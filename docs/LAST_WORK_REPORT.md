# LAST WORK REPORT

日期：2026-12-19
分支：native-d3d11-dev
本輪起始 HEAD：3697022cf35e705c8b9082982df71e8de3b45e52

## 1. 任務及證據

依 WORK_PROMPT 指示，先讀工作提示及狀態文件，再按 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF 與本分支 silk.html quick index 核對 source。沒有大段複製 native-d3d11-foundation 程式碼。

使用者本輪修改前的實機回報：Debug／Release 的 stocking drag 均正確影響 skirt solver，但 lift/rebound 有明顯掉幀，且 camera control 直到 rebound 結束才恢復。WndProc audit 指出直接原因：release settling 中 retained patch 尚未釋放，但其 kind 被誤當作仍佔用 pointer。

HEAD 3697022cf35e705c8b9082982df71e8de3b45e52 是 log-only commit，其 diff 僅更新 tests/compile.log 與 tests/debug.log；兩份 logs 是本輪 source 修改前的 build/runtime baseline。

## 2. Source changes

- src/win32_app.c：held drag 才擁有 pointer capture；button-up 後 patch 繼續供 CPU solver settling，但不再阻擋 orbit／pan／wheel。Settling 中左鍵略過 picker，不覆寫 retained patch。調整左鍵 release precedence 與 cursor priority。
- src/skirt.c：render vertex collision 使用 adjacent current row maxima + 同一 effective padding 作 conservative squared-radius reject；明確 miss 跳過 exact angular／bilinear sample；candidate 沿用原 sampler 與 radial projection。
- tests/math_test.c：新增 fractional-height／non-grid-angle row-bound regression，覆蓋 base hull、contact deposit、contact clear。
- docs/IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md、WORK_STATUS.md、LAST_WORK_REPORT.md 更新。

## 3. 遞迴影響檢查

- Input：settling patch 不因 camera gesture 結束而提早釋放；禁止 settling 中 second stocking pick；held drag 才阻擋 camera。Button-up、capture changed、cancel、focus loss 仍走 shared cleanup。
- Camera：rotate/pan/wheel 數學、basis、zoom anchor、capture 實作不改，只改 input gate 與 release precedence。
- Skirt：bound 是相鄰兩 row current maxima + 原 effective padding；bilinear sample 不會超過 bound。Candidate 仍 exact sample。Contact deposit/clear ownership unchanged。
- Physics：stocking force、ordinary/rise solver order、face sample AB/AC/AD/ABD/ACD order、三輪 correction、contact clear→stocking deposit→skirt step、PBD traversal 未改。
- Rendering：flush order、mesh ownership、renderer dynamic VBs、index buffers、HLSL/CSO/material/alpha/transparency 未改。
- Logs/build：沒有改人工 logs、Makefile 或 build scripts。

## 4. 最新修改前 profiling baseline

tests/debug.log：simulation.fixed_step_batch n=930 avg=44.3564 ms max=90.7307 ms；skirt.render_flush n=924 avg=24.4366 ms max=50.2585 ms；stocking.derived_data n=506 avg=12.8031 ms max=23.8264 ms；skirt.fixed_step n=4558 avg=6.9016 ms max=12.6994 ms；stocking.fixed_step n=2588 avg=3.7740 ms max=11.7893 ms；app.message_pump n=931 avg=1.1283 ms max=64.5099 ms；renderer.diagnostic_pass n=930 avg=0.2893 ms max=15.1545 ms（CPU scope，包括 submission/Present，不是 GPU time）。

simulation.fixed_step_batch 包含 solver nested scopes，不可與其相加。Flush／derived-data 是 post-substep CPU scope。這是 baseline，不是新舊比較，也不是 Release profile。

## 5. 驗證限制

修改前 tests/compile.log 記錄 UCRT64 Debug／Release build 成功、math_test 各 3,132,464 assertions、shader checker/package/PE import audit。它早於本輪 source 修改。

目前無法在使用者的 MSYS2 UCRT64／Windows D3D11.1 環境執行 build、math_test 或實機互動。因此本輪 source compile、regression、settling camera behavior、render-flush timing 與 frame-time improvement 均未驗證。未寫入預期結果至 tests/compile.log 或 tests/debug.log。

## 6. 更新檔案

src/win32_app.c、src/skirt.c、tests/math_test.c、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/WORK_STATUS.md、docs/LAST_WORK_REPORT.md。

## 7. 下一步

1. 目標 UCRT64 跑 Debug／Release build 及 math_test。
2. 實機驗證 held drag camera lock；settling 期間左鍵 orbit、右鍵 pan、wheel zoom；禁止第二次 patch pick；測 capture/focus cleanup。
3. 同一 lift/release trajectory 比較 flush、derived-data、fixed-step batch、message-pump scopes。
4. 如 derived-data 仍昂貴，先審核兩 chart normals 與 joined rise graph 依賴，再設計 incremental update。
5. 依 plan 繼續 dynamic skirt picker，再實作 pull-swing/reflex/body pose；shader/material/transparency 維持既定 gate。
