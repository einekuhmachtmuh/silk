# 工作報告：人工測試紀錄整合與 Stage 2 數學／Profile 基礎切片

日期：2026-12-17
目標分支：`native-d3d11-dev`

## 1. 工作基線與證據來源

本次依目標分支讀取：

- `docs/WORK_PROMPT.txt`
- `docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`
- `tests/debug.log`、`tests/compile.log`（原本 compile.log 不存在，後依使用者提供輸出建立）
- `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`
- `docs/NAMING_CONVENTIONS.md)、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`
- `src/`、`Makefile`、`scripts/build.sh` 的現況與引用關係

本分支既有 C 程式仍是 Win32／D3D11.1 平台 skeleton；主迴圈繪製的是 clear frame，尚無本專案所需的 body、hosiery、skirt scene、shader、材質貼圖、camera picking 或 cloth solver。IMPLEMENT_PLAN 的 Stage 2 是 static scene／CPU geometry，IMPLEMENT_DETAIL §3.1 已列出 math primitives，SILK_REF §14.2 提供 curve interpolation 的語意與公式。

## 2. 人工測試紀錄與原工作提示的缺口

### 2.1 Debug log

`tests/debug.log` 的現有人工紀錄顯示：

- D3D device 啟動成功，Feature Level 為 11_1。
- `R8G8B8A8_UNORM` render-target support flags 為 `0x33fef3f3`。
- Driver threading caps 為 `DriverConcurrentCreates=1`、`DriverCommandLists=0`；immediate context 保留在 renderer thread。
- 正常關閉記錄順序為 close request、main loop exit、renderer cleanup begin／complete、window destroyed、summary、session-ended marker。
- 該次共 853 frames；`renderer.clear_present` 的平均值 16.2347 ms、最小值 0.1493 ms、最大值 19.1839 ms；`app.message_pump` 平均值 1.5065 ms。

此 log 的啟動訊息明確表示 inherited stderr redirect 被保留，fallback `tests/debug.log` 沒有開啟；目前 repository 中的這份檔案因此是被保留下來的測試紀錄，不一定是上述程式啟動時寫入的實際目的地。計時 scope `renderer.clear_present` 只涵蓋 renderer clear／Present 路徑，不是完整 frame CPU time，也不能單獨換算或宣稱 FPS。log 沒有顯示 D3D 初始化或 shutdown error。

### 2.2 Compile log

工作開始時 target branch 的 `tests/` 只有 `debug.log`，並沒有 `compile.log`。因此依使用者在本次提示貼出的命令列、link/package 命令與 PE imports 輸出建立 `tests/compile.log`，並在檔首標註 provenance：這是使用者提供的既有紀錄，不是本次由我執行的 build。

該紀錄包含四個原始 C source 的 GCC compile commands、static link、runtime directories/package copy，以及 PE imports。其結果文字為 `No MSYS2/MinGW runtime DLL imports detected.`。這能記錄當時 skeleton build／import audit 的結果，但未包含可核對的 build hash 或 commit SHA；不能當成本次新增 math／geometry source 已經通過 UCRT64 build 的證據。

### 2.3 WORK_PROMPT 修正

原 `docs/WORK_PROMPT.txt` 只要求工作前讀取 `LAST_WORK_REPORT.md`，沒有要求先閱讀兩份人工 log。已修改為明確 session-start gate：每次工作開始先讀本文件、LAST_WORK_REPORT、WORK_STATUS、`tests/debug.log`、`tests/compile.log`，再按任務讀取 Plan、Detail、SILK_REF 及規範文件。

新增規則也要求辨識 log 的 branch/source 適用性；缺檔、讀取失敗、截斷或無法對應目前 source 時，要揭露限制，不得假設成功或把提示詞中提供的舊輸出說成新測試。另明確規定 timing scope 不得錯誤解讀成 FPS。

## 3. Stage 2 實作：CPU math／profile foundation

依 IMPLEMENT_PLAN Stage 2 及 IMPLEMENT_DETAIL §3.1、§3.8、SILK_REF §14.1–§14.2，本次落地第一個可獨立測試的切片：

| 檔案 | 內容 |
|---|---|
| `src/silk_types.h` | CPU math 用 `SilkVec3` |
| `src/silk_math.h`、`src/math.c` | finite check、clamp、smoothstep、Gaussian weight、Vec3 cross/dot/normalize |
| `src/geometry.h`、`src/geometry.c` | `SilkCurveView`、多欄位斜率建立及 cubic Hermite sample |
| `tests/math_test.c` | 數學及 profile regression tests |

