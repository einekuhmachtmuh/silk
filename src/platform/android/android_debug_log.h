#ifndef SILK_ANDROID_DEBUG_LOG_H
#define SILK_ANDROID_DEBUG_LOG_H

#ifndef SILK_DEBUG
#define SILK_DEBUG 0
#endif

#if SILK_DEBUG
#include <android/native_activity.h>

void silk_android_debug_log_request_storage_permission(ANativeActivity *activity);
int silk_android_debug_log_begin_session(ANativeActivity *activity);
int silk_android_debug_log_start(ANativeActivity *activity);
void silk_android_debug_log_event(const char *message);
void silk_android_debug_log_finish(const char *reason);
#endif

#endif
