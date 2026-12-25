# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Work target

修正 Android NativeActivity 中「在裙子／絲襪拖曳時加入第二指，後續 pinch 被當成 garment-owned pointer stream 而不能縮放相機」的問題；移除 orthographic zoom factor 固定 [1, 8] 政策界限，並同步維護工作規格、Plan、Detail、Status 與本報告。

Branch: native-armv8-dev

## Evidence read

- 依 docs/WORK_PROMPT.txt 規定讀取本 branch 的 WORK_PROMPT、docs/LAST_WORK_REPORT.md、docs/android/WORK_STATUS.md、完整 tests/compile.log 與 tests/debug.log，再查閱 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、legacy SILK_REF、silk.html 與相關 source/test/checker。
- tests/compile.log：156 lines；NDK r30 30.0.16248370、Android API 31、arm64-v8a。紀錄 native compile/link、SPIR-V 1.3 validation、APK alignment、v3 signature 與 ELF/payload checks。檢查未發現 warning/error/failure 字串。此為本次修改前的 build/package snapshot，不驗證本次 source changes。
- tests/debug.log：171 lines；Xiaomi 22041219NY、Android 12/API 31、Mali-G57 MC2、Vulkan 1.1.177。紀錄 renderer initialization、CAMERA／STOCKING_DRAG／SKIRT_DRAG／BLOCKED owner events 與 drag release；未包含第二指 takeover 或 pinch zoom diagnostic，最後是 NativeActivity destruction request，沒有 SESSION_END 或 fatal stack。
- tests/test_draw_debug2.jpg：使用者提供的實機截圖顯示人物佔據大部分畫面且近距離裁切，與 zoom factor 最低為 1 的限制一致。使用者另回報相機旋轉、絲襪拉扯及裙子拉扯原操作正常。
- silk.html legacy input path：第二個 touch contact 加入時先 release 現有 garment drag，再建立 two-finger camera gesture；legacy zoom 使用 cursor-anchor orthographic zoom，另以 ±500 限制單次 wheel delta。

## Findings

1. Android adapter 在 ACTION_DOWN 只 pick 一次並固定 owner。STOCKING／SKIRT owner 會將 gesture state 設成 SURFACE_OWNED_UNTIL_UP；原 POINTER_DOWN handler 對該 mode 直接 consume，所以第二指加入時不會轉成雙指 camera gesture。
2. 這不是應以 MOVE re-pick 解決的 hit-test 問題。正確行為是沿用原 captured pointer ID，在第二指加入時明確 end garment drag，再把當前兩指交給 camera；BLOCKED／INVALID hit 仍必須 fail-closed。
3. Camera core 原先在 wheel、pinch、pan、roll-anchor 與 MVP validation 多處限制 zoom_factor 為 [1, 8]。預設 factor=1 因而無法繼續 zoom-out。

## Changes

### Gesture ownership and handoff

- src/touch_gesture.h/.c：新增 silk_touch_gesture_take_over_surface_with_camera_pair。只接受 SURFACE_OWNED stream、恰好兩個不同且有效的 pointer、原 captured pointer ID 仍存在；使用當前 pair positions 建立 TWO_POINTER state。錯誤輸入不修改原 gesture state。
- src/platform/android/android_input.c：只在 active STOCKING_DRAG／SKIRT_DRAG 的 ACTION_POINTER_DOWN 且 pointer_count 恰為二時嘗試 handoff。先驗證原 pointer ID 與 pair，再建立候選 camera gesture，接著呼叫 silk_core_app_end_drag；只有 drag end 成功才清除 captured pick／drag pointer 並切換 CAMERA owner。該事件不重新 pick、不重複 dispatch，也不會同時更新 garment drag target 與 camera。BLOCKED／INVALID 不進入 handoff 路徑；end-drag failure 會還原 gesture state。Debug 新增 CAMERA_GESTURE_TAKEOVER diagnostic。
- POINTER_UP 後仍遵守 IGNORE_UNTIL_UP；不將剩餘手指提升為新單指 gesture。ACTION_CANCEL 與既有 lifecycle cancellation path 不變。

### Orthographic zoom range

- src/camera.h/.c：移除 SILK_CAMERA_MIN_ZOOM_FACTOR=1 與 SILK_CAMERA_MAX_ZOOM_FACTOR=8 policy constants。
- 新倍率以 double 計算，只有在能表示成正有限 float、focus 仍有限、且以目前 viewport aspect 可建構非退化且有限的 orthographic MVP 時才 commit。不可表示的候選值 failure-atomic 拒絕，不把 camera 留在部分更新狀態。
- cursor/centroid anchor 計算仍以舊 zoom factor 得 previous_height、新倍率得 next_height；確認 focus 與 MVP 後才發布新 zoom factor，維持 anchor-preserving zoom。
- wheel 單次 delta 的 ±500 guard 保留，因它只限制單一事件的指數增量，不是累積 zoom factor 的上下限。

