# LAST WORK REPORT

日期：2026-12-14  
專案分支：`native-d3d11-foundation`  
本次起始 HEAD：`f3492ba6f57a85d32c471b3b3044a37772c5dc0f`  
功能修改 commit：`7c64b5b73f2ea98c37202a2511e558af7f5a9f0b`  
CI Allman formatting commit：`ac9fb02de2167028c4d4f169101fb284bc1333ee`  
本次報告更新前程式碼 HEAD：`ac9fb02de2167028c4d4f169101fb284bc1333ee`

## 1. 工作前檢查

- 工作開始前已完整讀取前一份 `docs/LAST_WORK_REPORT.md`（blob `2e7d957de62d74dec260a1b17e2946deec29d588`）。
- 已讀取 `docs/NAMING_CONVENTIONS.md`（blob `39151c985d9222d0b7d24af0a917091797d6956c`）及 `.clang-format`。自有 C 識別字遵循模組前綴／snake_case，型別遵循 `SilkPascalCase`，縮排使用 Tab，大括號使用 Allman style。
- 已完整取得本分支 `silk.html`，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`，大小約 1.94 MB、43,937 lines；區分 Three.js bundled library 與應用程式程式碼，檢查相機、輸入、picking、衣物互動及動畫更新流程。
- 已讀取並視覺檢查 `test10_1.png`、`test10_2.png`、`test10_3.png`。三者 SHA 分別為 `066e390b56d4d124e2a0c712b17abdcf6bbfcd17`、`f402f6f4afccb8b8fcf51d68ca1cdc67ed316200`、`6a3b74708241e967af8efa7ee606ed7518bb1ad7`。

## 2. 原始 silk.html 與 native 相機流程比較

### 原始 silk.html

1. `cameraFocus` 保存相機注視點；`positionCamera()` 依 yaw、pitch 設定 camera position，呼叫 `lookAt(cameraFocus)` 並更新 world matrix。
2. `zoomAnchor()` 透過 raycaster 對可檢視物件或相機平面取樣，取得縮放／平移錨點。
3. `placeZoom()` 從 `camera.matrixWorld` 取出 screen-right 與 screen-up，依滑鼠位移和視野高度／畫布高度更新 `cameraFocus`，再更新 projection。
4. 原始頁面的右鍵在 `capturePointer()` 中屬於 orbit/rotation；中鍵或 Alt+左鍵則使用 anchor-based camera gesture。雙指手勢另負責縮放及平移。
5. `animate()` 每幀平滑更新 yaw/pitch，再呼叫 `positionCamera()`，最後執行布料模擬、變形更新及 render。

### native 原有流程

- `silk_renderer_update_camera()` 以固定基準 target、yaw、pitch 建立 left-handed view matrix 及 orthographic projection。
- `silk_win32_window_proc()` 的左鍵負責絲襪抓取、裙子拖曳，或在未命中可互動表面時旋轉相機；滾輪控制 distance。
- `silk_renderer_pick_surface()` 另行重建相機射線，因此相機視圖改變時，CPU picking 必須同步使用相同 camera transform。
- 原本沒有 camera pan offset，也沒有右鍵平移的 Win32 message handling。

### 本次差異修正

使用者明確要求 native 右鍵平移，因此本次不照搬原始頁面「右鍵旋轉」的配置，而是把右鍵指定為平移，左鍵既有功能及滾輪縮放維持不變。

- `SilkRenderer.camera_pan_world` 保存世界座標平移量。
- `silk_renderer_pan_camera()` 依目前 yaw/pitch 計算 camera basis：
  - screen-right = `(-cos(yaw), 0, sin(yaw))`
  - screen-up = `(-sin(yaw)sin(pitch), cos(pitch), -cos(yaw)sin(pitch))`
  - 每像素世界位移 = orthographic camera height / viewport pixel height。
- 滑鼠增量沿 screen-right 與 screen-down 方向平移 camera target；eye 與 target 同步平移，故不改變 yaw/pitch。沒有加入額外邊界限制，以保留視覺偵錯所需的自由移動。
- `silk_renderer_update_camera()` 將同一 offset 套用於 target 和 eye。
- `silk_renderer_pick_surface()` 的 ray origin 使用相同平移後的 target，避免畫面平移後 picking 仍對準舊視角。drag delta 的 basis 原本就是 camera-relative，僅計算相對位移，不需要額外套用 world offset。
- Win32 端以 `WM_RBUTTONDOWN`、`WM_MOUSEMOVE`、`WM_RBUTTONUP` 和 mouse capture 實作連續拖曳；capture 遺失、取消模式或失去焦點時清除平移狀態。右鍵平移期間忽略左鍵操作，避免兩種互動同時修改狀態；左鍵已在操作絲襪／裙子／旋轉時不啟動右鍵平移。

這是 O(1) 的 CPU camera-state 更新，不增加 GPU buffer、shader、draw call 或 cloth simulation 工作。視野縮放與解析度改變時，移動速度仍按實際每像素世界尺度調整。

## 3. 程式修改

功能 commit `7c64b5b` 修改：

- `src/app.h`：新增 camera-pan 狀態及滑鼠位置。
- `src/win32_app.c`：加入右鍵拖曳、mouse capture 與取消／失焦清理。
- `src/renderer.h`：加入 camera pan world offset 及函式宣告。
- `src/renderer.c`：加入 camera-relative 平移計算，並將 offset 套用到 view matrix。
- `src/renderer_pick.c`：讓 CPU picking 射線跟隨平移後的 camera。

CI 自動依專案 `.clang-format` 執行格式化，另產生 commit `ac9fb02`；該 commit 只調整 `renderer.c`、`renderer_pick.c` 的 initializer 換行，沒有演算法變更。

沒有修改 `silk.html`、geometry、cloth/skirt simulation、HLSL、材質參數或貼圖。

## 4. 驗證

GitHub Actions Windows UCRT64 workflow：

- Run：49314998653  
  https://github.com/einekuhmachtmuh/silk/actions/runs/49314998653
- 結果：success。
- `silk.html` formatting 及 JavaScript syntax 檢查通過。
- clang-format 19.1.7 dry-run／Werror、HTML/CSS/JavaScript/GLSL formatting、shell syntax 與 `git diff --check` 通過。
- MinGW UCRT64 Release build 使用 `-std=c11 -O3 -Wall -Wextra -Werror`，編譯及連結成功。
- 所有 HLSL entry points 編譯成功：solid、stocking、cloth compute、skirt、pile、hem、waistband。
- `stitch_test`：shared stocking topology tests passed。
- `wool_test`：512x512 brushed wool texture test passed。
- `resource_test`：三張 skin textures 載入及 mip levels 檢查通過。
- `geometry_test`：native scene geometry tests passed（body=58201、briefs=43937、stocking=36378/209856、skirt=21349）。
- PE import audit 通過，沒有 MinGW/MSYS2 runtime DLL imports。
- Windows UCRT64 portable artifact 已上傳：`silk-native-windows-ucrt64`，artifact ID `16766461965`，511,667 bytes，SHA-256 `52b5ecc589c0af8b7854fa1fba197b645c9ec0da573fa1ecec641ea4b5207883`。

CI 證明編譯、shader、既有 CPU tests 及 package 流程通過；**尚未在實體 Direct3D 11 GPU 上執行程式並驗證右鍵手勢，也沒有新視角截圖**，不可把 CI 成功等同於實機互動已確認。

## 5. test10 現象與後續待辦

- `test10_1.png`：可見臀部中線附近內褲局部穿出，以及大腿內側皮膚裸露。
- `test10_2.png`：內側裸露區延伸至較前方。
- `test10_3.png`：紅圈附近可見不規則、呈多邊形／三角片狀的視覺異常；單張畫面不足以判定是 skirt collision、動態幾何、自交、normal 或其他渲染問題。

這些問題本次均未修正。前次 `geometry.c` 對 body leg chart 的 course-height mapping 與 medial-cell culling 修正仍在分支上，但 test10 的新畫面表示「實際裸露已解決」尚未獲得證明；後續應用右鍵平移從正面、內側、後側及裙內視角重新檢查，再沿原始 `silk.html` 的幾何建立、brief fitting、stocking topology、skirt collision 與 draw order 逐項比較，不應直接以提高 opacity 或更改 denier 掩蓋幾何問題。

前次報告中的 50D 暫時比較設定本次保持不動。它不是本次平移功能的修改項目，也不作為裸露問題的修正；專案原定材質目標仍是墨黑 120D、預設彈性。

## 6. 保留的專案限制

本次未加入背景音樂、tear/hole/repair、獨立拉絲襪手模型、設置列表、額外絲襪彈性或裙款選項；未改變 shader 與 textures 的執行檔相鄰目錄部署規則。未修改既有 GPU／CPU 工作分配及多執行緒流程。

## 7. 相關來源

- 分支：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- 原始頁面：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- 命名規範：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- 本次測試圖：
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test10_1.png
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test10_2.png
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test10_3.png
- 本次修改：
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/win32_app.c
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer.c
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_pick.c
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer.h
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/app.h
- 功能 commit：https://github.com/einekuhmachtmuh/silk/commit/7c64b5b73f2ea98c37202a2511e558af7f5a9f0b
- Allman formatting commit：https://github.com/einekuhmachtmuh/silk/commit/ac9fb02de2167028c4d4f169101fb284bc1333ee
- CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49314998653
