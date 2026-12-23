#include "debug.h"

#include <errno.h>
#include <inttypes.h>
#include <io.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifdef SILK_DEBUG

#define SILK_DEBUG_CPU_METRIC_CAPACITY 40u
#define SILK_DEBUG_GPU_METRIC_CAPACITY 24u

typedef struct SilkDebugGpuMetric
{
	char label[96];
	uint64_t count;
	double minimum_ms;
	double maximum_ms;
	double total_ms;
} SilkDebugGpuMetric;

typedef struct SilkDebugCpuMetric
{
	char label[96];
	uint64_t count;
	double minimum_ms;
	double maximum_ms;
	double total_ms;
} SilkDebugCpuMetric;

static FILE *silk_debug_log_file = NULL;
static LARGE_INTEGER silk_debug_qpc_frequency;
static SRWLOCK silk_debug_output_lock = SRWLOCK_INIT;
static SRWLOCK silk_debug_metric_lock = SRWLOCK_INIT;
static SilkDebugCpuMetric silk_debug_cpu_metrics[SILK_DEBUG_CPU_METRIC_CAPACITY];
static SilkDebugGpuMetric silk_debug_gpu_metrics[SILK_DEBUG_GPU_METRIC_CAPACITY];
static uint64_t silk_debug_gpu_dropped_samples;
static uint64_t silk_debug_gpu_query_errors;

static int silk_debug_stream_has_valid_handle(FILE *stream)
{
	int descriptor;
	intptr_t native_handle;

	if (stream == NULL)
		return 0;

	descriptor = _fileno(stream);
	if (descriptor < 0)
		return 0;

	native_handle = _get_osfhandle(descriptor);
	return native_handle != (intptr_t)-1 && native_handle != (intptr_t)-2 && native_handle != (intptr_t)0;
}

static int silk_debug_stream_is_redirected(FILE *stream)
{
	int descriptor;
	intptr_t native_handle;
	DWORD file_type;

	if (!silk_debug_stream_has_valid_handle(stream))
		return 0;

	descriptor = _fileno(stream);
	native_handle = _get_osfhandle(descriptor);

	SetLastError(ERROR_SUCCESS);
	file_type = GetFileType((HANDLE)native_handle);
	return file_type == FILE_TYPE_DISK || file_type == FILE_TYPE_PIPE;
}

#endif

static void silk_debug_emit(const char *message)
{
	if (message == NULL)
		return;

#ifdef SILK_DEBUG
	AcquireSRWLockExclusive(&silk_debug_output_lock);
#endif

	OutputDebugStringA(message);
	fputs(message, stderr);
	fflush(stderr);

#ifdef SILK_DEBUG
	if (silk_debug_log_file != NULL)
	{
		fputs(message, silk_debug_log_file);
		fflush(silk_debug_log_file);
	}
	ReleaseSRWLockExclusive(&silk_debug_output_lock);
#endif
}

static void silk_debug_format_system_message(DWORD error_code, char *buffer, size_t buffer_size)
{
	DWORD length;

	if (buffer == NULL || buffer_size == 0u)
		return;

	length = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
							NULL,
							error_code,
							MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
							buffer,
							(DWORD)buffer_size,
							NULL);
	if (length == 0u)
	{
		snprintf(buffer, buffer_size, "system message unavailable");
		return;
	}

	while (length > 0u && (buffer[length - 1u] == '\r' || buffer[length - 1u] == '\n'))
	{
		buffer[length - 1u] = '\0';
		--length;
	}
}

void silk_debug_report_failure(const char *operation, HRESULT hresult, DWORD win32_error)
{
	char message[1024];
	char system_message[256];
	size_t offset = 0u;
	int written;

	message[0] = '\0';
	written = snprintf(message, sizeof(message), "Silk failure: %s", operation != NULL ? operation : "unknown operation");
	if (written > 0)
		offset = (size_t)written < sizeof(message) ? (size_t)written : sizeof(message) - 1u;

	if (FAILED(hresult) && offset < sizeof(message) - 1u)
	{
		silk_debug_format_system_message((DWORD)hresult, system_message, sizeof(system_message));
		written = snprintf(message + offset,
						   sizeof(message) - offset,
						   " | HRESULT=0x%08lx (%s)",
						   (unsigned long)(uint32_t)hresult,
						   system_message);
		if (written > 0)
			offset += (size_t)written < sizeof(message) - offset ? (size_t)written : sizeof(message) - offset - 1u;
	}

	if (win32_error != ERROR_SUCCESS && offset < sizeof(message) - 1u)
	{
		silk_debug_format_system_message(win32_error, system_message, sizeof(system_message));
		written = snprintf(message + offset,
						   sizeof(message) - offset,
						   " | Win32=%lu (%s)",
						   (unsigned long)win32_error,
						   system_message);
		if (written > 0)
			offset += (size_t)written < sizeof(message) - offset ? (size_t)written : sizeof(message) - offset - 1u;
	}

	if (offset < sizeof(message) - 2u)
	{
		message[offset++] = '.';
		message[offset++] = '\n';
		message[offset] = '\0';
	}

	silk_debug_emit(message);
}

