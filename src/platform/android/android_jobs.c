#include "jobs.h"

#include <pthread.h>
#include <string.h>
#if !defined(_WIN32)
#include <unistd.h>
#endif

#define SILK_JOBS_QUEUE_CAPACITY 128u
#define SILK_JOBS_MAX_WORKERS 4u

/* A batch remains alive on its caller's stack until every range has joined. */
typedef struct SilkJobBatch
{
	pthread_mutex_t lock;
	pthread_cond_t completed;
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
	pthread_mutex_t lock;
	pthread_cond_t wake;
	pthread_cond_t idle;
	pthread_t workers[SILK_JOBS_MAX_WORKERS];
	unsigned worker_count;
	unsigned joined_workers;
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
	pthread_mutex_lock(&batch->lock);
	if (!succeeded)
	{
		batch->failed = 1;
	}
	if (batch->pending > 0u)
	{
		--batch->pending;
	}
	if (batch->pending == 0u)
	{
		pthread_cond_broadcast(&batch->completed);
	}
	pthread_mutex_unlock(&batch->lock);
}

static void silk_jobs_execute(const SilkJob *job)
{
	const int succeeded = job->callback(job->context, job->begin, job->end);
	silk_jobs_complete_batch(job->batch, succeeded);
}

static void *silk_jobs_run_worker(void *opaque)
{
	SilkJobPool *pool = (SilkJobPool *)opaque;

	for (;;)
	{
		SilkJob job;

		pthread_mutex_lock(&pool->lock);
		while (pool->queued == 0u && !pool->stopping)
		{
			pthread_cond_wait(&pool->wake, &pool->lock);
		}

		if (pool->stopping && pool->queued == 0u)
		{
			pthread_mutex_unlock(&pool->lock);
			break;
		}

		job = pool->queue[pool->read_index];
		pool->read_index = (pool->read_index + 1u) % SILK_JOBS_QUEUE_CAPACITY;
		--pool->queued;
		++pool->running;
		pthread_mutex_unlock(&pool->lock);

		silk_jobs_execute(&job);

		pthread_mutex_lock(&pool->lock);
		--pool->running;
		if (pool->queued == 0u && pool->running == 0u)
		{
			pthread_cond_broadcast(&pool->idle);
		}
		pthread_mutex_unlock(&pool->lock);
	}

	return NULL;
}

static int silk_jobs_enqueue(const SilkJob *job)
{
	SilkJobPool *pool = &silk_jobs_pool;

	pthread_mutex_lock(&pool->lock);
	if (pool->stopping || pool->queued == SILK_JOBS_QUEUE_CAPACITY)
	{
		pthread_mutex_unlock(&pool->lock);
		return 0;
	}

	pool->queue[pool->write_index] = *job;
	pool->write_index = (pool->write_index + 1u) % SILK_JOBS_QUEUE_CAPACITY;
	++pool->queued;
	pthread_cond_signal(&pool->wake);
	pthread_mutex_unlock(&pool->lock);
	return 1;
}