曲線資料採 point-major、column-minor row-major layout。斜率依 SILK_REF 使用端點 secant；內點若相鄰 secants 變號或為零，tangent 設為零，否則採 weighted harmonic mean。Sample 使用 cubic Hermite；domain 外回傳端點而不 extrapolate。計算以 double intermediate 執行，輸入、landmark 次序、欄位與結果均作有限值／範圍驗證。

斜率建立先寫入 temporary buffer，全部成功才複製到輸出；失敗不留下部分斜率。Curve sample 的失敗路徑不寫入 result。這些 API 契約已補入 `IMPLEMENT_DETAIL.md` §3.1。採用 `silk_math.h` 而非自訂 `math.h`，避免與 C 標準函式庫標頭同名衝突。

## 4. Build graph 與測試整合

- Makefile 將 `src/math.c`、`src/geometry.c` 加入 app source list，將 `-lm` 加入連結選項。
- 新增 `math_test.exe` 與 `make test` target，測試程式以嚴格 C11 warnings 編譯。
- `scripts/build.sh debug` 與 `release` 均先執行 regression tests，再 package 並執行既有 PE import audit；原本 MSYS2 UCRT64／x86_64 MinGW target guard 保留。
- 更新 `IMPLEMENT_PLAN.md` Stage 2 的驗收表述，納入 scalar/vector edge cases 與 profile interpolation tests。
- 更新 `IMPLEMENT_DETAIL.md` §3.1，描述曲線 view 的資料 layout、lifetime、失敗與輸出語意；沒有重複 SILK_REF 的公式資料。

## 5. 本次實測與尚未完成的驗證

### 已執行

- Linux host GCC：`-std=c11 -O2 -Wall -Wextra -Werror -Wstrict-prototypes`，250 assertions passed。
- GCC AddressSanitizer／UndefinedBehaviorSanitizer build：250 assertions passed，未觀察到 sanitizer diagnostic。
- Clang host build：250 assertions passed。
- 以完整 Makefile `test` target 本機重建並執行：250 assertions passed。
- `scripts/build.sh` shell syntax check（`bash -n`）通過。
- 修改後的 WORK_PROMPT 與 compile.log 已由 GitHub 讀回確認；Makefile、build script 及新增 C／header／test files 亦已讀回確認。
- 既有文件的原章節順序保留；Plan 只更新 Stage 2 摘要，Detail 只補充 §3.1 的實際 API layout／error contract。

### 未執行，不得宣稱通過

- 本次環境沒有 MSYS2 UCRT64／Windows SDK／D3D11.1 runtime；沒有重新執行 `scripts/build.sh debug`、`scripts/build.sh release`、Windows PE import audit 或 native executable。
- 新增的 math／geometry source 尚未以目標 UCRT64 toolchain 編譯連結；現有 `tests/compile.log` 是先前使用者提供的 skeleton build 紀錄。
- 尚未建立 body／leg／hosiery／rise／briefs／skirt geometry、collider、camera、picking、renderer scene/shader/assets、stocking/skirt physics。
- 尚未有 scene numerical regression、D3D11 WARP test、GPU timestamp、畫面比對或 benchmark。

## 6. 恢復位置與下一個工作切片

目前可以確認的狀態：

- Stage 1 platform skeleton 已有使用者提供的 debug build／PE audit 記錄，且 `tests/debug.log` 有一次 Feature Level 11_1 的實際 D3D runtime 啟動及正常 shutdown 紀錄；但這些紀錄未附 source commit/hash，且未涵蓋所有 Stage 1 acceptance（例如 minimize、resize、device-removed、release package）。
- Stage 2 已完成第一個 CPU math／profile foundation 切片及 host regression tests，尚未完成 geometry。
- 下一個合理切片是依 SILK_REF 的 profile／body／leg geometry evaluator 契約建立 immutable geometry data，先以 profile landmarks 與固定 sample fixtures 做數值對照；再擴充至 body／leg mesh，而不是先匯入 foundation branch 的 scene 或 renderer 原始碼。

本次結束時仍須在使用者的 MSYS2 UCRT64 環境執行最新的 `scripts/build.sh debug`，檢查新增 source 的 warnings/link/runtime imports；只有該結果更新後，才能把這個實作切片標記為目標工具鏈通過。
