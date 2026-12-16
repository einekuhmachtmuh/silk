#include "renderer.h"
#include "debug.h"

#ifdef SILK_DEBUG

#include <float.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SILK_DEBUG_CPU_METRIC_CAPACITY 48u
#define SILK_DEBUG_GPU_METRIC_CAPACITY 32u
#define SILK_DEBUG_GPU_FRAME_RING_SIZE 4u
#define SILK_DEBUG_GPU_SCOPE_CAPACITY 64u
#define SILK_DEBUG_REPORT_INTERVAL 120u
#define SILK_DEBUG_GPU_INVALID_SCOPE UINT32_MAX

typedef struct SilkDebugCpuMetric
{
	char label[64];
	uint64_t count;
	double total_ms;
	double minimum_ms;
	double maximum_ms;
} SilkDebugCpuMetric;

typedef struct SilkDebugGpuMetric
{
	char label[64];
	uint64_t count;
	double total_ms;
	double minimum_ms;
	double maximum_ms;
} SilkDebugGpuMetric;

typedef struct SilkDebugGpuScope
{
	ID3D11Query *start_query;
	ID3D11Query *end_query;
	char label[64];
	int ended;
} SilkDebugGpuScope;

typedef struct SilkDebugGpuFrame
{
	ID3D11Query *disjoint_query;
	SilkDebugGpuScope scopes[SILK_DEBUG_GPU_SCOPE_CAPACITY];
	uint32_t scope_count;
	int pending;
} SilkDebugGpuFrame;

typedef struct SilkDebugGpuProfiler
{
	SilkDebugGpuFrame frames[SILK_DEBUG_GPU_FRAME_RING_SIZE];
	SilkDebugGpuMetric metrics[SILK_DEBUG_GPU_METRIC_CAPACITY];
	uint32_t cursor;
	int active_slot;
	uint64_t skipped_frames;
	uint64_t invalid_frames;
	uint64_t scope_overflows;
	int enabled;
} SilkDebugGpuProfiler;

static SRWLOCK silk_debug_cpu_lock = SRWLOCK_INIT;
static SilkDebugCpuMetric silk_debug_cpu_metrics[SILK_DEBUG_CPU_METRIC_CAPACITY];
static LARGE_INTEGER silk_debug_qpc_frequency;
static int silk_debug_qpc_available;
static uint32_t silk_debug_report_frame_count;

static void silk_debug_release_query(ID3D11Query **query)
{
	if (query != NULL && *query != NULL)
	{
		(*query)->lpVtbl->Release(*query);
		*query = NULL;
	}
}

static void silk_debug_release_gpu_frame(SilkDebugGpuFrame *frame)
{
	uint32_t i;

	if (frame == NULL)
		return;
	silk_debug_release_query(&frame->disjoint_query);
	for (i = 0u; i < SILK_DEBUG_GPU_SCOPE_CAPACITY; ++i)
	{
		silk_debug_release_query(&frame->scopes[i].start_query);
		silk_debug_release_query(&frame->scopes[i].end_query);
	}
	memset(frame, 0, sizeof(*frame));
}

static int silk_debug_bind_stderr(HANDLE source)
{
	HANDLE duplicate = NULL;
	int descriptor, result;

	if (source == NULL || source == INVALID_HANDLE_VALUE ||
		!DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &duplicate, 0u, TRUE, DUPLICATE_SAME_ACCESS))
		return 0;

	descriptor = _open_osfhandle((intptr_t)duplicate, _O_TEXT);
	if (descriptor < 0)
	{
		CloseHandle(duplicate);
		return 0;
	}

	result = _dup2(descriptor, _fileno(stderr));
	_close(descriptor);
	return result == 0;
}

void silk_debug_console_init(void)
{
	HANDLE standard_error, console_output;
	DWORD error;

	if (!AttachConsole(ATTACH_PARENT_PROCESS))
	{
		error = GetLastError();
		if (error != ERROR_ACCESS_DENIED && !AllocConsole())
			OutputDebugStringA("Silk debug: unable to attach to or allocate a console.\n");
	}

	standard_error = GetStdHandle(STD_ERROR_HANDLE);
	if (!silk_debug_bind_stderr(standard_error))
	{
		console_output = CreateFileW(L"CONOUT$",
									 GENERIC_WRITE,
									 FILE_SHARE_READ | FILE_SHARE_WRITE,
									 NULL,
									 OPEN_EXISTING,
									 FILE_ATTRIBUTE_NORMAL,
									 NULL);
		if (console_output != INVALID_HANDLE_VALUE)
		{
			silk_debug_bind_stderr(console_output);
			CloseHandle(console_output);
		}
	}

	setvbuf(stderr, NULL, _IONBF, 0);
	silk_debug_qpc_available =
		QueryPerformanceFrequency(&silk_debug_qpc_frequency) && silk_debug_qpc_frequency.QuadPart > 0;
	if (!silk_debug_qpc_available)
		OutputDebugStringA("Silk debug: QueryPerformanceFrequency unavailable; CPU timings disabled.\n");
	else
		silk_debug_log_a("[DEBUG] stderr diagnostics and CPU/GPU profiling enabled.\n");
}

