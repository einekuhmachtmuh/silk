# 本次工作報告：Debug 診斷與 CPU／GPU 效能量測

## 基準與目標

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 本次工作起始 HEAD：`ba5337de39fff0e67f136de963a6f2a4629bb7ea`
- 實作與驗證基準：`ce94f85aec785fc7529e92d6effcfc08a9225baf`
- 目標：加入 compile-time Debug build、stderr 診斷、CPU/GPU 細粒度計時，且不改變 Release 行為或原有場景／渲染語意。

工作前讀取了本分支的舊版工作報告、`silk.html`、`docs/IMPLEMENT_DETAIL.md`、命名及 LaTeX 規範，並對照 native scene build、skirt simulation、cloth compute/correction、renderer draw passes 與主迴圈流程。此次變更只增加除錯與效能量測，不新增或替換畫面功能。

## 實作內容

1. **Build mode**
   - 新增 `bash scripts/build.sh debug`，執行 `make clean package DEBUG=1`。
   - Makefile 只對正式應用程式 object 啟用 `SILK_DEBUG=1`；測試程式和 shader tool 不會意外依賴 profiler 符號。
   - 保留原有 C11、`-O3`、`-Wall -Wextra -Werror`、靜態連結、`-mwindows`、shader precompile 與 package 流程，另加入 `-g3`。Release 不啟用 instrumentation。

2. **stderr 與診斷**
   - 新增 `src/debug.h`、`src/debug.c`，Debug 啟動時嘗試附加 parent console；沒有 parent console 時建立 console，並將 CRT `stderr` 對應到 console standard error。
   - `SILK_DEBUG_LOG_A/W` 會同時輸出到 `stderr` 與 debugger。renderer、geometry、resources、Win32 window/input、scene、main 等原有診斷路徑已統一使用 wrapper；重要 startup／renderer failure 的 MessageBox 路徑也補上 Debug stderr 訊息。
   - Release log macro 仍映射到原本的 `OutputDebugStringA/W`。

3. **CPU timing**
   - 使用 QPC（`QueryPerformanceCounter`／`QueryPerformanceFrequency`），按穩定 label 聚合 sample count、average、minimum、maximum、total milliseconds。
   - 覆蓋 startup scene／renderer 初始化、message pump、body／stocking worker jobs、scene geometry／collider／stitch／attribute 建置、skirt 每個 fixed step 與 mesh flush、cloth integration／face correction／fixed-step command submission、renderer draw helper、skirt dynamic upload、frame command submission，以及 `Present` CPU call。
   - Worker job 在實際執行的 thread 上計時；跨執行緒統計由 SRW lock 保護。

4. **GPU timing**
   - 使用 D3D11 timestamp 與 timestamp-disjoint queries，依 query 回報的 frequency 換算毫秒。
   - 量測 cloth integration half-step、face wavefront、patch projection、stocking back/front face、body／brief、skirt opaque／pile／hem／waistband、render-target clear、dynamic mesh upload，以及 `Present` 前的 frame GPU timestamp interval。
   - 以四個 frame slots 的 query ring 延後讀取；每個 frame 最多 64 個 scopes。只用 `GetData(..., D3D11_ASYNC_GETDATA_DONOTFLUSH)` 非阻塞輪詢，不呼叫 `Flush`，不在每個 dispatch 後等待 GPU query。
   - 每 120 個繪製迴圈輸出一批 CPU/GPU 統計，正常結束時輸出剩餘樣本。query 尚未完成會略過 slot reuse，disjoint／query errors 會丟棄並計數。

5. **文件與 CI**
   - 在 `docs/IMPLEMENT_DETAIL.md` 新增 compile-time Debug、stderr、CPU/GPU scopes、非阻塞 GPU query、統計判讀及未來新增測試碼的規範。
   - 更新該文件內 `WinMain` 與 `silk_scene_build` 的 source locations。
   - Windows UCRT64 workflow 新增 Debug package build step；CI formatter 也將變更的 source 套用 Allman style。

## 驗證結果

GitHub Actions：[Windows UCRT64 Make build #807](https://github.com/einekuhmachtmuh/silk/actions/runs/49759739222)

- Source formatting／Allman style：通過。
- Release build、shader compilation、incremental shader verification、artifact upload：通過。
- Debug build：所有正式程式 source 均以 `-DSILK_DEBUG=1` 和 `-g3` 編譯，`silk_native.exe` 成功連結。
- HLSL：13 個 entrypoints 成功編譯。
- WARP：7 項 rise-patch、cloth integration、release、Rayleigh、radial collider、parallel wavefront regressions 通過。
- C／resource tests：shared stocking topology、512×512 wool texture、WIC resource loading、native scene geometry、camera pitch tests 通過。
- Import verification：未偵測到 MinGW/MSYS2 runtime DLL imports。

## 未完成的實機驗證與判讀限制

CI 完成的是 UCRT64 編譯、連結、shader／WARP regression、C tests 與 import verification；CI 沒有啟動互動式 GUI，也沒有在目標實體 GPU 上執行 profiler。因此尚未驗證實際 CMD stderr 顯示、視窗 resize/minimize/restore、GPU timestamp 數值與目標硬體 frame time/FPS。

`frame.gpu.queue_elapsed_before_present` 是兩個 GPU timestamp 之間的 elapsed interval，並非 GPU busy percentage 或 shader-only time；`Present` 另列 CPU 呼叫時間。CPU outer/inner scopes 可能重疊，不能將不同 label 的 total 直接相加。取得實際效能結論仍須在目標電腦以相同場景、相機、解析度、材質、driver 與 GPU 狀態測量；本次不宣稱 FPS 或 GPU throughput 已改善。
