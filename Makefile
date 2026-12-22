CC := gcc
OBJDUMP := objdump
TARGET := silk_native.exe
BUILD_DIR := build
DIST_DIR := dist
SOURCES := src/debug.c src/main.c src/win32_app.c src/camera.c src/renderer.c src/renderer_pick.c src/stocking.c src/math.c src/geometry.c src/profile.c src/skirt.c src/scene.c src/body_pose.c src/jobs.c src/resources.c src/wool.c
OBJECTS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SOURCES))
DEPFILES := $(OBJECTS:.o=.d)
HEADERS := $(wildcard src/*.h)
TEST_TARGET := $(BUILD_DIR)/math_test.exe
JOBS_TEST_TARGET := $(BUILD_DIR)/jobs_test.exe
WOOL_TEST_TARGET := $(BUILD_DIR)/wool_test.exe
WIN32_INPUT_TEST_TARGET := $(BUILD_DIR)/win32_input_test.exe
HOSE_INTRINSIC_BAKE_TARGET := $(BUILD_DIR)/hosiery_intrinsic_bake.exe
HOSE_INTRINSIC_TEST_TARGET := $(BUILD_DIR)/hosiery_intrinsic_test.exe
HOSE_INTRINSIC_DIAGNOSTIC_TEST_TARGET := $(BUILD_DIR)/hosiery_intrinsic_diagnostic_test.exe
HOSE_INTRINSIC_SOURCES := src/hosiery_intrinsic.c src/geometry.c src/profile.c src/math.c src/jobs.c
HOSE_INTRINSIC_HEADERS := src/hosiery_intrinsic.h src/geometry.h src/profile.h src/silk_math.h src/silk_types.h src/jobs.h
REGARMENT_TARGET := tests/regarment.exe
REGARMENT_SOURCES := tests/regarment.c src/geometry.c src/profile.c src/math.c src/jobs.c
REGARMENT_HEADERS := src/geometry.h src/profile.h src/silk_math.h src/silk_types.h src/jobs.h
HOSE_INTRINSIC_ASSET := $(BUILD_DIR)/hosiery/intrinsic_rest_v1.bin
TEST_SOURCES := tests/math_test.c src/renderer_pick.c src/stocking.c src/camera.c src/math.c src/geometry.c src/profile.c src/skirt.c src/scene.c src/body_pose.c src/jobs.c
TEST_HEADERS := src/renderer_pick.h src/stocking.h src/camera.h src/geometry.h src/silk_math.h src/silk_types.h src/profile.h src/skirt.h src/scene.h src/body_pose.h src/jobs.h src/pointer_state.h src/app.h src/renderer.h src/debug.h
WIN32_INPUT_TEST_SOURCES := tests/win32_input_test.c src/win32_app.c src/debug.c src/renderer_pick.c src/stocking.c src/camera.c src/math.c src/geometry.c src/profile.c src/skirt.c src/scene.c src/body_pose.c src/jobs.c
SHADER_SOURCE := shaders/solid.hlsl
SKIN_SOURCE := shaders/skin.hlsl
HOSE_SOURCE := shaders/hosiery.hlsl
HOSE_SHADOW_SOURCE := shaders/hosiery_shadow.hlsl
TEXTURE_ASSETS := textures/skin_photo.png textures/skin_grain.png textures/skin_dermis.jpg
SHADER_CHECKER := $(BUILD_DIR)/shader_checker.exe
SHADER_CHECKER_LIBS := -ld3dcompiler
SKIRT_SOURCE := shaders/skirt.hlsl
BRIEFS_SOURCE := shaders/briefs.hlsl
SHADER_OUTPUTS := $(BUILD_DIR)/shader/solid_vs.cso $(BUILD_DIR)/shader/solid_ps.cso \
	$(BUILD_DIR)/shader/hosiery_vs.cso $(BUILD_DIR)/shader/hosiery_ps.cso \
	$(BUILD_DIR)/shader/hosiery_shadow_vs.cso $(BUILD_DIR)/shader/hosiery_shadow_ps.cso \
	$(BUILD_DIR)/shader/skin_vs.cso $(BUILD_DIR)/shader/skin_ps.cso \
	$(BUILD_DIR)/shader/torso_skin_vs.cso $(BUILD_DIR)/shader/pelvic_skin_ps.cso \
	$(BUILD_DIR)/shader/abdomen_skin_ps.cso \
	$(BUILD_DIR)/shader/skirt_vs.cso $(BUILD_DIR)/shader/skirt_pile_vs.cso \
	$(BUILD_DIR)/shader/skirt_ps.cso $(BUILD_DIR)/shader/skirt_hem_ps.cso \
	$(BUILD_DIR)/shader/skirt_waistband_ps.cso $(BUILD_DIR)/shader/skirt_pile_ps.cso \
	$(BUILD_DIR)/shader/briefs_vs.cso $(BUILD_DIR)/shader/briefs_ps.cso
OPT_LEVEL ?= -O3
TEST_OPT_LEVEL ?= $(OPT_LEVEL)
TEST_CFLAGS := -std=c11 $(TEST_OPT_LEVEL) -Wall -Wextra -Werror -Wstrict-prototypes

CPPFLAGS := -Isrc -D_WIN32_WINNT=0x0602 -DWINVER=0x0602 -DUNICODE -D_UNICODE -DCOBJMACROS
CFLAGS := -std=c11 $(OPT_LEVEL) -Wall -Wextra -Werror -Wstrict-prototypes -ffunction-sections -fdata-sections
LDFLAGS := -mwindows -static -static-libgcc -Wl,--gc-sections -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va
LDLIBS := -ld3d11 -ldxgi -luuid -luser32 -lgdi32 -lkernel32 -lole32 -lwindowscodecs -lm

ifeq ($(DEBUG),1)
DEBUG_CPPFLAGS := -DSILK_DEBUG=1
DEBUG_CFLAGS := -g3
endif

.PHONY: all package verify test recover clean FORCE
-include $(DEPFILES)

all: $(BUILD_DIR)/$(TARGET) $(BUILD_DIR)/runtime_dirs $(SHADER_OUTPUTS)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/runtime_dirs: $(TEXTURE_ASSETS) | $(BUILD_DIR)
	mkdir -p $(BUILD_DIR)/shader $(BUILD_DIR)/textures $(BUILD_DIR)/tests
	cp $(TEXTURE_ASSETS) $(BUILD_DIR)/textures/
	touch $@

$(BUILD_DIR)/shader:
	mkdir -p $@

$(SHADER_CHECKER): tests/shader_checker.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(TEST_CFLAGS) -static -static-libgcc -o $@ $< $(SHADER_CHECKER_LIBS)

$(BUILD_DIR)/shader/solid_vs.cso: $(SHADER_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" solid_vs_main vs_5_0 "$@"

$(BUILD_DIR)/shader/solid_ps.cso: $(SHADER_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" solid_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/hosiery_vs.cso: $(HOSE_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" hosiery_vs_main vs_5_0 "$@"

$(BUILD_DIR)/shader/hosiery_ps.cso: $(HOSE_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" hosiery_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/hosiery_shadow_vs.cso: $(HOSE_SHADOW_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" hosiery_shadow_vs_main vs_5_0 "$@"

$(BUILD_DIR)/shader/hosiery_shadow_ps.cso: $(HOSE_SHADOW_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" hosiery_shadow_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/skin_vs.cso: $(SKIN_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" skin_vs_main vs_5_0 "$@"

$(BUILD_DIR)/shader/skin_ps.cso: $(SKIN_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" skin_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/torso_skin_vs.cso: $(SKIN_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" torso_skin_vs_main vs_5_0 "$@"

$(BUILD_DIR)/shader/pelvic_skin_ps.cso: $(SKIN_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" pelvic_skin_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/abdomen_skin_ps.cso: $(SKIN_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" abdomen_skin_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/skirt_vs.cso: $(SKIRT_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" skirt_vs_main vs_5_0 "$@"

$(BUILD_DIR)/shader/skirt_pile_vs.cso: $(SKIRT_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" skirt_pile_vs_main vs_5_0 "$@"

$(BUILD_DIR)/shader/skirt_ps.cso: $(SKIRT_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" skirt_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/skirt_hem_ps.cso: $(SKIRT_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" skirt_hem_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/skirt_waistband_ps.cso: $(SKIRT_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" skirt_waistband_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/skirt_pile_ps.cso: $(SKIRT_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" skirt_pile_ps_main ps_5_0 "$@"

$(BUILD_DIR)/shader/briefs_vs.cso: $(BRIEFS_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" briefs_vs_main vs_5_0 "$@"

$(BUILD_DIR)/shader/briefs_ps.cso: $(BRIEFS_SOURCE) $(SHADER_CHECKER) | $(BUILD_DIR)/shader
	$(SHADER_CHECKER) "$<" briefs_ps_main ps_5_0 "$@"

$(BUILD_DIR)/%.o: src/%.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEBUG_CPPFLAGS) $(CFLAGS) $(DEBUG_CFLAGS) -MMD -MP -MF $(BUILD_DIR)/$*.d -c $< -o $@

$(BUILD_DIR)/$(TARGET): $(OBJECTS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS) $(LDLIBS)

$(TEST_TARGET): $(TEST_SOURCES) $(TEST_HEADERS) FORCE | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -Isrc $(TEST_CFLAGS) -o $@ $(TEST_SOURCES) -lkernel32 -lm

$(JOBS_TEST_TARGET): tests/jobs_test.c src/jobs.c src/jobs.h FORCE | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -Isrc $(TEST_CFLAGS) -o $@ tests/jobs_test.c src/jobs.c -lkernel32

$(WOOL_TEST_TARGET): tests/wool_test.c src/wool.c src/wool.h FORCE | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -Isrc $(TEST_CFLAGS) -o $@ tests/wool_test.c src/wool.c -lm

$(WIN32_INPUT_TEST_TARGET): $(WIN32_INPUT_TEST_SOURCES) $(HEADERS) FORCE | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -DSILK_DEBUG=1 -Isrc $(TEST_CFLAGS) -o $@ $(WIN32_INPUT_TEST_SOURCES) $(LDLIBS)

$(HOSE_INTRINSIC_BAKE_TARGET): tools/hosiery_intrinsic_bake.c $(HOSE_INTRINSIC_SOURCES) $(HOSE_INTRINSIC_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -Isrc $(TEST_CFLAGS) -o $@ tools/hosiery_intrinsic_bake.c $(HOSE_INTRINSIC_SOURCES) -lkernel32 -lm

$(HOSE_INTRINSIC_ASSET): $(HOSE_INTRINSIC_BAKE_TARGET) $(HOSE_INTRINSIC_DIAGNOSTIC_TEST_TARGET) | $(BUILD_DIR)
	mkdir -p $(dir $@)
	$(HOSE_INTRINSIC_DIAGNOSTIC_TEST_TARGET)
	$(HOSE_INTRINSIC_BAKE_TARGET) "$@"

$(HOSE_INTRINSIC_TEST_TARGET): tests/hosiery_intrinsic_test.c $(HOSE_INTRINSIC_SOURCES) $(HOSE_INTRINSIC_HEADERS) FORCE | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -Isrc $(TEST_CFLAGS) -o $@ tests/hosiery_intrinsic_test.c $(HOSE_INTRINSIC_SOURCES) -lkernel32 -lm

$(HOSE_INTRINSIC_DIAGNOSTIC_TEST_TARGET): tests/hosiery_intrinsic_diagnostic_test.c $(HOSE_INTRINSIC_SOURCES) $(HOSE_INTRINSIC_HEADERS) FORCE | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -Isrc $(TEST_CFLAGS) -o $@ tests/hosiery_intrinsic_diagnostic_test.c $(HOSE_INTRINSIC_SOURCES) -lkernel32 -lm

$(REGARMENT_TARGET): $(REGARMENT_SOURCES) $(REGARMENT_HEADERS) FORCE
	$(CC) $(CPPFLAGS) $(TEST_CFLAGS) -o $@ $(REGARMENT_SOURCES) -lkernel32 -lm

recover: $(REGARMENT_TARGET)
	mkdir -p $(BUILD_DIR)/regarment
	./$(REGARMENT_TARGET) --out $(BUILD_DIR)/regarment

test: $(TEST_TARGET) $(JOBS_TEST_TARGET) $(WOOL_TEST_TARGET) $(WIN32_INPUT_TEST_TARGET) $(HOSE_INTRINSIC_TEST_TARGET) $(HOSE_INTRINSIC_ASSET) $(SHADER_OUTPUTS)
	./$(TEST_TARGET)
	./$(JOBS_TEST_TARGET)
	./$(WOOL_TEST_TARGET)
	./$(WIN32_INPUT_TEST_TARGET)
	./$(HOSE_INTRINSIC_TEST_TARGET) "$(BUILD_DIR)/hosiery/intrinsic_test_a.bin" "$(BUILD_DIR)/hosiery/intrinsic_test_b.bin" "$(BUILD_DIR)/hosiery/intrinsic_test_corrupt.bin"

package: all
	rm -rf $(DIST_DIR)
	mkdir -p $(DIST_DIR)/shader $(DIST_DIR)/textures $(DIST_DIR)/tests
	cp $(BUILD_DIR)/$(TARGET) $(DIST_DIR)/$(TARGET)
	cp $(SHADER_OUTPUTS) $(DIST_DIR)/shader/
	cp $(TEXTURE_ASSETS) $(DIST_DIR)/textures/

verify: $(BUILD_DIR)/$(TARGET) $(SHADER_CHECKER)
	@echo "PE imports for build-time shader checker:"
	@$(OBJDUMP) -p $(SHADER_CHECKER) | grep "DLL Name:" || true
	@if ! $(OBJDUMP) -p $(SHADER_CHECKER) | grep -E -i 'DLL Name: d3dcompiler(_[0-9]+)?\.dll'; then \
		echo "ERROR: shader_checker does not import a D3DCompiler runtime DLL." >&2; \
		exit 1; \
	else \
		echo "Build-time shader_checker imports D3DCompiler; the build host must provide it."; \
	fi
	@echo "PE imports for $(BUILD_DIR)/$(TARGET):"
	@$(OBJDUMP) -p $(BUILD_DIR)/$(TARGET) | grep "DLL Name:" || true
	@if $(OBJDUMP) -p $(BUILD_DIR)/$(TARGET) | grep -E -i 'DLL Name: (msys-|cygwin|libgcc|libstdc\+\+|libwinpthread|libatomic|libssp|libgomp|libquadmath)'; then \
		echo "ERROR: executable imports an MSYS2/MinGW runtime DLL." >&2; \
		exit 1; \
	else \
		echo "No MSYS2/MinGW runtime DLL imports detected."; \
	fi
	@if $(OBJDUMP) -p $(BUILD_DIR)/$(TARGET) | grep -E -i 'DLL Name: d3dcompiler(_[0-9]+)?\.dll'; then \
		echo "ERROR: application must not import D3DCompiler; only the build-time checker may use it." >&2; \
		exit 1; \
	else \
		echo "Application has no D3DCompiler runtime dependency."; \
	fi
	@if test -e $(DIST_DIR)/$(notdir $(SHADER_CHECKER)); then \
		echo "ERROR: build-time shader_checker was copied into dist/." >&2; \
		exit 1; \
	else \
		echo "Build-time shader_checker is not packaged."; \
	fi

clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)
	rm -f $(REGARMENT_TARGET)

FORCE:
