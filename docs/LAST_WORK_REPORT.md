# Latest Work Report — 2026-12-18

Repository：einekuhmachtmuh/silk  
Target branch：native-d3d11-dev  
依據：docs/WORK_PROMPT.txt、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/HOSIERY_DENIER_AND_RENDERING.md 與同分支 silk.html。

## 0. 本輪續作（2026-12-18）

- 重新依 WORK_PROMPT → IMPLEMENT_PLAN／IMPLEMENT_DETAIL → SILK_REF 的優先序核對 native-d3d11-dev；並回查 `silk.html` 的 ordinary `legPatch` 來源資料流程。
- 目前最新既有實機證據仍是 `tests/compile.log` 的 2,644,189 assertions、UCRT64 Debug／Release／shader/package/PE audit，以及 `tests/debug.log` 的 FL 11_1、6,732 frames、正常 shutdown。CPU timing 16.4614 ms 包含 draw submission／Present，非 GPU time 或 FPS。最新實機圖 `tests/test_scene_debug8.png`／`tests/test_scene_release8.png` 已解碼檢視，兩者都是 close-up opaque diagnostic output；不能驗收透明材質或 patch interaction。
- 新增 `src/stocking.h`／`src/stocking.c`：`silk_stocking_build_leg_patch` 將 static stocking pick triangle／barycentric／UV／position 驗證後，按 SILK_REF §14.7.2 建立 ordinary patch topology（elliptical support、U seam wrap、saddle cut、weights、neighbors、contact-face xyz offsets、anchor float offset）。只接受 `0.02 <= local y <= 2.72` 的 ordinary leg hit；建立具 transactional failure semantics；`silk_stocking_destroy_patch` 釋放所有 patch-owned arrays。
- 新增 regression 到 `tests/math_test.c`，涵蓋 seam neighbor、weights、neighbors、contact-face offsets、anchor component offset、rise-height rejection、side mismatch、NaN／occupied destination rejection 與 idempotent destroy；`Makefile` 已把 module 納入 app/test source lists 及 test header dependencies。
- 功能界線：目前只建立 ordinary leg patch topology，尚未連接 Win32／app、dynamic-position picking、rise patch、drag plane／target、CPU stocking solver、release/settling 或 skirt contact transaction。
- 本輪同步更新 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`WORK_STATUS.md`、`SILK_REF.md`，修正已實作 picker 的舊狀態矛盾與測試／圖片基線。沒有修改 HLSL、`silk.html`、build script 或既有人工 logs/screenshots。
- **驗證限制：**本環境沒有 MinGW UCRT64／D3D11 toolchain，clone 因 DNS 無法解析 github.com 失敗，repo 無可用 Actions workflow。故本輪 source/test 未編譯或執行；2,644,189 assertions 不包含新 patch builder，不能標記新回歸為 PASS。

## 1. 重連後核對與舊狀態修正

- 重新讀取 WORK_PROMPT、WORK_STATUS、LAST_WORK_REPORT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、HOSIERY_DENIER_AND_RENDERING，以及人工 compile/debug logs。
- 以 SILK_REF index 回查 silk.html 的 camera／zoomAnchor／placeZoom／wheel／capturePointer／updateLens。HTML 使用 OrthographicCamera；視野高度由 overviewHeight / zoomFactor 決定，zoomFactor 限制 1–8。eye-focus radius=7 是相機 orbit 半徑，不是 orthographic zoom 倍率。
- HOSIERY_DENIER_AND_RENDERING.md 重新檢查後，檔案完整，章節與 References [22]–[27] 連貫，結尾沒有截斷或未完成段落。本次未重寫該研究文件。
- 舊文件的測試／截圖紀錄曾落後；截至本輪重新核對，最新人工記錄為 2,644,189 assertions、6,732 frames、debug8／release8。
- 本輪已從 GitHub blob 解碼檢視 debug8/release8 PNG。兩圖均為拉近後 opaque diagnostic output，Debug／Release 相近；這不能驗收透明材質、picker 或數值 anchor。