void silk_debug_log_a(const char *message)
{
	if (message == NULL)
		return;
	fputs(message, stderr);
	fflush(stderr);
	OutputDebugStringA(message);
}

void silk_debug_log_w(const wchar_t *message)
{
	char converted[2048];

	if (message == NULL)
		return;
	OutputDebugStringW(message);
	if (WideCharToMultiByte(CP_ACP, 0u, message, -1, converted, (int)sizeof(converted), NULL, NULL) > 0)
	{
		fputs(converted, stderr);
		fflush(stderr);
	}
}

void silk_debug_cpu_begin(SilkDebugCpuTimer *timer)
{
	LARGE_INTEGER counter;

	if (timer == NULL)
		return;
	timer->start_ticks = 0;
	timer->valid = silk_debug_qpc_available && QueryPerformanceCounter(&counter);
	if (timer->valid)
		timer->start_ticks = counter.QuadPart;
}

void silk_debug_cpu_end(const char *label, const SilkDebugCpuTimer *timer)
{
	LARGE_INTEGER counter;
	SilkDebugCpuMetric *metric = NULL;
	double elapsed_ms;
	uint32_t i;

	if (label == NULL || timer == NULL || !timer->valid || !silk_debug_qpc_available ||
		!QueryPerformanceCounter(&counter) || counter.QuadPart < timer->start_ticks)
		return;

	elapsed_ms = (double)(counter.QuadPart - timer->start_ticks) * 1000.0 / (double)silk_debug_qpc_frequency.QuadPart;
	AcquireSRWLockExclusive(&silk_debug_cpu_lock);
	for (i = 0u; i < SILK_DEBUG_CPU_METRIC_CAPACITY; ++i)
	{
		if (silk_debug_cpu_metrics[i].count != 0u && strcmp(silk_debug_cpu_metrics[i].label, label) == 0)
		{
			metric = &silk_debug_cpu_metrics[i];
			break;
		}
		if (metric == NULL && silk_debug_cpu_metrics[i].count == 0u)
			metric = &silk_debug_cpu_metrics[i];
	}
	if (metric != NULL)
	{
		if (metric->count == 0u)
		{
			snprintf(metric->label, sizeof(metric->label), "%s", label);
			metric->minimum_ms = elapsed_ms;
			metric->maximum_ms = elapsed_ms;
		}
		else
		{
			if (elapsed_ms < metric->minimum_ms)
				metric->minimum_ms = elapsed_ms;
			if (elapsed_ms > metric->maximum_ms)
				metric->maximum_ms = elapsed_ms;
		}
		metric->count++;
		metric->total_ms += elapsed_ms;
	}
	ReleaseSRWLockExclusive(&silk_debug_cpu_lock);
}

static void silk_debug_print_cpu_report(void)
{
	SilkDebugCpuMetric snapshot[SILK_DEBUG_CPU_METRIC_CAPACITY];
	uint32_t count = 0u, i;

	AcquireSRWLockExclusive(&silk_debug_cpu_lock);
	for (i = 0u; i < SILK_DEBUG_CPU_METRIC_CAPACITY; ++i)
	{
		if (silk_debug_cpu_metrics[i].count != 0u)
		{
			snapshot[count++] = silk_debug_cpu_metrics[i];
			memset(&silk_debug_cpu_metrics[i], 0, sizeof(silk_debug_cpu_metrics[i]));
		}
	}
	ReleaseSRWLockExclusive(&silk_debug_cpu_lock);

	if (count == 0u)
		return;
	fprintf(stderr, "[PERF][CPU] aggregated timings (ms; each sample is one measured scope):\n");
	for (i = 0u; i < count; ++i)
	{
		const SilkDebugCpuMetric *metric = &snapshot[i];
		fprintf(stderr,
				"[PERF][CPU] %-38s n=%llu avg=%8.3f min=%8.3f max=%8.3f total=%9.3f\n",
				metric->label,
				(unsigned long long)metric->count,
				metric->total_ms / (double)metric->count,
				metric->minimum_ms,
				metric->maximum_ms,
				metric->total_ms);
	}
}

