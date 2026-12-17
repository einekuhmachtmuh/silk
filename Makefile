CC := gcc
TARGET := silk_native.exe
BUILD_DIR := build
DIST_DIR := dist
SOURCES := src/main.c src/renderer.c src/debug.c src/geometry.c
OBJECTS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SOURCES))
DEPFILES := $(OBJECTS:.o=.d)
HEADERS := $(wildcard src/*.h)
TEST_TARGET := $(BUILD_DIR)/geometry_curve_test.exe

MODE ?= release

CPPFLAGS := -Isrc -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00
CFLAGS := -std=c11 -O3 -Wall -Wextra -Werror -ffunction-sections -fdata-sections
LDFLAGS := -static -static-libgcc -Wl,--gc-sections -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va

ifeq ($(MODE),debug)
CPPFLAGS += -DSILK_DEBUG=1
CFLAGS += -g
LDFLAGS += -mconsole
EXPECTED_SUBSYSTEM := Windows CUI
else ifeq ($(MODE),release)
LDFLAGS += -mwindows
EXPECTED_SUBSYSTEM := Windows GUI
else
$(error Unsupported MODE '$(MODE)'; use MODE=release or MODE=debug)
endif

LDLIBS := -ld3d12 -ldxgi -lole32 -luser32 -lgdi32 -lkernel32 -ldxguid -luuid

.PHONY: all clean package test verify
-include $(DEPFILES)

all: $(BUILD_DIR)/$(TARGET) verify

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/%.o: src/%.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -MF $(BUILD_DIR)/$*.d -c $< -o $@

$(BUILD_DIR)/$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS) $(LDLIBS)

$(TEST_TARGET): tests/geometry_curve_test.c src/geometry.c src/geometry.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ tests/geometry_curve_test.c src/geometry.c -lm

test: $(TEST_TARGET)
	$(TEST_TARGET)

verify: $(BUILD_DIR)/$(TARGET)
	@echo "Checking PE subsystem ($(EXPECTED_SUBSYSTEM))..."
	@if objdump -p $(BUILD_DIR)/$(TARGET) | grep -F "$(EXPECTED_SUBSYSTEM)" >/dev/null; then \
		echo "PE subsystem check passed: $(EXPECTED_SUBSYSTEM)."; \
	else \
		echo "ERROR: executable does not use the expected $(EXPECTED_SUBSYSTEM) subsystem." >&2; \
		exit 1; \
	fi
	@echo "Checking imported DLLs..."
	@objdump -p $(BUILD_DIR)/$(TARGET) | grep "DLL Name" || true
	@if objdump -p $(BUILD_DIR)/$(TARGET) | grep -Ei 'DLL Name:.*(msys-|libgcc|libwinpthread|lib[^ ]*[.]dll|mingw)' ; then \
		echo "ERROR: executable still imports a MinGW/MSYS2 runtime DLL." >&2; \
		exit 1; \
	else \
		echo "No MinGW/MSYS2 runtime DLL imports detected."; \
	fi

package: all
	rm -rf $(DIST_DIR)
	mkdir -p $(DIST_DIR)/shader $(DIST_DIR)/textures
	cp $(BUILD_DIR)/$(TARGET) $(DIST_DIR)/$(TARGET)

clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)
