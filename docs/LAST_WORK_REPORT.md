# Latest Work Report — 2026-12-21

## 本輪結論

已定位並修正 Debug 無法建立 D3D11 device 的直接原因：先前程式在 SILK_DEBUG 下強制加入 D3D11_CREATE_DEVICE_DEBUG，要求外部 SDKLayers Debug Layer；現已改用預設 Direct3D core runtime。Win32 integration test 不是失敗來源，舊人工 log 顯示它在獨立 executable 中 17/17 checks PASS。**本輪修正尚未在目標 Windows/UCRT64 build 或實機執行，不能宣稱 Debug 啟動已 PASS。**

## 根因與修正

- 舊 tests/debug.log：Win32 input integration session 先完成 17/17 checks 並正常結束；後續 app 初始化 scene 後，D3D11CreateDevice(Feature Level 11_1) 回報 HRESULT 0x887A002D（DXGI_ERROR_SDK_COMPONENT_MISSING），frames=0。緊接著的 log 明確指出 D3D11 Debug Layer runtime unavailable。
- 舊 src/renderer.c 在 SILK_DEBUG 條件下額外設定 D3D11_CREATE_DEVICE_DEBUG，並 QueryInterface 取得 ID3D11InfoQueue；src/renderer.h 同時引入 d3d11sdklayers.h。這些是可選 Debug Layer 診斷功能，並非應用程式的 D3D11 core runtime 需求。
- 已移除 Debug device flag、SDKLayers-specific failure branch、InfoQueue acquisition／audit／COM release，以及 renderer.h 的 SDKLayers header／member。Debug device flags 恢復為 D3D11_CREATE_DEVICE_BGRA_SUPPORT；Feature Level 11_1 request／verification 維持不變。
- silk_renderer_destroy 改回 void cleanup API；所有 declaration／call sites（main shutdown 與 renderer partial-init failure）已更新。Resource ClearState、各 renderer-owned COM release、context/device release 的次序維持原樣；main 不再把 optional InfoQueue audit 失敗轉成 exit code 6。
- 保留 SILK_DEBUG 自有 HRESULT／Win32／device-removed diagnostics、stderr／tests/debug.log、QPC CPU timing 與既有非同步 D3D11 timestamp/disjoint profiler。此方案不提供 Debug Layer 的完整 API-parameter/resource-binding validation；如需該項診斷，必須於獨立環境明確安裝 matching SDKLayers／Graphics Tools，不得成為一般 Debug 啟動前提。
- Microsoft 官方文件核實：D3D11_CREATE_DEVICE_DEBUG 會啟用 Debug Layer，且要求安裝 D3D11*SDKLayers.dll；缺少時 device creation 失敗。Direct3D Core Layer 預設存在，額外 Debug Layer 是 optional layer。來源見 IMPLEMENT_DETAIL.md §10.2。

## Source／script／test 變更

- src/renderer.c：移除 SDKLayers flag／錯誤分支／InfoQueue helper 與 teardown；silk_renderer_destroy 改為 void。
- src/renderer.h：移除 d3d11sdklayers.h、ID3D11InfoQueue owner；destroy declaration 改為 void。
- src/main.c：renderer shutdown 只負責 cleanup，不再依賴 InfoQueue audit。
- scripts/build.sh：保留 Debug 的 make ... test package verify；註明 regression PASS 後仍是持續保護 active contracts 的測試，不應自動退役。
- tests/math_test.c：加上相同維護註記，未刪除、停用或 comment-out 任何仍對應 active behavior 的 registration。
- docs/WORK_PROMPT.txt、IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、WORK_STATUS.md 與本報告已同步；WORK_LOG.md 追加本輪技術決策與 recursive impact review。
- 未使用 native-d3d11-foundation 程式碼；這次修改以本 branch source、既有紀錄及 Microsoft API contract 為依據。

## 測試判斷與政策