static void silk_debug_gpu_metric_add(SilkDebugGpuProfiler *profiler, const char *label, double elapsed_ms)
{
	SilkDebugGpuMetric *metric = NULL;
	uint32_t i;

	for (i = 0u; i < SILK_DEBUG_GPU_METRIC_CAPACITY; ++i)
	{
		if (profiler->metrics[i].count != 0u && strcmp(profiler->metrics[i].label, label) == 0)
		{
			metric = &profiler->metrics[i];
			break;
		}
		if (metric == NULL && profiler->metrics[i].count == 0u)
			metric = &profiler->metrics[i];
	}
	if (metric == NULL)
		return;
	if (metric->count == 0u)
	{
		snprintf(metric->label, sizeof(metric->label), "%s", label);
		metric->minimum_ms = elapsed_ms;
		metric->maximum_ms = elapsed_ms;
	}
	else
	{
		if (elapsed_ms < metric->minimum_ms)
			metric->minimum_ms = elapsed_ms;
		if (elapsed_ms > metric->maximum_ms)
			metric->maximum_ms = elapsed_ms;
	}
	metric->count++;
	metric->total_ms += elapsed_ms;
}

static int
silk_debug_gpu_collect_frame(SilkRenderer *renderer, SilkDebugGpuProfiler *profiler, SilkDebugGpuFrame *frame)
{
	D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint;
	HRESULT hr;
	uint32_t i;

	if (!frame->pending)
		return 1;

	hr = ID3D11DeviceContext_GetData(renderer->context,
									 (ID3D11Asynchronous *)frame->disjoint_query,
									 &disjoint,
									 sizeof(disjoint),
									 D3D11_ASYNC_GETDATA_DONOTFLUSH);
	if (hr == S_FALSE)
		return 0;
	if (FAILED(hr))
	{
		SILK_DEBUG_LOG_A("Silk debug: GPU disjoint-query GetData failed; dropping one profiling frame.\n");
		frame->pending = 0;
		profiler->invalid_frames++;
		return 1;
	}

	if (disjoint.Disjoint || disjoint.Frequency == 0u)
	{
		frame->pending = 0;
		profiler->invalid_frames++;
		return 1;
	}

	double scope_times[SILK_DEBUG_GPU_SCOPE_CAPACITY] = {0.0};
	for (i = 0u; i < frame->scope_count; ++i)
	{
		SilkDebugGpuScope *scope = &frame->scopes[i];
		UINT64 start_timestamp, end_timestamp;

		if (!scope->ended)
			continue;
		hr = ID3D11DeviceContext_GetData(renderer->context,
										 (ID3D11Asynchronous *)scope->start_query,
										 &start_timestamp,
										 sizeof(start_timestamp),
										 D3D11_ASYNC_GETDATA_DONOTFLUSH);
		if (hr == S_FALSE)
			return 0;
		if (FAILED(hr))
		{
			SILK_DEBUG_LOG_A("Silk debug: GPU start-timestamp GetData failed; dropping one profiling frame.\n");
			frame->pending = 0;
			profiler->invalid_frames++;
			return 1;
		}
		hr = ID3D11DeviceContext_GetData(renderer->context,
										 (ID3D11Asynchronous *)scope->end_query,
										 &end_timestamp,
										 sizeof(end_timestamp),
										 D3D11_ASYNC_GETDATA_DONOTFLUSH);
		if (hr == S_FALSE)
			return 0;
		if (FAILED(hr) || end_timestamp < start_timestamp)
		{
			SILK_DEBUG_LOG_A("Silk debug: invalid GPU timestamp pair; dropping one profiling frame.\n");
			frame->pending = 0;
			profiler->invalid_frames++;
			return 1;
		}

		scope_times[i] = (double)(end_timestamp - start_timestamp) * 1000.0 / (double)disjoint.Frequency;
	}

	for (i = 0u; i < frame->scope_count; ++i)
	{
		if (frame->scopes[i].ended)
			silk_debug_gpu_metric_add(profiler, frame->scopes[i].label, scope_times[i]);
	}

	frame->pending = 0;
	return 1;
}

