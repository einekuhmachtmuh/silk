# 本次工作報告：strain/load strain、GPU profiler 與短裙 mesh flush

## 基準與範圍

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 本次起始 HEAD：`515ec637fcc3f6b05308d3b0a1ad4e8dcbb1da1e`
- 最新 branch HEAD：`8b57ffcad0659669fbe7e976a048af2d7738589f`
- 主要依據：`silk.html`、`docs/SILK_REF.md`、`docs/IMPLEMENT_DETAIL.md`、`tests/debug-run.log`
- 另外核對：`docs/LAST_WORK_REPORT.md`、`docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md`、`docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`、`scripts/build.sh`、`Makefile`、Windows UCRT64 workflow。

本次重新閱讀了上述文件與 `silk.html` 全檔，並針對 `beginGrab`、`legPatch`、`risePatch`、`updateMeshStrain`、`updateContactSkin`、`tickReflex`、`setLegPose`、短裙 panel／hem／waistband 與 native C/HLSL 實作逐項比對。沒有移植音效、手套模型、tear/hole/repair 或設定選單。

## 原始執行 log 判讀

`tests/debug-run.log` 顯示場景建立約 1005 ms、renderer init 約 381 ms；其中短裙幾何約 607 ms、絲襪幾何約 135 ms。執行期間：

- `scene.skirt_update.cpu` 約 23–27 ms/sample。
- `skirt.mesh_flush.cpu` 約 17–20 ms/sample。
- `frame.renderer_draw.cpu` 多數約 0.9–1.8 ms/sample。

這些 CPU scopes 有巢狀與重疊，不能把各項 total 相加。原 log 沒有任何 `[PERF][GPU]` row。原始碼檢查確認 renderer draw 已有 GPU timestamp scopes，但 renderer init 未呼叫 `silk_debug_gpu_profiler_init()`，導致 profiler pointer 為 NULL，GPU timing macros 全部略過；destroy 路徑亦未釋放 profiler。

## 本次實作

### 1. Debug GPU profiler lifecycle

- renderer 成功建立 D3D resources 與 swap-chain targets 並設定 initialized 後，呼叫 `silk_debug_gpu_profiler_init()`。
- `silk_renderer_destroy()` 在 ClearState、context/device release 前呼叫 `silk_debug_gpu_profiler_destroy()`。
- 呼叫受 `SILK_DEBUG` guard 保護；profiler query/allocation 問題不使 renderer initialization 失敗。

### 2. Stocking strain／load strain

- `stocking.hlsl` 新增與 C `SilkClothCB` 128-byte layout 相符的 VS constant buffer（b1）。
- `renderer_draw.c` 將 cloth CB 綁定至 stocking VS b1，並將 stitch adjacency SRV 綁至 t5；stocking draw 後解除六個 VS SRVs。
- ordinary patch 依 reference 的 tangent-frame area ratio、maximum axial ratio、anchor displacement、patch distance/loadWeight 與 smoothstep 組合式計算。
- rise patch 透過 shared-stitch representative／adjacency，計算相鄰代表點最大伸長，並加上 `0.95 * load * node.load_weight`。
- 後續 early-out 修正將 drag disabled／invalid anchor 檢查提前；ordinary patch 先判斷 leg chart、row、patch radius/distance，再計算 area／axial ratio。idle 或 patch 外 vertex 不會進行這些 strain 計算。
- 此為 VS 即時計算，沒有新增 CPU-side persistent stretch buffer。

### 3. 短裙 mesh flush 多執行緒

- panel angle unwrapping、六輪 spacing 與 clamp 保持依序執行。
- panel separation 在角度計算後分成四個獨立 column ranges。
- hem 與 waistband 的輸出 vertex ranges 各分成四份；job 讀取共用 immutable source/simulation state，只寫入互不重疊的 output vertex。
- 每階段在後續 normal rebuild／讀取前等待 job pool barrier；submit 失敗時在 caller thread 執行同一 range callback。
- mesh normal accumulation 保持 serial，避免對共享 vertex normals 產生 write race。
- 新增 `skirt.panel_separation.cpu`、`skirt.outer_normals.cpu`、`skirt.hem_mesh_update.cpu`、`skirt.waistband_update.cpu` 計時 scope，供下一次 Debug 執行拆分成本。

