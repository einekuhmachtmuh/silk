# 最後工作報告

日期：2026-12-16

## 本次工作基準

- Repository：`einekuhmachtmuh/silk`
- 工作分支：`native-d3d11-foundation`
- 本次 source snapshot：`f02bbad60d638c3246140c10725a49803ac57482`
- 最新文件同步提交：`94a68b99c42c258d429392f5823cb186325a5a21`
- 參照頁面：`silk.html`，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`。
- 問題截圖：`tests/result/test11_3.png`，blob `88e50adfa355ff54f6f285cf30126f8fae44da54`。
- 舊分支 `native-d3d11-stable-0.0` 的 `cloth_cs.hlsl` blob 為 `3dccaeb84b25c0cd3dac5cbb55260899b692283b`；它沒有目前版本的 radial collider、face-interior correction 或 release Rayleigh damping。兩分支不能只以畫面差異推論舊版本的 solver 比新版本更正確。

## 截圖與材料研究結論

`test11_3.png` 顯示釋放後中心有局部尖突／折角，周圍有可辨識的近環狀形變邊界。它至少涉及兩個不同問題：face-contact correction 是否因更新順序而製造局部不連續，以及 release spring 的空間頻率是否有足夠耗散。單純提高 spring stiffness 不能證明能修復前者。

已核對的同儕審查研究：

1. Tea Jovanović、Željko Penava、Zlatko Vrljičak（2022），“Impact of the Elastane Percentage on the Elastic Properties of Knitted Fabrics under Cyclic Loading,” *Materials*, 15(19), 6512，DOI：[10.3390/ma15196512](https://doi.org/10.3390/ma15196512)。研究 PA、wrapped elastane、bare elastane 的 plated weft-knitted fabrics，作 cyclic loading/unloading；elastane 比例會改變 elastic region，但該組試驗沒有發現 elastane 比例對 hysteresis index 的影響。研究樣本包含壓力襪用途相關織物。
2. Masaru Matsuo、Tomoko Yamada（2009），“Hysteresis of Tensile load — Strain Route of Knitted Fabrics under Extension and Recovery Processes Estimated by Strain History,” *Textile Research Journal*, 79(3), 275–284，DOI：[10.1177/0040517507090504](https://doi.org/10.1177/0040517507090504)。研究針織物 extension/recovery 的 load–strain hysteresis，並考慮時間依賴。
3. Miloš Lozo、Ivo Lovričević、Željka Pavlović、Zlatko Vrljičak（2021），“Designing compression of preventive compression stockings,” *Journal of Engineered Fibers and Fabrics*，DOI：[10.1177/15589250211060406](https://doi.org/10.1177/15589250211060406)。研究 PA microfilament/elastane 管狀針織樣本，明確涉及 pantyhose 與 preventive compression stockings；loop sinking depth、紗線及針織結構會影響伸長與壓力。Sage 官方說明該刊採 peer review：[期刊審查政策](https://journals.sagepub.com/author-instructions/JEF)。

材料結論的界限：針織物有方向性、elastic region、hysteresis，負載超過彈性區或經多次循環可能留下 unrecovered deformation；但上述研究沒有證明「卸載後完全沒有可辨識的空間回彈邊界」是普遍材料定律，也沒有量出本專案 120D 黑色褲襪的 damping coefficient。不能把數值 damping 宣稱為已校準的材料本構模型。

## 已確認的數值缺陷與修正

### 1. Face-interior correction ordering

HTML `clearPatchFaces()` 對每個受影響 quad 依序處理五個 samples：AB、AC、AD、ABD、ACD。每個 sample 立即修改共用頂點；後續 sample 讀取的是已更新的位置。最多三輪，每輪有接觸後再投影 patch nodes。

Native 舊實作由 per-particle gather 以同一 source snapshot 累加 correction，重疊 samples 看不到前一個 sample 已移動的頂點，可能重複套用過時 correction；另有 HTML 不存在的共同 sample-level taper。這是可由兩端程式流程直接證明的不等價，不是根據畫面猜測。

目前 Native 修正為：
- 每一輪 face pass 由一個有效 GPU invocation 按 HTML row/column 及五個 sample 順序，直接讀寫目前 particle UAV。
- renderer 依序 dispatch face pass 與 parallel node projection，最多三輪；沒有接觸時依 state flag 提前停止。
- 最後另做 velocity clamp。
- 普通 spring integration 仍保留 GPU ping-pong；只有需要保留 serial write-after-write 語意的 face correction 使用單一有效 invocation，避免共享頂點 UAV write race。

這項修正保留 Chapter 12 其他已完成功能，沒有整體回退至 `native-d3d11-stable-0.0`。

### 2. Release response

HTML ordinary patch release 使用固定基礎 damping；Native 原本同樣採單一 damping，無法獨立控制 graph 的低頻與高頻 mode。現在 release 使用 spatial Rayleigh damping approximation。令四鄰接 graph Laplacian 為 `L`，其 eigenvalues 位於 `0\leq\lambda\leq8`：

`\gamma(\lambda)=\alpha+\beta\lambda`

`\alpha=2\sqrt{k},\quad\beta=(2\sqrt{k+8c}-2\sqrt{k})/8`

預設 release `k=245,c=110` 時，`\alpha\approx31.30`、`\beta\approx4.47`。HLSL 以 `alpha` 作 exponential damping，另加鄰點 velocity-coupling term。這使低頻與最高頻端點 mode 取得 critical-damping coefficient；中間頻率是線性近似，不等於每個 mode 都精確 critical damping。這是離散 solver 的數值控制，不是實測材料參數；held damping 與 rise stitch damping 不變。

## WARP regression

`tools/shadercheck.c` 目前包含：
- radial collider 非均勻 profile：驗證 azimuth bins 64、96 讀到不同半徑。
- face-contact CPU serial reference：以多個重疊 penetration samples 比較每個 particle 的 position／velocity，涵蓋 HTML sample order 與最多三輪 node projection。
- release base damping regression。
- Rayleigh velocity-coupling regression：隔離零位移情況下的鄰點 velocity coupling。

這些是合成 fixture；它們不是實際完整腿部 pose 的 visual regression，也不代表已在本次 source snapshot 上執行成功。

## Action／建置狀態與限制

- 可直接取得的 Windows UCRT64 Actions run #739，run ID `49685788121`，執行於較早 commit `f260c5e1c32d5f580fad733ced29b54e2e34c204`，在 HLSL compile 失敗：FXC 回報 X3511（forced to unroll loop, but unrolling failed）。該 run 沒有完成 release build、WARP regressions 或 packaging。
- 之後 branch 將 face correction 改為每輪分開 dispatch 的 face pass + node projection 流程；目前 source snapshot `f02bbad60d638c3246140c10725a49803ac57482` 沒有可取得的對應 Actions run。不能把 #739 的舊失敗當成目前版本必然失敗，也不能把後續未驗證的程式當成已成功 build。
- 本次沒有 Windows UCRT64／FXC 執行環境，沒有本地執行 `scripts/build.sh`，也沒有在目前 source snapshot 上執行 WARP。
- 沒有目標 DirectX GPU 的新截圖；尚未以相同 camera yaw/pitch、pointer trajectory 重拍 `test11_3.png`。因此不能宣稱視覺問題已完全修復。
- 沒有 GPU timestamp、CPU profiler、frame-time 或 bandwidth benchmark，不能宣稱效能已提升或達到最大化。
- 尚未完成每個 1/90 s 的 HTML/Native position、velocity、contact field、normal、stretch 與 render vertex 數值差分。

## 本次文件同步

- `docs/SILK_REF.md`：補充每輪 face pass 與 node projection 的 dispatch 次序，補入 PA/elastane hosiery 與 knitted-fabric hysteresis 的研究、來源與研究限制。
- `docs/IMPLEMENT_DETAIL.md`：更新 HLSL／renderer／WARP function line references、face correction 執行順序、材料研究限制與 Action 驗證狀態；Source index 固定至 source commit `f02bbad60d638c3246140c10725a49803ac57482`。
- `docs/LAST_WORK_REPORT.md`：依要求完整覆寫本報告，不 append 前次報告。

## 下一步

1. 對目前 branch 最新 commit 執行 Windows UCRT64 `scripts/build.sh release`，確認 FXC compile、WARP regressions、incremental shader compilation 與 packaging。
2. 若 WARP 通過，在目標 GPU 以相同 camera／pointer sequence 重拍；比較中心幾何、patch 邊界與 release settling 時間。
3. 若尖點或環狀邊界仍存在，逐步比較 HTML／Native 每一 fixed step 的 node displacement、velocity、face sample correction、radial projection 與 render vertices；不要先回退 Chapter 12 功能。
