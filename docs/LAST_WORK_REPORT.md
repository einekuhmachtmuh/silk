# 本輪工作報告：Windows legacy identifier collision 與性能驗收閘門（2026-12-20）

## 工作基線
- Repository：einekuhmachtmuh/silk；branch：native-d3d11-dev。
- 本輪開始時 HEAD：259284e48c692f9dbf6f1656e39cdd549778500b。
- 已讀取 docs/WORK_PROMPT.txt、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/NAMING_CONVENTIONS.md、docs/WORK_STATUS.md、docs/LAST_WORK_REPORT.md、完整 tests/debug.log 與 tests/compile.log，並核對 silk.html 的 body pose／animate source 區段及目前 C／H／HLSL source。
- 依 WORK_PROMPT 的優先序，以專案要求及 silk.html 語意為準，SILK_REF 作 source quick index；foundation branch 沒有直接移植程式碼。

## 性能狀態與本輪實機回報
- 使用者口頭回報 Debug／Release 掉幀都比之前改善，但仍有輕微掉幀；Release 主觀感受比 Debug 好。本輪沒有實機圖片，故不作圖片分析或額外視覺推斷。
- 最新可讀 tests/debug.log 記錄 2,379 frames、3 個 background workers 加 caller thread、D3D Feature Level 11_1。CPU scope 平均值：
  - simulation.fixed_step_batch：41.5968 ms
  - skirt.render_flush：21.5670 ms
  - skirt.fixed_step：7.4563 ms
  - stocking.fixed_step：4.0768 ms
  - stocking.derived_data：9.9585 ms
  - skirt.render_upload：1.4897 ms
- 這些是 CPU scopes，部分巢狀，不能相加；不是 GPU timestamps、完整 frame time 或掉幀計數。該 log 未包含 skirt.fixed.collision_projection，也沒有 Release timing。因此它可指出 fixed-step batch／skirt flush 仍應優先量測，但不能驗證最新 collision range optimization 的效益，亦不能判斷 Release 和 Debug 的相對速度。
- tests/compile.log 記錄 3,258,510 assertions、jobs tests、Debug／Release build、SM5.0 shader compile 和 PE/package audit；但它早於 collision range source 與本輪命名改動，不能算目前 HEAD 的建置或測試結果。

## near 編譯衝突核對及修正
- commit af185881fc04390da76cf84dacacffa6d8a23465 在 src/skirt.c 新增 #include "debug.h"；src/debug.h 直接包含 <windows.h>。同一 translation unit 原先仍在 silk_skirt_separate_panels 使用裸識別字 near。Windows SDK 相容性標頭在部分組態可能將 near／far 定義為空 macro，preprocessor 因而可能在宣告處刪除識別字。
- 精確而言，near／far 在此是 Windows legacy compatibility macro collision，不是現代 C 標準保留字。Microsoft-hosted Q&A 可見 minwindef.h 的 near macro 定義；近年的 Windows build issue 亦記錄 windows.h 引入 near/far 空 macro 導致編譯錯誤。
- 檢查目前 branch 可讀 commit history，沒有找到一筆明確記錄 near／far 手動修正的 commit；而修正前 HEAD 的 src/skirt.c 仍有該識別字。
- 可核對的外部技術來源：Microsoft Q&A〈Why this program with near pointer doesn't work?〉（Debojit Acharjee 提問；Minxin Yu，Microsoft External Staff，2023-07-31 回覆）：https://learn.microsoft.com/en-nz/answers/questions/1338523/why-this-program-with-near-pointer-doesnt-work；GitHub issue #1486〈Windows build fails: near/far are empty macros from <windows.h> (compiler.hpp prefetch, deepseek41 prefill.cpp)〉（slavinjo，2026-12-05）：https://github.com/jesdga95/basalt/issues/1486；MinGW issue #2144〈windef.h defines for "far" and "near" should not be set by default〉（David Mathog，2013-12-04）：https://sourceforge.net/p/mingw/bugs/2144/。
因此不能把使用者提及的手動修正說成已存在於目前 branch history。本輪直接修正並提交。
- src/skirt.c：near 改名為 column_reference_angle；其初值、浮點式、round、陣列位置及執行順序不變。src/renderer_pick.h 的 camera near/far 只在註解中出現，保留自然語意，不做機械式修改。
- docs/NAMING_CONVENTIONS.md §2.3.1 新增規則：本專案自有識別字不得使用可能與 Windows SDK／其他平台標頭或 compiler compatibility macros 衝突的裸 token，特別是 near／far；不得以 #undef 或 include order 解決。

