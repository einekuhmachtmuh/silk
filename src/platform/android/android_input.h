#ifndef SILK_PLATFORM_ANDROID_ANDROID_INPUT_H
#define SILK_PLATFORM_ANDROID_ANDROID_INPUT_H

#include <android/input.h>
#include <android/native_window.h>

#include "core_app.h"
#include "touch_gesture.h"

typedef struct SilkAndroidInputState
{
	SilkTouchGestureState gesture;
	SilkRendererPick captured_pick;
	SilkCoreInputOwner owner;
	int32_t drag_pointer_id;
	int has_captured_pick;
	int has_drag_pointer;
} SilkAndroidInputState;

void silk_android_input_init(SilkAndroidInputState *input_state);
void silk_android_input_cancel(
	SilkAndroidInputState *input_state,
	SilkCoreApp *core_app);

int32_t silk_android_input_handle_event(
	SilkAndroidInputState *input_state,
	SilkCoreApp *core_app,
	AInputEvent *event,
	ANativeWindow *window);

#endif
