# 最後工作報告

日期：2026-12-16

## 工作基準

- Repository：einekuhmachtmuh/silk
- Branch：`native-d3d11-foundation`
- 本次工作開始時 HEAD：`be6ba1567feb81bd877597bbe03eef7b765f5f39`
- 原始 HTML：[`silk.html`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html)，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- 問題畫面：[`tests/result/test11_3.png`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test11_3.png)
- 建置入口：[`scripts/build.sh`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/scripts/build.sh)；本次未修改 build script。
- 先前工作報告已於本次開始時讀取；此檔已完全覆寫為本次報告，沒有沿用或附加舊報告內容。

## 本次目標

在保留既有 shader 數學與執行語意的前提下，降低接觸修正與一般 cloth integration 的 GPU 工作量，改善使用者回報的 FPS 下降。修改前先核對 `silk.html` 的 `legPatch()`、`clearPatchFaces()` 及 fixed-step 順序，再對照 HLSL、renderer dispatch、WARP CPU reference 與文件。

## 已完成的原始碼修改

1. **Face correction wavefront（`shaders/cloth_cs.hlsl`）**
   - 每個 face 仍依 `AB → AC → AD → ABD → ACD` 順序計算；在同一 face 內以 registers-local particle states 保留 sample 間的立即更新語意，最後才寫回該 face 的四個 vertices。
   - 將 face 依 `wave = 2 * row + rawColumn` 分組。共享 vertex 的 faces 必定落在不同 wave，且依賴 face 的 wave 次序與 HTML row-major 順序一致；同一 wave 不會有共享 vertex 的寫入。
   - 每個 wave 結束使用 `DeviceMemoryBarrierWithGroupSync()`，再進入下一 wave。原本由單一 lane 串行遍歷所有 faces 的方式已移除。
   - 使用 `groupshared uint[64]` 彙總 lane-local touched flags；不把大型 particle array 複製進 shared memory。flag 採連續 32-bit lane-index 存取，未設計 strided／transpose layout。D3D11 不規定所有 GPU 的 shared-memory bank mapping，不能在沒有目標硬體 profiling 的情況下宣稱 bank conflict 為零。
   - 排程要求 unwrapped patch column span 小於 `grid_u`；C renderer 會驗證此條件，避免週期 wrap 造成不同 raw columns alias。

2. **Patch-bounded projection 與 dispatch 合併（`src/renderer_draw.c`、`src/renderer.h`、`shaders/cloth_cs.hlsl`）**
   - C renderer 依 HTML 的 drag UV、radius、reach 與 row／column radius 計算 patch bounds，避免每輪投影整條腿的 18,189 個 nodes。
   - projection 改用 2D dispatch，只處理 patch rows／columns，並額外保留原 Native shader 的 duplicated seam column `grid_u`。
   - 第三輪 projection 同時執行最後一次 node projection 與 velocity clamp，移除原本額外的一次 full-grid clamp dispatch。
   - `SilkClothCB` 與 HLSL constant buffer 同步擴充至 128 bytes，加入 bounds/cache 欄位，並以 `_Static_assert` 核對 C layout。

3. **Patch-weight cache（`shaders/cloth_cs.hlsl`、`src/renderer_draw.c`）**
   - 第一個 integration half-step 計算 patch weight，暫存於原本未被其他 C/HLSL 執行路徑使用的 `SilkParticle.velocity.w`。
   - 第二個 half-step 以及後續 face／projection pass 重用該 weight；`velocity.xyz` 的物理計算沒有改變。
   - 已檢查 C/H 與其他 HLSL 對 `velocity.w` 的使用；幾何初始化只將其設為零，未發現其他路徑把它作為物理量讀取。

4. **WARP regression（`tools/shadercheck.c`）**
   - 保留既有 integration、release damping、Rayleigh coupling、radial lookup regression。
   - 新增兩個 half-step 的 cache write／reuse 檢查。
   - 新增正式 `128 × 140` grid 的 wavefront face-correction regression，以 serial CPU reference 比對 GPU 結果；包含 seam-crossing patch、patch bounds、非空 contact、projection、duplicate seam column，及每個 particle 的 position／velocity 分量和 cache 欄位。
   - 測試會檢查 fixture 確實造成 contact correction，避免空跑得到假通過；readback staging buffer 的 `ByteWidth` 明確使用 particle buffer 的完整 byte size，確保 `CopyResource` 兩端尺寸一致。
   - 這些測試程式已寫入，但本次尚未執行 Windows UCRT build 或 WARP regression，故目前不能宣稱測試通過。

