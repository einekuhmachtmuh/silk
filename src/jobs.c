#include "jobs.h"

#include <windows.h>
#include <process.h>
#include <stdint.h>

#define SILK_JOBS_QUEUE_CAPACITY 128u
#define SILK_JOBS_MAX_WORKERS 8u

typedef struct SilkJobBatch
{
	CRITICAL_SECTION lock;
	CONDITION_VARIABLE completed;
	size_t pending;
	int failed;
} SilkJobBatch;

typedef struct SilkJob
{
	SilkJobRangeCallback callback;
	void *context;
	size_t begin;
	size_t end;
	SilkJobBatch *batch;
} SilkJob;

typedef struct SilkJobPool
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
} SilkJobPool;

static SilkJobPool silk_jobs_pool;
static int silk_jobs_is_ready;

static void silk_jobs_complete_batch(SilkJobBatch *batch, int succeeded)
{
	EnterCriticalSection(&batch->lock);
	if (!succeeded)
		batch->failed = 1;
	if (batch->pending > 0u)
		--batch->pending;
	if (batch->pending == 0u)
		WakeAllConditionVariable(&batch->completed);
	LeaveCriticalSection(&batch->lock);
}

static void silk_jobs_execute(const SilkJob *job)
{
	int succeeded = job->callback(job->context, job->begin, job->end);
	silk_jobs_complete_batch(job->batch, succeeded);
}

static unsigned __stdcall silk_jobs_run_worker(void *opaque)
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

		silk_jobs_execute(&job);

		EnterCriticalSection(&pool->lock);
		--pool->running;
		if (pool->queued == 0u && pool->running == 0u)
			WakeAllConditionVariable(&pool->idle);
		LeaveCriticalSection(&pool->lock);
	}

	return 0u;
}

static int silk_jobs_enqueue(const SilkJob *job)
{
	SilkJobPool *pool = &silk_jobs_pool;

	EnterCriticalSection(&pool->lock);
	if (pool->stopping || pool->queued == SILK_JOBS_QUEUE_CAPACITY)
	{
		LeaveCriticalSection(&pool->lock);
		return 0;
	}

	pool->queue[pool->write_index] = *job;
	pool->write_index = (pool->write_index + 1u) % SILK_JOBS_QUEUE_CAPACITY;
	++pool->queued;
	WakeConditionVariable(&pool->wake);
	LeaveCriticalSection(&pool->lock);
	return 1;
}

int silk_jobs_init(unsigned worker_count)
{
	SYSTEM_INFO system_info;
	unsigned worker_index;

	if (silk_jobs_is_ready)
		return 1;

	GetSystemInfo(&system_info);
	if (worker_count == 0u)
	{
		worker_count = system_info.dwNumberOfProcessors > 1u
			? system_info.dwNumberOfProcessors - 1u
			: 1u;
	}
	if (worker_count > SILK_JOBS_MAX_WORKERS)
		worker_count = SILK_JOBS_MAX_WORKERS;
	if (worker_count == 0u)
		worker_count = 1u;

	ZeroMemory(&silk_jobs_pool, sizeof(silk_jobs_pool));
	InitializeCriticalSection(&silk_jobs_pool.lock);
	InitializeConditionVariable(&silk_jobs_pool.wake);
	InitializeConditionVariable(&silk_jobs_pool.idle);

	for (worker_index = 0u; worker_index < worker_count; ++worker_index)
	{
		uintptr_t handle = _beginthreadex(
			NULL, 0u, silk_jobs_run_worker, &silk_jobs_pool, 0u, NULL);
		if (handle == 0u)
			break;
		silk_jobs_pool.workers[worker_index] = (HANDLE)handle;
		++silk_jobs_pool.worker_count;
	}

	if (silk_jobs_pool.worker_count == 0u)
	{
		DeleteCriticalSection(&silk_jobs_pool.lock);
		ZeroMemory(&silk_jobs_pool, sizeof(silk_jobs_pool));
		return 0;
	}

	silk_jobs_is_ready = 1;
	return 1;
}