## 2. 原有 camera subsystem 與基線

既有 camera module 使用 unit quaternion、free yaw/pitch、right/up/forward basis、orthographic MVP 與 right/up pan。SilkApp 持有 camera state，main 每 frame 傳給 renderer；WndProc 已處理左鍵／右鍵手勢、mouse capture、capture loss、cancel、focus loss、application deactivation 及 Escape。Renderer 每 frame 由同一 camera state 產生 MVP。

原先尚未有正式 hit-test，因此左鍵在任何位置都會 orbit；這不是 HTML 左鍵拖布語意。其後本次已實作第一階段 static rest-mesh picker，詳見 §4。

舊人工證據（僅適用於其記錄版本）：
- tests/compile.log：2,644,189 assertions PASS；UCRT64 Debug／Release、D3DCompile VS／PS CSO、package 與 PE import audit 通過。此 log 涵蓋當時 camera zoom／static picker source 與 regression，但不含本輪新增 ordinary-patch builder。
- tests/debug.log：D3D11 FL 11_1、6,732 frames、正常 renderer／CPU scene shutdown。renderer.static_geometry mean 16.4614 ms 是包含 draw submission／Present 的局部 CPU scope，不是 GPU time、完整 frame time 或 FPS。
- 以上均早於本次 wheel zoom／static picker source 變更，不得作為新程式的 PASS。

## 3. 本次新增：orthographic 滑鼠滾輪 zoom

原始 HTML 使用 overviewHeight / zoomFactor 更新 orthographic view span，滾輪使用 exponential curve，並由 zoomAnchor／placeZoom 保持游標下的場景位置。本專案保留 eye-focus distance=7 與 orientation，改變 view span 才符合 OrthographicCamera 語意。

實作內容：
- src/camera.h：新增 zoom bounds 1–8、overview_height、zoom_factor、near/far render constants 與 silk_camera_zoom_at API。
- src/camera.c：以 Win32 signed wheel delta 更新 exponential zoom；wheel delta 先限制 ±500，倍率限制 1–8。用 double intermediate 計算舊／新 view-plane anchor 與 focus，finite/range validation 通過後一次提交。wheel zoom 不改 orientation 或 distance；pan 的 H/P 與 MVP 使用同一有效 view height。
- src/win32_app.c：加入 WM_MOUSEWHEEL，screen pointer 轉 client point；只在 client area 內且沒有 active camera gesture 時縮放。
- tests/math_test.c：加入 anchor 不漂移、wheel up/down 方向、倍率邊界、distance／orientation 不變、invalid input transactionality regression。
- 目前 anchor 是穿過 camera focus 的 view plane；這是 WORK_PROMPT 的專案覆寫。Static picker 僅供左鍵 hit classification，不接入 zoom anchor，因此不宣稱等同 HTML zoomAnchor 的可見物件 raycast。

## 4. 本次新增：static rest-mesh nearest-hit picker

依 IMPLEMENT_DETAIL §4.1 與 SILK_REF §14.9 的場景遮擋規則，先做與目前 renderer 相符的 static reference slice。

