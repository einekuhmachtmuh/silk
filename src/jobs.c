#include "jobs.h"
#include <windows.h>
#include <process.h>
#include <stdlib.h>

#define SILK_JOB_QUEUE_CAPACITY 128u
#define SILK_MAX_WORKERS 8u

typedef struct SilkJob
{
	SilkJobFn fn;
	void *argument;
} SilkJob;

struct SilkJobPool
{
	CRITICAL_SECTION lock;
	CONDITION_VARIABLE wake;
	CONDITION_VARIABLE idle;
	HANDLE workers[SILK_MAX_WORKERS];
	unsigned worker_count;
	unsigned read_index;
	unsigned write_index;
	unsigned queued;
	unsigned running;
	int stopping;
	SilkJob queue[SILK_JOB_QUEUE_CAPACITY];
};

static SilkJobPool g_pool;
static int g_pool_ready;

static unsigned __stdcall silk_worker_main(void *opaque)
{
	SilkJobPool *pool = (SilkJobPool *)opaque;

	for (;;)
	{
		SilkJob job;

		EnterCriticalSection(&pool->lock);
		while (pool->queued == 0u && !pool->stopping)
			SleepConditionVariableCS(&pool->wake, &pool->lock, INFINITE);

		if (pool->stopping && pool->queued == 0u)
		{
			LeaveCriticalSection(&pool->lock);
			break;
		}

		job = pool->queue[pool->read_index];
		pool->read_index = (pool->read_index + 1u) % SILK_JOB_QUEUE_CAPACITY;
		--pool->queued;
		++pool->running;
		LeaveCriticalSection(&pool->lock);

		job.fn(job.argument);

		EnterCriticalSection(&pool->lock);
		--pool->running;
		if (pool->queued == 0u && pool->running == 0u)
			WakeAllConditionVariable(&pool->idle);
		LeaveCriticalSection(&pool->lock);
	}

	return 0u;
}

int silk_jobs_init(unsigned worker_count)
{
	SYSTEM_INFO info;
	unsigned i;

	if (g_pool_ready)
		return 1;

	GetSystemInfo(&info);
	if (worker_count == 0u)
		worker_count = info.dwNumberOfProcessors > 1u ? info.dwNumberOfProcessors - 1u : 1u;
	if (worker_count > SILK_MAX_WORKERS)
		worker_count = SILK_MAX_WORKERS;

	ZeroMemory(&g_pool, sizeof(g_pool));
	InitializeCriticalSection(&g_pool.lock);
	InitializeConditionVariable(&g_pool.wake);
	InitializeConditionVariable(&g_pool.idle);

	for (i = 0u; i < worker_count; ++i)
	{
		uintptr_t handle = _beginthreadex(NULL, 0u, silk_worker_main, &g_pool, 0u, NULL);
		if (handle == 0u)
			break;
		g_pool.workers[i] = (HANDLE)handle;
		++g_pool.worker_count;
	}

	g_pool_ready = g_pool.worker_count != 0u;
	if (!g_pool_ready)
	{
		DeleteCriticalSection(&g_pool.lock);
		return 0;
	}
	return 1;
}

int silk_jobs_submit(SilkJobFn fn, void *argument)
{
	if (!g_pool_ready || fn == NULL)
		return 0;

	EnterCriticalSection(&g_pool.lock);
	if (g_pool.stopping || g_pool.queued == SILK_JOB_QUEUE_CAPACITY)
	{
		LeaveCriticalSection(&g_pool.lock);
		return 0;
	}

	g_pool.queue[g_pool.write_index].fn = fn;
	g_pool.queue[g_pool.write_index].argument = argument;
	g_pool.write_index = (g_pool.write_index + 1u) % SILK_JOB_QUEUE_CAPACITY;
	++g_pool.queued;
	WakeConditionVariable(&g_pool.wake);
	LeaveCriticalSection(&g_pool.lock);
	return 1;
}

void silk_jobs_wait(void)
{
	if (!g_pool_ready)
		return;

	EnterCriticalSection(&g_pool.lock);
	while (g_pool.queued != 0u || g_pool.running != 0u)
		SleepConditionVariableCS(&g_pool.idle, &g_pool.lock, INFINITE);
	LeaveCriticalSection(&g_pool.lock);
}

void silk_jobs_shutdown(void)
{
	unsigned i;

	if (!g_pool_ready)
		return;

	silk_jobs_wait();
	EnterCriticalSection(&g_pool.lock);
	g_pool.stopping = 1;
	WakeAllConditionVariable(&g_pool.wake);
	LeaveCriticalSection(&g_pool.lock);

	WaitForMultipleObjects(g_pool.worker_count, g_pool.workers, TRUE, INFINITE);
	for (i = 0u; i < g_pool.worker_count; ++i)
		CloseHandle(g_pool.workers[i]);

	DeleteCriticalSection(&g_pool.lock);
	ZeroMemory(&g_pool, sizeof(g_pool));
	g_pool_ready = 0;
}