void silk_debug_gpu_profiler_init(SilkRenderer *renderer)
{
	SilkDebugGpuProfiler *profiler;
	D3D11_QUERY_DESC desc;
	uint32_t i;

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL)
		return;

	profiler = (SilkDebugGpuProfiler *)calloc(1u, sizeof(*profiler));
	if (profiler == NULL)
	{
		SILK_DEBUG_LOG_A("Silk debug: GPU profiler allocation failed; CPU profiling remains active.\n");
		return;
	}

	memset(&desc, 0, sizeof(desc));
	desc.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
	for (i = 0u; i < SILK_DEBUG_GPU_FRAME_RING_SIZE; ++i)
	{
		const HRESULT hr = ID3D11Device_CreateQuery(renderer->device, &desc, &profiler->frames[i].disjoint_query);
		if (FAILED(hr))
		{
			char message[192];
			snprintf(message,
					 sizeof(message),
					 "Silk debug: create timestamp-disjoint query failed (HRESULT=0x%08lx).\n",
					 (unsigned long)hr);
			SILK_DEBUG_LOG_A(message);
			for (i = 0u; i < SILK_DEBUG_GPU_FRAME_RING_SIZE; ++i)
				silk_debug_release_gpu_frame(&profiler->frames[i]);
			free(profiler);
			return;
		}
	}

	profiler->active_slot = -1;
	profiler->enabled = 1;
	renderer->debug_gpu_profiler = profiler;
	SILK_DEBUG_LOG_A("[DEBUG] D3D11 timestamp profiler ready (4-frame query ring; no blocking readback).\n");
}

void silk_debug_gpu_profiler_destroy(SilkRenderer *renderer)
{
	SilkDebugGpuProfiler *profiler;
	uint32_t i;

	if (renderer == NULL || renderer->debug_gpu_profiler == NULL)
		return;
	profiler = renderer->debug_gpu_profiler;
	renderer->debug_gpu_profiler = NULL;
	for (i = 0u; i < SILK_DEBUG_GPU_FRAME_RING_SIZE; ++i)
		silk_debug_release_gpu_frame(&profiler->frames[i]);
	free(profiler);
}

void silk_debug_gpu_frame_begin(SilkRenderer *renderer)
{
	SilkDebugGpuProfiler *profiler = renderer != NULL ? renderer->debug_gpu_profiler : NULL;
	SilkDebugGpuFrame *frame;
	uint32_t slot;

	if (profiler == NULL || !profiler->enabled || renderer->context == NULL)
		return;

	slot = profiler->cursor;
	profiler->cursor = (profiler->cursor + 1u) % SILK_DEBUG_GPU_FRAME_RING_SIZE;
	frame = &profiler->frames[slot];
	if (frame->pending && !silk_debug_gpu_collect_frame(renderer, profiler, frame))
	{
		profiler->skipped_frames++;
		return;
	}

	frame->scope_count = 0u;
	for (uint32_t i = 0u; i < SILK_DEBUG_GPU_SCOPE_CAPACITY; ++i)
	{
		frame->scopes[i].label[0] = '\0';
		frame->scopes[i].ended = 0;
	}
	ID3D11DeviceContext_Begin(renderer->context, (ID3D11Asynchronous *)frame->disjoint_query);
	profiler->active_slot = (int)slot;
}

uint32_t silk_debug_gpu_timestamp_begin(SilkRenderer *renderer, const char *label)
{
	SilkDebugGpuProfiler *profiler = renderer != NULL ? renderer->debug_gpu_profiler : NULL;
	SilkDebugGpuFrame *frame;
	SilkDebugGpuScope *scope;
	D3D11_QUERY_DESC desc;
	HRESULT hr;
	uint32_t index;

	if (profiler == NULL || !profiler->enabled || profiler->active_slot < 0 || label == NULL)
		return SILK_DEBUG_GPU_INVALID_SCOPE;
	frame = &profiler->frames[profiler->active_slot];
	if (frame->scope_count >= SILK_DEBUG_GPU_SCOPE_CAPACITY)
	{
		profiler->scope_overflows++;
		return SILK_DEBUG_GPU_INVALID_SCOPE;
	}

	index = frame->scope_count++;
	scope = &frame->scopes[index];
	memset(&desc, 0, sizeof(desc));
	desc.Query = D3D11_QUERY_TIMESTAMP;
	if (scope->start_query == NULL)
	{
		hr = ID3D11Device_CreateQuery(renderer->device, &desc, &scope->start_query);
		if (FAILED(hr))
			goto query_failure;
	}
	if (scope->end_query == NULL)
	{
		hr = ID3D11Device_CreateQuery(renderer->device, &desc, &scope->end_query);
		if (FAILED(hr))
			goto query_failure;
	}

	snprintf(scope->label, sizeof(scope->label), "%s", label);
	scope->ended = 0;
	ID3D11DeviceContext_End(renderer->context, (ID3D11Asynchronous *)scope->start_query);
	return index;

query_failure:
{
	char message[192];
	snprintf(message,
			 sizeof(message),
			 "Silk debug: create timestamp query failed (HRESULT=0x%08lx); GPU profiling disabled.\n",
			 (unsigned long)hr);
	SILK_DEBUG_LOG_A(message);
	profiler->enabled = 0;
}
	return SILK_DEBUG_GPU_INVALID_SCOPE;
}

