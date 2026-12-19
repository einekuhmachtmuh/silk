#ifndef SILK_JOBS_H
#define SILK_JOBS_H

#include <stddef.h>

typedef int (*SilkJobRangeCallback)(void *context, size_t begin, size_t end);

/*
 * The pool runs CPU-only half-open ranges. parallel_for is synchronous: all
 * ranges have completed before it returns, including when a callback fails.
 * The caller also executes one range, so worker_count counts background
 * workers only. A missing pool or rejected queue submission falls back to
 * caller-thread execution. Callbacks must not recursively dispatch, wait, or
 * shut down the pool. The app owner must stop dispatch before shutdown.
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
