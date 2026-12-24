#include "jobs.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

#define SILK_TEST_JOBS_CALLER_COUNT 16u
#define SILK_TEST_JOBS_BATCH_COUNT 24u
#define SILK_TEST_JOBS_CONCURRENT_ITEM_COUNT 4099u

typedef struct SilkTestJobsContext
{
	atomic_uint *visits;
	atomic_uint callback_count;
	atomic_int *failed;
} SilkTestJobsContext;

static atomic_uint silk_test_jobs_concurrent_visits[
	SILK_TEST_JOBS_CALLER_COUNT][SILK_TEST_JOBS_CONCURRENT_ITEM_COUNT];

static int silk_test_jobs_mark_range(void *opaque, size_t begin, size_t end)
{
	SilkTestJobsContext *context = (SilkTestJobsContext *)opaque;
	size_t index;

	atomic_fetch_add_explicit(&context->callback_count, 1u, memory_order_relaxed);
	for (index = begin; index < end; ++index)
	{
		atomic_fetch_add_explicit(&context->visits[index], 1u, memory_order_relaxed);
	}
	return 1;
}

static int silk_test_jobs_mark_failure_range(void *opaque, size_t begin, size_t end)
{
	SilkTestJobsContext *context = (SilkTestJobsContext *)opaque;
	size_t index;

	atomic_fetch_add_explicit(&context->callback_count, 1u, memory_order_relaxed);
	for (index = begin; index < end; ++index)
	{
		atomic_fetch_add_explicit(&context->visits[index], 1u, memory_order_relaxed);
	}
	return begin != 0u;
}

static int silk_test_jobs_run_partition_case(
	size_t item_count,
	size_t minimum_grain,
	int expect_parallel)
{
	SilkTestJobsContext context;
	atomic_uint *visits;
	size_t index;
	unsigned callback_count;
	int succeeded;

	visits = (atomic_uint *)calloc(item_count == 0u ? 1u : item_count, sizeof(*visits));
	if (visits == NULL)
	{
		fprintf(stderr, "jobs test failed: allocation for %zu items\n", item_count);
		return 0;
	}
	for (index = 0u; index < item_count; ++index)
	{
		atomic_init(&visits[index], 0u);
	}
	atomic_init(&context.callback_count, 0u);
	context.failed = NULL;
	context.visits = visits;

	succeeded = silk_jobs_parallel_for(
		item_count, minimum_grain, silk_test_jobs_mark_range, &context);
	callback_count = atomic_load_explicit(&context.callback_count, memory_order_relaxed);
	if (!succeeded)
	{
		fprintf(stderr, "jobs test failed: partition dispatch returned failure for %zu items\n", item_count);
		free(visits);
		return 0;
	}
	for (index = 0u; index < item_count; ++index)
	{
		if (atomic_load_explicit(&visits[index], memory_order_relaxed) != 1u)
		{
			fprintf(stderr, "jobs test failed: item %zu was not visited exactly once\n", index);
			free(visits);
			return 0;
		}
	}
	if (item_count == 0u)
	{
		if (callback_count != 0u)
		{
			fprintf(stderr, "jobs test failed: zero-item dispatch invoked callback\n");
			free(visits);
			return 0;
		}
	}
	else if (expect_parallel && callback_count < 2u)
	{
		fprintf(stderr, "jobs test failed: expected parallel partitions for %zu items\n", item_count);
		free(visits);
		return 0;
	}
	else if (!expect_parallel && callback_count != 1u)
	{
		fprintf(stderr, "jobs test failed: expected caller-only fallback for %zu items\n", item_count);
		free(visits);
		return 0;
	}

	free(visits);
	return 1;
}

