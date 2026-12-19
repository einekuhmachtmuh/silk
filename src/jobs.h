#ifndef SILK_JOBS_H
#define SILK_JOBS_H

#include <stddef.h>

typedef int (*SilkJobRangeCallback)(void *context, size_t begin, size_t end);

/*
 * The pool runs CPU-only half-open ranges. parallel_for is synchronous: every
 * submitted range has completed before it returns. The caller also executes a
 * range, so worker_count is the number of background workers, not total
 * participating threads. A missing pool or rejected queue submission falls
 * back to caller-thread execution.
 */
int silk_jobs_init(unsigned worker_count);
unsigned silk_jobs_worker_count(void);
int silk_jobs_parallel_for(
	size_t item_count,
	size_t minimum_grain,
	SilkJobRangeCallback callback,
	void *context);
void silk_jobs_wait(void);
void silk_jobs_shutdown(void);

#endif
