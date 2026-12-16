# 最後工作報告

日期：2026-12-16

## 工作基準

- Repository：einekuhmachtmuh/silk
- Branch：`native-d3d11-foundation`
- 本次工作開始時 HEAD：`be6ba1567feb81bd877597bbe03eef7b765f5f39`
- 主要優化 commit：`5d0afe0881e20013d89777d2c919bf04f1c7cb3b`
- WARP staging buffer 修正：`a0b3241cdd4d9b3ab9a420e1ed4f16f503fe1c3e`
- FXC uniform-barrier 修正：`44be0bb7d10897f990166a3e87c53c6e67495584`
- Windows workflow 自動格式整理：`7dd8e20dc3b4ace8c67aa3af65a442868df52a51`
- 本次報告更新前 branch HEAD：`7dd8e20dc3b4ace8c67aa3af65a442868df52a51`
- 原始 HTML：[`silk.html`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html)，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec)
- 問題畫面：[`tests/result/test11_3.png`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test11_3.png)
- 建置入口：[`scripts/build.sh`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/scripts/build.sh)，本次未修改。
- 每次工作前已讀取舊版 `LAST_WORK_REPORT.md`；本檔現已完全覆寫為本次完整報告，不是附加舊內容。

## HTML 語意核對

已重新閱讀 `silk.html`，重點核對 `legPatch()`、`clearPatchFaces()`、face 建立次序及 fixed-step 執行流程。

HTML 的 face 依 row-major 順序建立；每個 face 按 `AB → AC → AD → ABD → ACD` 計算五個 samples，sample correction 立即修改來源 vertices，後續 samples 會讀取先前修改後的位置。每輪 face pass 後進行 patch node projection，最多三輪，再處理 velocity clamp。Native 優化不能將這個依賴順序改成任意平行 gather。

## 已完成的原始碼修改

1. **Face correction wavefront — `shaders/cloth_cs.hlsl`**
   - 同一 face 內仍依 `AB → AC → AD → ABD → ACD` 順序計算，並以 registers-local particle states 保留 sample 之間的立即更新；每個 face 完成後才寫回其四個 vertices。
   - 將 face 依 `wave = 2 * row + rawColumn` 分組。共享 vertex 的 faces 必定位於不同 wave，且依賴 faces 的 wave key 次序與 HTML row-major 次序一致；同一 wave 內 faces 不共用 vertices，因此可並行寫入。
   - 每個 wave 後使用 `DeviceMemoryBarrierWithGroupSync()`。FXC 曾對 varying early-return 之後的 group barrier 報 X4026；已將流程改為所有 lanes 無條件執行相同 wave loop／barrier，GPU state flag 只略過 face 工作，不會令部分 lanes 提前離開同步點。
   - row bound 的除二 helper 改為正整數 bit shift，避免 HLSL signed integer division warning。
   - 使用 `groupshared uint[64]` 彙總 touched flags，不把大型 particle array 複製到 shared memory。flags 以連續 32-bit lane-index 存取，沒有刻意建立 strided／transpose bank pattern。D3D11 不規定所有 GPU 的 shared-memory bank mapping，實際 bank conflict 仍需依目標硬體 profiling。
   - wave scheduling 要求 unwrapped patch column span 小於 `grid_u`；C renderer 驗證此條件，防止週期 wrap 造成不同 raw columns alias。

2. **Patch-bounded projection 與 dispatch 合併 — `src/renderer.h`、`src/renderer_draw.c`、`shaders/cloth_cs.hlsl`**
   - 依 HTML 的 drag UV、radius、reach 與 row／column radius 計算 patch bounding range。
   - projection 改成 2D dispatch，只處理 patch rows／columns，並保留 Native 原有的 duplicated seam column `grid_u`。
   - 第三輪 projection 同時完成 final node projection 與 velocity clamp，移除額外的 full-grid clamp dispatch。
   - C/HLSL `SilkClothCB` 同步擴充至 128 bytes，並以 `_Static_assert` 核對 constant-buffer layout。

3. **Patch-weight cache — `shaders/cloth_cs.hlsl`、`src/renderer_draw.c`**
   - 第一個 integration half-step 將 patch weight 暫存到原本未被其他 C/HLSL 執行路徑使用的 `SilkParticle.velocity.w`。
   - 第二個 half-step 及後續 face／projection pass 重用該 weight；`velocity.xyz` 的物理計算保持原樣。
   - 已搜索 C/H 與其他 HLSL 對該分量的使用；未找到其他物理或材質路徑讀取 `velocity.w`。初始化路徑只將它設為零。
   - WARP 已實測 cache 寫入及第二個 half-step 重用，並驗證該分量沒有在這兩個步驟中被改壞。

4. **Regression — `tools/shadercheck.c`**
   - 保留既有 rise-patch adjacency、release damping、Rayleigh velocity coupling、radial lookup 測試。
   - 新增正式 `128 × 140` grid 的 wavefront face-correction fixture，以 serial CPU reference 對照 WARP GPU 結果；涵蓋 seam-crossing patch、patch bounds、非空 contact、三輪 projection、duplicate seam column，以及每個 particle 的 position／velocity 分量和 cache 欄位。
   - 新增 cache write／reuse 測試。readback staging buffer 的 `ByteWidth` 明確使用 particle buffer 的完整 byte size，確保 `CopyResource` 兩端資源尺寸一致。
   - regression 會驗證 CPU fixture 確實產生 contact correction，避免空 fixture 產生假通過。

## Shader compiler flags

`tools/shadercheck.c` 原本已對 13 個 shader entrypoints 使用 `D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3`。本次確認其已生效，沒有重複修改相同 flag，也沒有將既有 O3 設定誤報成新增的效能改善。