- src/renderer_pick.h／src/renderer_pick.c 提供 silk_renderer_pick_surface。輸入 scene、camera、pointer pixel、viewport，輸出 disposition、surface、triangle index、vertex indices、barycentric、UV、position、normal 與 ray distance。
- Orthographic ray 使用 camera focus、forward、right/up、effective orthographic height；ray clip near/far 與 renderer 共用 0.03／25.0 constants。
- 每次 click 逐 triangle 掃描 renderer 當前真正繪製的 11 組 immutable rest meshes：torso yoke／abdomen、雙腿 skin、pelvic saddle、briefs、雙腿 hosiery、skirt、waistband、hem-facing。Möller–Trumbore 使用 double intermediate，按實際 ray distance 選最近 hit，不以 mesh scan order 假設前後。當前 renderer 為 no-cull，picker 同樣不做 backface culling；近似同深度（1e-7 tolerance）時保守優先 BLOCKED。若 vertex normal 插值為零，使用命中 triangle geometric normal。
- disposition 為 NONE（無 hit）、BLOCKED（最近 hit 是非 hosiery surface）或 STOCKING（最近 hit 是 hosiery）。無效 index／hit data 使呼叫失敗，result 不被部分覆寫。
- src/win32_app.c 左鍵 down 先確定 renderer initialized、沒有 pending resize、client 與 renderer viewport 尺寸一致。只有 NONE 開始 orbit；BLOCKED 抑制 orbit；STOCKING 已辨識，但 drag solver 尚未建立，因此記錄 hit 並抑制 orbit。右鍵 pan／wheel zoom 不受影響。
- Makefile 已把 src/renderer_pick.c 加入 app/test source lists，並將 header 加入 test dependencies。
- tests/math_test.c 新增 nearest ordering、前景 blocker、同深度 blocker tie、stocking hit、barycentric／UV、zero-normal fallback、no-hit、invalid-index transactionality regression。

功能界線：目前 renderer 只畫 static rest positions，所以 picker 使用同一份陣列；這只對目前 opaque diagnostic rest-pose pass 成立。尚未使用 deformed hosiery positions、未建立 BVH／uniform bins／SIMD、未建立 ordinary/rise patch、drag plane、drag target 或 release/settling solver。當動態布料接上 renderer 後，picker 必須切換到與 draw 完全相同的 current positions，不能繼續取 rest positions。當前 linear scan 是 reference path，尚無性能量測。

## 5. 文件同步

- WORK_PROMPT.txt：加入 orthographic wheel zoom、倍率及 cursor view-plane anchor 要求。
- IMPLEMENT_PLAN.md：刪除重複 camera heading；記錄 wheel zoom、static picker milestone 與 dynamic picking／drag 待辦。
- IMPLEMENT_DETAIL.md：新增 zoom API 行為與 §4.1 static picker 實作／限制；保留 dynamic deformed picking 的規範。
- SILK_REF.md：補上 camera／picker／Win32／tests source quick links，並更新 readiness 狀態。
- WORK_STATUS.md：更新現行 source、人工 evidence、picker 狀態與下一步。
- LAST_WORK_REPORT.md：本檔更新為本輪完整結果。
- HOSIERY_DENIER_AND_RENDERING.md：覆核完整，沒有修改。

## 6. Commit 與影響覆核

本次 source／build graph commits：
- 0aed790d52553341face539e7ab0461c3938fe08 — camera zoom state/API。
- 04bc8135a3e5bb1b5c6541abc4557637986331d2 — cursor-anchored orthographic zoom。
- 6f8ed999e2d4098e7065bd473466f1b62e57c6a9 — Win32 wheel event。
- ad630b8af404faae58c956fec0da2281128d5602、9cf647d093549cb46aef7c2490cb9e9159b51beb — zoom regression 與 wheel sign correction。
- 7b98da275ea4d0ebf27ebdc3731e235f8125f88c — picker public contract。
- 7a9b71023cd9bf0996240580d0b7a936b0096126 — static nearest-hit implementation。
- 96d628c4eaf3299124cfcffc1869d7b753c24a13 — picker 加入 app／test build graph。
- f237497285774a29c5c6fb1b7e7e58dfe69aaa8b — WndProc nearest-hit gate。
- e1b3177ea6a2279e39819651b6b06c9d77101113、8f51fbce522144d5c490ec346e7723b7f9ac968a — shared camera near/far clip constants。
- b9c1cd4d91d446d4c885cfb66dea9c429d580a62 — zero-normal geometric fallback。
- 4d70c46ed10b1f97f99c997b4a3308e1601cb452 — picker 使用共享 far clip constant。
- 316abcbd48f68ad9b01147fc40f918add4aba0c3、b5ae19ae137dec8653237ffcb55f9ac1b8b530ae — picker regressions。

