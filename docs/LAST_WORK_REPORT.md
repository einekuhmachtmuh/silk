# 最後工作報告

日期：2026-12-16

## 工作基準與目前版本

- Repository：einekuhmachtmuh/silk
- Branch：native-d3d11-foundation
- 本次檢查的 source commit：674d83378b2ae5fbe195b382c37108713f337af9
- 參照頁面：silk.html，blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec
- 問題截圖：tests/result/test11_3.png，blob 88e50adfa355ff54f6f285cf30126f8fae44da54

## 問題判讀與材料研究

截圖呈現拉扯中心的局部尖突／折角，以及周圍可辨識的近環狀回復邊界。這不應直接歸因於「絲襪彈性太強」或只調 stiffness；至少要分別檢查接觸投影的幾何連續性，以及 release 時不同空間頻率的振盪耗散。

已核對的同儕審查研究：

1. Tea Jovanović、Željko Penava、Zlatko Vrljičak（2022），“Impact of the Elastane Percentage on the Elastic Properties of Knitted Fabrics under Cyclic Loading,” Materials, 15(19), 6512，[DOI](https://doi.org/10.3390/ma15196512)。試驗涵蓋 PA、wrapped elastane、bare elastane 的 plated weft-knitted fabrics。elastane 比例會改變 elastic region，但該組試驗未發現比例對 hysteresis index 的顯著影響；不可簡化成 elastane 越多、遲滯必然越大。期刊審查政策：[Materials peer-review policy](https://www.mdpi.com/journal/Materials/instructions)。
2. Masaru Matsuo、Tomoko Yamada（2009），“Hysteresis of Tensile load — Strain Route of Knitted Fabrics under Extension and Recovery Processes Estimated by Strain History,” Textile Research Journal, 79(3), 275–284，[DOI](https://doi.org/10.1177/0040517507090504)。研究針織物 extension/recovery 的 load–strain hysteresis，並處理時間依賴。
3. Miloš Lozo、Ivo Lovričević、Željka Pavlović、Zlatko Vrljičak（2021），“Designing compression of preventive compression stockings,” Journal of Engineered Fibers and Fabrics，[DOI](https://doi.org/10.1177/15589250211060406)。研究 PA microfilament/elastane 管狀針織樣本，涉及 pantyhose 與 preventive compression stockings；loop sinking depth、紗線及針織結構影響伸長與壓力。期刊審查政策：[JEF peer-review instructions](https://journals.sagepub.com/author-instructions/JEF)。

材料證據支持針織物有方向性、elastic region、循環 hysteresis，並可能留下 unrecovered deformation；但沒有證明「卸載後完全沒有可辨識的空間回彈邊界」是普遍定律，也沒有量出本專案 120D 黑色褲襪的本構參數。因此以下 Rayleigh damping 是數值 solver 的 mode-shaping，不是材料實測校準。

## 已確認的程式差異與修改

### 1. Face-interior correction ordering

HTML clearPatchFaces() 依 face row/column 順序處理五個 samples：AB、AC、AD、ABD、ACD。每個 sample 立即修改來源頂點，後續 sample 讀取更新後位置；最多三輪，每輪接觸後再投影 patch nodes。

舊 Native per-particle gather 從同一 source snapshot 累加 sample correction。當同一 quad 多個 samples 重疊穿透時，後續 sample 看不到先前 vertex movement，可能重複套用過時 correction；Native 另曾加入 HTML 沒有的 sample-level taper。這是可由程式流程證明的語意差異，不是只憑截圖猜測。

目前 source 的處理方式：
- Face pass 由單一有效 GPU invocation 依 HTML face/sample 順序讀寫目前 particle UAV。
- renderer 每輪先 dispatch face pass，再 dispatch parallel node projection；最多三輪，state buffer 記錄是否有接觸並讓 shader 後續 pass early-out。
- 最後另 dispatch velocity clamp。
- 普通 spring integration 仍採 GPU source/destination ping-pong；只把有共享頂點 write-after-write 順序依賴的 face correction 序列化，沒有回退 Chapter 12 其他功能。
- WARP fixture 已加入 CPU serial reference，比較多個重疊 samples 後每個 particle 的 position/velocity；但目前尚未實際執行成功，不能把它當成通過的測試。

### 2. Release response

普通 patch release 改用 spatial Rayleigh damping approximation。令四鄰接 graph Laplacian 為 L，其 eigenvalues 位於 0 ≤ λ ≤ 8：

γ(λ) = α + βλ

α = 2√k，β = (2√(k+8c) − 2√k)/8

預設 release k=245、c=110 時，α≈31.30、β≈4.47。HLSL 使用 alpha 作 exponential damping，並加入鄰點 velocity-coupling term。此線性 fit 令低頻與最高頻端點 mode 對應 critical-damping coefficient，中間頻率只是近似；不是每個 mode 都精確 critical damping。held damping 與 rise stitch damping 不變。

## 驗證狀態

**尚未通過完整建置。**

- 最新可取得的 Windows UCRT64 workflow [#767](https://github.com/einekuhmachtmuh/silk/actions/runs/49698063078)，source commit 674d833。clang-format 與 C compilation（包含 shadercheck.exe）通過；在 FXC 編譯 cloth_cs_main 時失敗，diagnostic 為 internal error: compilation aborted unexpectedly。因此 release build、WARP regression、incremental shader compilation、package/upload 都未完成。
- 前一 workflow [#766](https://github.com/einekuhmachtmuh/silk/actions/runs/49698040396) 在相近 face-loop 版本回報 FXC X3531；較早的 [#765](https://github.com/einekuhmachtmuh/silk/actions/runs/49697544230) 在 O2 編譯回報 X3511。這些結果顯示目前 FXC loop compilation 是阻塞項目，不可宣稱已修復。
- 本環境沒有 Windows UCRT64／FXC，無法直接執行 scripts/build.sh release 或 WARP。沒有目標 DirectX GPU 的新截圖，也沒有同 camera yaw/pitch、pointer trajectory 的 visual regression。
- 沒有 GPU timestamp、CPU profiler、frame-time 或 bandwidth benchmark，不能宣稱效能提升或最大化。
- 尚未完成每個 1/90 s 的 HTML/Native position、velocity、contact field、normal、stretch、render vertex 數值差分。

## 文件同步

- docs/IMPLEMENT_DETAIL.md：已更新 face correction 的 per-pass dispatch、state buffer、Rayleigh damping、WARP regression 範圍及 source index，固定到本次 source commit。
- docs/SILK_REF.md：已同步 face pass／node projection 的順序及針織材料研究的適用範圍，source reference 固定到本次 source commit。
- docs/LAST_WORK_REPORT.md：本檔依要求完整覆寫，沒有 append 舊報告。

## 尚待完成

1. 先解決 FXC 對 silk_process_patch_faces() 動態 loop 的編譯內部錯誤；不要用降低全域最佳化等級掩蓋問題。
2. 重新執行 Windows UCRT64 scripts/build.sh release，確認所有 HLSL、WARP、incremental compile、package 與 DLL import scan。
3. WARP 通過後，在目標 GPU 用同一相機與 pointer 軌跡重拍 test11_3.png，再判斷中心幾何與回復邊界是否改善。
4. 若仍異常，逐 fixed step 對照 HTML／Native 的 face sample position、node projection、velocity 與 render vertices；不要先回退 Chapter 12。