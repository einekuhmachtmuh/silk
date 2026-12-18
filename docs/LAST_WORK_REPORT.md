# Latest Work Report — 2026-12-18

目標 branch：native-d3d11-dev  
Repository：einekuhmachtmuh/silk  
本次工作以 docs/WORK_PROMPT.txt、docs/WORK_STATUS.md、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md 及本 branch 的 silk.html 為準。

## 1. 本次重新核對

- 完整讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log、tests/compile.log；再核對 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、NAMING_CONVENTIONS 與相機相關原始碼。
- 以 SILK_REF 的索引回查 silk.html 的 camera、zoomAnchor、placeZoom、wheel handler、capturePointer 及 updateLens 實際區段（silk.html 約 41734–41924 行）。來源相機是 OrthographicCamera；放大縮小由 zoomFactor 及 orthographic span 控制，不是改變 eye-focus radius。
- 重新讀取 HOSIERY_DENIER_AND_RENDERING.md。該檔存在、章節與 References [22]–[27] 完整，結尾連貫，未發現斷線造成的截斷或未完成段落；本次沒有重寫該研究檔。
- 發現原有文件有落後及重複：IMPLEMENT_PLAN 的 camera heading 重複；WORK_STATUS、LAST_WORK_REPORT、SILK_REF 尚保留 2,644,057 assertions／1,299 frames／debug6-release6 的舊狀態，沒有反映最新人工測試及 debug7/release7 圖片。已同步修正。

## 2. 原有 camera implementation 與實際基線

原有 camera 程式並非只新增孤立數學函式：SilkApp 持有 camera state，main 每 frame 把相同 state 傳給 renderer；renderer 依 quaternion basis／focus／orthographic projection 建立 MVP；WndProc 已處理左鍵暫時 orbit、右鍵 pan、mouse capture、capture loss、cancel、focus loss、application deactivation、context menu suppression 及 Escape。其 gesture cleanup 與 renderer call site 已覆核。

目前限制仍是 nearest-hit picker 尚未實作：診斷模式左鍵按在模型或背景都會 orbit，未能拖拉絲襪，也未能把其他前景表面判為 BLOCKED。這不是完整正式 pointer flow。

最新人工測試檔在 wheel-zoom 修改前已更新：
- tests/compile.log：2,644,120 assertions PASS；camera rotation／pan source 及當時 regression 已列入測試；UCRT64 Debug／Release、D3DCompile VS／PS CSO、package 與 PE import audit 通過。正式 app 無 D3DCompiler import，未匯入 MSYS2／MinGW runtime DLL，build-time checker 不進 dist/。
- tests/debug.log：D3D11 Feature Level 11_1；4,990 frames；renderer 與 CPU scene 正常 shutdown。renderer.static_geometry mean 16.2912 ms 是含 draw submission／Present 的局部 CPU scope，不代表 GPU time、完整 frame time 或 FPS。
- 最新實機檔案為 tests/test_scene_debug7.png、tests/test_scene_release7.png。使用者回報這兩張畫面尚未實作 hosiery transparency；下半身與 briefs 均沒有穿出，且包覆於 hosiery 內。opaque diagnostic renderer 無法確認 briefs 與下半身彼此的交界，也不能驗收透明層混合、depth ordering 或 transmission。
- 本工作執行環境的 GitHub connector 可以確認 PNG 檔案及 blob metadata，但無法解碼 PNG 供獨立像素檢查；因此上述視覺結論依使用者觀察，不宣稱本次已獨立分析圖像。

上述 compile/debug logs 有效地證明其所記錄版本的 camera rotation／pan 與既有 build baseline；它們早於本次 wheel-zoom source/test 修改，不能延伸成新修改的測試通過證據。

## 3. 本次新增：游標錨定的 orthographic wheel zoom

原始 HTML 的 zoom 行為：
- overviewHeight 作為基準視高，camHeight = overviewHeight / zoomFactor。
- zoomFactor 限制 1–8。
- 滾輪使用 exponential factor，並在游標位置取 zoomAnchor；原始 zoomAnchor 優先 raycast inspectable objects，無 hit 時才使用穿過 cameraFocus 的 view plane。
- placeZoom 透過 camera screen-right／screen-up 調整 focus，讓 anchor 留在同一螢幕位置。

本專案相機是 orthographic，因此改變 distance 不會產生透視放大效果。保留 eye-focus distance=7，改以 projection span 表達 zoom，才能符合 silk.html 的相機模型。

本次修改：
- src/camera.h：加入 zoom bounds、overview_height、zoom_factor 及 silk_camera_zoom_at API。
- src/camera.c：加入游標錨定 zoom；倍率範圍 1–8，輪軸輸入限制於 ±500，按 Win32 wheel zDelta 的方向使用 exponential curve；以 double intermediate 計算舊、新 view-plane anchor 及 focus，通過 finite/range checks 後一次提交。zoom 不改 orientation 或 distance。pan 的 H/P 與 orthographic MVP 改用 overview_height / zoom_factor。
- src/win32_app.c：加入 WM_MOUSEWHEEL；screen cursor 轉 client coordinates，只在 client area 且沒有 camera gesture 時執行 zoom。WndProc 只更新 camera state，不在訊息處理中建立 GPU resource 或呼叫 draw。
- tests/math_test.c：新增 zoom regression source，涵蓋 Win32 wheel 方向、游標 anchor 保持、倍率上下限、distance／orientation 不變及非法輸入的 state preservation。
- 沒有變更 shader、renderer resource ownership、D3D state、scene geometry ownership 或 build graph；Makefile 原已把 camera.c 加入 app／test targets，故無需修改。

