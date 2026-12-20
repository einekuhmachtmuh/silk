# 本輪工作報告：body pull-swing fixed-step source integration（2026-12-20）

## 工作基線與既有狀態

- Repository：einekuhmachtmuh/silk；branch：native-d3d11-dev。
- 修改前 branch HEAD：e4245be79624d5b52ab403b9cf83daac71ce2731（docs: align hosiery shadow receiver status）。
- 本輪先讀取 docs/WORK_PROMPT.txt，再依指定流程核對 LAST_WORK_REPORT.md、WORK_STATUS.md、tests/debug.log、tests/compile.log，之後核對 IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md 與 silk.html 的 pose／physics／animate source。
- 目前 source 已包含 display-frame reflex／bilateral leg-pose transaction、CPU stocking／skirt solver、contact transaction、skirt dirty render flush、HOSIERY shader／alpha source pass、每腿 yarn-shadow caster、WIC skin maps／PCF receiver、sRGB RTV source path。Stage 3A／3B／4 仍未完成目標平台驗證。Body transform／world matrix、body-aware picking／renderer transform、yarn-shadow light transform／dirty key 與完整 skirt wool material 尚未完成。

## 既有人工 log 的有效範圍

- tests/compile.log 記錄 Debug／Release build、每次 math_test 3,239,448 assertions、jobs_test、solid.hlsl VS／PS compile、package 與 PE import audit；正式 app 無 D3DCompiler runtime import，checker 不進 package。
- tests/debug.log 記錄 Feature Level 11_1 啟動、349 frames、stocking／camera input 診斷及正常 shutdown；renderer 實際載入 solid_vs.cso／solid_ps.cso，仍是 solid opaque diagnostic pass。
- 因此兩份 log 僅證明其記錄的舊 source snapshot；不能證明其後新增的 body-pose、HOSIERY／skin／shadow／sRGB source，也不能代表正式材質 renderer 已完成。

## 本輪實作

- src/body_pose.h／.c 新增 SilkBodySwing 與 silk_body_swing_step，保存 body-local x／y offset、velocity 及 tension。
- 依 silk.html physics(dt) 保留原始 update order 與數值：held target.x×0.065、target.y×0.05；spring=62、damping=6；先更新 velocity，再以新 velocity 更新 offset；未 held 時 forcing 為零，tension 依 exp(-9dt) 衰減。原頁的 skirt-pinch forcing 不屬本專案 scope，未移植。
- src/app.h 由 SilkApp 持有 swing state；src/main.c 在每個 1/90 s fixed substep 的 contact clear 後、stocking solver 前執行一次。即使沒有 active patch 或 release-settling 已結束，仍推進 oscillator。
- tests/math_test.c 新增 90-step held response、360-step zero-forcing settling、tension decay、stale-target suppression 及 invalid-input failure-atomicity assertions，並註冊至既有 math_test。
- 更新 IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md、WORK_STATUS.md 及本報告，記錄 source mapping、呼叫順序、驗收狀態及尚未完成的 transform work。

## Recursive impact review

- Swing state 是 SilkApp 擁有的 CPU value type，沒有新增 heap allocation、COM object、D3D resource 或 cleanup path。
- Fixed-step order 現為 contact clear → body swing／tension → active stocking solve／contact deposit → skirt solver；stocking／skirt ownership、contact producer／consumer barrier、PBD order 與 D3D immediate-context ownership均未改動。
- Target 只在 held 時採用現有 drag 的 body-local target；release／no-patch 時不消費 stale target。
- 未修改 body quaternion、camera／picker 座標、renderer matrix、HLSL、skin／hosiery resource、yarn-shadow pass、white clear color 或 materials。因此本輪只完成數值 state，不能宣稱 body swing 已呈現在畫面。

## 驗證與限制

- 此環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3DCompiler 或 D3D11.1 runtime；本輪沒有執行 Debug／Release build、make test、math/jobs tests、shader checker、package／PE audit、D3D debug layer 或 hardware acceptance。
- 新增 C regression 目前只是 source，尚未執行；舊 logs 的 3,239,448 assertions 與 349-frame diagnostic runtime 不得算成本輪 PASS。
- 本輪沒有索取或產生實機測試圖片；本切片不需要圖片作為 source-level acceptance。

## 下一個必要工作

1. 在目標 MSYS2 UCRT64 執行 Debug／Release build 與 make test，先驗證本輪 C／regression source。
2. 完成 source-faithful body rotation／position／world matrix，並遞迴同步 body quaternion、picker local/world conversion、renderer object transforms。
3. 擴充 yarn-shadow light matrix／dirty key，使 body transform 變更時刷新相應 caster，再驗收 skin／hosiery／shadow 使用同一 pose epoch。
4. 完成預設 skirt wool material 及 Stage 3A／3B／4 的 D3D11.1 runtime／visual acceptance；未完成前不標記相關階段 complete。