CC := gcc
OBJDUMP := objdump
TARGET := silk_native.exe
BUILD_DIR := build
DIST_DIR := dist
SOURCES := src/debug.c src/main.c src/win32_app.c src/renderer.c src/math.c src/geometry.c src/profile.c src/skirt.c src/scene.c
OBJECTS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SOURCES))
DEPFILES := $(OBJECTS:.o=.d)
HEADERS := $(wildcard src/*.h)
TEST_TARGET := $(BUILD_DIR)/math_test.exe
TEST_SOURCES := tests/math_test.c src/math.c src/geometry.c src/profile.c src/skirt.c src/scene.c
TEST_HEADERS := src/geometry.h src/silk_math.h src/silk_types.h src/profile.h src/skirt.h src/scene.h
OPT_LEVEL ?= -O3
TEST_OPT_LEVEL ?= $(OPT_LEVEL)
TEST_CFLAGS := -std=c11 $(TEST_OPT_LEVEL) -Wall -Wextra -Werror -Wstrict-prototypes

CPPFLAGS := -Isrc -D_WIN32_WINNT=0x0602 -DWINVER=0x0602 -DUNICODE -D_UNICODE -DCOBJMACROS
CFLAGS := -std=c11 $(OPT_LEVEL) -Wall -Wextra -Werror -Wstrict-prototypes -ffunction-sections -fdata-sections
LDFLAGS := -mwindows -static -static-libgcc -Wl,--gc-sections -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va
LDLIBS := -ld3d11 -ldxgi -luuid -luser32 -lgdi32 -lkernel32 -lm

ifeq ($(DEBUG),1)
DEBUG_CPPFLAGS := -DSILK_DEBUG=1
DEBUG_CFLAGS := -g3
endif

.PHONY: all package verify test clean
-include $(DEPFILES)

all: $(BUILD_DIR)/$(TARGET) $(BUILD_DIR)/runtime_dirs

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/runtime_dirs: | $(BUILD_DIR)
	mkdir -p $(BUILD_DIR)/shader $(BUILD_DIR)/textures $(BUILD_DIR)/tests
	touch $@

$(BUILD_DIR)/%.o: src/%.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEBUG_CPPFLAGS) $(CFLAGS) $(DEBUG_CFLAGS) -MMD -MP -MF $(BUILD_DIR)/$*.d -c $< -o $@

$(BUILD_DIR)/$(TARGET): $(OBJECTS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS) $(LDLIBS)

$(TEST_TARGET): $(TEST_SOURCES) $(TEST_HEADERS) | $(BUILD_DIR)
	$(CC) -Isrc $(TEST_CFLAGS) -o $@ $(TEST_SOURCES) -lm

test: $(TEST_TARGET)
	./$(TEST_TARGET)

package: all
	rm -rf $(DIST_DIR)
	mkdir -p $(DIST_DIR)/shader $(DIST_DIR)/textures $(DIST_DIR)/tests
	cp $(BUILD_DIR)/$(TARGET) $(DIST_DIR)/$(TARGET)

verify: $(BUILD_DIR)/$(TARGET)
	@echo "PE imports for $(BUILD_DIR)/$(TARGET):"
	@$(OBJDUMP) -p $(BUILD_DIR)/$(TARGET) | grep "DLL Name:" || true
	@if $(OBJDUMP) -p $(BUILD_DIR)/$(TARGET) | grep -E -i 'DLL Name: (msys-|cygwin|libgcc|libstdc\+\+|libwinpthread|libatomic|libssp|libgomp|libquadmath)'; then \
		echo "ERROR: executable imports an MSYS2/MinGW runtime DLL." >&2; \
		exit 1; \
	else \
		echo "No MSYS2/MinGW runtime DLL imports detected."; \
	fi

clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)
