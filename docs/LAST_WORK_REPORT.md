# LAST_WORK_REPORT

工作日期：2026-12-16（Asia/Taipei）
Repository／branch：einekuhmachtmuh/silk／native-d3d12-rtx4060-dev

## 1. 本次完成事項

本次對現有 D3D12 bootstrap 的 CPU/GPU synchronization 錯誤處理做了一個範圍明確的修正：統一 per-frame fence wait 與 queue-idle wait，並在 event wait 後再次驗證 fence completion 與 device state。

已完成：
- silk_renderer_wait_for_fence() 在等待前及 event 喚醒後均重新讀取 ID3D12Fence::GetCompletedValue。
- 若回傳 UINT64_MAX，透過 ID3D12Device::GetDeviceRemovedReason 取得 removal reason，並保留 DXGI_ERROR_DEVICE_REMOVED fallback。
- 若 event 喚醒但 completed value 仍低於要求值，明確回報 E_FAIL，不再把 event wake-up 本身當作 GPU work 已完成。
- Win32 wait 失敗時讀取 GetLastError；錯誤碼意外為零時使用 E_FAIL，避免形成看似成功的 HRESULT。
- silk_renderer_wait_idle() 保留 queue signal，後續委派給同一 fence wait helper，移除重複的 SetEventOnCompletion／WaitForSingleObject 實作。
- 更新 IMPLEMENT_DETAIL.md 的 frame lifecycle、fence diagnostics 與 Microsoft API references。
- 依要求 append TEMP_WORK_STATUS.txt，並完整重寫本文件。

沒有修改 simulation、geometry、shader、draw order、command submission order、fence monotonic sequence、backbuffer／allocator 配對、Present interval 或 frame-in-flight 數量。

## 2. 工作前檢查與原始頁面閱讀

工作開始前讀取舊版 docs/LAST_WORK_REPORT.md，並核對：
- docs/IMPLEMENT_PLAN.md
- docs/IMPLEMENT_DETAIL.md
- docs/SILK_REF.md
- docs/TEMP_WORK_STATUS.txt
- docs/NAMING_CONVENTIONS.md
- docs/GITHUB_MARKDOWN_LATEX_RULES.txt
- scripts/build.sh、Makefile、.github/workflows/windows-ucrt.yml
- 目標分支 src/main.c、src/renderer.h、src/renderer.c

依 SILK_REF.md 的函式與行號索引，重新讀取 canonical silk.html application-owned code，範圍為第 38,342–43,937 行（5,596 行；同一 canonical blob SHA：3d303ec2fd11c47990f9ad715b72a2d09ec246ec）。本次按區間取得完整自有程式碼共 949,509 characters，辨識 189 個函式／主要初始化宣告與資料流位置。Three.js r174 bundle 不視為 silk 自有演算法，本次不審計第三方 bundle 內部實作。

再次確認與本次 renderer synchronization 修改相關的語意邊界：
- 原始動畫使用 1/90 s fixed step；每個 substep 的 dressHull.clear → physics → drape.step 次序不能被打亂。
- 所有 substeps 結束後才執行一次 drape.flush()。
- HTML 的右鍵是 orbit，但本專案要求右鍵沿 camera screen-right／screen-up pan；yaw／pitch 也應更自由。這些 native input override 不因本次 fence 修改而改變。
- 專案固定墨黑 120D、預設彈性與短裙；不做背景音樂、手模型、tear／hole／repair 與設定列表。

## 3. D3D11 reference 與本分支差異

複核 SILK_REF.md、IMPLEMENT_PLAN.md 與 IMPLEMENT_DETAIL.md §20.5 中已由具體 source blob 定位的 D3D11 reference findings。重要差異仍包括：
- D3D11 silk_stitch_begin_patch 對 rise 上界 node 設零權重後仍繼續 BFS traversal；HTML 在上界停止 traversal。
- D3D11 main.c 先更新 skirt，renderer draw 內才 dispatch stocking compute；HTML 要求每個 fixed substep 先完成 stocking physics／per-node contact deposit，再由 skirt solver 消費。
- D3D11 hosiery picker 使用 particle.rest，不是變形後的 live positions，並以最大 barycentric 權重角點代替完整 surface anchor。
- D3D11 shader 的 max(stretch_u, stretch_v) 並不等於 HTML regular patch 的 tangent-frame area ratio、axial ratio 與 load-weighted descriptor。
- D3D11 .cso 是 DXBC，不可作為 D3D12 DXIL。
- CPU worker pool 的 startup geometry parallelism 不能推論 runtime solver 一定會加速。

本次只修正 D3D12 bootstrap 的 fence/error path，沒有複製 D3D11 source，也沒有更改上述 HTML dependency graph。

另檢查了一項可能的 resize 問題：WM_SIZE 只設定 pending flag；主迴圈執行 silk_renderer_resize()，若失敗會顯示錯誤並退出 render loop。因此沒有對這條已正確處理的路徑做不必要修改。

## 4. Source 修改

修改檔案：src/renderer.c

### 4.1 Device-removal reporting

新增 silk_renderer_report_device_removed()：
- Device pointer 存在時呼叫 ID3D12Device::GetDeviceRemovedReason。
- 若 API 回報 S_OK，但 fence 已回報 UINT64_MAX，使用 DXGI_ERROR_DEVICE_REMOVED 作為保底錯誤。
- 透過既有 silk_renderer_set_error() 輸出 stage、adapter 與 HRESULT。

