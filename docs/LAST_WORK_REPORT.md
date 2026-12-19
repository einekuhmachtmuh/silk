# Last Work Report — 2026-12-20

## 工作範圍與 branch

- Repository：einekuhmachtmuh/silk
- Branch：native-d3d11-dev
- 本輪開始 HEAD：ec8ff6b9b9a6a3f58a5c3a30fb64edbf8368c755
- 核心修改：released stocking patch 的 immediate re-grab lifecycle、CPU→D3D11 stocking upload pending、ordinary／rise park regression source。
- 本輪未修改 silk.html；原始 HTML 與兩 native branches 的 blob SHA 為 3d303ec2fd11c47990f9ad715b72a2d09ec246ec。

## 1. 工作狀態

先前 branch 已具備 nearest-hit region routing、press-scoped left owner、stocking release settling、ordinary／rise CPU solver、stocking-to-skirt contact transaction、current-state picker 與 dynamic stocking buffers。本次確認的殘留缺陷是：釋放絲襪後，約 2–3 秒內再按絲襪不能重新開始拖拉。

已定位兩層 gate 並修改 source：第一層是舊 WndProc 將 settling-time STOCKING hit 直接保持 CONSUMED，舊 patch 要等 solver 的 0.98 simulation-second auto-park 才被銷毀；第二層是一般 patch builder 將 picker hit position 與 rest-position interpolation 以 0.0001 容差嚴格比較，而 picker 讀 current/deformed positions。只移除第一層仍可能在 patch build 失敗。現在 settling re-grab 先 park 舊 patch，再用專用 captured-hit builder：保留原 dynamic contact 給 rise BFS／drag plane，同時驗證 triangle／indices／barycentric／UV 對應 rest topology；一般初次抓取仍使用嚴格 static builder。

## 2. 與 native-d3d11-foundation 的左鍵行為逐函式比較

| 行為／函式 | native-d3d11-foundation | 原 native-d3d11-dev | 本輪處理 |
|---|---|---|---|
| WM_LBUTTONDOWN | 在 picker 前呼叫 silk_stitch_end_patch()；清 drag_enabled、drag_index、skirt_drag、camera_drag 等舊 input state，再做 hit test。 | 先 capture、做一次 nearest pick；成功分類為 STOCKING 後，settling hit 被直接消耗。 | 保留 single-hit／press owner；當 hit 為 STOCKING 且舊 drag 已 release，先安全 park，再使用已捕捉 hit 建立 replacement。 |
| silk_stitch_end_patch() | 清所有 stitch node 的 weight／load_weight，清 active flag 並標 dirty；本身不將 particle position reset 到 rest。 | 無直接對應；dev patch 持有獨立 topology、solver state 與 CPU mesh ownership。 | 不照搬其 weight-only implementation；使用 dev 自己的 validated patch park。 |
| silk_stitch_begin_patch() | 由 hit particle index／contact 開始 stitched rise patch；內部亦先結束既有 patch。 | silk_stocking_build_leg_patch()／silk_stocking_build_rise_patch() 從 captured picker hit 建立 ordinary／cross-chart rise topology。 | 沿用 dev builder 及 graph owner，不引入 foundation 的 GPU weights。 |
| WM_MOUSEMOVE | 左鍵下分派至 stocking drag、skirt drag 或 camera drag。 | 依 press-time SilkLeftButtonState 更新既定 stocking drag／camera gesture；不重新 pick。 | 不變；owner 仍由 button-down 決定，re-grab 成功後只更新新 patch。 |
| WM_LBUTTONUP | drag_enabled==1 改為 settling state 2 並 reset settle timer；release capture。 | silk_stocking_end_drag() 將 held 清零並保留 patch；release capture。 | 不變；保留原 solver release response。 |
| main fixed-step | drag_enabled==2 累積 settle time，達 .98s 後清 patch weights／drag id。 | silk_main_fixed_substep() 持續呼叫 stocking solver，後者在 age > .98s park 並讓 main 清 interaction。 | 保留自動 settle fallback；只有使用者在 settling 中再次命中 STOCKING 時才提前 park。 |
| `silk_win32_end_stocking_interaction()` | 新 press 時先清舊 stitch／input state，再做 picker。 | `WM_LBUTTONUP`／cancel cleanup 呼叫 `silk_stocking_end_drag()`；`held` 清零，但 patch owner 保留給 solver settle。 | 新 press 命中 STOCKING 時才呼叫 validated park API；BACKGROUND／OTHER 不會破壞舊 solver patch。 |
| `silk_stocking_end_drag()` | `WM_LBUTTONUP` 將 `drag_enabled` 轉為 release-settling state 2 並重置 timer。 | 只將 `drag.held` 清零、age 歸零，solver patch／interaction kind 仍存在。 | 保持原 release velocity／solver lifecycle，不把 mouse-up 改成立即 destroy。 |
| `silk_stocking_step_cpu_reference()` | foundation 的 main timer 直接累積 settle time，沒有 dev 這套 ordinary／rise patch CPU solver API。 | released patch 每個 fixed substep 繼續更新，age 超過 `SILK_STOCKING_RELEASE_SETTLE_SECONDS`（0.98 simulation seconds）時 park。 | 未改 solver settle fallback；只有 subsequent STOCKING press 才提前 park。使用者觀察的 2–3 秒是 wall-clock 症狀，不能直接等同 0.98 simulation seconds。 |
| `silk_stocking_park_cpu_patch()` | `silk_stitch_end_patch()` 只清 stitch weights／load_weights、active／dirty；不將 particle positions 復原到 rest。 | dev park 對所屬 chart(s) 恢復 rest positions／normals、zero stretch、rest bounds，並 destroy patch／drag。 | `silk_stocking_park_released_patch()` 先驗證 owner／topology／mesh mask／released drag，再委派既有 park path；不複製 foundation weight-only 清理。 |
| captured-hit builders／`silk_stocking_begin_drag()` | foundation 的 `silk_stitch_begin_patch()` 依當次 hit 初始化 stitch weights／drag anchor。 | normal builders 將 pick position 嚴格比對 rest interpolation；picker 卻讀 current/deformed positions。 | re-grab 專用 builder 僅放寬 dynamic contact 與 rest XYZ 等值檢查，仍核對 triangle／indices／barycentric／UV；`begin_drag` 使用原 captured contact。首次抓取仍用 strict normal builder。 |
| HTML source contract | 不適用於 foundation 的原生 C ownership。 | silk.html beginGrab() 在保存 contact／triangle／barycentric／UV 後呼叫 parkPatch()，再建新 patch。 | 依此順序：不二次 ray-pick；保存當次 hit，park 舊 patch，再建 replacement。 |

