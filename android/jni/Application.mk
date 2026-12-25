APP_ABI := arm64-v8a
APP_PLATFORM := android-31
APP_STL := none
APP_CFLAGS := -std=c11 -Wall -Wextra -Wpedantic
# Apply the project-wide optimization override to C translation units only.
APP_CONLYFLAGS += -O3
