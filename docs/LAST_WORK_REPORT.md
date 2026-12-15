# 最後工作報告

日期：2026-12-16

## 本次基準與選定項目

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 本次修正前 HEAD：`9762c1716db9383aa208e5386ef2b4f074160a47`
- 功能與文件修正 commit：`845429d9af39b191965c824744f048ba55282777`
- HLSL 註解清理 commit：`d23037331805ae0acb7679fd8f55222285a25c2a`
- 本報告 commit：本次 commit 的 parent 為上述註解清理 commit。
- 參考原始頁面：`silk.html`；本次重新檢查 `clearPatchFaces()`（約 L43071–43130）及 `physics()`（約 L43132 起）。
- 第 12 章選定項目：`14.7 face-interior correction`。使用者描述的異常位於受拉／未受拉區域交界，屬於幾何輪廓問題；相較材質 strain 或 reflex pose，face correction 與 patch 邊緣接觸幾何的關聯較直接。

## 原始流程與 Native 差異

`silk.html` 的 `clearPatchFaces(patch, peer, positions)`：
1. 迭代 `patch.contactFaces`，每個 quad 檢查三個 edge midpoint 與兩個 triangle centroid。
2. sample 穿入 peer collider 時，把同一個 x/z 投影位移加到該 sample 的來源頂點。
3. 最多執行三輪；每輪有接觸修正後，再對 `patch.nodes` 執行 own-leg 與 peer-leg radial projection。
4. 原始 HTML 以 `patch.nodes` 成員資格限制更新，沒有對 face correction 乘上連續權重。

Native `cloth_cs.hlsl` 採 GPU per-particle gather：每個 particle 收集其 incident quads 的 sample correction，平均後只寫回自己的 destination particle；透過 ping-pong buffers 保持讀寫分離及唯一輸出 ownership。這與 HTML 的 serial in-place mutation 並非逐步數值等價。

Native 另將平均 contact correction 乘上該 particle 的 `patch_weight`，使 patch 邊緣的修正隨拉力 influence 平滑衰減。這是原始 HTML 沒有的視覺穩定措施，不能宣稱是原始算法的直接等價實作；但它與此專案既有的 test11 邊界異常回歸測試相符，目的在避免受拉與未受拉區域間的幾何突變。

## 本次實際修改

- `shaders/cloth_cs.hlsl`：恢復 face-contact correction 乘上 `patch_weight_value` 的平滑 taper，並補上明確註解。未改動三輪 face-correction pass、GPU gather、ping-pong、particle ownership、shader ABI 或資源綁定；另移除與新邏輯矛盾的舊註解。
- `tools/shadercheck.c`：保留低權重 patch edge 測試場景，明確要求 edge pull weight 小於 core 的 10%，並驗證 edge correction 小於 core correction 的 25%；同時確認 patch 外粒子與另一腿粒子不變。這個測試保護 taper，而非把「接觸投影不得衰減」誤當成測試契約。
- `docs/IMPLEMENT_DETAIL.md`：修正第 12 章的理由、Native 與 HTML 的差異、WARP regression 說明；明確標示 taper 是 Native 視覺穩定取捨，不是 HTML 原始行為。
- `docs/SILK_REF.md`：修正 `clearPatchFaces()` 與 Native mapping note，避免把原始 HTML 的 patch membership 與 Native 的連續 taper 混為一談。
- 本文件依要求完整覆寫，沒有追加上一份報告內容。

## 工作過程中的錯誤判斷與處置

中間 commit `0ff41f6b154716a7f54fc15ce4f8eee434f4a894` 曾移除 contact correction 的 patch-weight taper，並將測試改為要求低權重邊緣仍保有大幅 correction。歷史與原有 WARP regression 顯示，taper 原本就是針對受拉／未受拉邊界問題而設的保護措施；只根據 HTML 的演算法差異就移除它，忽略了專案優先考慮實際顯示效果的要求，這項判斷不成立。

該錯誤方向已在 `845429d9af39b191965c824744f048ba55282777` 撤回。workflow #695/#696 是錯誤新契約與舊 regression 衝突；#697 在錯誤新契約下成功，不能作為恢復 taper 後的驗收證據。

## 驗證與限制

- Windows UCRT64 workflow #698（commit `845429d9af39b191965c824744f048ba55282777`）、#699（commit `a4d45d90a0a54dccf4ded2b968c9be603d6cf6a2`）及 #700（commit `d23037331805ae0acb7679fd8f55222285a25c2a`）在本報告更新時仍未完成；#698 已進入 source format verification，#699/#700 尚在初始化／前置步驟。故目前不宣稱最終版本 build/test 通過。
- #697 曾成功完成 format、`scripts/build.sh release`、incremental shader compilation regression 及 portable artifact upload，但它驗證的是移除 taper 的中間版本，不代表本次最終行為。
- 本工作環境沒有可用的 MinGW UCRT64 toolchain，未能在本機執行 `scripts/build.sh`。
- 沒有實際目標 GPU 上的互動錄影或本次修正後畫面，因此不能宣稱 test11_1.png／test11_2.png 的形變已完全解決。WARP regression 只驗證合成 collider／particle 場景中的 shader 行為，不能替代實機視覺驗收。
- 原始 HTML 的 serial in-place correction 與 Native gather／average 仍有順序及數值差異；本次只恢復並測試 taper，沒有證明兩者逐步數值等價。

## 尚待處理

1. 等待最終 branch HEAD 的 Windows UCRT64 CI；若失敗，依實際 log 修正。
2. 在目標 GPU 上重現 test11 拖曳姿勢，對照修正前後 patch 邊界的輪廓與粒子位移；若仍有折角，下一步應分析 gather 平均與 serial vertex mutation 的分配差異，而不是直接移除 taper。
3. 在沒有上述實機證據前，不擴大修改 reflex pose、strain、材質或其他 solver 分支。
