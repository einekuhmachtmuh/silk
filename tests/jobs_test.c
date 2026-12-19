#include "jobs.h"

#include <stdatomic.h>
#include <stdio.h>

#define SILK_JOBS_TEST_ITEM_COUNT 32771u

typedef struct SilkJobsTestContext
{
	atomic_uint *visits;
	atomic_uint callback_count;
} SilkJobsTestContext;

static atomic_uint silk_jobs_test_serial_visits[SILK_JOBS_TEST_ITEM_COUNT];
static atomic_uint silk_jobs_test_parallel_visits[SILK_JOBS_TEST_ITEM_COUNT];
static atomic_uint silk_jobs_test_remainder_one_visits[SILK_JOBS_TEST_ITEM_COUNT];
static atomic_uint silk_jobs_test_failure_visits[SILK_JOBS_TEST_ITEM_COUNT];

static int silk_test_jobs_mark_range(void *opaque, size_t begin, size_t end)
{
	SilkJobsTestContext *context = (SilkJobsTestContext *)opaque;
	size_t index;

	atomic_fetch_add_explicit(&context->callback_count, 1u, memory_order_relaxed);
	for (index = begin; index < end; ++index)
		atomic_fetch_add_explicit(&context->visits[index], 1u, memory_order_relaxed);
	return 1;
}

static int silk_test_jobs_mark_failure_range(void *opaque, size_t begin, size_t end)
{
	SilkJobsTestContext *context = (SilkJobsTestContext *)opaque;
	size_t index;

	atomic_fetch_add_explicit(&context->callback_count, 1u, memory_order_relaxed);
	for (index = begin; index < end; ++index)
		atomic_fetch_add_explicit(&context->visits[index], 1u, memory_order_relaxed);
	return begin != 0u;
}

static int silk_test_jobs_verify_visits(
	const atomic_uint *visits,
	size_t item_count,
	unsigned expected)
{
	size_t index;

	for (index = 0u; index < item_count; ++index)
		if (atomic_load_explicit(&visits[index], memory_order_relaxed) != expected)
			return 0;
	return 1;
}

int main(void)
{
	SilkJobsTestContext context;
	size_t index;

	context.visits = silk_jobs_test_serial_visits;
	atomic_init(&context.callback_count, 0u);
	if (!silk_jobs_parallel_for(
			SILK_JOBS_TEST_ITEM_COUNT, 128u, silk_test_jobs_mark_range, &context) ||
		!silk_test_jobs_verify_visits(
			silk_jobs_test_serial_visits, SILK_JOBS_TEST_ITEM_COUNT, 1u))
	{
		fprintf(stderr, "jobs_test failed: uninitialized serial fallback\n");
		return 1;
	}

	if (!silk_jobs_init(2u) || silk_jobs_worker_count() == 0u)
	{
		fprintf(stderr, "jobs_test failed: worker pool initialization\n");
		return 1;
	}

	context.visits = silk_jobs_test_parallel_visits;
	atomic_store_explicit(&context.callback_count, 0u, memory_order_relaxed);
	if (!silk_jobs_parallel_for(
			SILK_JOBS_TEST_ITEM_COUNT, 128u, silk_test_jobs_mark_range, &context) ||
		!silk_test_jobs_verify_visits(
			silk_jobs_test_parallel_visits, SILK_JOBS_TEST_ITEM_COUNT, 1u) ||
		atomic_load_explicit(&context.callback_count, memory_order_relaxed) < 2u)
	{
		fprintf(stderr, "jobs_test failed: parallel range coverage\n");
		silk_jobs_shutdown();
		return 1;
	}

	/* 32770 items / 3 partitions leaves remainder 1; no range may overlap or disappear. */
	context.visits = silk_jobs_test_remainder_one_visits;
	atomic_store_explicit(&context.callback_count, 0u, memory_order_relaxed);
	if (!silk_jobs_parallel_for(
			SILK_JOBS_TEST_ITEM_COUNT - 1u, 128u,
			silk_test_jobs_mark_range, &context) ||
		!silk_jobs_test_verify_visits(
			silk_jobs_test_remainder_one_visits,
			SILK_JOBS_TEST_ITEM_COUNT - 1u, 1u) ||
		atomic_load_explicit(
			&silk_jobs_test_remainder_one_visits[SILK_JOBS_TEST_ITEM_COUNT - 1u],
			memory_order_relaxed) != 0u)
	{
		fprintf(stderr, "jobs_test failed: remainder-one range partitioning\\n");
		silk_jobs_shutdown();
		return 1;
	}

	context.visits = silk_jobs_test_failure_visits;
	atomic_store_explicit(&context.callback_count, 0u, memory_order_relaxed);
	if (silk_jobs_parallel_for(
			SILK_JOBS_TEST_ITEM_COUNT, 128u,
			silk_test_jobs_mark_failure_range, &context) ||
		!silk_test_jobs_verify_visits(
			silk_jobs_test_failure_visits, SILK_JOBS_TEST_ITEM_COUNT, 1u) ||
		atomic_load_explicit(&context.callback_count, memory_order_relaxed) < 2u)
	{
		fprintf(stderr, "jobs_test failed: callback failure propagation or completion barrier\n");
		silk_jobs_shutdown();
		return 1;
	}

	silk_jobs_wait();
	silk_jobs_shutdown();
	context.visits = silk_jobs_test_serial_visits;
	atomic_store_explicit(&context.callback_count, 0u, memory_order_relaxed);
	if (!silk_jobs_parallel_for(
			SILK_JOBS_TEST_ITEM_COUNT, 128u, silk_test_jobs_mark_range, &context))
	{
		fprintf(stderr, "jobs_test failed: post-shutdown serial fallback\n");
		return 1;
	}

	for (index = 0u; index < SILK_JOBS_TEST_ITEM_COUNT; ++index)
		if (atomic_load_explicit(&silk_jobs_test_serial_visits[index], memory_order_relaxed) != 2u)
		{
			fprintf(stderr, "jobs_test failed: serial fallback coverage after shutdown\n");
			return 1;
		}

	printf("jobs tests passed: %u ranges in parallel, serial fallback and failure barrier verified\n",
		atomic_load_explicit(&context.callback_count, memory_order_relaxed));
	return 0;
}
