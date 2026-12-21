#include "app.h"
#include "debug.h"

#include <stdio.h>

int main(void)
{
	SILK_DEBUG_INITIALIZE();
	SILK_DEBUG_OPEN_LOG();
	SILK_DEBUG_LOG("Win32 input integration test session started.\n");

	if (!silk_win32_run_input_integration_tests())
	{
		SILK_DEBUG_LOG("Win32 input integration tests FAILED.\n");
		SILK_DEBUG_SHUTDOWN();
		return 1;
	}

	SILK_DEBUG_LOG("Win32 input integration tests passed.\n");
	SILK_DEBUG_SHUTDOWN();
	puts("Win32 input integration tests passed.");
	return 0;
}
