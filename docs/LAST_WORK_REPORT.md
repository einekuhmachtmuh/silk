# 工作報告：Profile-driven pelvis／leg geometry primitives

日期：2026-12-17  
目標 repository：einekuhmachtmuh/silk  
目標分支：native-d3d11-dev  
本次程式與測試修改完成時的 branch HEAD：`f59ac0f3b9e5db18e2f585e519bcb6e62f58c611`

## 1. 開工文件與工作提示

依 `docs/WORK_PROMPT.txt` 的 session-start 順序，讀取：

1. `docs/WORK_PROMPT.txt`
2. `docs/LAST_WORK_REPORT.md`
3. `docs/WORK_STATUS.md`
4. `tests/debug.log`
5. `tests/compile.log`

其後讀取 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`，並定位本 branch `silk.html` 的 profile、torso、pelvis 原始實作。沒有把 foundation branch 的 C/HLSL 原始碼複製到本次修改。

開工期間 branch 曾由 `5724f58d...` 前進至 `f91bd8fd...`。重新讀取最新 HEAD 後，確認另一個先行提交已新增 `src/profile.h`、`src/profile.c`，以及 profile regression tests；因此本次沒有重做 profile table，而是以該提交為基線繼續實作。

## 2. 開工時的狀態與測試紀錄

### `tests/debug.log`

保存的測試紀錄顯示一次 D3D11 Feature Level 11_1 啟動及正常關閉，R8G8B8A8_UNORM render-target support 為 `0x33fef3f3`，threading caps 為 DriverConcurrentCreates=1、DriverCommandLists=0；shutdown summary 記錄 758 frames。

該次 inherited stderr redirect 被保留，程式明確表示沒有開啟 fallback `tests/debug.log`。CPU metrics 只有 `app.message_pump` 與 `renderer.clear_present`；後者平均 16.4657 ms，不能解讀為 GPU time、完整 frame time 或 FPS。log 未附 source commit／hash，不能確定它對應目前 HEAD。

### `tests/compile.log`

目前 log 記錄的是 250 assertions、當時的 platform files 加 `math.c`／`geometry.c` compile/link、package 與 PE import audit；輸出未發現 MSYS2／MinGW runtime DLL。它沒有 commit SHA／source hash，也沒有編譯最新 profile module，因此不能作為目前 `profile.c` 或本次幾何修改的 UCRT build proof。

前一份工作報告記錄 profile table slice 曾以 host GCC／Clang、ASan／UBSan 及 Makefile test 通過 280 assertions。這是前一提交留下的測試紀錄，本次沒有重新執行，不能延伸成最新程式已通過。

## 3. 本次實作

依本 branch `silk.html` 的 `profile[]`、`torsoSections[])、`torsoSection`、`legCenter`、`halfDepth`、`pelvicSurface`、`halfPelvis`，以及 `SILK_REF.md` §14.2–§14.3.3 的公式參考，新增下列 API：

- `silk_geometry_sample_torso_section`：由 14-point torso profile 取樣 width、front、back。
- `silk_geometry_sample_leg_center`：按 side 計算 leg center，保留左側 stance／bend compensation。
- `silk_geometry_sample_half_depth`：以 profile front/back 邊界計算 half-depth。
- `silk_geometry_sample_pelvic_surface`：實作前／後方向權重、gluteal fold、seat／cheek、groove、sacrum、belly 與 iliac relief。
- `silk_geometry_sample_half_pelvis`：按來源角度映射將左右 chart 映至共同 pelvis surface，並保留角域外的 anterior／posterior closure branch。

特別核對了 profile 四欄語意：原始資料的 horizontal-center 欄位，不等於 `legCenter` 的 z。來源 `legCenter` 的 z 使用 front 與 back 的平均值；本次程式與文件明確保留這個行為。

新函式採 finite input validation、side 僅接受 -1／+1、torso section 要求正 width 且 front > back。函式先建立 local result，全部成功後才更新 caller output；失敗不留下 partial output。中間運算使用 double，輸出仍為 float model-space data。