### Regression fixtures and checker

- tests/android/android_touch_gesture_test.c：新增 drag-to-camera handoff、wrong captured pointer rejection、pointer reorder、POINTER_UP no-promotion、anchor continuity、zoom factor 0.5 與 10，以及 projection underflow/overflow rejection 的 fixtures。
- scripts/check_android_env.sh：新增 handoff API／adapter／debug event／test assertions，並禁止重新引入舊 zoom factor policy macros。

### Documentation

- docs/WORK_PROMPT.txt：更新第二指 handoff 與 zoom numeric contract。
- docs/android/IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md：同步 owner transition、fail-closed exclusions、pointer lifecycle、anchor-preserving zoom 與 projection representability。
- docs/android/WORK_STATUS.md：更新目前 logs 的實際行數與 SHA、build/device evidence 邊界，新增本輪工作 §46，並註明 §45 的 log 行數是當時歷史 snapshot。
- docs/LAST_WORK_REPORT.md：本檔完整覆寫成本輪工作報告。
- tests/compile.log、tests/debug.log、tests/test_draw_debug2.jpg 未修改。

## Commits

- fbc0af41c09cfec279622e3eb6b590a0ed56a837 — gesture handoff、zoom factor policy removal、regression fixtures 與 checker assertions。
  https://github.com/einekuhmachtmuh/silk/commit/fbc0af41c09cfec279622e3eb6b590a0ed56a837
- db34c3c2998d3754d1b89c872d650ffae0c061ec — 保留 pre-zoom orthographic anchor，將新倍率暫存至 candidate 通過 focus 計算後才發布。
  https://github.com/einekuhmachtmuh/silk/commit/db34c3c2998d3754d1b89c872d650ffae0c061ec
- a862f107757c8ca84accbde1d6ff461e2504f26b — 加入 orthographic MVP representability gate 與極端倍率 rejection fixtures。
  https://github.com/einekuhmachtmuh/silk/commit/a862f107757c8ca84accbde1d6ff461e2504f26b
- 30d452c141f297ec2e323892b7c203be6ea382ed — 同步 WORK_PROMPT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、WORK_STATUS。
  https://github.com/einekuhmachtmuh/silk/commit/30d452c141f297ec2e323892b7c203be6ea382ed

## Recursive impact review

- Input ownership：每段 stream 仍只在 ACTION_DOWN 做一次 CPU nearest-surface pick；MOVE 不 re-pick。新 handoff 僅限已有成功 drag backend 的 STOCKING／SKIRT owner。背景 CAMERA 保持原路徑；BLOCKED／INVALID、第三指、失效 pointer、不一致 captured ID 與 end-drag failure 都不會取得 camera owner。
- Solver lifetime：先 end drag 再切換 owner。Stocking patch 沿用 release-settling semantics；skirt drag 釋放 weighted pins。handoff 成功後清除 drag pointer，因此後續 MOVE 不再更新 garment target。
- Pointer identity/lifecycle：使用 pointer ID 而非 event index；pair order 可變。POINTER_UP 不 promotion；ACTION_CANCEL、focus loss、pause/resume/stop、window teardown 沿用既有清理路徑。
- Camera math：保留 orthographic projection、screen-right/up pan、yaw/pitch/roll、cursor/centroid anchor preservation 與 camera.distance 語意。zoom factor 不再有任意 [1,8] 限制；以 positive finite float、focus 及完整 MVP representability 作硬邊界。
- Renderer/scene/build graph：未更動 scene geometry、nearest-surface precedence、occlusion classification、drag plane、solver internals、Vulkan resource/synchronization、shader ABI、draw ordering 或 Android.mk source graph。
- Tests/docs：加入 host regression source 與靜態 checker assertions；同步核心及非核心文件。原始 logs 與實機圖片保持不變。

## Verification and limitations