#ifdef SILK_DEBUG

void silk_debug_initialize(void)
{
	if (silk_debug_stream_is_redirected(stderr))
	{
		silk_debug_log("debug output: inherited stderr redirect detected; skipping console attach to preserve it.\n");
	}
	else
	{
		BOOL attached = AttachConsole(ATTACH_PARENT_PROCESS);

		if (!attached)
		{
			DWORD error_code = GetLastError();
			if (error_code != ERROR_ACCESS_DENIED && !AllocConsole())
				silk_debug_report_failure("AllocConsole", S_OK, GetLastError());
		}

		if (GetConsoleWindow() != NULL)
		{
			if (!silk_debug_stream_has_valid_handle(stderr) && freopen("CONOUT$", "w", stderr) == NULL)
				silk_debug_log("cannot attach CRT stderr to console: %s\n", strerror(errno));
			setvbuf(stderr, NULL, _IONBF, 0);
		}
	}

	if (!QueryPerformanceFrequency(&silk_debug_qpc_frequency) || silk_debug_qpc_frequency.QuadPart <= 0)
	{
		silk_debug_qpc_frequency.QuadPart = 0;
		silk_debug_report_failure("QueryPerformanceFrequency for diagnostics", E_FAIL, GetLastError());
	}
}

void silk_debug_open_log(void)
{
	DWORD error_code;

	if (silk_debug_stream_is_redirected(stderr))
	{
		silk_debug_log("debug output: preserving the inherited stderr redirection; fallback tests/debug.log is not opened.\n");
		return;
	}

	if (!CreateDirectoryA("tests", NULL))
	{
		error_code = GetLastError();
		if (error_code != ERROR_ALREADY_EXISTS)
			silk_debug_report_failure("CreateDirectoryA(tests)", S_OK, error_code);
	}

	silk_debug_log_file = fopen("tests/debug.log", "ab");
	if (silk_debug_log_file == NULL)
	{
		char message[256];
		snprintf(message,
				 sizeof(message),
				 "Silk debug: cannot open tests/debug.log: %s\n",
				 strerror(errno));
		silk_debug_emit(message);
		return;
	}

	silk_debug_log("----- debug session started -----\n");
}

void silk_debug_log(const char *format, ...)
{
	char body[1536];
	char message[1792];
	LARGE_INTEGER counter;
	double elapsed_ms = 0.0;
	va_list arguments;
	int written;

	if (format == NULL)
		return;

	va_start(arguments, format);
	written = vsnprintf(body, sizeof(body), format, arguments);
	va_end(arguments);
	if (written < 0)
		return;

	if (silk_debug_qpc_frequency.QuadPart > 0 && QueryPerformanceCounter(&counter))
		elapsed_ms = (double)counter.QuadPart * 1000.0 / (double)silk_debug_qpc_frequency.QuadPart;

	snprintf(message,
			 sizeof(message),
			 "[%10.3f ms][thread=%lu] %s",
			 elapsed_ms,
			 (unsigned long)GetCurrentThreadId(),
			 body);
	silk_debug_emit(message);
}

void silk_debug_cpu_begin(SilkDebugCpuTimer *timer)
{
	if (timer == NULL)
		return;

	timer->valid = 0;
	timer->start_ticks.QuadPart = 0;
	if (silk_debug_qpc_frequency.QuadPart > 0)
		timer->valid = QueryPerformanceCounter(&timer->start_ticks);
}

void silk_debug_cpu_end(const char *label, const SilkDebugCpuTimer *timer)
{
	LARGE_INTEGER end_ticks;
	SilkDebugCpuMetric *metric = NULL;
	double elapsed_ms;
	uint32_t index;

	if (label == NULL || timer == NULL || !timer->valid ||
		!QueryPerformanceCounter(&end_ticks) || end_ticks.QuadPart < timer->start_ticks.QuadPart ||
		silk_debug_qpc_frequency.QuadPart <= 0)
		return;

	elapsed_ms = (double)(end_ticks.QuadPart - timer->start_ticks.QuadPart) * 1000.0 /
				 (double)silk_debug_qpc_frequency.QuadPart;

	AcquireSRWLockExclusive(&silk_debug_metric_lock);
	for (index = 0u; index < SILK_DEBUG_CPU_METRIC_CAPACITY; ++index)
	{
		if (silk_debug_cpu_metrics[index].count != 0u &&
			strcmp(silk_debug_cpu_metrics[index].label, label) == 0)
		{
			metric = &silk_debug_cpu_metrics[index];
			break;
		}
		if (metric == NULL && silk_debug_cpu_metrics[index].count == 0u)
			metric = &silk_debug_cpu_metrics[index];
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
		++metric->count;
		metric->total_ms += elapsed_ms;
	}
	ReleaseSRWLockExclusive(&silk_debug_metric_lock);
}

void silk_debug_gpu_record(const char *label, double elapsed_ms)
{
	SilkDebugGpuMetric *metric = NULL;
	uint32_t index;

	if (label == NULL || !isfinite(elapsed_ms) || elapsed_ms < 0.0)
	{
		silk_debug_gpu_note_error();
		return;
	}

	AcquireSRWLockExclusive(&silk_debug_metric_lock);
	for (index = 0u; index < SILK_DEBUG_GPU_METRIC_CAPACITY; ++index)
	{
		if (silk_debug_gpu_metrics[index].count != 0u &&
			strcmp(silk_debug_gpu_metrics[index].label, label) == 0)
		{
			metric = &silk_debug_gpu_metrics[index];
			break;
		}
		if (metric == NULL && silk_debug_gpu_metrics[index].count == 0u)
			metric = &silk_debug_gpu_metrics[index];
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
		++metric->count;
		metric->total_ms += elapsed_ms;
	}
	else
	{
		++silk_debug_gpu_query_errors;
	}
	ReleaseSRWLockExclusive(&silk_debug_metric_lock);
}

void silk_debug_gpu_note_drop(void)
{
	AcquireSRWLockExclusive(&silk_debug_metric_lock);
	++silk_debug_gpu_dropped_samples;
	ReleaseSRWLockExclusive(&silk_debug_metric_lock);
}

void silk_debug_gpu_note_error(void)
{
	AcquireSRWLockExclusive(&silk_debug_metric_lock);
	++silk_debug_gpu_query_errors;
	ReleaseSRWLockExclusive(&silk_debug_metric_lock);
}

void silk_debug_write_summary(uint64_t frame_count)
{
	SilkDebugCpuMetric cpu_snapshot[SILK_DEBUG_CPU_METRIC_CAPACITY];
	SilkDebugGpuMetric gpu_snapshot[SILK_DEBUG_GPU_METRIC_CAPACITY];
	uint32_t cpu_metric_count = 0u;
	uint32_t gpu_metric_count = 0u;
	uint64_t gpu_dropped_samples;
	uint64_t gpu_query_errors;
	uint32_t index;

	AcquireSRWLockExclusive(&silk_debug_metric_lock);
	for (index = 0u; index < SILK_DEBUG_CPU_METRIC_CAPACITY; ++index)
	{
		if (silk_debug_cpu_metrics[index].count != 0u)
			cpu_snapshot[cpu_metric_count++] = silk_debug_cpu_metrics[index];
	}
	for (index = 0u; index < SILK_DEBUG_GPU_METRIC_CAPACITY; ++index)
	{
		if (silk_debug_gpu_metrics[index].count != 0u)
			gpu_snapshot[gpu_metric_count++] = silk_debug_gpu_metrics[index];
	}
	gpu_dropped_samples = silk_debug_gpu_dropped_samples;
	gpu_query_errors = silk_debug_gpu_query_errors;
	ReleaseSRWLockExclusive(&silk_debug_metric_lock);

	silk_debug_log("shutdown summary: frames=%" PRIu64 ", cpu_metrics=%u, gpu_metrics=%u, gpu_dropped=%" PRIu64 ", gpu_query_errors=%" PRIu64 "\n",
				   frame_count,
				   cpu_metric_count,
				   gpu_metric_count,
				   gpu_dropped_samples,
				   gpu_query_errors);

	for (index = 0u; index < cpu_metric_count; ++index)
	{
		const SilkDebugCpuMetric *metric = &cpu_snapshot[index];
		silk_debug_log("[PERF][CPU] %s n=%" PRIu64 " avg=%.4f ms min=%.4f ms max=%.4f ms total=%.4f ms\n",
					   metric->label,
					   metric->count,
					   metric->total_ms / (double)metric->count,
					   metric->minimum_ms,
					   metric->maximum_ms,
					   metric->total_ms);
	}
	for (index = 0u; index < gpu_metric_count; ++index)
	{
		const SilkDebugGpuMetric *metric = &gpu_snapshot[index];
		silk_debug_log("[PERF][GPU] %s n=%" PRIu64 " avg=%.4f ms min=%.4f ms max=%.4f ms total=%.4f ms\n",
					   metric->label,
					   metric->count,
					   metric->total_ms / (double)metric->count,
					   metric->minimum_ms,
					   metric->maximum_ms,
					   metric->total_ms);
	}
}

void silk_debug_shutdown(void)
{
	silk_debug_log("----- debug session ended -----\n");

	if (silk_debug_log_file != NULL)
	{
		fflush(silk_debug_log_file);
		fclose(silk_debug_log_file);
		silk_debug_log_file = NULL;
	}
}

#endif
