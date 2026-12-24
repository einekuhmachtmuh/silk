#ifndef SILK_ANDROID_DEBUG_LOG_H
#define SILK_ANDROID_DEBUG_LOG_H

#ifndef SILK_DEBUG
#define SILK_DEBUG 0
#endif

#if SILK_DEBUG
#include <android/native_activity.h>

void silk_android_debug_log_request_storage_permission(ANativeActivity *activity);
void silk_android_debug_log_write_on_exit(ANativeActivity *activity);
#endif

#endif