- GitHub source changes與文件均已提交並讀回。Branch 沒有 .github/workflows/ workflow，因此沒有可觸發的 repository CI job。
- 本執行環境沒有 repository checkout；container 對 github.com DNS 解析失敗，也沒有 pinned Android NDK／SDK、MSYS2 CLANG64 或 adb。因此本輪未能執行 scripts/test_android_touch.sh、scripts/test_android_core.sh、scripts/check_android_env.sh、ASan／UBSan、NDK Debug/Release build、APK packaging/install 或實機測試。
- 新增 regression fixtures 尚未執行，不能標示 PASS。156-line compile.log 與 171-line debug.log 是本輪修改前的 baseline，不能作為目前 source 的 build/device PASS 證據。
- 下一輪須先在 pinned NDK r30 host 執行 touch/core host runners 與 environment checker，重建 exact branch HEAD 的 Debug APK，安裝至 Android 12 裝置，驗證：背景 pinch、裙子 drag 中加入第二指、絲襪 ordinary/rise drag 中加入第二指、遮擋區不轉交 camera、POINTER_UP 不 promotion、zoom factor 小於 1 與大於 8、anchor continuity 及極端倍率 rejection。新 debug log 應出現 CAMERA_GESTURE_TAKEOVER。

## Continued implementation — Vulkan scene vertex ABI-v2 (2026-12-25)

### Rationale and scope

The project roadmap and `docs/android/VULKAN_GL_OPT_GUIDE` were read before
choosing the next renderer task. The CPU scene already contained UV,
abdomen-height, HOSIERY rest-wale and stretch streams, but ABI-v1 packing
uploaded only position/normal. The chosen task carries these existing
simulation/geometry fields into the GPU vertex stream without fabricating
denier-derived opacity, fiber diameter, transmission, IOR, roughness or other
unmeasured material constants.

### Changes

- ABI-v2 `SilkVkSceneVertex` is 48 bytes: position vec3 @0, normal vec3 @12,
  UV vec2 @24, layout auxiliary vec4 @32.
- ABDOMEN_HEIGHT stores `height_above_band` in auxiliary.x. HOSIERY stores
  `rest_wale` in xyz and `stretch` in w. Other layouts get zero auxiliary.
- CPU packer copies all channels and rejects non-finite UV, height, rest-wale
  and stretch values during construction and packed validation.
- Vulkan pipeline declares four attributes and queries attribute-count,
  stride/offset and vertex-format support. The GPU buffer module uses
  `sizeof(SilkVkSceneVertex)`, so allocations and per-slot uploads inherit
  the 48-byte stride without a hard-coded v1 byte count.
- Host core tests verify attribute mapping and failure-atomic malformed
  stream rejection. Shader ABI manifest schema v2 distinguishes the two
  active shader inputs (position/normal) from four pipeline vertex attributes.
- No GLSL source, descriptor/UBO/push-constant layout, draw ordering,
  synchronization or visible shading changed. Shaders still do not consume
  UV/wale/stretch; this is data plumbing, not final material rendering.
- Vertex payload/upload bytes per vertex double from 24 to 48. This cost needs
  target Mali memory/upload profiling before any performance/optimization
  claims.

### Commits

- `5375c205268f05259f6e1f2467a9f9186f92d335` — ABI-v2 layout, packer and
  Vulkan pipeline vertex input.
  https://github.com/einekuhmachtmuh/silk/commit/5375c205268f05259f6e1f2467a9f9186f92d335
- `8aedd7376d7da4aeb071ba324b75037c64fee595` — host packing regressions,
  finite-data rejection tests, shader manifest and environment assertions.
  https://github.com/einekuhmachtmuh/silk/commit/8aedd7376d7da4aeb071ba324b75037c64fee595
- `14bbc1177f555627bd3d6d3a0198c1ab42ea1572` — manifest schema v2 and
  separate names for reflected shader inputs and pipeline vertex attributes.
  https://github.com/einekuhmachtmuh/silk/commit/14bbc1177f555627bd3d6d3a0198c1ab42ea1572

### Verification boundary

Source and documentation were read back from GitHub. This environment has no
local checkout, pinned NDK/SDK, MSYS2 CLANG64 or adb. No host regression,
Python shader ABI check, Bash environment check, SPIR-V rebuild, NDK Debug/
Release build, APK packaging, Vulkan validation-layer run or device rendering
was executed. Existing compile/debug logs predate ABI-v2 and are not current
verification. Branch has no GitHub Actions workflow under `.github/workflows/`.
The current renderer is source-integrated but unverified on the target device.

### ABI host-contract follow-up

Commit
[877e661b7cf9e1077c4ad7808df75cf8acd6571c](https://github.com/einekuhmachtmuh/silk/commit/877e661b7cf9e1077c4ad7808df75cf8acd6571c)
adds `scene_abi.c` to the core POSIX host runner and a test that
`silk_vk_scene_abi_contract_version()` equals
`SILK_VK_SCENE_ABI_VERSION`. It also makes extreme zoom-projection fixtures
deterministic by setting explicit overview heights for vertical projection
underflow and overflow. These tests have not been executed in this environment.