### 4. 專案限制與尚未能完成的項目

- **contact skin hole relief**：reference `updateContactSkin()` 在沒有 holes 或 patch 為 rise 時立即返回。專案明確不做 tears/holes，因此此 relief branch 依專案限制排除，而不是漏掉必要功能。
- **reflex/body balance**：HTML `tickReflex()`／`setLegPose()` 不只是轉動 torso。它同步更新兩腿 calm/rest/skin pose、保留 live patch 位移、collider row centers、skin/cloth normals、seams、bounds 與 body balance。native 尚無相同的 per-leg calm pose snapshots／pose-row state 及完整幾何、particle、collider、bounds/picking 同步更新管線。只改 world matrix 或 particle position 會產生幾何與碰撞不一致，因此沒有用近似動畫冒充完成。
- **surface anchor**：native pick 保留 triangle barycentric 資訊，但 drag solver 仍使用最大 barycentric 權重頂點作 anchor index；HTML ordinary patch anchor 是 rounded UV center，兩者仍有差異。
- **dressHull contact timing**：native 仍以 drag segment samples 作接觸近似，尚未將每個 1/90 s GPU physics substep 的 tights contact field 同步 deposit 到 skirt solver。
- **畫面／物理等價**：沒有完成每個 fixed-step 的 reference/native position、velocity、contact field、normal、stretch、render vertex numerical diff，也未做同相機與 pointer trajectory 的逐角度截圖比對。

## 驗證結果

Windows UCRT64 GitHub Actions：

- Workflow：[`49779848634`](https://github.com/einekuhmachtmuh/silk/actions/runs/49779848634)
- Workflow conclusion：`success`
- 實際 build/test source commit：`795b63401c05dbba7c469133f3f1a037c4f2ab89`
- Workflow 成功產生 Allman formatter commit：`8b57ffcad0659669fbe7e976a048af2d7738589f`；目前 branch HEAD 為此 commit。
- 成功步驟：format/source style、`scripts/build.sh release`、HLSL entrypoint precompile、incremental shader compilation、portable folder upload、Debug instrumentation、WARP regressions、C tests。
- Stocking VS／PS HLSL 均由 FXC 成功編譯。
- WARP regression 通過：rise patch adjacency、held patch integration/cache weights、release critical damping、Rayleigh coupling、radial collider、production-grid face wavefront 對 serial reference。
- C tests 通過：shared stocking topology、wool texture、WIC resource loading、scene geometry、camera pitch。
- `make verify` 顯示 `No MinGW/MSYS2 runtime DLL imports detected.`。
- Portable artifact：`silk-native-windows-ucrt64`，17 files，548,353 bytes，artifact ID `16991190247`；可由上述 Actions run 頁面下載。

早期修正過程中，第一輪 CI 曾捕捉到三個重複宣告及一個 `-Werror` 未使用變數，均已修正。中間一輪 workflow 的 Release build、shader compilation、WARP/C tests 與 Debug instrumentation 通過，但最後 formatter cherry-pick 因當時 branch 正在被後續修正 commit 推進而 conflict；停止連續 push 後，最新 workflow `49779848634` 的 formatter commit 與完整 workflow 均成功。此歷史失敗不是最新 branch 的 build/test failure。

## 效能結論與未驗證事項

本次已將短裙 mesh flush 的可獨立輸出工作分派至四個 CPU job ranges，並補充子計時；strain shader 亦避免 idle／patch 外 vertex 做 area／axial 計算。但**沒有同一目標 CPU/GPU 的前後 benchmark**，故不能宣稱 frame time 或 FPS 已改善，也不能宣稱效能已最大化。

GPU profiler 接線修正已通過 Debug instrumentation build/test，但原始 `tests/debug-run.log` 是修改前 log。本次沒有在實體 GPU 上啟動互動程式取得新的 `[PERF][GPU]` samples，也沒有畫面截圖／camera sweep／pointer path 比對。之後應以最新 Debug 執行 log 量測 profiler query，再判斷 GPU bottleneck 與 skirt subphase 的實際時間變化。

