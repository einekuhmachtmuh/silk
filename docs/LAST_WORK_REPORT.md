# Native D3D11 — 本輪工作報告

日期：2026-12-20
分支：native-d3d11-dev
起始 branch HEAD：d7e5742619e0f9a05dc61b494c9677d79c8bbd77
本輪 test source commit：bb8bd8ca7a7133ea86c94af9826689357fc2acba
本輪 source slice：HTML non-tear reflex／pose recurrence reference regression（Stage 5）

## 工作狀態

最新已核對的 target logs 已包含上一輪 pointer-owner state machine：Debug regression **3,259,560 assertions PASS**、113-step serial／parallel stocking-to-skirt trajectory matched、jobs regression 與 deterministic wool test PASS；Debug／Release 各編譯 19 個 SM5.0 entrypoints，package／PE audit 通過。Release 按 build policy 不執行獨立 regression executables。Debug runtime log 記錄 D3D11 Feature Level 11_1、515 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。使用者回報最新 Debug／Release 畫面功能正常；這是視覺 smoke 回報，不是 pixel diff。

本輪新 fixture 尚晚於上述 log snapshot，不能將 3,259,560 assertions 說成本輪新 regression 的 PASS。

## 本輪實作

### Independent HTML reflex reference

tests/math_test.c 新增 SilkTestBodyReflexReference 與 silk_test_body_pose_reflex_reference。Test oracle 從 silk.html::tickReflex(dt) 獨立轉寫 non-tear branch，與 production src/body_pose.c 分開實作，避免測試只重用同一段函式而無法發現 recurrence drift。

每個 display-step 呼叫 silk_body_pose_advance_reflex 後，以 silk_body_pose_get_reflex_balance 比對 oracle balance；在 phase boundaries 使用正式 silk_body_pose_apply，檢查 left／right collider pose amounts 對應 active side 與 contralateral following。

輸入 schedule 覆蓋：
- tension 恰為 0.065 時不載入、onset 跨越 0.055 s。
- 上升／下降 load rate、excitation decay、不同 display dt（最高 0.055 s）。
- held 狀態下 active-side 切換、release 時 stale nonzero tension、另一側 re-grab。
- critically-damped recovery、following／balance decay 及最終 zero settling。

依專案 no-tear scope，oracle 不包含 HTML tear-pulse target branch；非破損 load-induced pose 完整保留。

## 影響檢查

- 僅新增 test oracle／fixture 並註冊於 scene geometry regression；沒有修改 production C、Win32 pointer owner、camera、picker、stocking／skirt solver、resource／renderer、HLSL／CSO、Makefile 或 build policy。
- 幾個 phase boundary 會透過正式 pose transaction 將 scene 套用至 expected pose，最後在 release 完全歸零後還原。測試另驗證每一步 balance；不新增 test-only production API。
- 已核對 HTML setLegPose／tickReflex 與 animate(ms) 的 display-frame 呼叫位置；已更新 IMPLEMENT_DETAIL.md §6.7、SILK_REF.md §14.36、IMPLEMENT_PLAN.md §38、WORK_STATUS.md §40。
- 未修改 silk.html、人工 tests/compile.log／tests/debug.log；未從 native-d3d11-foundation 複製 source。

## 驗證界線

現有 target logs 驗證的是先前 source snapshot，不包含本輪新 reflex-reference fixture。目前執行環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3D11 runtime 或 D3DCompile；因此沒有在此執行本輪 Debug regression、Release link、shader compile、package／PE audit 或 GPU runtime。不能宣稱新測試 PASS。

下一步需在目標 UCRT64 執行 scripts/build.sh debug，檢查新增 fixture 與整套 regression，再跑 scripts/build.sh release 確認所有 19 個 CSO 及 package／PE audit。之後繼續完整 HTML golden-state、Win32 message/capture trajectory、pose／strain／normal 每步比較及 debug-layer／pixel acceptance。
