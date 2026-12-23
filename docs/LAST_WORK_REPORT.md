# 本輪工作報告（2026-12-23）

## 結論

已依使用者回饋，回退前一輪未解決兩側局部矩形露膚／細縫、且使褲襪外觀惡化的 stretch-dependent hosiery alpha 修正。回退已提交至 `native-d3d11-stable-0.0`；只撤銷該輪 18 個 commits 的 9 個檔案變更，保留更早的 skirt 工作與其他分支歷史。

## 實際回退

- `shaders/hosiery.hlsl` 恢復為本次工作開始前的 blob `8c513db800dc80a35d8c2bc22ebd09f62e2f9d23`，包括原本的 `thinSheet` stretch-retention alpha conversion 與 stretched-knit alpha contribution。
- 設計／參考文件 `D3D_11_1_OPT_GUIDE`、`HOSIERY_DENIER_AND_RENDERING.md`、`IMPLEMENT_DETAIL.md`、`IMPLEMENT_PLAN.md)、`SILK_REF.md` 恢復至基準 commit `09871f51eb54af3201119d18cb168ff9eaa103b7`。
- 撤銷前一輪寫入的 hosiery 診斷及修正報告；三份工作紀錄文件僅保留本次回退摘要。
- Rollback commit：`1d256484d595676de9c0adb52db9fdd0380b8114`。

## 影響檢查

- 前一輪完整變更範圍是連續 18 個 commits，僅改動上述 shader 與 8 份文件；本次未 reset branch。
- 未修改 `src/skirt.c`、`tests/math_test.c`、geometry、pose、solver、renderer、camera、pointer、ABI、CSO／build scripts。
- `tests/compile.log` 與 `tests/debug.log` 保留原 blob，沒有被回寫或用來聲稱回退通過測試。
- 前一輪之前的 skirt render-flush recovery commits 保持不變。

## 驗證限制

- GitHub read-back 已確認 shader 與五份設計／參考文件恢復至基準 blob；兩份人工 logs 的 SHA 不變。
- 本輪沒有執行 Windows/UCRT build、SM5 compilation、regression、D3D11 runtime 或 GPU screenshot。
- 因此只能確認 source/document rollback 已完成；尚不能保證褲襪畫面已完全回到原狀。應以回退後版本在同一場景、相機、光照及操作條件下比較確認。