- 目前 compile.log 記錄先前 Debug regression：math/profile/geometry/skirt 3,272,315 assertions PASS；113 fixed-step serial/parallel trajectory matched；jobs PASS；wool deterministic 512×512 RGBA8 test PASS；Win32 input integration 17/17 PASS。Debug／Release 各 19 個 SM5.0 entrypoints、package／PE import audit 亦 PASS。這些 log 是修改前證據，不涵蓋本輪 source。
- 沒有找到可安全永久停用的 active test。math_test 中 camera／wheel-anchor／pan／pointer lifecycle／picker／drag／body pose／geometry／collision／skirt／serial-parallel fixtures 均仍對應目前功能；jobs_test、wool_test 及 Win32 input replay 亦保護仍使用的 subsystem。單次 PASS 不是不再回歸測試的理由。
- WORK_PROMPT 要求 scripts/build.sh debug 自動跑完整 make test，因此未 comment-out test target 或 math_test registration。Release 仍依既有政策不建置／執行獨立 regression executables，只做 app／shader／package／PE audit。
- 不應混淆 D3DCOMPILER_47.dll 與 SDKLayers：前者是 build-time shader_checker.exe 的依賴；compile.log 證明舊建置主機可執行 shader checker。後者是本次 Debug app device creation 被強制要求的 optional Debug Layer runtime。

## Recursive impact review

- 已掃描 renderer.c／renderer.h／main.c 的 silk_renderer_destroy 所有 declaration／call sites。兩處 caller（partial-init failure 與 main shutdown）均只需要清理，不再需要 audit return value；signature 改為 void 後無遺漏呼叫點。
- Debug-only gpu_profiler 與 timestamp/disjoint query function 未移除，因它們只使用 D3D11 core query interfaces，且 WORK_PROMPT／IMPLEMENT_DETAIL 明確要求保留。
- D3D11 device flags、Feature Level 11_1 requirement、device/context interface acquisition、format support、threading-capability diagnostics、renderer draw passes、camera／picker／drag、solver、scene geometry、HLSL／CSO、textures、package inputs 均未改變。
- UINT_MAX 等 renderer size-overflow validation 仍需要 limits.h；刪除 InfoQueue 後該 include 仍有效，未作不必要清理。
- scripts/build.sh Debug suite 的完整 test invocation 保持；Release policy 未改。math_test assertions／fixtures 保持，只新增維護政策 comment。
- D3D11 Debug Layer 相關舊紀錄保留於歷史工作 log；本輪修正不修改人工 tests/compile.log／tests/debug.log。

## 驗證界線與待辦

- 已核對的舊 compile.log blob：f15b111e37e9a63dc20f34a68e11b4c883758e9b；舊 debug.log blob：2fc3f4adb6b2ff8e8d1a28d5325e957ac4ee3d80。上述測試數字只歸屬這些 logs 所記錄的舊 build。
- 本環境沒有 MSYS2 UCRT64／MinGW-w64 Windows compiler、Windows SDK headers 或 D3D11 runtime。因此沒有執行本輪 Debug／Release build、math_test.exe、jobs／wool／Win32 test executables 或修正後 Debug app runtime。不可將 source-integrated 說成 PASS。
- 下一個必要驗收是使用者在目標 UCRT64 機器重跑 scripts/build.sh debug，確認 debug.log 已無 SDK_COMPONENT_MISSING、device 建立到 Feature Level 11_1，並正常進入 renderer／Present 後關閉；接著重跑 scripts/build.sh release 確認 Release 不回歸。若有新 compile.log／debug.log push，才能更新 target acceptance。
- Stage 5 完整 HTML fixed-step golden dataset／per-step tolerances 仍欠缺獨立 HTML reference execution；不能用本輪的 no-pinch recurrence 或 native serial／parallel equality 假冒完整 HTML oracle。body／briefs／saddle dynamic picker synchronization、BVH/refit、GPU edge-shadow texture consumer、逐材質 pixel/reference、真實 Alt+Tab／硬體滑鼠 smoke、120D calibration、clean-machine deployment 及 Release end-to-end performance acceptance 仍未完成。