## 本輪文件及程式碼變更
- src/skirt.c：僅局部變數改名。
- docs/NAMING_CONVENTIONS.md §2.3.1：平台相容性識別字命名規則。
- docs/IMPLEMENT_DETAIL.md §14.32：記錄 macro collision、recursive impact review、性能證據限制及下一個完整功能切片。
- docs/IMPLEMENT_PLAN.md §28：凍結擴大侵略性優化的條件及目標平台驗收要求。
- docs/SILK_REF.md §14.32：列出 silk.html body transform 語意與 Native 相關模組的快速索引，並明確標註尚未實作。
- docs/WORK_STATUS.md §28：記錄口頭回報、log 數據、修正、決策及待辦。
- docs/LAST_WORK_REPORT.md：完整覆寫成本報告。

## 遞迴影響檢查
- C 改動僅改一個區域識別字與一個對應讀取；未動演算法、資料布局、公開 ABI、headers、shader input／cbuffer、GPU resource、job scheduling、simulation state 或 cleanup ownership。
- 只掃描並保留非識別字的 near/far 註解；不改寫 external API 或自然語言內容。
- 命名文件限制的是 project-owned identifiers，不把 Windows／Direct3D 固定 API 名稱或註解中的一般英文錯當成可重命名識別字。
- Body transform 尚未改碼。它涉及 state／frame order、renderer MVP、shader normals／lighting、picker ray inverse transform、world-space drag anchor／plane、solver local chart、yarn-shadow light matrix 與 cache invalidation；只改 MVP 或只轉 mesh 都會破壞座標契約。已先將依賴索引寫入 SILK_REF，避免留下不完整 transform。

## 優化決策
**目前不擴大侵略性優化。**最新 log 指向 fixed-step batch 與 skirt flush 的量測優先級，但 collision range source 新增的 Debug scope 尚未在 log 出現，且未有相同軌跡的 Release frame pacing。此時繼續平行化 in-place PBD、shared-vertex normals／seams／shadow reductions 或移往 GPU，沒有本輪實機數據支持。
下一次目標機驗收：
1. 執行 scripts/build.sh debug、scripts/build.sh release 與 make test。
2. 以同一 StockingPose drag／release trajectory 取得新 Debug／Release log。
3. 比較 collision projection、fixed-step、render flush／upload 和 Release frame pacing；確認 serial／parallel exact-state equivalence。
4. 只有 state equivalence 通過且整體 frame pacing 有可重複改善，才擴大優化。
功能面下一個工作仍是一次整合 silk.html 的 body.rotation.z、body.position.x、updateMatrixWorld(true)，不是拆開只旋轉某些 mesh。

## 驗證限制
本執行環境沒有使用者的 MSYS2 UCRT64／Windows SDK／D3D11.1 runtime，也沒有在目標 Windows 機執行 build、make test、shader checker、D3D debug layer 或實機 A/B benchmark。故本輪只完成 GitHub source／文件修改與靜態核對；**不能宣稱本輪編譯、測試或性能 PASS**。新增的 collision parallel implementation 仍須目標機驗收；Stage 3A／3B／4 尚未完成。

## Commits
- source rename：9139a5f96e1d9c223d91b0b5ac2db1577d8e227b
- naming convention：3d6b9b816b09778fddd4cbf9c0ef5d85d2099eba
- implementation detail：c4d66863c9b564c8a1a6fde2f4026c866dcc6a72
- implementation plan：b0a2b7caf109fe3d2a1567468e138b43248d9466
- SILK_REF：f904674ed83567bacbb5dfcf9253f20ddfb7ab51