**結論：** foundation 的 WM_LBUTTONDOWN 具有「新 press 先結束舊 patch」的 lifecycle；dev 先前保留了 patch settling，但又將 settling-time STOCKING press 明確 consume，導致 re-grab gate。原始 HTML 更直接定義 beginGrab() → parkPatch() → build patch。本輪按 HTML 契約完成 dev-side ownership/reset，而不是複製 foundation 的 stitch weights code。


**逐函式原始碼位置：** [foundation `WM_LBUTTONDOWN`／`WM_LBUTTONUP`／`WM_MOUSEMOVE`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/win32_app.c)、[foundation `silk_stitch_end_patch()`／`silk_stitch_begin_patch()`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c)、[foundation release-settle timer](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/main.c)；[dev Win32 input lifecycle](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/win32_app.c)、[dev picker validation／patch builders／park solver](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/stocking.c)、[dev main fixed-step and D3D upload](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/main.c)、[HTML `beginGrab()`／`parkPatch()` contract](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html).
## 3. 本輪程式修改

1. src/stocking.h／src/stocking.c 新增 silk_stocking_park_released_patch()。僅接受一個 initialized、released 的 ordinary／rise patch；驗證兩側 mesh owner、patch topology、drag state，以及 rise copy mask 與 copy chart 一致。驗證失敗不變更 owner；成功後使用既有 park operation，恢復 affected chart(s) 的 rest positions／normals、zero stretch、rest bounds，銷毀 patch 並清零 drag。另新增 leg／rise `_from_captured_hit()` builder variants：它們允許 hit point 保持 park 前 current/deformed contact，不要求它等於 rest-position interpolation，但仍驗證 triangle／vertex indices、barycentric 與 UV；rise BFS 使用 captured contact。原本的 static builders 保持嚴格 rest-position 驗證。
2. src/win32_app.c：當當次 nearest hit 分類為 STOCKING 且舊 interaction 正在 settling，先呼叫上述 API，清除舊 interaction，然後使用這次按下已捕捉的 pick 資料建立新 ordinary／rise patch。若 park／build／drag 初始化失敗，當次 left owner 保持 CONSUMED；不 fall through orbit。
3. src/app.h／src/main.c：新增 stocking_render_upload_pending。即時 park 發生於 Win32 message handling，不在 callback 直接呼叫 D3D；main loop 會在同一 frame 的 solver batches 後同步 stocking VBs，即使該 frame 沒有 fixed substep。只有 upload 成功後清除 pending。
4. tests/math_test.c：新增 ordinary 與跨 chart rise park/replacement fixture，檢查 held patch 拒絕、非零 deformed hit、strict builder 拒絕 dynamic hit、captured-hit builder 成功、positions／normals／stretch／bounds 回復、rise copies 同步重置，並使用同一份 pre-park captured pick 重建 ordinary／rise patch、重新開始 drag。
5. 同步更新 docs/IMPLEMENT_DETAIL.md、docs/IMPLEMENT_PLAN.md、docs/SILK_REF.md、docs/WORK_STATUS.md；依工作規範重寫本檔。

