#include "jobs.h"
#include <windows.h>
#include <process.h>
#include <stdlib.h>

#define SILK_JOBS_QUEUE_CAPACITY 128u
#define SILK_JOBS_MAX_WORKERS 8u

typedef struct SilkJob
{
	SilkJobCallback callback;
	void *argument;
} SilkJob;

struct SilkJobPool
{
	CRITICAL_SECTION lock;
	CONDITION_VARIABLE wake;
	CONDITION_VARIABLE idle;
	HANDLE workers[SILK_JOBS_MAX_WORKERS];
	unsigned worker_count;
	unsigned read_index;
	unsigned write_index;
	unsigned queued;
	unsigned running;
	int stopping;
	SilkJob queue[SILK_JOBS_QUEUE_CAPACITY];
};

static SilkJobPool silk_jobs_pool;
static int silk_jobs_pool_ready;

static unsigned __stdcall silk_jobs_worker_main(void *opaque)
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
		pool->read_index = (pool->read_index + 1u) % SILK_JOBS_QUEUE_CAPACITY;
		--pool->queued;
		++pool->running;
		LeaveCriticalSection(&pool->lock);

		job.callback(job.argument);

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

	if (silk_jobs_pool_ready)
		return 1;

	GetSystemInfo(&info);
	if (worker_count == 0u)
		worker_count = info.dwNumberOfProcessors > 1u ? info.dwNumberOfProcessors - 1u : 1u;
	if (worker_count > SILK_JOBS_MAX_WORKERS)
		worker_count = SILK_JOBS_MAX_WORKERS;

	ZeroMemory(&silk_jobs_pool, sizeof(silk_jobs_pool));
	InitializeCriticalSection(&silk_jobs_pool.lock);
	InitializeConditionVariable(&silk_jobs_pool.wake);
	InitializeConditionVariable(&silk_jobs_pool.idle);

	for (i = 0u; i < worker_count; ++i)
	{
		uintptr_t handle = _beginthreadex(NULL, 0u, silk_jobs_worker_main, &silk_jobs_pool, 0u, NULL);
		if (handle == 0u)
			break;
		silk_jobs_pool.workers[i] = (HANDLE)handle;
		++silk_jobs_pool.worker_count;
	}

	silk_jobs_pool_ready = silk_jobs_pool.worker_count != 0u;
	if (!silk_jobs_pool_ready)
	{
		DeleteCriticalSection(&silk_jobs_pool.lock);
		return 0;
	}
	return 1;
}

int silk_jobs_submit(SilkJobCallback callback, void *argument)
{
	if (!silk_jobs_pool_ready || callback == NULL)
		return 0;

	EnterCriticalSection(&silk_jobs_pool.lock);
	if (silk_jobs_pool.stopping || silk_jobs_pool.queued == SILK_JOBS_QUEUE_CAPACITY)
	{
		LeaveCriticalSection(&silk_jobs_pool.lock);
		return 0;
	}

	silk_jobs_pool.queue[silk_jobs_pool.write_index].callback = callback;
	silk_jobs_pool.queue[silk_jobs_pool.write_index].argument = argument;
	silk_jobs_pool.write_index = (silk_jobs_pool.write_index + 1u) % SILK_JOBS_QUEUE_CAPACITY;
	++silk_jobs_pool.queued;
	WakeConditionVariable(&silk_jobs_pool.wake);
	LeaveCriticalSection(&silk_jobs_pool.lock);
	return 1;
}

void silk_jobs_wait(void)
{
	if (!silk_jobs_pool_ready)
		return;

	EnterCriticalSection(&silk_jobs_pool.lock);
	while (silk_jobs_pool.queued != 0u || silk_jobs_pool.running != 0u)
		SleepConditionVariableCS(&silk_jobs_pool.idle, &silk_jobs_pool.lock, INFINITE);
	LeaveCriticalSection(&silk_jobs_pool.lock);
}

void silk_jobs_shutdown(void)
{
	unsigned i;

	if (!silk_jobs_pool_ready)
		return;

	silk_jobs_wait();
	EnterCriticalSection(&silk_jobs_pool.lock);
	silk_jobs_pool.stopping = 1;
	WakeAllConditionVariable(&silk_jobs_pool.wake);
	LeaveCriticalSection(&silk_jobs_pool.lock);

	WaitForMultipleObjects(silk_jobs_pool.worker_count, silk_jobs_pool.workers, TRUE, INFINITE);
	for (i = 0u; i < silk_jobs_pool.worker_count; ++i)
		CloseHandle(silk_jobs_pool.workers[i]);

	DeleteCriticalSection(&silk_jobs_pool.lock);
	ZeroMemory(&silk_jobs_pool, sizeof(silk_jobs_pool));
	silk_jobs_pool_ready = 0;
}
