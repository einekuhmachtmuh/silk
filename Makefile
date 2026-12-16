CC = gcc
TARGET := silk_native.exe
BUILD_DIR := build
DIST_DIR := dist
SOURCES := src/debug.c src/main.c src/win32_app.c src/renderer.c src/renderer_draw.c src/renderer_pick.c src/resources.c src/geometry.c src/scene.c src/stitch.c src/skirt.c src/wool.c src/jobs.c
OBJECTS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SOURCES))
DEPFILES := $(OBJECTS:.o=.d)
HEADERS := $(filter-out src/resource.h,$(wildcard src/*.h))
SHADERS := shaders/solid.hlsl shaders/cloth_cs.hlsl shaders/stocking.hlsl shaders/skirt.hlsl
STAGED_SHADERS := $(patsubst shaders/%.hlsl,$(BUILD_DIR)/shader/%.hlsl,$(SHADERS))
SHADER_ENTRIES := solid_vs_main solid_ps_main stocking_vs_main stocking_ps_main cloth_cs_main cloth_faces_cs_main cloth_projection_cs_main skirt_vs_main skirt_ps_main skirt_pile_vs_main skirt_hem_ps_main skirt_waistband_ps_main skirt_pile_ps_main
SHADER_BINARIES := $(addprefix $(BUILD_DIR)/shader/,$(addsuffix .cso,$(SHADER_ENTRIES)))
TEXTURES := textures/skin_dermis.jpg textures/skin_grain.png textures/skin_photo.png
CPPFLAGS := -Isrc -D_WIN32_WINNT=0x0602 -DWINVER=0x0602
CFLAGS := -std=c11 -O3 -Wall -Wextra -Werror -Wno-unused-parameter -ffunction-sections -fdata-sections
ifeq ($(DEBUG),1)
DEBUG_CPPFLAGS := -DSILK_DEBUG=1
CFLAGS += -g3
endif
LDFLAGS := -mwindows -static -static-libgcc -Wl,--gc-sections -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va
LDLIBS := -ld3d11 -ldxgi -ld3dcompiler -lwindowscodecs -lole32 -luser32 -lgdi32 -lkernel32 -luuid
.PHONY: all clean package verify stage-shaders stage-textures check-shaders check-stitch check-wool check-resources check-geometry check-renderer-pick
-include $(DEPFILES)
all: $(BUILD_DIR)/$(TARGET) check-shaders check-stitch check-wool check-resources check-geometry check-renderer-pick verify
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)
$(BUILD_DIR)/shader: | $(BUILD_DIR)
	mkdir -p $@
$(BUILD_DIR)/%.o: src/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEBUG_CPPFLAGS) $(CFLAGS) -MMD -MP -MF $(BUILD_DIR)/$*.d -c $< -o $@
$(BUILD_DIR)/shader/%.hlsl: shaders/%.hlsl | $(BUILD_DIR)/shader
	cp $< $@
stage-shaders: $(STAGED_SHADERS)
stage-textures: $(TEXTURES) | $(BUILD_DIR)
	mkdir -p $(BUILD_DIR)/textures
	cp $(TEXTURES) $(BUILD_DIR)/textures/
$(BUILD_DIR)/$(TARGET): $(OBJECTS) $(SHADER_BINARIES)
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS) $(LDLIBS)
$(BUILD_DIR)/shadercheck.exe: tools/shadercheck.c src/renderer.h src/silk_types.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static -static-libgcc -o $@ $< -ld3d11 -ld3dcompiler
$(SHADER_BINARIES) &: $(STAGED_SHADERS) $(BUILD_DIR)/shadercheck.exe
	rm -f $(SHADER_BINARIES)
	cd $(BUILD_DIR) && ./shadercheck.exe
	@for shader in $(notdir $(SHADER_BINARIES)); do \
		if [ ! -s "$(BUILD_DIR)/shader/$$shader" ]; then \
			echo "ERROR: shader compiler did not produce $(BUILD_DIR)/shader/$$shader." >&2; \
			exit 1; \
		fi; \
	done
check-shaders: $(SHADER_BINARIES)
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
$(BUILD_DIR)/renderer_pick_test.exe: tests/renderer_pick_test.c src/renderer_pick.c src/renderer.h src/silk_types.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static -static-libgcc -o $@ tests/renderer_pick_test.c src/renderer_pick.c -lm
check-renderer-pick: $(BUILD_DIR)/renderer_pick_test.exe
	./$(BUILD_DIR)/renderer_pick_test.exe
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
	cp $(SHADER_BINARIES) $(DIST_DIR)/shader/
	cp $(BUILD_DIR)/textures/* $(DIST_DIR)/textures/
clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)
