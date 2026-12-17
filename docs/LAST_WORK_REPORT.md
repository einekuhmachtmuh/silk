# 工作報告：人工測試紀錄核對與 HTML profile data slice

日期：2026-12-17
目標分支：native-d3d11-dev

## 1. 工作起點與文件核對

本次讀取目標分支的 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log、tests/compile.log，並核對 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、命名規範、數學排版規範、D3D_11_1_OPT_GUIDE，以及 silk.html 中 profile[]、curveSlopes、sampleCurve 與 torsoSections[] 的原始程式。

實際計畫檔是 docs/IMPLEMENT_PLAN.md；沒有副檔名的 docs/IMPLEMENT_PLAN 路徑不存在。沒有把 native-d3d11-foundation 的 C/HLSL 原始碼搬入本分支；所有 profile 數值直接依本 branch silk.html 核對。

## 2. 工作提示與人工 log 狀態

### WORK_PROMPT

目前 docs/WORK_PROMPT.txt 已要求每次開始工作前依序閱讀 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log、tests/compile.log，再依工作需要讀取 Plan、Detail、SILK_REF 與規範文件。也明定缺檔、截斷、branch/source 對應資訊不足時必須揭露；舊 log 不能證明新 source 已驗收。這已滿足本次提出的「開始工作前真正讀取人工測試紀錄」要求，本次沒有重複添加相同規則。

### tests/debug.log

最新紀錄顯示 inherited stderr redirect 被保留、D3D11 Feature Level 11_1 啟動成功、R8G8B8A8_UNORM render-target support 為 0x33fef3f3、DriverConcurrentCreates=1、DriverCommandLists=0；正常關閉次序為 close request、main loop exit、renderer cleanup begin／complete、window destroyed、summary、session-ended marker。該次記錄 758 frames。

CPU timer scope 只有 app.message_pump 與 renderer.clear_present；後者平均 16.4657 ms，這不是 GPU timing、完整 frame time 或 FPS。由於程式明確保留 inherited stderr redirect，repo 中的 tests/debug.log 應視為保存下來的測試紀錄，不可假設它就是該次執行實際寫入的目的地。這次 smoke 記錄不能取代 minimize、resize、device-removed、畫面與效能驗收。

### tests/compile.log

最新檔案列出 250 assertions 的 math/profile test run、原 platform translation units，以及 math.c、geometry.c 的 MinGW/UCRT compile、static link、package 與 PE imports；結果文字為 No MSYS2/MinGW runtime DLL imports detected。與較舊版本不同，最新 compile.log 已包含 math.c 和 geometry.c，因此不再將它描述成只編譯原先四個 platform files。

但 compile.log 沒有可核對的 commit SHA 或 source hash，且這份 log 中的 test 執行數是 250 assertions，compile list 尚未包含本次新加入的 profile.c。因此它能提供目前數學／曲線基礎模組已進入一次人工 UCRT build／PE audit 的證據，但不能證明本次 profile module 或之後任何 source revision 已通過 UCRT64 編譯。這份 log 也沒有證明 release build、clean、minimized close 或其他完整 Stage 1 gate。

## 3. 既有 math／curve implementation

分支已有 SilkVec3、scalar/vector math、SilkCurveView、row-major multi-column curve slope builder 和 cubic Hermite sampler。曲線演算法依 SILK_REF §§2.2–2.3、§14.2 及 silk.html curveSlopes/sampleCurve：端點取相鄰 secant；內點相鄰 secants 變號或其中一側為零時 tangent 為零，否則採 weighted harmonic mean；sample 使用 cubic Hermite；超出 domain 時 clamp 到端點，不 extrapolate。

斜率 builder 先寫入 temporary buffer，全部成功才複製輸出；invalid input／allocation／數值範圍錯誤不留下 partial result。Curve view 是借用資料，不擁有 landmark／value／slope arrays。

## 4. 本次新增：source-backed profile data

新增 src/profile.h 與 src/profile.c，直接由本 branch silk.html 的 profile[] 與 torsoSections[] 抽取資料：

- Leg profile：20 個高度 landmarks，每點四欄 half width、front boundary、horizontal center、back boundary。
- Torso sections：14 個高度 landmarks，每點三欄 width、front boundary、back boundary。
- 最後 torsoMeshTop 依 source 的 navelHeight 4.187、torsoFrameTop +0.170、torsoMeshTop +0.038 推導為 4.395；不是獨立量測點。
- Landmark/value arrays 使用 static const；每個 SilkProfileSet 自己持有 slope arrays。初始化先建 temporary owner，兩組 slopes 都成功後才整體提交。
- getter 每次建立 non-owning SilkCurveView。owner 必須已初始化且在 view 使用期間存活；不能在 view 使用期間重新初始化。owner 不儲存 self pointer，因此可複製；複製後應重新呼叫 getter，避免 view 指向原物件 slope storage。

這些是 source model-space units，不是 SI 人體測量值，亦非經人體測量校準的資料。

## 5. Tests、build graph 與文件更新

- 擴充 tests/math_test.c：加入 profile initialize／getter、20×4 與 14×3 shape、代表性 landmark values、torsoMeshTop 4.395 的精確取樣、超界 endpoint clamp、profile owner copy 及 invalid arguments。
- Makefile 將 profile.c 加入 application/test sources，profile.h 加入 test dependencies。scripts/build.sh 原有 debug/release test → package → PE verify 流程維持不變。
- IMPLEMENT_DETAIL §3.1 增補 profile API contract、owner/view lifetime 與 immutable table 的來源說明；IMPLEMENT_PLAN Stage 2 和 acceptance matrix 納入 profile tables regression；WORK_STATUS append 本次實作與驗證限制；LAST_WORK_REPORT 完整覆寫為本報告。
- WORK_PROMPT 已經具有明確的 startup log gate，沒有再次改動。

## 6. 本次 host test 結果與限制

已執行：
- GCC C11，280 assertions passed。
- Clang C11，280 assertions passed。
- GCC AddressSanitizer + UndefinedBehaviorSanitizer，280 assertions passed。
- GCC -fanalyzer 對 profile.c 無診斷。
- Makefile 的 make clean test，280 assertions passed。
- scripts/build.sh bash -n 通過。

未執行、不可宣稱通過：
- 未以目前 source 執行 MSYS2 UCRT64 debug/release/clean；尚未為 profile.c 產生新的 PE import audit。
- 未重新執行 Windows D3D11 runtime、resize/minimize/device-removed、WARP、shader compilation、screen comparison、GPU timestamp 或 benchmark。
- 尚未實作 arch offsets、body／leg／hosiery mesh、rise stitch graph、briefs、skirt hull/simulation、scene builder、renderer passes、HLSL 或 textures。

## 7. 恢復位置

目前 Stage 1 有最新人工 compile.log（數學／曲線源碼 build 與 PE audit）及 debug.log（FL 11_1 一次正常啟動／關閉）的證據，但 log 未附可核對 source hash，且 release/minimize/resize/device-removed 等驗收仍未齊全。Stage 2 已完成 scalar/vector math、Hermite curve API 與 HTML leg/torso immutable profile tables；尚未完成 body／leg geometry。

下一步先在 MSYS2 UCRT64 對最新 branch 執行 scripts/build.sh debug、release、clean，重新產生能識別 branch commit／source revision 的 compile log 並核對 PE imports；再按 SILK_REF 對應 silk.html source 實作 arch offsets 與 body／leg geometry。
