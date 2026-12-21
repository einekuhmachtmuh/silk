# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：native-d3d11-dev
本輪工作：移除一般 Debug 啟動對 D3D11 SDKLayers／Debug Layer 的硬性依賴；保留自有 diagnostics 與完整持續性 regression suite
renderer cleanup／Debug device 修正：src/renderer.c cefd16f3fbd2f9657079444b82a1eae9fcdb22e0
renderer interface 修正：src/renderer.h e373cde6a9c5d7c6e4c623a573218f14098e7234
shutdown 修正：src/main.c 8048fd1e9242c85865da10e076195ac627cf8558
測試政策註記：scripts/build.sh 01ff1d96ca85effe4f1b08f710173d7f5e6b1ff8；tests/math_test.c ca68cafe8ae56664d75e72a5343f492e8e93b934
規格同步：WORK_PROMPT.txt ca6844e8d63f1213293d4d4f0e27cd4ceab0fa86；IMPLEMENT_PLAN.md 4d4818a9a9a152496a263ebb63f29f35ff40cf1d；IMPLEMENT_DETAIL.md d95b99d3e559ff637d8d82e3686feecdc706fb4c
目前人工 build log blob：f15b111e37e9a63dc20f34a68e11b4c883758e9b
目前人工 runtime log blob：2fc3f4adb6b2ff8e8d1a28d5325e957ac4ee3d80
文件職責：本文件是唯一 current-state 摘要；日期化技術決策與遞迴影響檢查見 WORK_LOG.md；本輪完整結論見 LAST_WORK_REPORT.md。

## 目前狀態

- 使用者先前回報 Release 畫面正常；本輪提供的 tests/debug.log 則記錄 Win32 input integration 17/17 PASS 後，app 在 D3D11 device creation 階段以 HRESULT 0x887A002D（DXGI_ERROR_SDK_COMPONENT_MISSING）失敗，frames=0。這不是 Win32 test runner 造成的錯誤：該測試在獨立 executable 中先完成並正常退出。
- 根因已由 source 與 log 共同確認：先前 SILK_DEBUG 分支額外設定 D3D11_CREATE_DEVICE_DEBUG，且要求 SDKLayers Debug Layer runtime；Microsoft 文件明確指出此 flag 需要 D3D11*SDKLayers.dll，缺少時 device creation 失敗。已移除此 flag、InfoQueue acquisition/audit 及 SDKLayers-specific failure branch。一般 Debug 仍用 Direct3D core runtime、Feature Level 11_1 與原有 D3D11_CREATE_DEVICE_BGRA_SUPPORT。
- 已移除 renderer.h 對 d3d11sdklayers.h 的條件 include 及 ID3D11InfoQueue field；silk_renderer_destroy 改回 void cleanup API，main 不再以不存在的 optional audit 改變 exit code。Renderer-owned COM resource cleanup、ClearState、context/device release 次序未改。
- Debug 自有 diagnostics 仍保留：HRESULT／Win32／device-removed errors、stderr／tests/debug.log、QPC CPU scopes，以及既有非同步 D3D11 timestamp/disjoint profiler。這些不等價取代 Debug Layer 的 API/resource consistency validation；只是 SDKLayers 不再是一般 Debug 啟動條件。
- 目前人工 tests/compile.log 記錄先前 Windows UCRT64 Debug／Release 建置。Debug regression 結果：math/profile/geometry/skirt 3,272,315 assertions PASS；113 fixed-step serial/parallel stocking-to-skirt trajectory matched；jobs regression PASS；deterministic wool test PASS（512×512 RGBA8，26,165 raised-fibre pixels，green channel [72,229]）；Win32 input integration 17/17 PASS。Debug／Release 各編譯 19 個 SM5.0 shader entrypoints，package／PE audit PASS；application 無 D3DCompiler runtime dependency，無 MSYS2／MinGW runtime DLL imports。
- tests/compile.log 與 tests/debug.log 都早於本輪 source fix，故不涵蓋移除 D3D11_CREATE_DEVICE_DEBUG 後的新 Debug binary。舊 log 只能證明它們實際列出的舊 source／命令範圍；不可據此宣稱本輪修正已通過。
- 本輪沒有把任何仍對應 active project contract 的 regression 從 Debug suite 停用。scripts/build.sh debug 仍自動執行完整 make test；Release 仍只建置 app／CSO／package／PE audit，不執行獨立 math/jobs/wool/Win32 regression executables。tests/math_test.c 所列 camera、pointer、picking、body pose、geometry、collision、skirt、serial/parallel 等測試均保護目前仍存在的行為，單次 PASS 不是日後不再執行的充分理由。
- Stage 5 correctness baseline freeze 仍未完成：完整且獨立的 HTML fixed-step reference dataset／per-step tolerances 尚不存在。局部 pull-swing recurrence／display-clock fixture 與 native serial/parallel equality 不可替代完整 HTML oracle。
- 尚未完成的 acceptance：目標機重跑本輪修正後的 Debug／Release build、Debug app startup/runtime smoke、真實 Alt+Tab/deactivation 與 mouse hardware smoke、body／briefs／saddle dynamic picker synchronization 與 BVH/refit、GPU edge-shadow texture consumer、逐材質 pixel/reference、透明排序及 intact yarn shadow 視覺比較、120D 實物校準、clean-machine deployment、Release end-to-end performance baseline。

