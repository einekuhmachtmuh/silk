# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：`native-d3d11-dev`
最新 source／test slice：`1282e9399aa9f0f38486ac07cb92e82e04a6f16a`
目前人工 build log blob：`7c48c1d8afc9352021eeba152e2c444fc8a552cb`
目前人工 runtime log blob：`a7e52bca77ebfcd4bc598987119c3a5607e4fa8f`
文件職責：本文件是唯一 current-state 摘要；完整日期化歷史與每輪 recursive impact review 見 [WORK_LOG.md](WORK_LOG.md)，本輪完整報告見 [LAST_WORK_REPORT.md](LAST_WORK_REPORT.md)。

## 目前狀態

- 使用者回報最新 Debug／Release 的畫面及互動功能均正常。這是使用者提供的實機狀態；本輪沒有重新執行 Windows runtime，也沒有新增 visual evidence。它不等同完整 HTML pixel equivalence、D3D11 debug-layer hazard audit 或物理材料校準。
- 目前 `tests/compile.log` 記錄 Debug／Release build；Debug math／profile／geometry／skirt suite **3,265,538 assertions PASS**、stocking-to-skirt serial／parallel trajectory **113 fixed steps matched**、jobs regression 與 deterministic wool test PASS（512×512 RGBA8、26,165 raised-fibre pixels、green-channel [72,229]）。Debug 與 Release 各編譯 **19 個 SM5.0 entrypoints**；兩組 package／PE audit PASS；application 無 D3DCompiler runtime dependency，亦無 MSYS2／MinGW runtime DLL imports。Release 依政策不執行獨立 math／jobs／wool regression executables。
- Compile log 的 3,265,538 比先前狀態摘要的 3,265,482 多 56，恰等於上一個 30-step pull-swing checkpoint fixture 的 56 checks；但 log 本身沒有 source SHA，故只記錄 log 明載結果，不推定其精確 source commit。**本輪新增的 mixed-clock regression 不在這份既有 log 的驗證範圍內。**
- 目前 `tests/debug.log` 記錄 D3D11 **Feature Level 11_1**、3 background workers plus caller；shutdown summary 為 **185 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors**。Log 中可見普通／rise hosiery drag、release settling／re-grab、camera orbit 事件及 renderer／scene cleanup。
- GPU timing：`renderer.scene_draw_gpu` 平均 **28.1764 ms（n=181）**；`renderer.yarn_shadow_gpu` 平均 **0.7795 ms（n=80）**。前者涵蓋 back-buffer clear／scene draws，排除 yarn-shadow 與 Present；後者只計 dirty caster redraw。兩者均不是完整 frame time／FPS；4 dropped queries 不等於 query errors。
- 既有 pull-swing checkpoints、reflex trajectory、body-transform trajectory 及 113-step serial／parallel test 已在 source 中；本輪新增 `tests/math_test.c::silk_test_body_animation_clock_integration`，將 display-frame reflex、1/90 s fixed-step pull-swing 與 render-frame body transform 放在同一 deterministic clock sequence 中。細節見 `IMPLEMENT_DETAIL.md` §6.10 與 `SILK_REF.md` §14.16。
- Stage 2 geometry／CPU baseline、Stage 3A／3B 主要 source integration 與 Stage 4 fixed-step／skirt integration 已有大量實作及 regression；仍不可標示整個移植驗收完成。**Stage 5 correctness baseline freeze 仍進行中。**

## 尚未完成的 acceptance

1. **新 mixed-clock regression：**已 source-integrated，尚未在目標 UCRT64 `math_test.exe` 執行。
2. **Win32 input integration：**真實 LMB／RMB／wheel message routing、mouse capture acquisition/loss、focus loss、cancel mode、deactivation、non-client move／size、`WM_SIZE`／client-screen coordinate replay，以及 gesture-owner cleanup 的目標 Windows 驗收。
3. **HTML numerical reference：**完整 fixed-step golden trajectory／tolerances，以及逐步比較 stocking pose、strain、normals、collider、contact、skirt state 尚未完成；目前 checkpoints 與局部 trajectory regression 不能代替完整 scene state oracle。
4. **Stage 3A renderer acceptance：**D3D11 debug-layer resource-hazard audit、逐材質 pixel/reference comparison、目標黑色 120D hosiery 實物校準、clean-machine acceptance。
5. **性能採納門檻：**沒有 Release runtime timing 或同軌跡 Debug／Release A/B；現有 Debug trace 不是完整 frame time，不能批准侵略性 solver／shader optimization。白色 diagnostic background 依 WORK_PROMPT 保持不變。

## 本輪工作與驗證界線

- 新增 `silk_test_body_animation_clock_integration`，240 個 deterministic display frames；raw display delta 累加 visual elapsed，reflex／simulation 使用 55 ms clamp，reflex／pose 每 display frame 更新一次，pull-swing 依 accumulator 執行 1/90 s substeps，body transform 每 frame 評估。數值模型得到 527 fixed steps、9 個零步數 frame、144 個多步數 frame；測試檢查零步／多步路徑、逐步 swing state、雙側 collider pose amount、reflex settle 與 transform。
- 同步更新 `IMPLEMENT_DETAIL.md` §6.10、`SILK_REF.md` §14.16、`WORK_LOG.md` §46 與 `LAST_WORK_REPORT.md`。
- Recursive impact review：只改 test source 與文件；未改 runtime source／ABI、main scheduling、stocking／skirt solver、contact order、camera／picker／Win32 input、renderer／GPU resource、HLSL／CSO、Makefile 或 build script。Makefile 已確認 math test source 原本就在 Debug regression target；Release 不跑該 target。沒有使用 `native-d3d11-foundation` 原始碼。
- 本輪只以獨立數值模擬核對輸入序列的 step 數與 release settle；它不是 C regression 執行。工作環境只有 Linux GCC，沒有 MSYS2 UCRT64、MinGW-w64 GCC、Windows SDK／D3D11 runtime，因此**未執行本輪新 test 的編譯或目標 Debug／Release build**。舊 compile/debug logs 保持未修改，也不得視為新 test PASS。