## Shader compiler flags

`tools/shadercheck.c` 已對 13 個 shader entrypoints 使用 `D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3`。因此使用者提出的 `D3DCOMPILE_OPTIMIZATION_LEVEL3` 已經生效；本次沒有重複修改相同 flag，也不把它當成新增效能提升來源。

## 可核對的工作量估算（不是 FPS benchmark）

對 production grid 的 regression fixture，拖曳參數為 `drag_u=0.125`、`drag_v=0.5`、`drag_radius=0.1`。C/HLSL bounds 算得 row range 為 55 rows，unwrapped column range 為 107 columns；projection 每 row 覆蓋 108 columns（含 seam duplicate），每次 dispatch 為 2 × 55 = 110 workgroups。

- 舊 projection：每次 285 workgroups；三輪 projection 加最後 full-grid clamp，共 1,140 workgroups。
- 新 projection：三輪各 110 workgroups，第三輪兼做 clamp，共 330 workgroups。
- 此 fixture 的 projection workgroup 數減少約 71%。這只比較 dispatch workgroup 數，不代表 GPU time 或 FPS 同比例改善。
- Wavefront fixture 有 5,885 個候選 face coordinates、215 個 wave；靜態排程檢查中，同 wave 無共享頂點衝突，每 wave 最多 54 faces，低於 64 lanes。這是拓撲排程檢查，不是 FXC/WARP 或硬體執行結果。

## 文件同步

已同步修改：
- `docs/IMPLEMENT_DETAIL.md`：更新 renderer dispatch、HLSL 函式、wavefront、projection、cache、shader compile flags、WARP fixture 與效能限制。
- `docs/SILK_REF.md`：更新 HTML/native face correction 對照、依賴順序、shared-memory 限制及本次測試狀態。
- `docs/NAMING_CONVENTIONS.md`：更新 cloth shader entrypoint 職責。
- 本文件 `docs/LAST_WORK_REPORT.md`：完全覆寫為本次工作報告。

沒有修改 `silk.html`、`scripts/build.sh`、貼圖、其他視覺 shader，亦沒有改變絲襪材質、裙子樣式、操作方式或專案功能範圍。

## CI 與尚未完成事項

1. **Windows UCRT build**：GitHub Actions run [49708904291](https://github.com/einekuhmachtmuh/silk/actions/runs/49708904291) 的 style／format 步驟成功，C source compilation 完成；FXC 在 `cloth_faces_cs_main` 報 X4026，原因是 GPU state UAV read 所在的 varying early-return 令 wave barrier 被判定為非 uniform control flow。已移除該 early-return，改為所有 lanes 無條件執行 wave loop／barrier，state flag 只控制 face body，並以 bit shifts 取代 signed integer division helper。此修正尚待最新 commit 的 Windows UCRT workflow 確認。
   - Readback staging size 修正已在 commit `a0b3241cdd4d9b3ab9a420e1ed4f16f503fe1c3e` 提交；該中間 commit 的 HLSL 尚未包含 X4026 修正，因此不能當作最終成功驗證。
   - 新版 WARP regression 尚未成功執行，不得記為通過。
2. **FPS**：沒有目標 GPU 的 timestamp query、GPU profiler、CPU profiler、frame-time 或 FPS before/after 數據。雖然 projection workgroup 數與串行 face 工作已減少，但 wave barrier、driver scheduling、register pressure、cache／bank 行為可能改變最終效益；目前不能宣稱 FPS 已回升。
3. **畫面等價**：尚未在目標 GPU 以相同相機、拖曳軌跡和解析度重新產生 `test11_3.png`，亦未完成與 HTML 的逐像素／幾何比較。
4. **shared-memory banking**：目前只避免刻意使用 strided shared-memory layout；實際 bank conflict 依 GPU architecture，仍需對目標硬體 profiling。
5. **整體物理等價**：wavefront 只保留 face correction 中共享頂點的更新依賴；Native solver 的其他 CPU/GPU 更新模型差異仍存在，不能宣稱整體 solver 已逐步數值等價。

## 本次修改檔案

- [shaders/cloth_cs.hlsl](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl)
- [src/renderer.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer.h)
- [src/renderer_draw.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c)
- [tools/shadercheck.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tools/shadercheck.c)
- [docs/IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)
- [docs/SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)
- [docs/NAMING_CONVENTIONS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md)
- [docs/LAST_WORK_REPORT.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md)
