#ifndef SILK_JOBS_H
#define SILK_JOBS_H
typedef struct SilkJobPool SilkJobPool;
typedef void (*SilkJobCallback)(void *argument);
int silk_jobs_init(unsigned worker_count);
int silk_jobs_submit(SilkJobCallback callback, void *argument);
void silk_jobs_wait(void);
void silk_jobs_shutdown(void);
#endif