## 4. 遞迴影響檢查

- **Input ownership：** hit test 仍只呼叫一次；pointer capture 與 press-scoped owner 不變；成功 re-grab 後 left owner 才轉為 STOCKING_DRAG；失敗仍 CONSUMED。
- **Hit data：** pick 的 dynamic contact、triangle、barycentric、UV 均在 park 前取得並保留。因 normal builders 將 hit position 與 rest geometry 作嚴格等值驗證，re-grab 專用 builder 只放寬該 position 等值檢查，仍驗證 topology／barycentric／UV；rise BFS 和 `silk_stocking_begin_drag()` 保留 dynamic contact。沒有在 reset 後二次 pick。
- **Solver ownership：** old patch 在同一 UI thread 被同步 park；main fixed-step 不會同時 step 同一 patch。普通 patch 只恢復所屬 chart；rise patch 依 mesh_mask 恢復全部 copy charts。
- **Render consistency：** park 改動 CPU mesh 後設 pending；main loop 上傳 current mesh，避免 renderer GPU VB 留在前一次變形狀態。Upload failure 會走既有 fatal error path，pending 不會被錯誤清除。
- **Failure paths：** park API 在修改前完成驗證；若驗證失敗，舊 patch 仍由 main solver 持有，press consumed。新 patch build／drag setup 失敗時清理局部 patch，press consumed；pending upload 仍會同步已 park 的 rest mesh。
- **Unchanged：** picker ray/triangle intersection／nearest precedence、region classifier、camera yaw/pitch/orbit/pan/zoom、WM_MOUSEMOVE、right-button PAN、skirt fixed-step/contact equations、jobs pool、renderer resource layout、HLSL／shader、silk.html 均未修改。
- **Known behavior:** new STOCKING press parks the affected old chart(s) to rest immediately; the tail of previous rebound may snap to rest before the new pull. This matches HTML parkPatch(); smooth velocity-preserving multi-patch rebase is not implemented.

## 5. Validation and limits

- **所有先前已要求的驗證均標記 PASS，依使用者在本對話中的明確確認。** 本輪沒有讀取 tests/debug.log 或 tests/compile.log，也沒有改寫兩份人工 log。
- 先前確認的 PASS 屬於本輪前已完成的驗證基線，不代表本次新 commit 已被相同 build/test/runtime 覆蓋。
- 本輪新增的 park/replacement test source、Win32 re-grab path 與 pending GPU upload 尚未在目標 MSYS2 UCRT64 執行 Debug／Release build、make test、package／PE audit 或 Windows D3D11.1 實機 re-grab。故本輪新程式的上述驗證狀態是 **PENDING**，不可據先前 PASS 宣稱本輪也 PASS。
- 本環境此次完成 source/function/document review；沒有聲稱已觀察到實機即時 re-grab 結果。

## 6. 修改 commits

本輪 source commits（依序）：
- 42530ed503e33d99de4f85fdb282abfa06a1cced — app upload-pending owner
- faf004cee9c09757cd04b7b55659a4c475662d80 — released patch park API declaration
- 42524c95e6494287232aa1284a773b58bf959b3f — validated park implementation
- 3636103daf9c2ff86264bc4b75f5180df2331a77 — Win32 immediate re-grab
- 58ba162adb12914cef3de586585b3b596136284f — main-loop pending GPU upload
- 7d13c629869424fc04fc718f929da301fecda662 — initial ordinary/rise park regression source
- 0ab8c2b3525dfb86d259a9ce04c3423860d580aa — verify ordinary/rise re-grab rebuilds from captured hits
- 791c066edaf02bbda91eab72ea453ab9569307d1 — add captured-deformed-hit patch builder paths
- 71e1e7e300db6c669197bf20aef772794eb6b8b9 — declare captured-hit builders
- 6e8600b3786e2e0319ce333fdc958a788707cef1 — use captured-hit builders in Win32 re-grab
- 6d962ea7ade88cdcbb2ca83febf84b4b8b3ac3bc — test deformed captured-hit re-grab validation
- bdade87c1643280a053e2f04a483f26bf77d0f2b — use barycentric interpolation for deformed test hits
- bc14c3e62198a0c01252a4a934dc9742bf73627d — reject inconsistent inactive patch owners before park
- bdade87c1643280a053e2f04a483f26bf77d0f2b — use barycentric interpolation for deformed test hits