static int silk_test_jobs_run_failure_case(void)
{
	SilkTestJobsContext context;
	atomic_uint visits[4099u];
	size_t index;
	unsigned callback_count;
	int succeeded;

	for (index = 0u; index < 4099u; ++index)
	{
		atomic_init(&visits[index], 0u);
	}
	atomic_init(&context.callback_count, 0u);
	context.failed = NULL;
	context.visits = visits;
	succeeded = silk_jobs_parallel_for(
			4099u, 32u, silk_test_jobs_mark_failure_range, &context);
	callback_count = atomic_load_explicit(&context.callback_count, memory_order_relaxed);
	if (succeeded || callback_count < 2u)
	{
		fprintf(stderr, "jobs test failed: callback failure was not propagated\n");
		return 0;
	}
	for (index = 0u; index < 4099u; ++index)
	{
		if (atomic_load_explicit(&visits[index], memory_order_relaxed) != 1u)
		{
			fprintf(stderr, "jobs test failed: failure path returned before all ranges completed\n");
			return 0;
		}
	}
	return 1;
}

static void *silk_test_jobs_run_concurrent_caller(void *opaque)
{
	SilkTestJobsContext *context = (SilkTestJobsContext *)opaque;
	unsigned batch_index;

	for (batch_index = 0u; batch_index < SILK_TEST_JOBS_BATCH_COUNT; ++batch_index)
	{
		if (!silk_jobs_parallel_for(
				SILK_TEST_JOBS_CONCURRENT_ITEM_COUNT,
				64u,
				silk_test_jobs_mark_range,
				context))
		{
			atomic_store_explicit(context->failed, 1, memory_order_relaxed);
			break;
		}
	}
	return NULL;
}

static int silk_test_jobs_run_concurrent_case(void)
{
	pthread_t callers[SILK_TEST_JOBS_CALLER_COUNT];
	SilkTestJobsContext contexts[SILK_TEST_JOBS_CALLER_COUNT];
	atomic_int failed;
	unsigned caller_index;
	size_t item_index;

	atomic_init(&failed, 0);
	for (caller_index = 0u; caller_index < SILK_TEST_JOBS_CALLER_COUNT; ++caller_index)
	{
		contexts[caller_index].visits = silk_test_jobs_concurrent_visits[caller_index];
		contexts[caller_index].failed = &failed;
		atomic_init(&contexts[caller_index].callback_count, 0u);
		for (item_index = 0u; item_index < SILK_TEST_JOBS_CONCURRENT_ITEM_COUNT; ++item_index)
		{
			atomic_init(&silk_test_jobs_concurrent_visits[caller_index][item_index], 0u);
		}
	}

	for (caller_index = 0u; caller_index < SILK_TEST_JOBS_CALLER_COUNT; ++caller_index)
	{
		if (pthread_create(
				&callers[caller_index],
				NULL,
				silk_test_jobs_run_concurrent_caller,
				&contexts[caller_index]) != 0)
		{
			atomic_store_explicit(&failed, 1, memory_order_relaxed);
			break;
		}
	}
	if (caller_index != SILK_TEST_JOBS_CALLER_COUNT)
	{
		unsigned created_count = caller_index;
		while (created_count > 0u)
		{
			--created_count;
			pthread_join(callers[created_count], NULL);
		}
		fprintf(stderr, "jobs test failed: concurrent caller thread creation\n");
		return 0;
	}
	for (caller_index = 0u; caller_index < SILK_TEST_JOBS_CALLER_COUNT; ++caller_index)
	{
		if (pthread_join(callers[caller_index], NULL) != 0)
		{
			fprintf(stderr, "jobs test failed: concurrent caller thread join\n");
			return 0;
		}
	}
	if (atomic_load_explicit(&failed, memory_order_relaxed) != 0)
	{
		fprintf(stderr, "jobs test failed: concurrent parallel_for dispatch\n");
		return 0;
	}
	for (caller_index = 0u; caller_index < SILK_TEST_JOBS_CALLER_COUNT; ++caller_index)
	{
		for (item_index = 0u; item_index < SILK_TEST_JOBS_CONCURRENT_ITEM_COUNT; ++item_index)
		{
			if (atomic_load_explicit(
					&silk_test_jobs_concurrent_visits[caller_index][item_index],
					memory_order_relaxed) != SILK_TEST_JOBS_BATCH_COUNT)
			{
				fprintf(stderr, "jobs test failed: concurrent range coverage\n");
				return 0;
			}
		}
	}
	return 1;
}

