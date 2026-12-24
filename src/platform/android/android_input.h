#ifndef SILK_PLATFORM_ANDROID_ANDROID_INPUT_H
#define SILK_PLATFORM_ANDROID_ANDROID_INPUT_H

#include <android/input.h>
#include <android/native_window.h>

#include "camera.h"
#include "touch_gesture.h"

void silk_android_input_cancel(SilkTouchGestureState *gesture_state);

int32_t silk_android_input_handle_event(
	SilkTouchGestureState *gesture_state,
	SilkCamera *camera,
	AInputEvent *event,
	ANativeWindow *window);

#endif
