#include "app.h"

#include <stdio.h>

int main(void)
{
	if (!silk_win32_run_input_integration_tests())
		return 1;

	puts("Win32 input integration tests passed.");
	return 0;
}