int main(void)
{
	static const struct
	{
		size_t item_count;
		size_t minimum_grain;
		int expect_parallel;
	} partition_cases[] = {
		{0u, 1u, 0},
		{1u, 1u, 0},
		{127u, 128u, 0},
		{128u, 128u, 0},
		{129u, 128u, 0},
		{257u, 128u, 1},
		{32770u, 128u, 1},
		{32771u, 128u, 1},
		{4099u, 0u, 1}
	};
	const size_t partition_case_count = sizeof(partition_cases) / sizeof(partition_cases[0]);
	size_t case_index;
	unsigned cycle_index;

	if (!silk_test_jobs_run_partition_case(32771u, 128u, 0))
	{
		fprintf(stderr, "jobs test failed: pre-init serial fallback\n");
		return 1;
	}
	if (silk_jobs_parallel_for(0u, 1u, NULL, NULL) != 0 ||
		!silk_jobs_parallel_for(0u, 1u, silk_test_jobs_mark_range, NULL))
	{
		fprintf(stderr, "jobs test failed: zero-item/null-callback contract\n");
		return 1;
	}
	if (!silk_jobs_init(2u) || silk_jobs_worker_count() == 0u || silk_jobs_worker_count() > 2u)
	{
		fprintf(stderr, "jobs test failed: worker pool initialization\n");
		return 1;
	}
	if (!silk_jobs_init(1u) || silk_jobs_worker_count() == 0u)
	{
		fprintf(stderr, "jobs test failed: idempotent initialization\n");
		silk_jobs_shutdown();
		return 1;
	}
	for (case_index = 0u; case_index < partition_case_count; ++case_index)
	{
		if (!silk_test_jobs_run_partition_case(
				partition_cases[case_index].item_count,
				partition_cases[case_index].minimum_grain,
				partition_cases[case_index].expect_parallel))
		{
			silk_jobs_shutdown();
			return 1;
		}
	}
	if (!silk_test_jobs_run_failure_case() || !silk_test_jobs_run_concurrent_case())
	{
		silk_jobs_shutdown();
		return 1;
	}
	silk_jobs_wait();
	silk_jobs_shutdown();
	silk_jobs_shutdown();
	if (silk_jobs_worker_count() != 0u ||
		!silk_test_jobs_run_partition_case(32771u, 128u, 0))
	{
		fprintf(stderr, "jobs test failed: post-shutdown serial fallback\n");
		return 1;
	}
	for (cycle_index = 0u; cycle_index < 32u; ++cycle_index)
	{
		if (!silk_jobs_init(1u) ||
			!silk_test_jobs_run_partition_case(1025u, 64u, 1))
		{
			silk_jobs_shutdown();
			fprintf(stderr, "jobs test failed: repeated init/dispatch cycle %u\n", cycle_index);
			return 1;
		}
		silk_jobs_shutdown();
	}
	if (!silk_jobs_init(0u) || silk_jobs_worker_count() > 4u ||
		!silk_test_jobs_run_partition_case(8193u, 64u, silk_jobs_worker_count() > 0u))
	{
		silk_jobs_shutdown();
		fprintf(stderr, "jobs test failed: automatic worker sizing\n");
		return 1;
	}
	silk_jobs_shutdown();

	printf("Android POSIX jobs tests passed: %zu partition cases, failure barrier, %u concurrent callers x %u batches, 32 lifecycle cycles\n",
		partition_case_count,
		SILK_TEST_JOBS_CALLER_COUNT,
		SILK_TEST_JOBS_BATCH_COUNT);
	return 0;
}
