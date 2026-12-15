CC = gcc
TARGET := silk_native.exe
BUILD_DIR := build
DIST_DIR := dist
SOURCES := src/main.c src/win32_app.c src/renderer.c src/renderer_draw.c src/renderer_pick.c src/resources.c src/geometry.c src/scene.c src/stitch.c src/skirt.c src/wool.c src/jobs.c
OBJECTS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SOURCES))
DEPFILES := $(OBJECTS:.o=.d)
HEADERS := $(filter-out src/resource.h,$(wildcard src/*.h))
SHADERS := shaders/solid.hlsl shaders/cloth_cs.hlsl shaders/stocking.hlsl shaders/skirt.hlsl
TEXTURES := textures/skin_dermis.jpg textures/skin_grain.png textures/skin_photo.png
CPPFLAGS := -Isrc -D_WIN32_WINNT=0x0602 -DWINVER=0x0602
CFLAGS := -std=c11 -O3 -Wall -Wextra -Werror -Wno-unused-parameter -ffunction-sections -fdata-sections
LDFLAGS := -mwindows -static -static-libgcc -Wl,--gc-sections -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va
LDLIBS := -ld3d11 -ldxgi -ld3dcompiler -lwindowscodecs -lole32 -luser32 -lgdi32 -lkernel32 -luuid
.PHONY: all clean package verify stage-shaders stage-textures check-shaders check-stitch check-wool check-resources check-geometry
-include $(DEPFILES)
all: $(BUILD_DIR)/$(TARGET) check-shaders check-stitch check-wool check-resources check-geometry
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)
$(BUILD_DIR)/%.o: src/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -MF $(BUILD_DIR)/$*.d -c $< -o $@
stage-shaders: $(SHADERS) | $(BUILD_DIR)
	mkdir -p $(BUILD_DIR)/shader
	cp $(SHADERS) $(BUILD_DIR)/shader/

stage-textures: $(TEXTURES) | $(BUILD_DIR)
	mkdir -p $(BUILD_DIR)/textures
	cp $(TEXTURES) $(BUILD_DIR)/textures/
$(BUILD_DIR)/$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS) $(LDLIBS)
	$(MAKE) verify
$(BUILD_DIR)/shadercheck.exe: tools/shadercheck.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static -static-libgcc -o $@ $< -ld3d11 -ld3dcompiler

check-shaders: stage-shaders $(BUILD_DIR)/shadercheck.exe
	cd $(BUILD_DIR) && ./shadercheck.exe

$(BUILD_DIR)/stitch_test.exe: tests/stitch_test.c src/stitch.c src/silk.h $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static -static-libgcc -o $@ tests/stitch_test.c src/stitch.c -lm

check-stitch: $(BUILD_DIR)/stitch_test.exe
	./$(BUILD_DIR)/stitch_test.exe

$(BUILD_DIR)/wool_test.exe: tests/wool_test.c src/wool.c src/silk.h $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static -static-libgcc -o $@ tests/wool_test.c src/wool.c -lm

check-wool: $(BUILD_DIR)/wool_test.exe
	./$(BUILD_DIR)/wool_test.exe

$(BUILD_DIR)/resource_test.exe: tests/resource_test.c src/resources.c src/silk.h $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static -static-libgcc -o $@ tests/resource_test.c src/resources.c -ld3d11 -ldxgi -lwindowscodecs -lole32 -luuid

check-resources: $(BUILD_DIR)/resource_test.exe stage-textures
	cd $(BUILD_DIR) && ./resource_test.exe

$(BUILD_DIR)/geometry_test.exe: tests/geometry_test.c src/geometry.c src/scene.c src/stitch.c src/skirt.c src/jobs.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static -static-libgcc -o $@ tests/geometry_test.c src/geometry.c src/scene.c src/stitch.c src/skirt.c src/jobs.c -lm

check-geometry: $(BUILD_DIR)/geometry_test.exe
	./$(BUILD_DIR)/geometry_test.exe

verify: $(BUILD_DIR)/$(TARGET)
	@echo "Checking imported DLLs..."
	@objdump -p $(BUILD_DIR)/$(TARGET) | grep "DLL Name" || true
	@if objdump -p $(BUILD_DIR)/$(TARGET) | grep -Ei 'DLL Name:.*(msys-|libgcc|libwinpthread|lib[^ ]*[.]dll|mingw)' ; then \
		echo "ERROR: executable still imports a MinGW/MSYS2 runtime DLL."; exit 1; \
	else echo "No MinGW/MSYS2 runtime DLL imports detected."; fi
package: all
	rm -rf $(DIST_DIR)
	mkdir -p $(DIST_DIR)/shader $(DIST_DIR)/textures
	cp $(BUILD_DIR)/$(TARGET) $(DIST_DIR)/$(TARGET)
	cp $(BUILD_DIR)/shader/*.hlsl $(DIST_DIR)/shader/
	cp $(BUILD_DIR)/shader/*.cso $(DIST_DIR)/shader/
	cp $(BUILD_DIR)/textures/* $(DIST_DIR)/textures/
clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)