### 4.2 Checked fence wait

silk_renderer_wait_for_fence() 現在：
1. fence_value == 0 時直接返回，避免不必要的 wait。
2. 先讀取 completed value；UINT64_MAX 視為 device removal。
3. 若已達 requested value，直接返回。
4. 否則呼叫 SetEventOnCompletion 並等待 auto-reset event。
5. event 喚醒後再次讀取 completed value。
6. 若再次得到 UINT64_MAX，取得 device removal reason。
7. 若 completed value 仍小於 requested value，回報 E_FAIL，並把 requested／completed value 寫入錯誤 stage。
8. 若 WaitForSingleObject 失敗，保留 Win32 error；若錯誤碼為零則使用 E_FAIL。

silk_renderer_wait_idle() 現在只負責在 Direct queue signal 新 fence value，然後共用上述 helper。這讓 backbuffer allocator reuse、resize idle wait 與 shutdown idle wait 使用同一 completion 判定。

這項修正有助於避免 device removal 時錯誤地把 event wake-up 當作正常 fence completion；但尚未以實際 device-removal injection 測試，因此目前只能確認 source logic 與 compile，不宣稱 runtime fault path 已通過。

## 5. Commit 與文件變更

Source commits：
- fence wait hardening：bb7959485e0b783d2ad5a58c34670fd572a4f59d
- 明確整理 device-removal fallback：744862cb08bf9134e2361e774c1ce970da47d0e7

文件更新：
- docs/IMPLEMENT_DETAIL.md：更新 §20.2 frame／idle wait lifecycle，新增 §20.6 fence completion diagnostics，補上 Microsoft API references。
- docs/IMPLEMENT_PLAN.md：記錄 fence wait hardening 與最新 UCRT64 CI 結果；Phase 0 manual runtime gate 仍標示未完成。
- docs/TEMP_WORK_STATUS.txt：已追加 source commits、修改原因、CI run、artifact 與未驗證範圍。
- docs/LAST_WORK_REPORT.md：本文件已整份取代上一份工作報告。

## 6. UCRT64 CI 驗證

最新 source commit 744862cb08bf9134e2361e774c1ce970da47d0e7 對應 GitHub Actions：

https://github.com/einekuhmachtmuh/silk/actions/runs/49732704029

Run ID：49732704029；job ID：153202384795；所有 steps 均成功：
1. MSYS2 UCRT64 setup
2. bash -n scripts/build.sh
3. bash scripts/build.sh release
4. bash scripts/build.sh verify
5. portable package layout checks
6. artifact upload
7. checkout cleanup

Build log 確認：
- src/main.c、src/renderer.c 均以 C11、O3、Wall、Wextra、Werror 編譯。
- 成功連結 D3D12／DXGI／Win32 libraries。
- objdump imported DLL check 通過，log 明確顯示 No MinGW/MSYS2 runtime DLL imports detected.
- dist/silk_native.exe、dist/shader/、dist/textures/ 均存在。

Artifact：
- Name：silk-native-d3d12-ucrt64
- ID：16969535113
- Size：31,656 bytes
- SHA-256：d56f048806001e409728434046ec228d318d09c2e7a76381d79d42fee8761906

這是 compile／link／static import／package layout 的驗證。artifact 內 shader/ 與 textures/ 仍為空目錄；CI 不會啟動 GUI，也不會執行 fence wait 或 RTX 4060 GPU workload。

## 7. 尚未完成與限制

以下項目仍未驗證：
- MSYS2 terminal 外實際啟動 portable executable。
- RTX 4060 實際 adapter selection、driver、Feature Level 12_2 與 Shader Model 6.5。
- D3D12 device initialization、resize／Present 的實機表現。
- 真實 GPU device removal／hung/reset fault injection 與 DRED breadcrumbs。
- shader／DXIL、scene geometry、120D hosiery material、GPU stocking simulation、skirt Verlet／ordered PBD、Picking、camera pan／yaw／pitch。
- PIX capture、GPU timestamps、visual/numerical regression 與 p50／p95／p99 performance benchmark。

目前分支仍是 clear-only D3D12 bootstrap。不能宣稱 3D 場景已完成、GPU runtime 正常或效能已提升。

## 8. 官方 API 與 repository 來源

1. ID3D12Fence::GetCompletedValue method — Microsoft Learn，頁面未列個人作者。
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12fence-getcompletedvalue
2. ID3D12Fence::SetEventOnCompletion method — Microsoft Learn，頁面未列個人作者。
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12fence-seteventoncompletion
3. ID3D12Device::GetDeviceRemovedReason method — Microsoft Learn，頁面未列個人作者。
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device-getdeviceremovedreason
4. Target branch：
   https://github.com/einekuhmachtmuh/silk/tree/native-d3d12-rtx4060-dev
5. Canonical HTML：
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/silk.html
6. D3D11 reference branch：
   https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
7. Latest successful UCRT64 CI：
   https://github.com/einekuhmachtmuh/silk/actions/runs/49732704029

本報告區分 source-level correction、Windows CI compile/package evidence 與尚未執行的 GPU runtime validation；沒有把 compile success 當成 device-removal fault test 或 RTX 4060 驗收。