## 可核對的工作量估算（不是 FPS benchmark）

以 production-grid WARP fixture 的 `drag_u=0.125`、`drag_v=0.5`、`drag_radius=0.1` 計算，bounds 為 55 rows × 107 unwrapped columns；projection 每 row 處理 108 columns（含 seam duplicate），每次 dispatch 為 2 × 55 = 110 workgroups。

- 舊 projection：每次 285 workgroups；三輪 projection 加最後 full-grid clamp，共 1,140 workgroups。
- 新 projection：三輪各 110 workgroups，第三輪合併 clamp，共 330 workgroups。
- 該 fixture 的 projection workgroup 數減少約 71%；這只比較 workgroup 數，不能推論 GPU time 或 FPS 也改善 71%。
- Wavefront fixture 有 5,885 個候選 face coordinates、215 個 wave；靜態拓撲檢查中，同 wave 沒有共享頂點衝突，每 wave 最多 54 faces，低於 64 lanes。
- 以上工作量估算已由實際 production-grid WARP regression 通過 serial CPU reference 核對；但不等於目標 GPU 的效能量測。

## Windows UCRT64 CI 與實測結果

GitHub Actions [run 49709531135](https://github.com/einekuhmachtmuh/silk/actions/runs/49709531135) 對 commit `44be0bb7d10897f990166a3e87c53c6e67495584` 完整結束，結果為 `completed / success`。以下步驟全部成功：

- **Format and verify source style**：Allman／clang-format、HTML format 與語法檢查成功。
- **Build and package**：`scripts/build.sh release` 成功；13 個 HLSL entrypoints 全部由 FXC 編譯。
- **WARP regressions**：以下 log 明確回報成功：
  - `Rise-patch WARP regression OK)
  - `Cloth integration WARP regression OK: held patch responds and stores patch weights.`
  - `Cloth integration WARP regression OK: cached weights survive the second half-step.`
  - `Cloth release WARP regression OK`
  - `Cloth Rayleigh WARP regression OK`
  - `Leg radial-collider WARP regression OK`
  - `Cloth parallel wavefront WARP regression OK: production-grid face ordering and patch projection match the serial reference.`
- **C tests**：stitch topology、wool、resource、geometry、renderer-pick 測試均在 workflow 中成功執行；geometry 與 camera pitch 測試有明確成功輸出。
- **Standalone import check**：`make verify` 回報 `No MinGW/MSYS2 runtime DLL imports detected.`
- **Incremental shader compilation**：regression 步驟成功，確認 shader 輸出未變更時不會重複編譯。
- **Portable artifact**：成功上傳 `silk-native-windows-ucrt64`，546,050 bytes，artifact ID `16958743044`，目前未過期，預定於 2027-03-16 到期。

早期 run [49708904291](https://github.com/einekuhmachtmuh/silk/actions/runs/49708904291) 曾因 varying control flow 中的 barrier 報 FXC X4026；run [49709180510](https://github.com/einekuhmachtmuh/silk/actions/runs/49709180510) 是 barrier 修正提交前的中間版本，因此同樣失敗。這兩次失敗已用來定位並修正 uniform-barrier 控制流程；最終 run 49709531135 已通過。

workflow 成功後建立的 `7dd8e20dc3b4ace8c67aa3af65a442868df52a51` 是自動格式整理 commit。已檢查其相對測試 commit 的 diff，變更限於 formatter 排版／空白，不改變程式 token 或執行邏輯；branch 目前以此 commit 為基礎。

## 仍未完成、不能宣稱的事項

1. **目標 GPU FPS**：沒有目標 GPU 的 timestamp query、GPU profiler、CPU profiler、frame-time 或 FPS before/after 數據。雖然已降低 patch projection workgroups、移除單 lane face traversal，且合併一個 dispatch，但 wave barrier、register pressure、driver scheduling、cache／bank 行為仍可能影響實際速度。因此不能宣稱 FPS 已回升，也不能宣稱效能已達最大化。
2. **Shared-memory banking**：程式沒有刻意建立 strided bank pattern，但實際 bank layout 依 GPU architecture；需在目標 GPU profiling 才能確認是否有 bank conflict。
3. **畫面等價**：尚未用目標 GPU 以相同相機、拖曳軌跡及解析度重新產生 `test11_3.png`，也未完成與 HTML 的逐像素／幾何比較。
4. **整體物理等價**：production-grid WARP 已證明 face-correction wavefront 與 serial CPU reference 相符；這不代表 Native solver 其他 CPU/GPU 更新模型都已逐步數值等價。

## 文件同步與範圍

已更新：
- `docs/IMPLEMENT_DETAIL.md`：同步 renderer／HLSL 行號、wavefront barrier、patch projection、cache 與 WARP 結果。
- `docs/SILK_REF.md`：同步本次 HTML/native 語意比較及最新實測狀態。
- `docs/NAMING_CONVENTIONS.md`：同步 cloth shader entrypoints 職責。
- 本檔 `docs/LAST_WORK_REPORT.md`：完全覆寫為本次完整報告。

未修改 `silk.html`、`scripts/build.sh`、貼圖、其他視覺 shader；沒有更改絲襪材質、裙子樣式、操作方式或專案功能範圍。

## 本次涉及檔案

- [shaders/cloth_cs.hlsl](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl)
- [src/renderer.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer.h)
- [src/renderer_draw.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c)
- [tools/shadercheck.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tools/shadercheck.c)
- [docs/IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)
- [docs/SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)
- [docs/NAMING_CONVENTIONS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md)
- [docs/LAST_WORK_REPORT.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md)
