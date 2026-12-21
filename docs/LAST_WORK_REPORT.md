# 本輪工作報告（2026-12-21）

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev

## 1. 問題與結論

使用者指出目前固定步長 reference JSON 都是 ordinary；選擇 rise capture 時出現找不到 hosiery hit。

檢查 tests/html_test/silk_M.html 的 picker 與 authoritative silk.html 對應語意後，問題定位在 reference harness 的自動選點，不在 rise solver 本身：

- 原 findPick('rise') 和 ordinary 共用固定四個 cardinal yaw、10×11 NDC grid。
- rise 卻只接受 body-local contact y>2.72，而且其 hosiery surface 是窄的、跨兩個 UV charts 的 shared-stitch region。
- 固定 10×11 格點不是完整可見表面搜尋；即使有可見 rise triangle，也可能全部落在格點之間，產生 false negative。
- beginGrab() 只有在 hit 已取得後才會依 contact.y>2.72 呼叫 risePatch()；risePatch() 再以實際 hit 的 barycentric anchor 進入 leg.riseIds／riseStitches graph。沒有證據顯示這次錯誤由 patch builder 的拓樸或 solver 引起。

## 2. 修正內容

修改 [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html)，新增 rise-only projected mesh candidate search：

1. 掃描兩側 hosiery mesh 的 indexed triangles，排除退化面。
2. 以 barycentric interior samples 建立候選點，只保留 y>2.72 且最大權重 anchor 具有有效 riseIds 的候選。
3. 將候選從 cloth-local transform 到 world，再依八個 yaw views 投影至 NDC；每個 view 以 320×320 screen cells 去重，先檢查畫面中心附近的候選。
4. 每個候選仍交由原 hitCloth() 做 nearest-hit query；skin、briefs 或其他前景 blocker 仍會擋住，不會穿透拾取。
5. 只接受 body-local hit y>2.72、實際 barycentric anchor 有效，且以實際 face／contact 呼叫 risePatch() 後 nodes 非空的候選。
6. JSON meta.pick 增加 searchMethod、searchDiagnostics。找不到時會回報候選數、投影 cell、ray tests、可見 hosiery hits、高位 hits 及有效 rise patch 數。

ordinary 路徑保留原本 10×11 NDC grid，並保留原有 body-local hit 範圍 0.02≤y≤2.72。遞迴檢查發現拆分分支時可能接受 y>2.72 的 ordinary hit，已在 follow-up commit 補回高度 gate。沒有修改 silk.html、hitCloth()、beginGrab()、risePatch()、physics()、fixed-step trajectory 或 solver。

Initial rise-picker commit：cdc34a139bb3f48af5359bec0fca081761f34651  
Ordinary-height preservation follow-up：ae858dd79dd43f1da7bd26f6b144bc41e05eafe8  
Final test-page blob：82573dbb080fab54e87bcb9005c3ec00e7de4d3f

同時更新 [reference_repeatability.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/reference_repeatability.html)：ordinary 必須帶 coarse-ndc-grid 且 diagnostics=null；rise 必須帶 projected-rise-mesh-candidates，並要求所有搜尋／有效 patch 計數為正。缺少 searchMethod／searchDiagnostics 的舊格式 JSON 會被拒絕比較，需用更新後測試頁重新 capture。Comparator commit d0cefb4c8fb3ed1c044c0bbf2c40a2e6629cda9e；blob edd25ac3c45819f4167c27e93efc6cbc78eeff72。

## 3. 驗證

已執行的檢查：

- rise search function 通過 V8 Function syntax parsing。
- Synthetic geometry fixture 證明：投影位置落在原 10×11 NDC grid 取樣點之間時，新 projected-candidate search 仍可找到可見 rise hit。
- Synthetic blocker fixture 證明：nearest non-hosiery blocker 不會被穿透。
- Synthetic empty-patch fixture 證明：risePatch() 回傳空 nodes 時不會接受該 hit。

這些測試只驗證搜尋控制流程與拒絕條件，不等於 Chrome／WebGL 真實場景測試。**本輪尚未在目標 Chrome 執行 rise capture，也尚未產生 rise JSON**；因此不能聲稱已實機確認使用者遇到的問題完全排除。仍須用更新後的 silk_M.html 執行一次 rise capture，確認得到 150 frames 的 JSON／JSON.GZ。

## 4. 文件更新與遞迴影響檢查

- [IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md) §10.3：補充 ordinary／rise 不同選點策略、mesh projection、nearest-hit blocker、risePatch preflight、diagnostics，以及 comparator 對 searchMethod／searchDiagnostics 的驗證。最終 commit 36ece276262d0712f7ce2e78c682214f894a4572；blob f44468330c833ade8056d81c30014dde39d0b20d。
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)：更新最新問題、修正及驗證狀態。Initial status commit ba53a1c65a64c2c06be0a7a83cfa2c32305f4adb；ordinary guard follow-up commit 58c478ce9068f637dc9e4a7a218820bb0e13bb57；comparator metadata validation status commit 637c32e638fcef9656828e2d710a4f983bfed70e；final blob 6b821642b6376304edd9f6f5bedd3a55e753c677。
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)：新增第 62 節，記錄 source audit、實作、驗證及限制。
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md) 新增第 62 節並記錄 ordinary-height preservation、comparator metadata validation；final commit 7c92a5a34d743041ca120ea17b0bf5f05968fbfa，blob 954e1346fb8abce8f9783faa4b864ac3a0d46bf3。
- 本文件完整覆寫為本輪報告。

遞迴影響檢查：修改只發生在 test-only reference picker。ordinary picker、profiler、File System Access writer、原始 HTML solver／input、native C／HLSL／CSO／ABI、build scripts、native tests 和人工 logs 均未修改。沒有使用 native-d3d11-foundation source。

## 5. 目前狀態與未完成事項

- 既有 tests/compile.log 與 tests/debug.log 保持原樣；其中既有人工 Debug／Release build、3,272,315 assertions、serial／parallel 113 steps、Win32 integration 17/17、D3D11 Feature Level 11_1 及 176-frame runtime 記錄未受本輪修改影響。本輪沒有重新執行 Windows/UCRT64 build、native regression 或 D3D11 runtime。
- Stage 5 correctness freeze 仍未完成。需先確認 rise capture 能成功輸出，再讓 ordinary 與 rise 各自至少重複兩次，使用 reference_repeatability.html 檢查初始 pick 與逐步 state 的可重現性；之後才可建立 per-field tolerances、native decoder／comparator 並接入 regression。
- HLSL／D3D11 shader optimization 及 authoritative stocking／skirt solver 改寫仍不在本輪範圍。

## 6. 執行環境限制

本輪透過 GitHub connector 讀取及提交 branch 檔案，未能在本機 Windows／MSYS2 UCRT64 或目標 Chrome／WebGL 執行。因此 real-browser picking、實際 rise JSON 輸出、檔案寫入與 native build/runtime 均未驗證。已完成的 synthetic tests 不可替代這些實機檢查。
