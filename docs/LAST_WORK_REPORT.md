# 最後工作報告

日期：2026-12-16

## 本次基準

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 本次覆核起始 HEAD：`3755921d267075fc34ae80e0bfa42b7705303ff6`
- 覆核前文件修正 commits：`5cfaac4bfbc05367f79176bf5c8c8e718ba0bc17`、`7ea98addc625ac8c285d97d6634b99bb6ae879f5`
- 覆核基準原始頁面 blob：`silk.html`，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- 本次核對重點：`legPatch()`、`clearPatchFaces()`、`clearLegSurface()`、`physics()`、`cloth_cs.hlsl` 的 face-correction gather，以及 `renderer_draw.c` 的 compute dispatch／ping-pong 順序。

## 覆核結論

**沒有找到需要撤回或修改 HLSL 演算法的錯誤；找到並修正了先前文件的三項不一致／不精確描述。**

1. 原始 `clearPatchFaces()` 每個 quad 檢查的是**兩個 edge midpoints、一個 diagonal midpoint、兩個 triangle centroids**。先前報告與兩份文件把前三個 sample 誤稱為「三個 edge midpoints」；第三個 sample 實際是對角線 midpoint。已修正文件及本報告。
2. `IMPLEMENT_DETAIL.md` 的 §8.2 與 §12.7 仍殘留「patch_weight 只判斷 membership／已移除 taper」的舊說明，與現行 HLSL 及 §12 本身矛盾。
3. `SILK_REF.md` §9.12.2 仍聲稱 patch weight 不能衰減 contact correction，與現行 HLSL 及本專案既定的邊界穩定取捨矛盾。

## 原始 HTML 與 Native 程式核對

### HTML 行為

`legPatch()` 依 UV／距離建立 nodes、連續 pull weight 與 `contactFaces`。每個 contact quad 以 a、b、c、d 表示，`clearPatchFaces()` 依序測試：

- a–b midpoint
- a–c midpoint
- a–d diagonal midpoint
- triangle (a,b,d) centroid
- triangle (a,c,d) centroid

sample 穿入 peer collider 時，HTML 把投影的 x/z 位移依序加到該 sample 的來源頂點。最多三輪；每輪若有任何 sample 被修正，便再對整個 `patch.nodes` 執行 own-leg 與 peer-leg radial projection。這是 serial、in-place、依 face/sample 順序更新的流程。

### Native 行為

- `silk_accumulate_patch_face()` 使用相同的三個 midpoint 與兩個 triangle centroid，並以四個頂點的 patch membership 篩選完整 quad。
- `silk_accumulate_contact_sample()` 只讓該 sample 的來源頂點收集其 peer-collider projection。
- `silk_apply_leg_patch_face_correction()` 每個 particle gather 最多四個 incident quads 的 correction，取平均後乘上該 particle 的 `patch_weight`，再執行 own／peer radial projection並更新 position／velocity。
- `renderer_draw.c` 在兩個 integration half-step 後，執行最多三個 face-correction dispatch。每個 dispatch 由 source SRV 讀取、destination UAV 寫入，解除 SRV/UAV 綁定後交換 ping-pong index；沒有多個 thread 寫同一 particle。
- CPU 傳入的 `drag_radius` 由同一 row 左右兩鄰點的 rest-space chord 推估；HLSL 的 seam column 映射與 `legPatch()` 的週期 UV chart 相符。

Native 的 taper 是刻意保留的邊界穩定措施，不是 HTML 原始行為。HTML serial in-place 與 Native gather／average 的寫入順序及位移分配不同，因此不能宣稱逐步數值等價。專案以實際顯示效果為最高原則；目前有既有 test11 regression 支持保留 taper，沒有足夠證據把它移除。

## 本次修改

本次**沒有修改 C 或 HLSL 原始碼**：覆核後，現行 `patch_weight_value` taper、sample participant gather、ping-pong ownership 及三輪 correction dispatch 均與本次採用的 Native 數值模型一致；移除 taper 反而會違反既有 regression 的目的。

只修正文檔：

- `docs/IMPLEMENT_DETAIL.md`
  - §8.2 修正 sample 幾何描述。
  - §8.2 修正函式說明，明確記錄 correction 乘上 `patch_weight`。
  - §12 face-correction 差異說明修正為現行 taper 行為，並保留與 HTML 非逐步等價的限制。
- `docs/SILK_REF.md`
  - 原始 HTML 函式表修正為兩個 edge midpoints、一個 diagonal midpoint、兩個 triangle centroids。
  - §9.12.2 Native mapping note 修正為現行 per-particle gather／average 加 patch-weight taper。
- 本文件依要求完整覆寫，不 append 舊報告。

## 驗證

- GitHub Actions run `49671249794`（commit `3b083a928fc4989b3118d63c4a1e5b451fa75c7e`）完整成功：source formatting、Windows UCRT64 build/package、incremental shader compilation regression、portable artifact upload 均成功。
- Workflow log 明確執行 `bash scripts/build.sh release`。
- `cloth_cs.hlsl` 的 11 個 shader entry 均編譯成功。
- WARP regression 明確通過：
  - rise-patch adjacency filter；
  - held-cloth integration；
  - release recovery；
  - leg-patch face-contact：edge taper 保留，patch 外與 peer leg 不變。
- 後續 `3755921d267075fc34ae80e0bfa42b7705303ff6` 是 GitHub Actions 自動套用 Allman formatting 的 HLSL 換行整理，該 commit 標記 `[skip ci]`；其差異只有同一表達式的換行，沒有演算法或數值改動。其後兩個 commits 僅修正文檔。
- 上述 CI 成功證明該程式版本可通過 UCRT64 build 與 WARP regression；不等於在目標 GPU 上完成視覺驗收。

## 尚未證明的事項

- 沒有目標 GPU 的 test11_1／test11_2 拖曳畫面或錄影，不能宣稱受拉／未受拉邊界異常已完全解決。
- WARP 使用合成 collider／particle fixture，不能替代實機 GPU、實際 pose、透明渲染及互動時序的視覺檢查。
- Native gather／average 與 HTML serial in-place 仍非逐步數值等價；本次沒有建立完整 CPU reference 對照或每 substep 的誤差界。
- 沒有進行 GPU timestamp、CPU profiling 或 benchmark，不能宣稱此修正提高效能。

## 下一步

1. 在目標 GPU 重現 test11 拖曳路徑，記錄修正前後同一視角、同一 pointer trajectory 的畫面。
2. 若仍有折角，先比較 HTML serial sample mutation 與 Native gather／average 的 per-vertex correction 分配及多輪更新結果；不要在缺乏測試證據時移除 taper。
3. 任何後續 solver 修改都應增加可重現的 WARP fixture，並保留實機視覺驗收作為獨立檢查。