文件更新 commits：
- 8ff0b80a4a2056d92476035ef14f8320d9cb1f2a — WORK_PROMPT。
- 25863ab38c0f2f408ca8704517f4c1a0cde107c4、64b5e9c317cd7356977aa19a18877f0075116e44、3297451cfdf6c3c664ffb5c12d2045456e1f179b、b9acc10b9ca4aca3cc05e7e6cf1bb0134cdcd7d9 — IMPLEMENT_PLAN。
- 9ade24a31cc08749330fd9d72273e163be25585d、2253fd8bfe07117c4df7ea4ba9f28d3977a48be5、95ebb3e03f968ed9ee806ab17e23f2cd2f51609a、751e109c4e010496dfb1b1db61a3d933df216edf — IMPLEMENT_DETAIL。
- 16558da03eb4c528cc26a4d8524251764b1f17a、1c67734e7cba906afc61bef12e86b22d47cfdab1、a25d6fc002ff0068a2537a5a00d48e5ada757af1 — SILK_REF。
- 37c085e26951355350b9f1f75c0404d0ab6f9e2f、1970ab69900371746a75eff08f9d598581a5c7eb — WORK_STATUS。
- b16a71fcc8fc1e81e7b411ce73d71b714eb88b57 — SILK_REF Stage 3B partial-status clarification。

遞迴影響檢查：
- SilkCamera 新增 fields 只影響 camera state、camera tests 與讀取它的 renderer/picker；MVP 和 pan 都讀同一 effective orthographic height。
- Picker 只讀 scene／camera CPU data，不持有記憶體、不分配 heap、不建立 COM／D3D resources、不改 scene geometry／simulation state。
- WndProc 在 viewport stale、resize pending、picker failure、BLOCKED 或 STOCKING hit 時不開始 camera gesture；no-hit 才 orbit。Mouse capture／release lifecycle 未新增 owner。
- renderer_pick.c 已加入 app 與 test target；test header dependency 更新，沒有修改 shader／CSO／runtime package contract。
- near/far 常數由 camera header 提供，renderer projection 與 picker ray clip 共用。
- 未從 native-d3d11-foundation 大段複製程式；依 dev 自有 geometry／scene owners 與 HTML 行為規格建立 reference picker。

## 7. 無法執行的驗證及下一步

本工作環境沒有目標 Windows UCRT64／D3D11 runtime；嘗試本地 clone 時 DNS 無法解析 github.com，repo 亦沒有可用 GitHub Actions workflow。因此本輪新增的 `stocking.c` 與 ordinary-patch regression 沒有執行編譯、CPU test、Debug／Release build、PE audit 或 D3D11 runtime；只能稱為 source 已加入，不能稱為 PASS。舊 2,644,189 assertions／6,732-frame logs 僅屬於其記錄時的 source。

在目標 UCRT64 主機下一步：
1. 執行 scripts/build.sh debug、scripts/build.sh release，重跑所有 tests，先處理 compiler/test failures。
2. 實機驗收 wheel up/down、倍率 1–8、游標 anchor、zoom 後 pan、viewport resize、pointer 在非 client 區域時的處理。
3. 驗收 picker 的 front/back ordering、遮擋集合、side mapping、coincident blocker、no-hit orbit，以及不同 zoom／orbit angles 的實際 hit locations。
4. 建立 deformed-position picking；與 reference scan 比較後再加入 BVH/refit。
5. 將本輪 ordinary patch builder 接至 app/input owner；另行實作 canonical rise patch、固定 drag plane、drag target、CPU stocking solver 與 release/settling，再接 pose/reflex、stocking contact 與 same-substep skirt coupling。
6. 最後才接正式透明 hosiery、far/near passes、intact-yarn shadow 與 calibrated materials。透明度未完成前，不可從 debug8/release8 的 opaque output 推論 hosiery transmission 或 briefs／下半身彼此的關係。
