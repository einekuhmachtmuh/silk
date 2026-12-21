# Latest Work Report — 2026-12-21

## 文件整理與回讀修正

- `WORK_LOG.md` 集中保存原 `WORK_STATUS.md` 歷史、Plan／Detail／SILK_REF 的日期化 appendices，以及從 Detail 主章節抽離的歷史 build／test／runtime snapshots。原始文字與來源行號保留，最新狀態不再由舊 snapshot 推定。
- 恢復 `IMPLEMENT_PLAN.md` §8.4 的 D3D11.1 execution model、HLSL optimization gate、immediate-context ownership、DXBC／GPU query 限制，並修正 §8.3 → §8.4 → §8.5 順序。
- 修正 `SILK_REF.md` 指向已搬移日期章節的引用，改為指向 source contract 與 WORK_LOG。
- 更新 `IMPLEMENT_DETAIL.md` 中過時的 source-only／pending claims；保留演算法、owner、同步與 regression case 設計，過時測試狀態改以 current `WORK_STATUS.md` 為準。
- 核對 `tests/math_test.c::main`，rise graph、pelvic saddle、briefs mesh、skirt、camera、pointer-state、body swing／transform 等 regression 均已註冊；stocking collision fixtures 由 `silk_test_scene_geometry_owner` 呼叫。人工 log 只報 aggregate assertion count，未虛構 fixture-level 數字。

## 目前驗證依據

- `tests/compile.log`：Debug 3,265,455 assertions PASS、113-step serial／parallel trajectory match、jobs／wool tests PASS；Debug／Release 各編譯 19 個 SM5.0 entries，package／PE audits PASS。
- `tests/debug.log`：D3D11 FL 11_1、508 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。GPU timings 僅代表對應 partial scopes，不是 full-frame time／FPS。
- 未完成項目仍為 Win32 event/capture replay、HTML per-step golden states、D3D11 debug-layer hazard audit、逐材質 pixel/reference comparison、120D 實物校準與 clean-machine acceptance，詳見 `WORK_STATUS.md`。

## 本輪限制

只修改 docs，沒有改動 C／HLSL／Makefile／build script／人工測試 logs；未重新執行目標 Windows build、runtime 或視覺 pixel comparison。