本次沒有建立 mesh、index buffers、normals、bounds、arch offset lookup、colliders 或 scene DAG；也沒有修改 renderer、HLSL 或 assets。未從 `native-d3d11-foundation` 複製幾何程式碼。

## 4. Regression tests

擴充 `tests/math_test.c`，新增 35 個 assertion checks，涵蓋：

- torso section 的代表性 Hermite sample 及超出 domain 時的 endpoint clamp。
- 左右腿 center 與 half-depth 的數值 fixture。
- pelvic surface anterior／posterior relief。
- half-pelvis 一般角域映射及角域外 closure branch。
- invalid torso section、invalid side、non-finite input，以及失敗時 caller output 保持不變。

依 profile table 的 float32 儲存、Hermite slope float storage 與 double sampling 重新核對新增 fixtures；數值落在 tests 所設容差內。這是獨立數值核對，並非執行 C regression test。

**本次新增的 C assertions 尚未執行。** 容器有 host GCC、Clang、make，但沒有 repository checkout；對 `raw.githubusercontent.com` 的連線因 DNS 解析失敗，無法取得 source clone。環境亦沒有 `MSYSTEM=UCRT64`、`x86_64-w64-mingw32-gcc` 或 MSYS2 UCRT64 路徑。因此本次沒有執行 `make clean test`、GCC／Clang compile、ASan／UBSan、`scripts/build.sh debug`、`release`、`clean`、PE import audit 或 Windows D3D runtime。不能宣稱新增的 35 checks 已通過。

## 5. 修改檔案與文件同步

本次程式及測試修改：

- `src/geometry.h`：新增 section／center types 與 profile-driven geometry API。
- `src/geometry.c`：新增上述五個 evaluator。
- `tests/math_test.c`：新增 35 個 assertions。

文件同步：

- `docs/IMPLEMENT_DETAIL.md` §3.1：新增已落地 evaluator 的責任、資料語意、錯誤與輸出契約；完整公式與數值仍以 `SILK_REF.md` 為準，避免複製第二份常數表。
- `docs/IMPLEMENT_PLAN.md`：Stage 2 與驗收矩陣新增 torsoSection／legCenter／halfDepth／pelvicSurface／halfPelvis fixtures。
- `docs/WORK_STATUS.md`：append 本次實作、修改檔案、測試限制及恢復位置。
- `docs/LAST_WORK_REPORT.md`：依工作提示完整覆寫為本報告。

沒有新增 translation unit，所以 Makefile 的 source list 不需修改。沒有修改 `WORK_PROMPT.txt`、`SILK_REF.md`、`tests/debug.log` 或 `tests/compile.log`。

## 6. Repository diff 與目前邊界

從開始本次程式修改前的 `f91bd8fd0a4be97f268d17fdec251b397b051c27` 比對到文件更新前的 `f59ac0f3b9e5db18e2f585e519bcb6e62f58c611`，branch 前進 6 commits，變更恰為 6 個檔案：`src/geometry.h`、`src/geometry.c`、`tests/math_test.c`、`docs/IMPLEMENT_DETAIL.md`、`docs/IMPLEMENT_PLAN.md)、`docs/WORK_STATUS.md`。已回讀這些修改檔案與最新 branch HEAD，沒有覆寫 profile table 提交或其他並行檔案。

Stage 2 仍未完成。尚缺 arch offsets、thigh surface／adductor／inguinal／gluteal transition、legPoint／legSectionPoint、body／leg skin mesh、hosiery chart topology、rise canonical stitch graph、pelvic saddle、briefs、skirt hull/rest geometry、colliders、attributes 與 scene builder。Renderer、shader／texture、stocking/skirt solver 亦尚未落地。

## 7. 下一步恢復位置

先在可取得最新 checkout 的 host 環境執行 `make clean test`，核對目前 315 assertion checks 是否全數通過；再於 MSYS2 UCRT64 執行 `scripts/build.sh debug` 與 `release`，產生帶 branch commit／source revision 識別的 compile log 並檢查 PE import table。完成後再進入 arch offset lookup 與 source-ordered thigh／leg surface correction pipeline。不可把本次新增 evaluator 描述成完整 pelvis／leg mesh，也不可把舊 compile.log 當成最新 source 的 build proof。