unsigned silk_jobs_worker_count(void)
{
	return silk_jobs_is_ready ? silk_jobs_pool.worker_count : 0u;
}

int silk_jobs_parallel_for(
	size_t item_count,
	size_t minimum_grain,
	SilkJobRangeCallback callback,
	void *context)
{
	SilkJobBatch batch;
	size_t partition_count;
	size_t range_count;
	size_t base_count;
	size_t remainder;
	size_t partition_index;
	int succeeded;

	if (callback == NULL)
		return 0;
	if (item_count == 0u)
		return 1;
	if (minimum_grain == 0u)
		minimum_grain = 1u;

	if (!silk_jobs_is_ready || silk_jobs_pool.worker_count == 0u ||
		item_count <= minimum_grain)
		return callback(context, 0u, item_count);

	/* Keep every submitted range at least minimum_grain elements wide. */
	range_count = item_count / minimum_grain;
	partition_count = (size_t)silk_jobs_pool.worker_count + 1u;
	if (partition_count > range_count)
		partition_count = range_count;
	if (partition_count < 2u)
		return callback(context, 0u, item_count);

	InitializeCriticalSection(&batch.lock);
	InitializeConditionVariable(&batch.completed);
	batch.pending = 1u;
	batch.failed = 0;
	base_count = item_count / partition_count;
	remainder = item_count % partition_count;

	for (partition_index = 1u; partition_index < partition_count; ++partition_index)
	{
		SilkJob job;
		const size_t begin = partition_index * base_count +
			(partition_index <= remainder ? partition_index : remainder);
		const size_t end = begin + base_count +
			(partition_index < remainder ? 1u : 0u);

		job.callback = callback;
		job.context = context;
		job.begin = begin;
		job.end = end;
		job.batch = &batch;

		EnterCriticalSection(&batch.lock);
		++batch.pending;
		LeaveCriticalSection(&batch.lock);

		if (!silk_jobs_enqueue(&job))
		{
			EnterCriticalSection(&batch.lock);
			--batch.pending;
			LeaveCriticalSection(&batch.lock);

			if (!callback(context, begin, end))
			{
				EnterCriticalSection(&batch.lock);
				batch.failed = 1;
				LeaveCriticalSection(&batch.lock);
			}
		}
	}

	{
		const SilkJob caller_job = {
			callback,
			context,
			0u,
			base_count + (remainder > 0u ? 1u : 0u),
			&batch
		};
		silk_jobs_execute(&caller_job);
	}

	EnterCriticalSection(&batch.lock);
	while (batch.pending != 0u)
		SleepConditionVariableCS(&batch.completed, &batch.lock, INFINITE);
	succeeded = !batch.failed;
	LeaveCriticalSection(&batch.lock);
	DeleteCriticalSection(&batch.lock);
	return succeeded;
}

void silk_jobs_wait(void)
{
	if (!silk_jobs_is_ready)
		return;

	EnterCriticalSection(&silk_jobs_pool.lock);
	while (silk_jobs_pool.queued != 0u || silk_jobs_pool.running != 0u)
		SleepConditionVariableCS(&silk_jobs_pool.idle, &silk_jobs_pool.lock, INFINITE);
	LeaveCriticalSection(&silk_jobs_pool.lock);
}

void silk_jobs_shutdown(void)
{
	unsigned worker_index;

	if (!silk_jobs_is_ready)
		return;

	silk_jobs_wait();
	EnterCriticalSection(&silk_jobs_pool.lock);
	silk_jobs_pool.stopping = 1;
	WakeAllConditionVariable(&silk_jobs_pool.wake);
	LeaveCriticalSection(&silk_jobs_pool.lock);

	for (worker_index = 0u; worker_index < silk_jobs_pool.worker_count; ++worker_index)
	{
		WaitForSingleObject(silk_jobs_pool.workers[worker_index], INFINITE);
		CloseHandle(silk_jobs_pool.workers[worker_index]);
	}

	DeleteCriticalSection(&silk_jobs_pool.lock);
	ZeroMemory(&silk_jobs_pool, sizeof(silk_jobs_pool));
	silk_jobs_is_ready = 0;
}
