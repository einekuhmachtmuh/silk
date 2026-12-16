# 本次工作報告：絲襪 strain、GPU profiler 接線與短裙 flush 多執行緒

## 基準與本次目標

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 工作起始 HEAD：`515ec637fcc3f6b05308d3b0a1ad4e8dcbb1da1e`
- 主要依據：`silk.html`、`docs/SILK_REF.md`、`docs/IMPLEMENT_DETAIL.md`、`tests/debug-run.log`
- 覆核文件：`docs/LAST_WORK_REPORT.md`、`docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`、`scripts/build.sh`、`Makefile`、Windows UCRT workflow。

本次以指定 branch 的最新 commit 為基準，重新讀取工作報告與上述參考文件，再核對 HTML 的 `beginGrab`、`legPatch`、`risePatch`、`updateMeshStrain`、`updateContactSkin`、`tickReflex`、skirt panel／hem／waistband 更新及 native renderer／compute／job-pool 流程。

## 執行 log 判讀

`tests/debug-run.log` 顯示場景建立約 1005 ms、renderer init 約 381 ms；其中短裙幾何約 607 ms、絲襪幾何約 135 ms。執行期間 `scene.skirt_update.cpu` 約 23–27 ms/sample，`skirt.mesh_flush.cpu` 約 17–20 ms/sample，`frame.renderer_draw.cpu` 多數約 0.9–1.8 ms/sample。這些 CPU timing scopes 有巢狀與重疊，不能將 total 相加。

該 log 沒有任何 `[PERF][GPU]` row。原始碼核對確認 `renderer_draw.c` 已有 GPU timestamp begin/end scopes，但 `silk_renderer_init()` 沒有建立 `debug_gpu_profiler`，所以 GPU macros 因 profiler pointer 為 NULL 而無效；這不是 GPU timing 結果為零，也不能從 CPU draw submission 時間推論 GPU 執行時間。

## 本次修改

1. **接通 Debug GPU profiler lifecycle**
   - 在 renderer 完成全部 D3D resources／swap-chain targets 建立並設定 initialized 後呼叫 `silk_debug_gpu_profiler_init()`。
   - 在 `silk_renderer_destroy()` 的 `ClearState` 及 context/device release 前呼叫 `silk_debug_gpu_profiler_destroy()`。
   - 呼叫受 `SILK_DEBUG` guard 保護；profiler allocation/query 建立失敗時保留 CPU diagnostics，不使 Release 或一般 renderer init 路徑改變。

2. **移植 reference strain/load strain**
   - `stocking.hlsl` 新增與 C `SilkClothCB` 128-byte layout 對應的 VS constant buffer（b1）。
   - `renderer_draw.c` 將現有 cloth CB 綁到 stocking VS b1，並將 stitch adjacency SRV 綁到 t5；draw 後解除六個 VS SRVs。
   - ordinary patch 依 HTML 的 area ratio、最大 axial ratio、anchor displacement、橢圓 patch distance/loadWeight 及 smoothstep 組合式計算 strain。
   - rise patch 以 stitch representative/adjacency、patch 內 node `load_weight`，計算相鄰代表點最大伸長與 anchor load。
   - 不新增 CPU-side strain buffer；在 vertex shader 中直接由現有 particle/stitch resources 計算，符合 GPU 負責每頂點材質輸入的現有架構。

3. **降低短裙 mesh flush 的 CPU 序列工作**
   - 六輪 panel spacing、angle unwrapping 與 clamp 仍維持原有順序。
   - panel spacing 結束後，分四個 job ranges 平行處理彼此獨立的 panel columns。
   - hem 與 waistband 每個 output vertex 亦分四個 ranges；各 job 只讀共用 source/simulation data 並寫入互不重疊的輸出 vertex。
   - 每個階段都在後續 normal rebuild／讀取前呼叫 job barrier；submit 失敗時在 caller thread 執行相同 range callback。
   - normal accumulation 保留 serial，避免多執行緒對 shared vertex normal 做未同步加總。
   - 新增 `skirt.panel_separation.cpu`、`skirt.outer_normals.cpu`、`skirt.hem_mesh_update.cpu`、`skirt.waistband_update.cpu` 子計時，下一次 Debug 執行可定位剩餘成本。

4. **更新文件**
   - 更新 `docs/IMPLEMENT_DETAIL.md` Chapter 12 strain、contact skin、skirt flush、CPU/GPU profiler 的比較判定。
   - 將 `contact skin` 從「未實作」改列「依專案限制排除」：reference `updateContactSkin()` 在 `!leg.holes.length || patch.rise` 時立即返回；本專案不做 tear/hole，因此其 relief branch 不屬於應完成項目。
   - 保留 `reflex pose/body balance`、完整 barycentric surface anchor、逐 fixed-step skirt contact deposit 等尚未完成項目，不以近似功能冒稱完成。
   - 本文件覆寫舊版工作報告，記錄此次起始 HEAD、修改及驗證界線。

## 驗證狀態與限制

- 本次已核對修改涉及的 C/HLSL 資料布局、D3D11 VS SRV/CB binding、stitch adjacency index、job pool submit/wait 與 mesh output ownership。
- 本次執行環境未提供 MSYS2 UCRT64／Windows MinGW build runtime，因此**尚未實際執行** `bash scripts/build.sh debug` 或 `release`；亦尚未執行 HLSL compiler、WARP shader regression、C tests、`make verify`、實體 GPU 執行及畫面比對。
- 本次 commit 會觸發 branch workflow；workflow 結果須以 GitHub Actions 實際執行狀態為準，不能在提交時預先宣稱通過。
- 四分割 job ranges 沒有前後實測數據，所以目前只能確認演算法資料相依允許獨立輸出，不能聲稱 frame time 已下降。
- GPU profiler lifecycle 修正後，仍須重新執行 Debug build 並確認有實際 `[PERF][GPU]` samples；如果 query 尚未完成、disjoint 或 driver query 建立失敗，應依 profiler 記錄判讀。

## 尚未完成、不得標記為完成

1. **Reflex／body balance**：HTML pose 會同步移動腿部 skin、stocking rest/current data、collider centers，並修改 body rotation/x position；native 尚無完整對應 state／update pipeline。不能只加一個 torso rotation 常數冒稱等價。
2. **完整 surface anchor**：native pick 仍將 triangle barycentric hit 折疊至最大權重頂點；ordinary patch load anchor 與 HTML rounded UV center 仍有差別。
3. **裙裝接觸時序**：native skirt contact 仍以 drag segment 五個 samples 近似，尚未將每個 1/90 s GPU physics step 的實際 tights contact field deposit 給同一 substep skirt solver。
4. **實機驗證**：沒有相同相機、pointer trajectory 的 reference/native state diff、畫面截圖比對或目標 GPU frame-time benchmark。
5. **其餘物理／畫面等價**：沒有證明 spring integration、GPU collision、透明繪製、close-up knit detail 與全部 yaw/pitch 的數值／畫面完全等價。