void silk_debug_gpu_timestamp_end(SilkRenderer *renderer, uint32_t scope_index)
{
	SilkDebugGpuProfiler *profiler = renderer != NULL ? renderer->debug_gpu_profiler : NULL;
	SilkDebugGpuFrame *frame;
	SilkDebugGpuScope *scope;

	if (profiler == NULL || profiler->active_slot < 0 || scope_index == SILK_DEBUG_GPU_INVALID_SCOPE)
		return;
	frame = &profiler->frames[profiler->active_slot];
	if (scope_index >= frame->scope_count)
		return;
	scope = &frame->scopes[scope_index];
	if (scope->start_query == NULL || scope->end_query == NULL || scope->ended)
		return;
	ID3D11DeviceContext_End(renderer->context, (ID3D11Asynchronous *)scope->end_query);
	scope->ended = 1;
}

void silk_debug_gpu_frame_end(SilkRenderer *renderer)
{
	SilkDebugGpuProfiler *profiler = renderer != NULL ? renderer->debug_gpu_profiler : NULL;
	SilkDebugGpuFrame *frame;

	if (profiler == NULL || profiler->active_slot < 0)
		return;
	frame = &profiler->frames[profiler->active_slot];
	ID3D11DeviceContext_End(renderer->context, (ID3D11Asynchronous *)frame->disjoint_query);
	frame->pending = 1;
	profiler->active_slot = -1;
}

static void silk_debug_print_gpu_report(SilkDebugGpuProfiler *profiler)
{
	uint32_t i, count = 0u;

	if (profiler == NULL)
		return;
	for (i = 0u; i < SILK_DEBUG_GPU_METRIC_CAPACITY; ++i)
		if (profiler->metrics[i].count != 0u)
			count++;

	if (count != 0u)
	{
		fprintf(stderr, "[PERF][GPU] timestamp intervals (ms; distinct from CPU submit time):\n");
		for (i = 0u; i < SILK_DEBUG_GPU_METRIC_CAPACITY; ++i)
		{
			const SilkDebugGpuMetric *metric = &profiler->metrics[i];
			if (metric->count == 0u)
				continue;
			fprintf(stderr,
					"[PERF][GPU] %-38s n=%llu avg=%8.3f min=%8.3f max=%8.3f total=%9.3f\n",
					metric->label,
					(unsigned long long)metric->count,
					metric->total_ms / (double)metric->count,
					metric->minimum_ms,
					metric->maximum_ms,
					metric->total_ms);
		}
	}

	if (profiler->skipped_frames != 0u || profiler->invalid_frames != 0u || profiler->scope_overflows != 0u)
		fprintf(stderr,
				"[PERF][GPU] skipped_frames=%llu invalid_frames=%llu scope_overflows=%llu\n",
				(unsigned long long)profiler->skipped_frames,
				(unsigned long long)profiler->invalid_frames,
				(unsigned long long)profiler->scope_overflows);

	memset(profiler->metrics, 0, sizeof(profiler->metrics));
	profiler->skipped_frames = 0u;
	profiler->invalid_frames = 0u;
	profiler->scope_overflows = 0u;
}

void silk_debug_report_frame(SilkRenderer *renderer)
{
	++silk_debug_report_frame_count;
	if (silk_debug_report_frame_count < SILK_DEBUG_REPORT_INTERVAL)
		return;
	silk_debug_report_frame_count = 0u;
	silk_debug_print_cpu_report();
	silk_debug_print_gpu_report(renderer != NULL ? renderer->debug_gpu_profiler : NULL);
}

void silk_debug_report_final(SilkRenderer *renderer)
{
	SilkDebugGpuProfiler *profiler = renderer != NULL ? renderer->debug_gpu_profiler : NULL;
	uint32_t i, pending = 0u;

	if (profiler != NULL)
	{
		for (i = 0u; i < SILK_DEBUG_GPU_FRAME_RING_SIZE; ++i)
		{
			if (profiler->frames[i].pending && !silk_debug_gpu_collect_frame(renderer, profiler, &profiler->frames[i]))
				pending++;
		}
		silk_debug_print_gpu_report(profiler);
		if (pending != 0u)
			fprintf(stderr,
					"[PERF][GPU] %u profiling frame(s) remained in flight at shutdown; no wait was issued.\n",
					pending);
	}

	silk_debug_print_cpu_report();
}

#endif
