# 最後工作報告

日期：2026-12-16

## 工作基準

- Repository：einekuhmachtmuh/silk
- Branch：`native-d3d11-foundation`
- 本次實際建置並通過 CI 的 source commit：[`5f71dc5`](https://github.com/einekuhmachtmuh/silk/commit/5f71dc5ee2429cd340b59ebfccd23b23a471baf1)
- incremental-shader CI 預期數修正 commit：[`be365d8`](https://github.com/einekuhmachtmuh/silk/commit/be365d85583185d3d10240ee5eff4aa3aebde2ba)
- 完整成功 workflow：[Windows UCRT64 #775](https://github.com/einekuhmachtmuh/silk/actions/runs/49701922195)
- HTML 參照：`silk.html`，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- 問題畫面：`tests/result/test11_3.png`，blob `88e50adfa355ff54f6f285cf30126f8fae44da54`

## 問題與材料研究

問題截圖可見拉扯中心的尖突／局部折角、狹長折痕及近環狀的回復邊界。這些幾何異常不能只靠調高彈性係數解決；必須區分 face contact 的空間更新順序與 release 時的振盪耗散。

已核對的同儕審查研究：

1. Tea Jovanović、Željko Penava、Zlatko Vrljičak（2022），“Impact of the Elastane Percentage on the Elastic Properties of Knitted Fabrics under Cyclic Loading,” *Materials*, 15(19), 6512，[DOI](https://doi.org/10.3390/ma15196512)。試驗涵蓋 PA、wrapped elastane、bare elastane 的 plated weft-knitted fabrics。elastane 比例會改變 elastic region，但該組試驗未發現比例對 hysteresis index 的顯著影響；不能推論 elastane 越多、遲滯必然越大。期刊審查政策：[Materials peer-review policy](https://www.mdpi.com/journal/Materials/instructions)。
2. Masaru Matsuo、Tomoko Yamada（2009），“Hysteresis of Tensile load — Strain Route of Knitted Fabrics under Extension and Recovery Processes Estimated by Strain History,” *Textile Research Journal*, 79(3), 275–284，[DOI](https://doi.org/10.1177/0040517507090504)。研究針織物 extension／recovery 的 load–strain hysteresis，並處理時間依賴。
3. Miloš Lozo et al.（2021），“Designing compression of preventive compression stockings,” *Journal of Engineered Fibers and Fabrics*，[DOI](https://doi.org/10.1177/15589250211060406)。研究 PA microfilament／elastane 管狀針織樣本，涉及 pantyhose 與 preventive compression stockings；loop sinking depth、紗線及針織結構影響伸長與壓力。期刊審查政策：[JEF peer-review instructions](https://journals.sagepub.com/author-instructions/JEF)。

研究支持針織物存在 elastic region、循環 hysteresis 與可能的 unrecovered deformation，但不支持「所有真實褲襪卸載後都完全沒有可辨識回彈邊界」這種普遍命題，也沒有量出本專案 120D 材料的專屬本構參數。Rayleigh damping 是 solver 的數值近似，不是材料實測校準值。

## 根因判讀

### 1. HTML 與 Native 的 face correction 更新順序

HTML `clearPatchFaces()` 依 face row／column 順序走訪五個 samples：AB、AC、AD、ABD、ACD。每個 sample 立即修改共用 vertices；後續 sample 讀取先前 sample 更新後的位置。每輪完成後投影 patch nodes，最多三輪，並可依 contact state 提前結束。

先前 Native per-particle gather 從同一份舊 particle state 收集多個 sample 的 correction。當多個 samples 在同一 quad 重疊穿透時，後續 sample 看不到先前 vertex movement，可能累加過時 correction；這與 HTML serial in-place ordering 不等價。它是可由程式流程證明的數值缺陷，與「材料太有彈性」無關。

### 2. 舊分支比較

`native-d3d11-stable-0.0` 的 inspected commit 為 `673b89d2fa4fc949cc494d3d58eac1e1246e25ab`。其 `shaders/cloth_cs.hlsl` 為 309 行、只有一個 `CSMain`；沒有 `face_correction`、`leg_colliders`、peer-leg surface projection 或 face-sample correction。舊分支缺少這個接觸修正路徑，所以「沒有相同尖突」不是 Chapter 12 新功能有錯的證明，也不能當成相同物理條件的 A/B 測試。本次沒有回退 Chapter 12。

### 3. 本次修正

- `cloth_cs_main`：只負責一般 cloth integration、stitch graph 與一般 leg patch spring／collision。
- `cloth_faces_cs_main`：單一有效 GPU invocation（thread 0）依 HTML sample／face 順序原地更新目前 particle UAV；其他 invocation 返回，避免 shared-vertex UAV write race。
- `cloth_projection_cs_main`：以平行 dispatch 執行 own／peer node projection，最後按 contact state clamp x/z velocity。
- renderer 每輪依序 face pass → node projection，最多三輪；保留 early-exit state。一般 spring integration 仍使用 GPU ping-pong，只有具有 write-after-write 順序依賴的 face traversal 保留 serial section。
- 這次把 face traversal 與 projection 分成不同 FXC entrypoint 是為了縮小 compiler call graph；不改動 face sample 的幾何數學、resource layout、solver pass 順序、Rayleigh 係數或 Chapter 12 其他功能。
- 三個 entrypoint 均符合 `docs/NAMING_CONVENTIONS.md` 的 `<shader>_<stage>_main` 規則。

## 驗證結果

**Windows UCRT64 完整 CI：#775 success。**

[Workflow #775](https://github.com/einekuhmachtmuh/silk/actions/runs/49701922195) 對 formatter commit `5f71dc5` 完整通過：

1. Allman／clang-format、HTML formatting、`bash -n scripts/build.sh` 及 `git diff --check`。
2. `bash scripts/build.sh release`：成功。
3. 13 個 shader entrypoints 皆以 FXC O3 編譯並產生 DXBC。三個 cloth CS 大小：
   - `cloth_cs_main.cso`：31,160 bytes
   - `cloth_faces_cs_main.cso`：28,824 bytes
   - `cloth_projection_cs_main.cso`：11,500 bytes
4. WARP regressions 全部通過：
   - Rise-patch adjacency filter。
   - Cloth held integration。
   - Release critical-damping base term。
   - Rayleigh velocity coupling 與有效鄰點數。
   - Leg radial collider azimuth bins 64／96。
   - 多個重疊 face samples 與 HTML ordered in-place CPU reference 的 position／velocity 比對。
5. C test targets、executable link、package 均成功。
6. `make verify` 顯示 `No MinGW/MSYS2 runtime DLL imports detected.`。
7. Incremental-shader regression 三個狀態全部成功：未變更時零次編譯；刪除一個 .cso 後剛好編譯 13 個 entrypoints；重建後再次執行為零次編譯。
8. portable artifact `silk-native-windows-ucrt64` 已上傳。

中間的 [#774](https://github.com/einekuhmachtmuh/silk/actions/runs/49701536841) 已先通過 release build、13 個 FXC entrypoints、上述 WARP／C tests 與 DLL import scan；它只因 workflow 還把 incremental compile 數量寫死為 11 而失敗。修正 workflow 預期值為 13 後，#775 全流程 success。先前 #772／#773 的合併 correction kernel 仍會觸發 FXC internal error；拆成 face 與 projection 兩個較小 call graph 後，#774 的 13 個 shader 全部編譯成功。

## 尚未證明／仍需實機確認

1. **test11_3.png 的畫面改善尚未完成實機驗證。** WARP fixture 已證明合成多重穿透 samples 的 position／velocity 與 ordered CPU reference 一致；但它不是實際 pose、相機角度與 GPU raster output 的 screenshot regression。仍需在目標 GPU 以相同 yaw／pitch、拖曳路徑與 release 時機重拍。
2. **真實材料參數未校準。** 研究沒有提供本專案 120D 墨黑褲襪的完整 constitutive model 或專屬阻尼值。
3. **效能最大化尚未量測。** 沒有 GPU timestamp、CPU profiler、frame-time、dispatch cost 或 bandwidth benchmark；不能宣稱已達最佳效能。Face pass 的單一 invocation 是為保留 shared-vertex serial ordering 的 correctness trade-off。
4. **完整數值等價尚未建立。** 仍未對真實 pose 每個 1/90 s state 做 HTML／Native position、velocity、contact field、normal、stretch 與 render vertex 的全面差分。
5. **錯誤覆蓋仍非完整形式證明。** 本次 build／WARP 成功不等同所有 Win32／D3D failure path、geometry validation 均已證明完整。

## 文件同步

- `docs/IMPLEMENT_DETAIL.md`：更新三個 compute entrypoint、renderer pass switching、13 個預編譯 shader、三份 cloth DXBC、line references、最新 Actions 結果及 source index。
- `docs/SILK_REF.md`：更新 HLSL entrypoint 連結名稱，保留 face correction ordering 的數值限制。
- `docs/NAMING_CONVENTIONS.md`：將新 entrypoints 納入 shader stage 對照表。
- `docs/LAST_WORK_REPORT.md`：依要求完整覆寫本檔，未 append 舊報告。
- `.github/workflows/windows-ucrt.yml`：incremental-shader regression 的 expected count 從 11 更新為 13。
