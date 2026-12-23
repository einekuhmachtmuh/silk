# 本輪工作報告（2026-12-23）

## 結論

已在 `native-d3d11-stable-0.0` 完成 Debug-only GPU／CPU performance attribution instrumentation，並同步更新實作細節、工作狀態與歷史紀錄。這一輪建立更細的量測能力，尚未提交以新量測證據為基礎的 shader／solver performance optimization；因此不宣稱已有 FPS 或 frame-time 改善。

工作起始 HEAD：`c38b1cbd46c3a564ed43e75800d7b4398179e9bf`。

## Source changes

- `src/renderer.h`、`src/renderer.c`：將 GPU timestamp profiler 擴充成 11 個 scopes：`scene_draw`、`yarn_shadow`、左右 yarn-shadow caster、`base_geometry`、`pelvic_skin`、`briefs`、`skirt`、`abdomen_skin)、左右 hosiery。既有 8-slot ring 保留；每 slot 配置 1 個 `TIMESTAMP_DISJOINT` 與 11 組 timestamp pairs（完整 ring 共 184 個 query objects）。
- 每個有效 frame 仍僅一個 disjoint interval。Query 至少延後 3 frames，以 `D3D11_ASYNC_GETDATA_DONOTFLUSH` 在 renderer-owning immediate-context thread 非阻塞輪詢；不 busy-wait、不呼叫 `Flush`。Query creation 失敗會停用 profiler，但不使 renderer initialization 失敗。
- Parent／child GPU scopes 刻意巢狀，不可加總；scene scope 排除 `Present`；yarn-shadow cache hit 不產生假零毫秒樣本。
- 所有 profiler state、helpers 及 scope calls 均在 `SILK_DEBUG` 之下；Release 的 `SILK_RENDERER_GPU_SCOPE_BEGIN/END` 展開為 `((void)0)`。不啟用 `D3D11_CREATE_DEVICE_DEBUG`，不使用 SDKLayers／`ID3D11InfoQueue`，不新增 D3DCompiler runtime dependency。
- `src/skirt.c`：在既有 `skirt.render_flush` 之下增加 7 個 Debug QPC 子階段 metrics：`mapping`、`panel_separation`、`normals`、`normal_seam`、`bounds`、`hem_facing)、`edge_shadow`。只包住原有階段呼叫，未改變演算法、順序、worker partition、資料 ownership 或 dirty-state semantics。
- `src/debug.c`：GPU metric capacity 提高至 24；CPU metric capacity 原有 32 已足夠。
- `src/renderer.c` 明確加入 `<stdio.h>`，供 query diagnostics 的 `snprintf` 使用。

Source commits：
- `ecf5a079a6e1a149938de00eda5a6f515d6ab209`
- `e107649b66110e17205b255273bba8b0c7eebf86`
- `63faacc5781e6451ec6c60b1b0a6f34a2a765cac`
- `14534c55cb13046f477f7e889db995f08dc7d2e7`
- `5540fa7848cbce31e22bacd6884b81dedf9383fd`
- `d029a761fdd7b72e6e4beeee454e7c3a6297f69e`

## 文件更新

- `docs/IMPLEMENT_DETAIL.md` 已記錄 11 個 GPU scope、巢狀 interval semantics、query lifecycle、Release compile-out、D3D11 core-only dependency，以及 skirt flush CPU metrics。
- `docs/WORK_STATUS.md` 已更新最新 current state、baseline log blob IDs、source／docs commits、遞迴影響檢查及下一驗收 gate。
- `docs/WORK_LOG.md` 增加本輪日期化工作紀錄。
- 已閱讀 `docs/WORK_PROMPT.txt`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md)、`docs/SILK_REF.md)、`docs/D3D_11_1_OPT_GUIDE`；以 `SILK_REF.md` 定位並核對相關 `silk.html` render／shadow／animation source。HTML、HLSL、CSO、ABI、build scripts 均未修改。

## 修改前基線（不是本輪驗證）

- `tests/compile.log` blob `41d9ef23d30bb22a485f77345482559416e5beaf`：記錄舊 revision 的 Debug／Release build、19 個 SM5.0 entrypoints、Debug regressions（math 3,315,630 assertions、jobs、wool、Win32 input 17/17）及 packaging／PE import audits 成功。
- `tests/debug.log` blob `526cc06eb783d44ecd0ffdca8c39deb4ee452440`：記錄舊 profiler 542 frames、`renderer.scene_draw_gpu` 平均 24.5476 ms、`renderer.yarn_shadow_gpu` 平均 0.7579 ms、GPU query errors 0、dropped samples 4。此 scene metric 不包含 `Present`。
- 使用者表示本輪開始前最新 Debug／Release 實機畫面正常；這是本輪修改前的使用者回報，不是本輪改動後的測試證據。
- 上述兩份人工 logs 未修改；不得將其中 PASS 視為本輪變更的 PASS。

## 遞迴影響檢查

- Read-back 確認 11 labels、每個 scope 的 begin/end pair 管理、ring reset／retire、disjoint validity、延遲非阻塞回收、partial query initialization cleanup，以及 renderer destroy 先 `ClearState` 再 Release query COM objects。
- 移除不再使用的 static shadow wrappers，並明確 include `<stdio.h>`，避免 unused-function／implicit-declaration 類 build issue。
- Render pass markers 只插入 timestamp query commands；沒有改變 DrawIndexed、render-target binding、shader／constant-buffer、blend／depth／rasterizer state 或 Present 順序。
- Skirt CPU timers 不改動 flush 的 stage ordering／error paths；Release macros 不建立 timer locals 或呼叫 QPC。

## 尚未執行

本輪未執行目標 Windows/UCRT Debug／Release build、`make test`、SM5 compilation、D3D11 FL 11_1 runtime、GPU screenshot／image comparison，也沒有新硬體 profiler log。因此不能宣稱本輪程式可編譯、regression PASS、畫面已重新驗證或效能已改善。下一 gate 是在目標主機依序執行 `scripts/build.sh debug` 與 `scripts/build.sh release`，再收集新 Debug runtime metrics 並確認 Release 無 profiler code。
