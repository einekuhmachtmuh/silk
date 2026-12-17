# 工作報告：thighSurface 與 archOffsets 幾何基礎切片

日期：2026-12-17  
目標分支：`native-d3d11-dev`  
本次基線 HEAD：`1e7a8692631b11fc5f48812c1ca7326975537dd8`  
本次工作：新增 `silk_geometry_sample_thigh_surface`、`silk_geometry_prepare_arch_offsets`、`silk_geometry_sample_arch_offset` 及 regression fixtures。

## 1. 開工基線與目前狀態

已依 `docs/WORK_PROMPT.txt` 要求先讀取本文件、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`，再讀取 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、命名及 Markdown 數學排版規範。

目前既有程式已包含 Win32/D3D11.1 platform skeleton、math/vector、Hermite profile sampling、leg/torso/thighArch profile tables，以及 torso/leg-center/half-depth/pelvic-surface/half-pelvis/adductorWidth scalar evaluators。幾何尚未進入完整 mesh／scene pipeline。

## 2. 最新人工測試紀錄能支持的範圍

`tests/compile.log` 在本次修改前保存的內容記錄：
- math/profile tests：342 assertions PASS；
- MinGW-style C translation units 編譯與連結；
- package 目錄建立及 PE import audit，結果為沒有 MSYS2/MinGW runtime DLL imports。

`tests/debug.log` 保存的人工 session 記錄 D3D11 Feature Level 11_1、RGBA8 render-target support、539 frames 後 renderer cleanup 與正常視窗關閉。其 CPU scopes 只有 `app.message_pump` 與 `renderer.clear_present`；後者平均 16.2174 ms 不能解讀成 GPU time、完整 frame time 或 FPS。log 明確記錄 inherited stderr redirect 被保留，fallback `tests/debug.log` 沒有重新開啟。

上述兩份 log 是本次 source 變更前的人工紀錄；本次新增程式碼與測試未被它們覆蓋。

## 3. 本次實作

### 3.1 thighSurface

新增 `silk_geometry_sample_thigh_surface`，以本 branch HTML／`SILK_REF.md` §14.3.3 為唯一行為來源。實作包含：
- profile half-width、half-depth 與 side-specific leg center；
- patella facet、recess、quadriceps、tibial ridge、tendon、calf-head、hamstring、popliteal、calf、condyle scalar fields；
- y>2.86 的 half-pelvis blending、medial join、posterior/anterior depth blending、underturn；
- adductor width join 與 pelvic inner recess。

所有計算使用 double intermediates，最後檢查 finite／float representability 才提交 `SilkVec3`；invalid input 不改 caller output。此函式只回傳 scalar point，不建立網格或 normals。

### 3.2 archOffsets

新增 `silk_geometry_prepare_arch_offsets` 與 `silk_geometry_sample_arch_offset`：
- 以 HTML 的 periodic legOpening Hermite curve（端點 tangent 設為零）取得 saddleFloor。
- 按 HTML 三段迴圈建立 contour，實際 append 數為 81+160+80=321。右側 rail 的起點由 floor 段包含，不重複存入。
- 建立 257 個 angular offset values，對應 256 個 angular intervals；ellipse depth 依角度正負採 HTML 的兩個值。
- lookup 以 temporary object 建置，全部成功後一次提交；取樣使用 source-style linear interpolation 和 endpoint clamp。

本次修正 `IMPLEMENT_DETAIL.md` 原先把 contour 數寫成 322 的問題，並在 `SILK_REF.md` 說明「含共享端點的幾何 rail 點數」與「實際串接 array append 數」不同。此 lookup 目前尚未接入 `legPoint`。

## 4. Tests 與驗證狀態

新增 regression assertions，涵蓋左右 thigh point、upper pelvis blend、invalid side／NaN 的 output preservation、arch offsets 代表性索引、有限值、取樣及 clamp。

**本次沒有實際執行新增測試或建置。** 本次本機 shell 無法解析 GitHub host，因而未能取得 checkout 進行建置；GitHub connector 可正常讀寫 repository；因此沒有 GCC／Clang、ASan／UBSan、MSYS2 UCRT64 或 Windows D3D runtime 測試結果。新增 assertions 不可宣稱 PASS。沒有修改人工 `tests/compile.log` 或 `tests/debug.log`，也沒有將先前的 342 assertions 說成覆蓋本次新程式碼。

## 5. 文件更新

- `IMPLEMENT_DETAIL.md`：加入新 API contract，更新目前已落地 scalar evaluators、archOffsets lookup 狀態與 contour count；未複製 `SILK_REF.md` 的完整公式。
- `IMPLEMENT_PLAN.md`：只更新 geometry acceptance matrix 的測項。
- `SILK_REF.md`：補充原始 contour loops 共享端點的 count 計算。
- `WORK_STATUS.md`：append 本次可恢復狀態、測試限制與未完成項目。
- `LAST_WORK_REPORT.md`：本文件完整覆寫。

未修改 `WORK_PROMPT.txt`、`silk.html`、HLSL、shader guide、Makefile、build script、texture assets 或人工 logs。沒有從 `native-d3d11-foundation` 搬入 C/HLSL 程式碼。

## 6. 下一步

1. 在可用環境對最新 HEAD 執行 `make clean test`、GCC/Clang 及 sanitizer；先處理任何編譯或 numerical fixture 偏差。
2. 將 archOffsets 接入 `legPoint`，並按原始順序實作 anterior fairing／inguinal recess、posterior seat/fold 與 garment gap。
3. 再實作 legSectionPoint、skin/hosiery grid、topology、normals、bounds、rise stitch identities 及 body/leg mesh builders。
4. 其後依 Plan 的依賴順序完成 saddle、briefs、dressHull、skirt 與 scene builder；之後才進入 renderer/shaders、互動及 solver integration。

本次未完成完整 geometry、renderer、scene、物理 solver 或效能最佳化驗收。