int silk_jobs_init(unsigned worker_count)
{
	unsigned worker_index;

	if (silk_jobs_is_ready)
	{
		return 1;
	}

#if !defined(_WIN32)
	if (worker_count == 0u)
	{
		const long online_cpus = sysconf(_SC_NPROCESSORS_ONLN);
		/* Keep one CPU slot for the app/game owner and one for rendering. */
		worker_count = online_cpus > 2 ? (unsigned)(online_cpus - 2) : 0u;
	}
#else
	/*
	 * MSYS2 UCRT64 host tests do not provide POSIX sysconf. Keep automatic
	 * sizing at zero so parallel_for uses its existing caller-thread fallback.
	 * Explicit worker counts still exercise the pthread implementation.
	 */
#endif
	if (worker_count > SILK_JOBS_MAX_WORKERS)
	{
		worker_count = SILK_JOBS_MAX_WORKERS;
	}

	memset(&silk_jobs_pool, 0, sizeof(silk_jobs_pool));
	if (pthread_mutex_init(&silk_jobs_pool.lock, NULL) != 0)
	{
		return 0;
	}
	if (pthread_cond_init(&silk_jobs_pool.wake, NULL) != 0)
	{
		pthread_mutex_destroy(&silk_jobs_pool.lock);
		memset(&silk_jobs_pool, 0, sizeof(silk_jobs_pool));
		return 0;
	}
	if (pthread_cond_init(&silk_jobs_pool.idle, NULL) != 0)
	{
		pthread_cond_destroy(&silk_jobs_pool.wake);
		pthread_mutex_destroy(&silk_jobs_pool.lock);
		memset(&silk_jobs_pool, 0, sizeof(silk_jobs_pool));
		return 0;
	}

	for (worker_index = 0u; worker_index < worker_count; ++worker_index)
	{
		if (pthread_create(
				&silk_jobs_pool.workers[worker_index],
				NULL,
				silk_jobs_run_worker,
				&silk_jobs_pool) != 0)
		{
			break;
		}
		++silk_jobs_pool.worker_count;
	}

	/* A partial pool is useful; zero workers means documented serial fallback. */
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
	{
		return 0;
	}
	if (item_count == 0u)
	{
		return 1;
	}
	if (minimum_grain == 0u)
	{
		minimum_grain = 1u;
	}

	if (!silk_jobs_is_ready || silk_jobs_pool.worker_count == 0u ||
		item_count <= minimum_grain)
	{
		return callback(context, 0u, item_count);
	}

	range_count = item_count / minimum_grain;
	partition_count = (size_t)silk_jobs_pool.worker_count + 1u;
	if (partition_count > range_count)
	{
		partition_count = range_count;
	}
	if (partition_count < 2u)
	{
		return callback(context, 0u, item_count);
	}

	if (pthread_mutex_init(&batch.lock, NULL) != 0)
	{
		return callback(context, 0u, item_count);
	}
	if (pthread_cond_init(&batch.completed, NULL) != 0)
	{
		pthread_mutex_destroy(&batch.lock);
		return callback(context, 0u, item_count);
	}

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
		int queued;

		job.callback = callback;
		job.context = context;
		job.begin = begin;
		job.end = end;
		job.batch = &batch;

		pthread_mutex_lock(&batch.lock);
		++batch.pending;
		pthread_mutex_unlock(&batch.lock);

		queued = silk_jobs_enqueue(&job);
		if (!queued)
		{
			silk_jobs_execute(&job);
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

	pthread_mutex_lock(&batch.lock);
	while (batch.pending != 0u)
	{
		pthread_cond_wait(&batch.completed, &batch.lock);
	}
	succeeded = !batch.failed;
	pthread_mutex_unlock(&batch.lock);

	pthread_cond_destroy(&batch.completed);
	pthread_mutex_destroy(&batch.lock);
	return succeeded;
}

void silk_jobs_wait(void)
{
	if (!silk_jobs_is_ready)
	{
		return;
	}

	pthread_mutex_lock(&silk_jobs_pool.lock);
	while (silk_jobs_pool.queued != 0u || silk_jobs_pool.running != 0u)
	{
		pthread_cond_wait(&silk_jobs_pool.idle, &silk_jobs_pool.lock);
	}
	pthread_mutex_unlock(&silk_jobs_pool.lock);
}

void silk_jobs_shutdown(void)
{
	unsigned worker_index;

	if (!silk_jobs_is_ready)
	{
		return;
	}

	silk_jobs_wait();
	pthread_mutex_lock(&silk_jobs_pool.lock);
	silk_jobs_pool.stopping = 1;
	pthread_cond_broadcast(&silk_jobs_pool.wake);
	pthread_mutex_unlock(&silk_jobs_pool.lock);

	for (worker_index = silk_jobs_pool.joined_workers;
		worker_index < silk_jobs_pool.worker_count;
		++worker_index)
	{
		if (pthread_join(silk_jobs_pool.workers[worker_index], NULL) != 0)
		{
			return;
		}
		++silk_jobs_pool.joined_workers;
	}

	pthread_cond_destroy(&silk_jobs_pool.idle);
	pthread_cond_destroy(&silk_jobs_pool.wake);
	pthread_mutex_destroy(&silk_jobs_pool.lock);
	memset(&silk_jobs_pool, 0, sizeof(silk_jobs_pool));
	silk_jobs_is_ready = 0;
}
