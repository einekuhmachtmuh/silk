# Native D3D11 專案工作狀態

更新日期：2026-12-19
工作分支：native-d3d11-dev
本輪起始 HEAD：3697022cf35e705c8b9082982df71e8de3b45e52

## 目前已落地

- Win32 window/message loop、D3D11.1 Feature Level 11_1 renderer、quaternion camera、orbit／pan／wheel zoom。
- CPU stocking ordinary／rise patch、drag solver、release settling、stocking contact → skirt fixed-step transaction。
- 3,078-node／20,736-link CPU skirt solver；simulation-owned outer／hem dynamic meshes、dirty-only flush、panel separation、normals／bounds、hem-facing、192-bin CPU edge profile；renderer slot 8／9 dynamic VBs、slot 10 waistband immutable。
- CPU optimization candidates：stocking height-only collider broadphase、skirt hull row-maxima、PBD edge-factor precompute、Debug CPU scopes。
- 本輪 source 變更：Win32 held／settling input ownership 分離；skirt render-vertex collision 新增 row-maximum broadphase。

## 使用者實機回報（本輪修改前）

- Debug／Release 的絲襪拖拉均正確影響 skirt solver，視覺功能正常。
- 拉起與回彈期間兩組態皆明顯掉幀。
- 回彈結束前左／右鍵 camera control 無效。Source audit 找到 WndProc 將 retained patch existence 當成 pointer ownership。
- 新 source 尚未實機驗證。

## 本輪 source 變更

- src/win32_app.c：新增 held／settling predicates。Held drag 保持 pointer capture 與 camera exclusion；settling patch 保留給 solver，但允許 orbit／pan／wheel；左鍵 settling 時跳過 picker，避免覆寫 retained patch；更新 LButton-up precedence 與 cursor priority。
- src/skirt.c：render vertex collision 使用 adjacent current row maxima + 相同 effective padding 作 conservative squared-radius reject；確定 misses 跳過 exact angular sample，candidate 沿用原 exact sampler／projection。
- tests/math_test.c：新增 fractional-height／non-grid-angle row-bound regression，涵蓋 base hull、contact deposit、contact clear。
- docs/IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md、WORK_STATUS.md、LAST_WORK_REPORT.md 更新。
- 未從 native-d3d11-foundation 大段複製 source；未修改 solver force／ordering、contact transaction、mesh ownership、renderer resources、HLSL／CSO／materials、Makefile、build script 或人工 logs。

## 最新既有驗證（本輪 source 修改前）

- tests/compile.log：UCRT64 Debug／Release build 成功；math_test 各 3,132,464 assertions；shader checker、package、PE import audit 有完成紀錄。這不是本輪新增 source 的 build。
- Skirt geometry diagnostic：35,719／35,719 hits、0 misses、minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。
- tests/debug.log：D3D11 FL 11_1、930 frames、正常 shutdown。CPU scopes：
  - simulation.fixed_step_batch n=930 avg=44.3564 ms max=90.7307 ms
  - skirt.render_flush n=924 avg=24.4366 ms max=50.2585 ms
  - stocking.derived_data n=506 avg=12.8031 ms max=23.8264 ms
  - skirt.fixed_step n=4558 avg=6.9016 ms max=12.6994 ms
  - stocking.fixed_step n=2588 avg=3.7740 ms max=11.7893 ms
  - app.message_pump n=931 avg=1.1283 ms max=64.5099 ms
  - renderer.diagnostic_pass n=930 avg=0.2893 ms max=15.1545 ms；CPU submission／Present scope，不是 GPU timestamp。
- simulation.fixed_step_batch 包含 solver nested scopes，不能與 nested averages 相加。以上只是修改前 baseline，沒有本輪改善數據。

## 本輪新增 source 驗證限制

**尚未驗證。**目前無法使用目標 MSYS2 UCRT64／Windows D3D11.1 執行 build、math_test 或實機互動。新 broadphase regression、settling camera controls、render-flush timing 改善、rebound frame-time 改善與新版 Debug／Release 視覺都不能標示 PASS。未修改人工 tests/compile.log／tests/debug.log。

## 下一步

1. 目標 UCRT64 執行 Debug／Release build 與 math_test，檢查新增 broadphase、既有 flush/contact/solver regressions。
2. Windows 實機驗證 held drag camera lock；release settling 時 LButton orbit、RButton pan、wheel zoom 可用；禁止第二次 stocking patch pick；capture/focus loss cleanup 正常。
3. 相同 lift/release trajectory 比較 skirt.render_flush、stocking.derived_data、simulation.fixed_step_batch、app.message_pump；CPU scopes 不可當 GPU time 或直接換算 FPS。
4. 若 flush 改善有限，再審核 derived-data 的 two-chart normal／joined-rise dependencies。
5. 其後續做 dynamic skirt picker，再實作 pull-swing/reflex/pose/body transform；GPU edge shadow、正式材質與 transparency 維持既定階段。

## 不可變更的限制

- 保留白色 diagnostic clear color，除非使用者明確要求移除。
- 不引入 hands/gloves、tears/holes/damage UI 或音樂；保持 intact hosiery coverage。
- HLSL／D3D11 shader optimization 前完整閱讀 docs/D3D_11_1_OPT_GUIDE。
- 不以舊 log 或未執行測試宣稱 PASS；未量化不得宣稱效能改善。

## 恢復點

下次先讀 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、本文件、tests/compile.log、tests/debug.log，再讀 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF 並依 dev branch silk.html quick index 恢復。優先驗證本輪 UCRT64 regression 與 release-settling camera interaction。