重要差異／限制：原始 HTML 的 zoomAnchor 會先 raycast 畫面中可檢視物件；目前 native nearest-hit picker 不存在，所以本次先以穿過 camera focus 的 view plane 作 anchor。不能宣稱已完全符合 scene-hit anchored zoom；picker 完成後應再接上 scene-hit anchor。

## 4. 文件同步

- WORK_PROMPT.txt：新增簡短的 orthographic wheel zoom、1–8 倍率、游標 view-plane anchor 與不改 eye-focus radius 要求。
- IMPLEMENT_PLAN.md：移除重複的 camera heading；更新診斷相機控制、WM_MOUSEWHEEL、zoom span、anchor fallback 及後續 picker 限制。
- IMPLEMENT_DETAIL.md：更新 SilkCamera 欄位、pan scale、MVP 驗證，新增 silk_camera_zoom_at／WM_MOUSEWHEEL 的方向、倍率、anchor 計算、交易式更新及與 HTML scene-hit anchor 的差異。
- SILK_REF.md：更新 HTML camera／zoom 對照、native wheel zoom 現況、debug7/release7、最新人工 log 數值及 camera status。
- WORK_STATUS.md：更新新舊功能、測試邊界、圖像觀察來源、材料研究狀態與後續工作順序。
- LAST_WORK_REPORT.md：本檔為本次完整結果，不沿用舊版結論。
- HOSIERY_DENIER_AND_RENDERING.md：已確認完整，本次未修改。

## 5. 修改紀錄與遞迴影響覆核

本次新增／修改的程式 commit：
- 0aed790d52553341face539e7ab0461c3938fe08 — camera.h zoom state/API。
- 04bc8135a3e5bb1b5c6541abc4557637986331d2 — camera.c zoom implementation。
- 6f8ed999e2d4098e7065bd473466f1b62e57c6a9 — Win32 WM_MOUSEWHEEL handler。
- ad630b8af404faae58c956fec0da2281128d5602 — 新增 wheel zoom anchor／bounds／invalid-input regression。
- c9d6e564ddb6e4a71b429b2f46dd319eb3c71b82 — 修正正向 Win32 wheel delta 的 zoom-in 方向。
- 9cf647d093549cb46aef7c2490cb9e9159b51beb — 對齊 Win32 wheel direction 與 regression。

文件修改 commits：
- WORK_PROMPT.txt：8ff0b80a4a2056d92476035ef14f8320d9cb1f2a。
- IMPLEMENT_PLAN.md：25863ab38c0f2f408ca8704517f4c1a0cde107c4，後續清除重複 zoom 說明：3297451cfdf6c3c664ffb5c12d2045456e1f179b。
- IMPLEMENT_DETAIL.md：9ade24a31cc08749330fd9d72273e163be25585d、2253fd8bfe07117c4df7ea4ba9f28d3977a48be5、95ebb3e03f968ed9ee806ab17e23f2cd2f51609a。
- SILK_REF.md：16558da03eb4c528cc26a4d8524251764b1f17a4、1c67734e7cba906afc61bef12e86b22d47cfdab1。
- WORK_STATUS.md：37c085e26951355350b9f1f75c0404d0ab6f9e2f。
- 本報告覆寫為本次結果。

遞迴影響覆核：
- SilkCamera 欄位改動僅影響 camera module 與 math tests；Win32 與 renderer 透過 camera API／state 使用，renderer draw signature 未變。
- zoom 改變的只有 focus 與 zoom_factor；quaternion orientation、eye-focus distance、scene／mesh owner、COM lifetime 與 D3D immediate-context ownership 不變。
- pan scale 及 MVP 均由同一個 overview_height / zoom_factor 計算，避免 zoom 後平移尺度與畫面不一致。
- WM_MOUSEWHEEL 使用既有 Win32 message loop／WndProc，不新增 thread、heap allocation、GPU resource 或 shutdown owner。
- tests/math_test.c 已登記新 regression；Makefile 已含 src/camera.c，無 build graph 修改。
- 未把 native-d3d11-foundation 的程式碼大段複製進 dev branch；本次依 silk.html 正式 zoom 語意及 dev branch 自有 API 實作。

## 6. 尚未驗證與下一步

本次嘗試 clone native-d3d11-dev 作本機重建，但執行環境 DNS 無法解析 github.com；同時沒有目標 Windows UCRT64 toolchain／D3D11 device。因此：
- 新增的 wheel-zoom C source 尚未在本次執行環境編譯。
- 新增的 wheel-zoom CPU regression 尚未執行；舊 2,644,120 assertions 不是新 zoom 測試的 PASS。
- 沒有新 Debug／Release build、PE audit、D3D11 runtime 操作、zoom screenshot、GPU profiling 或 benchmark。
- 必須在目標 UCRT64 主機重新執行 scripts/build.sh debug 與 scripts/build.sh release，再實機確認 wheel up/down、1×／8× bounds、cursor anchor、zoom 後 pan、active gesture 與 focus/capture loss。完成前不得把新 zoom 宣稱為驗收通過。

下一個主要實作工作仍是 orthographic nearest-hit picker 與 foreground blocker，接著才是 hosiery patch／drag plane／release settling、pose/reflex、fixed-step stocking-to-skirt coupling，最後進入正式透明 hosiery/material/shadow pipeline。