## 測試與建置政策

1. scripts/build.sh debug 仍執行 make DEBUG=1 OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O2 test package verify。Win32 test 與 math/jobs/wool regression 均保留；沒有發現可安全永久退役或被新覆蓋取代的 active test。
2. scripts/build.sh release 不建置／執行 regression executables；仍必須通過 runtime CSO compilation、package 與 PE import audit。
3. D3DCOMPILER_47.dll 是 build-time shader_checker.exe 的依賴；它不同於先前讓 Debug app 起動失敗的 D3D11*SDKLayers.dll。正式 app 不得匯入 D3DCompiler。
4. 如需真正的 D3D11 Debug Layer validation，應在獨立驗證機明確安裝 matching SDKLayers／Graphics Tools 後另行啟用；不可使一般 Debug build/runtime 依賴該 optional component。Feature Level 11_1 是專案既定硬性目標，不因移除 Debug Layer 而降級。

## Recursive impact 與驗證界線

- 已檢查 renderer.c、renderer.h、main.c 的所有 silk_renderer_destroy declaration／call sites：renderer initialization failure cleanup 與 WinMain shutdown 均只需 cleanup，不再消費 audit result；void API 已同步更新所有 call sites。
- 已移除所有 runtime source 對 D3D11_CREATE_DEVICE_DEBUG、ID3D11InfoQueue 及 d3d11sdklayers.h 的依賴；保留 D3D11_CREATE_DEVICE_BGRA_SUPPORT、Feature Level 11_1 request／verify、ID3D11Device1／Context1 acquisition、format/threading capability checks、GPU profiler query ownership。
- scripts/build.sh 未停用 test target；新增註解說明 PASS 後持續保留 regression。tests/math_test.c 增加同一政策註記，沒有刪除或 comment-out active test registration。
- 未修改 silk.html、SILK_REF.md、camera／picker／stocking／skirt solver、Win32 production gesture mapping、HLSL／CSO、textures、white diagnostic background，以及人工 tests/compile.log／tests/debug.log。未複製 native-d3d11-foundation 原始碼。
- 本執行環境沒有可用的 MSYS2 UCRT64／MinGW-w64 Windows compiler、Windows SDK headers 或 D3D11 runtime；因此本輪沒有執行目標 Windows Debug／Release build、math_test.exe、Win32 input test executable 或 D3D11 runtime smoke。所有本輪 source changes 均標記為 source-integrated／target verification pending，不得標示 PASS。
- 既有人工 logs 保持未修改且可信於其記載範圍；它們明確記錄舊版本 Debug Layer runtime 缺失與 17/17 Win32 replay，不能作為本輪修正後的 build/runtime PASS。
