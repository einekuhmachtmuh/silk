# Native D3D11 逐函式實作規格

文件職責：定義逐函式／資源／資料 owner／錯誤處理／同步與驗收契約；不作逐次 source-change 日誌。  
目標 branch：`native-d3d11-dev`；起始來源為 `main`。  
本文件定義函式責任、輸入輸出、資料擁有權、錯誤路徑及驗收條件。實作前仍須重讀 `SILK_REF.md` 對應段落與 `silk.html` 原始碼。當前完成狀態見 `WORK_STATUS.md`；逐次 source-change 與歷史驗證紀錄見 `WORK_LOG.md`。

## 0. 共通契約

### 0.1 語意來源

- 使用者固定的 scope／互動契約及 `HOSIERY_PHYSICS_ROADMAP.md` 的物理目標優先於 HTML。HTML source 只描述 legacy scene／solver／shader 行為，不定義新 constitutive model。
- `SILK_REF.md` 保存 HTML 的描述性 source audit；本文件保存現有／目標 native 函式契約。遇到 legacy source formula 時，應標明其 provenance 與用途，不因記錄在此處就把它升格為物理規範。
- foundation branch 的既有 C/HLSL 函式不是本 branch 已存在的 source。下列簽名是建議的目標介面，正式落地時以實際 header / build graph 為準。

### 0.2 座標、單位與數值

1. 所有來源幾何／solver 數值皆為 model-space units；不是 SI 公尺、毫米或真實布料應力。模型 y 是高度軸，前後方向使用 z。
2. 靜態 rest geometry、當前可見位置、normal、stretch、solver displacement／velocity 必須分開管理。normal、bounds、strain 均是位置或狀態的衍生資料，更新順序不能錯置。
3. body、legs、briefs、stockings、skirt 的 local geometry 使用同一 body-local frame。Ray hit 先在 world space 取得，再轉 body-local；方向向量只乘 inverse rotation，不套用 translation。
4. 所有來自滑鼠、計時器、檔案、GPU query 或外部 API 的數值皆需檢查 finite／range。固定來源 landmark 有效，不代表 C 外部輸入可略過驗證。
5. 零向量正規化須定義為零向量保持零；除非呼叫端明確要求 fallback，不能任意替換成 +Z 或其他方向。這對未被 triangle indices 引用的 grid vertex 特別重要。
6. C／HLSL 共用結構要核對欄位 offset、stride、alignment、packing；命名相同不代表 ABI 相同。以 `_Static_assert` 及 shader regression 驗證。
7. C 自有函式使用 `silk_<module>_<verb>_<object>`；型別使用 `SilkPascalCase`；local／parameter／member 使用 `lower_snake_case`；巨集與 enum member 使用 `SILK_UPPER_SNAKE_CASE`。Win32／D3D 外部 API 名稱不可改。

### 0.3 固定執行參數

| 項目 | 固定值／規則 | 來源性質 |
|---|---|---|
| Hosiery dye | 黑色，RGB source 基線約 (0.092, 0.091, 0.098) | silk.html shader |
| Denier | 120 | 專案覆寫 |
| Elastic | 65 | silk.html 原始預設並由專案固定 |
| Skirt style | 0（HTML 預設） | silk.html 原始預設並由專案固定 |
| Hosiery grid | U=128、V=140 | silk.html / SILK_REF |
| Rise bridge | 8 bands | silk.html / SILK_REF |
| Fixed step | 1/90 s | silk.html |
| Display dt cap | 0.055 s | silk.html |
| Camera yaw | unrestricted | 專案要求 |
| Camera pitch | unrestricted; no functional clamp | 專案要求，需使用穩定 orientation basis |
| Right mouse | camera right/up pan | 專案覆寫 HTML orbit |
| Left mouse | stocking drag; skirt hit reserved for a future independent skirt-drag state; all other regions outside hosiery/skirt rotate | 專案要求與 native current input mapping |
| Tears/holes | not implemented | 專案排除 |

120D 的 base coverage 計算是來源 shader 的 visual heuristic：

$$b=0.246+0.0060(120)=0.966$$

不得把 0.966 寫成實測孔隙率或「96.6% 真實纖維覆蓋率」。參考研究指出 denier 不能單獨決定成品透光率；材料成分、filament count／DPF、knit gauge、course/wale、stitch length、伸長狀態與整理工序均影響外觀。沒有產品 COA／顯微影像／受控光學測量時，這些參數應標示為 empirical 或 uncalibrated。

### 0.4 實作階段與本文件索引

`IMPLEMENT_PLAN.md` §12 是專案階段與完成閘門的概括表，§12.1 是函式級 call-flow 圖；本節只提供 Plan 階段到逐函式規格的定位，不複製 Plan 的工作說明，也不在此重述公式。函式呼叫次序、條件路徑與 display／fixed-step 分界以本章 §8.2 為準。

| Plan 階段 | Detail 定位 |
|---|---|
| 0. Geometry／source inventory | §§0.1–0.5、§3；body／leg／rise source anchors 見 SILK_REF |
| 1. Visual／literature priors | TIGHTS_SHADER_TO_REAL.md §10；geometry extraction 見 §2.8 |
| 2. Intrinsic material rest | §2.8；target material schema 由 HOSIERY_PHYSICS_ROADMAP／TIGHTS_SHADER_TO_REAL 定義 |
| 3. Build-time worn-equilibrium bake | §2.8、§8.2.1 |
| 4. Target runtime solver | §§4.6–4.11；目前 function 仍是 legacy baseline，target solver 未實作 |
| 5. Runtime contact／garment integration | §§4–5、§8.2.2–8.2.6 |
| 6. Optical／appearance | §§7.9–7.10.8；視覺 priors 見 TIGHTS_SHADER_TO_REAL.md §10 |
| 7. Acceptance／profiling／release | §§3–10 |

若 Plan 階段與單一函式細節看似衝突，先按 WORK_PROMPT、HOSIERY_PHYSICS_ROADMAP 與 IMPLEMENT_PLAN 的優先序判斷目標；再閱讀本 branch silk.html 與 SILK_REF.md 確認 legacy 行為及相依影響。不得以 legacy formula 反向覆蓋已批准的物理模型方向；foundation branch 的 native code 只可用於對照資料布局、排程或測試經驗。第一輪材料數值採 TIGHTS_SHADER_TO_REAL.md §10 的 VISUAL_PRIOR／LITERATURE_PRIOR，而不是等待完整量測；這些值在實作與畫面擬合期間仍須標示 uncalibrated。


### 0.5 Legacy hosiery solver 與 target-model reference 的界線

目前 `silk_stocking_step_cpu_reference` 的 spring／coupling／damping、patch displacement、radial／face correction 與 release path 依 HTML-derived model 建立。它是可執行的 **legacy solver baseline**，可用於舊行為 A/B、互動 regression、差異診斷及作為 prototype 起點；函式名稱中的 `reference` 不代表其參數已由真實褲襪材料校準。

新 hosiery constitutive model 應另立 target-model state、材料參數 schema、CPU reference 與 regression。新模型可改變 node／element state、mass representation、integration、constraint／contact 與 derived strain，只要保留明確固定的 scene／interaction／platform contract，並通過 HOSIERY_PHYSICS_ROADMAP 的 material、numerical、contact 與 appearance acceptance。

`silk.html` 的 `physics(dt)`、`targetFromVector`、scalar stretch 及 `hosiery.hlsl` 的 denier-derived `baseDensity=0.966`／hand-authored reflection 都應保留為 legacy baseline 描述，不可直接當作真實 stress、material density、porosity、opacity 或 calibrated BRDF。HTML 150-step captures 只驗證指定 trajectory 的 repeatability；它們不是新模型的物理 ground truth，也不是修改 solver／material model 的前置 gate。

## 1. 啟動與 Win32 application

### 1.1 `WinMain` — process entry

責任：建立 `SilkApp`，建立 diagnostics，設定 executable directory，初始化 scene、window、renderer，啟動 message/frame loop，最後依反向擁有權順序清理；HWND 必須晚於使用它的 swap chain／renderer resources 銷毀。

必要順序：
1. Debug build 初始化 console/stderr/log；release 不建立 profiler。
2. 取得 executable absolute path，將 current directory 或所有資源路徑固定至 executable directory。
3. 檢查同目錄 `shader/`、`textures/` 存在；錯誤訊息列出完整期望路徑。
4. 建立 CPU scene data；scene build 失敗立即走統一 shutdown。
5. 建立 window，建立 D3D11.1 renderer。
6. 啟動 QPC clock，執行 message pump 和 frame scheduler。
7. renderer destroy（釋放 RTV、swap chain、context、device）→ 若 HWND 仍有效則 DestroyWindow → scene destroy → debug summary／flush／close。WM_CLOSE 只提出 shutdown request，不得在 WindowProc 提前 DestroyWindow；如此才能讓 renderer 先於 HWND 釋放。

禁止把大量 scene／renderer 工作寫入 WindowProc；WindowProc 僅更新 app state 或執行最小必要 resize/focus/capture 操作。

### 1.2 `silk_win32_create_window`

輸入：`HINSTANCE`、初始 client size、window style。輸出：HWND 或明確錯誤。註冊 window class、建立視窗、設定 user data、顯示視窗。每一個 Win32 API 失敗應記錄 API 名稱與 `GetLastError()`；不得只回傳 NULL。

### 1.3 `silk_win32_window_proc`

處理 WM_NCCREATE、WM_SIZE、WM_MOUSEBUTTONDOWN/UP、WM_MOUSEMOVE、WM_CAPTURECHANGED、WM_KILLFOCUS、WM_SETFOCUS、WM_MOUSEWHEEL、WM_KEYDOWN、WM_CLOSE、WM_DESTROY。

- 左鍵與右鍵狀態互斥管理；不要把布料拖拉、orbit、pan 共用一個含糊 boolean。
- 左鍵開始時先做 nearest-hit pick；只有有效 hosiery hit 才建立 pull patch。沒有 hit 才開始 orbit；被 skin／briefs 擋住的 hit 不可穿透。
- 右鍵 down 設定 pan anchor 並 SetCapture；move 以 camera right/up 更新 focus；`WM_RBUTTONUP` 結束 pan。`WM_KILLFOCUS`、`WM_ACTIVATEAPP(FALSE)`、`WM_CANCELMODE`、`WM_CAPTURECHANGED`、close／destroy 與 shutdown 視為左、右鍵同時 release：分別執行兩個 owner 的結束轉移，再釋放共用 capture。
- Resize 將尺寸標記 dirty；不要在 WindowProc 重複建立整套 D3D resources。renderer resize 在安全 frame boundary 執行。
- WM_CLOSE 只提出 shutdown request：設定 `app->running=0` 並 `PostQuitMessage(0)`，不得在 WindowProc 內呼叫 DestroyWindow。HWND 仍是 swap chain 的視窗 owner；應由 WinMain 在 renderer／swap chain cleanup 完成後才 DestroyWindow，避免先銷毀 HWND、後釋放依附它的 renderer。WM_DESTROY 再次清除 running 並 PostQuitMessage；message pump 在每次 Dispatch 後檢查 running，不能在關閉後繼續渲染。確保 shutdown summary 只輸出一次。
- WM_CONTEXTMENU／右鍵 context menu 必須抑制。

### 1.4 `silk_win32_set_executable_directory`

取得 exe path、截取所在資料夾、設定工作路徑。路徑 buffer 長度、Unicode conversion 與 truncation 都要檢查。驗證單數 `shader/` 及 `textures/`；不能把 source `shaders/` 當 runtime folder。

### 1.5 `silk_app_update`／`silk_app_shutdown`

`silk_app_update` 將已取樣 input state 轉換為 camera／stocking state，不直接發出 GPU draw。shutdown 統一結束 active drag、release pointer capture、停止 jobs、釋放 renderer 與 scene。重複呼叫 shutdown 應安全。

## 2. Diagnostics、人工 debug 與 jobs

### 2.1 `silk_debug_initialize`

僅在 `SILK_DEBUG` 定義時編譯有效。先檢查 CRT `stderr` 的 OS handle：若 `GetFileType` 回報 `FILE_TYPE_DISK` 或 `FILE_TYPE_PIPE`，即視為呼叫端提供的外部 redirect，記錄提示後跳過 `AttachConsole`／`AllocConsole`，避免 console attach 更換 process standard handles。Microsoft 的 `GetStdHandle` 文件說明，AttachConsole 可能替換標準 handles；只有符合 `STARTF_USESTDHANDLES` 的啟動條件時才保留原值。若沒有 disk／pipe redirect，才嘗試 `AttachConsole(ATTACH_PARENT_PROCESS)`，失敗再嘗試 `AllocConsole()`；只有 CRT `stderr` handle 無效且已取得 console 時才以 `freopen("CONOUT$", ...)` 接上 console。取得 executable directory 後再決定 log destination：若 `stderr` 已明確重導向，直接使用 inherited stderr 並略過 fallback file；否則建立 executable-adjacent `tests/debug.log`。任何 log 開啟失敗都提示實際錯誤並繼續執行，不可因此中止 app。相關 API：[`_get_osfhandle`](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/get-osfhandle)、[`GetFileType`](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfiletype)、[`GetStdHandle`](https://learn.microsoft.com/en-us/windows/console/getstdhandle)、[`STARTUPINFO`](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-startupinfoa)。

### 2.2 `silk_debug_log`、`silk_debug_record_cpu`、`silk_debug_record_gpu`

- log 欄位至少包含 monotonic timestamp、thread id、module、event、狀態值及錯誤碼。
- CPU timing 用 QPC，累計 count/min/max/mean/total。
- Debug source 已建立 8-slot `TIMESTAMP`／`TIMESTAMP_DISJOINT` ring；每個有效 render frame 最多 Begin／End 一個 disjoint query，並延後至少 3 個 frame 才開始 poll。
- `GetData(..., D3D11_ASYNC_GETDATA_DONOTFLUSH)` 只在 renderer-owning immediate-context thread 每 frame 輪詢 oldest slot 一次；`S_FALSE` 保留 slot 等下次輪詢，不 busy-loop、不呼叫 Flush、不做同步等待。Disjoint／zero frequency 樣本丟棄。
- `ID3D11Query *` 是 renderer 持有及 CreateQuery／Release 使用的具體介面；D3D11 `Begin`／`End` 與 `GetData` 的參數型別是基底 `ID3D11Asynchronous *`。C 不會像 C++ 一樣自動執行 derived-to-base interface pointer conversion，因此呼叫處明確轉型；不改變 COM ownership 或 query lifetime。
- `renderer.scene_draw_gpu` 量測 main back-buffer clear 與 opaque／skin／hosiery draw region，排除 yarn-shadow caster 與 `Present`；`renderer.yarn_shadow_gpu` 只在 dirty yarn-shadow pass 實際重繪時記錄，不把 cache hit 假報為 0 ms draw。
- Query initialization failure disables the GPU profiler while preserving renderer operation; query errors stop further polling, and Release creates no query objects or profiler callbacks. The latest Debug runtime log confirms successful profiler initialization and two GPU metric series; explicit hardware fault-injection coverage remains a separate failure-path acceptance item.

### 2.3 `silk_debug_write_summary`／`silk_debug_shutdown`

在 window close 或 fatal shutdown 輸出一次結算。總結各 CPU/GPU scope、GPU query dropped／error、錯誤事件、frame／substep 數、最大 patch/node count、collision correction、upload bytes。GPU summary 另列 count／average／min／max／total；renderer shutdown 時先 ClearState，再釋放 query COM owners，未完成 slot 計為 dropped，不為了取得最後樣本而等待。先 flush log，再關閉 file/console handle。重複 shutdown 不可重複 free 或重複輸出 summary。

人工 log 預設固定為 executable directory 下的 `tests/debug.log`。若呼叫端已把 `stderr` 明確重導向，該 redirect 是本次啟動的 log path override：保留 inherited handle 並不另開相對路徑 fallback file；否則建立並追加至 executable-adjacent `tests/debug.log`。若 fallback 目錄或檔案不可寫，stderr 提示實際錯誤，不可靜默改寫到不明路徑。shutdown marker 無論使用外部 redirect 或 fallback file 都應輸出；先 flush，再關閉程式自己開啟的 file handle。重複 shutdown 不可重複 free 或重複輸出 summary。

### 2.4 `silk_jobs_init`／`silk_jobs_parallel_for`／`silk_jobs_wait`／`silk_jobs_shutdown`

本 branch 已有可同步 join 的 CPU worker pool，API 位於 `src/jobs.h`／`src/jobs.c`：

- `silk_jobs_init(0)` 依 logical processor count 設定 worker 數（processor count 減一、最少 1、最多 8）；非零參數可指定背景 worker 數。Pool 在 `WinMain` 的 scene build 前初始化，初始化失敗不阻斷 app，所有範圍工作改走 caller-thread fallback。
- `silk_jobs_parallel_for(N, grain, callback, context)` 以半開區間把 N 個元素分配給背景 workers 與呼叫者 thread；呼叫者本身亦執行一個 partition。每個 range 只覆蓋一次、範圍不重疊，並在返回前等待所有已提交／inline 工作完成。grain 為 0 時視為 1；partition 數不超過 floor(N/grain)，因此每個 range 至少有 grain 個元素；工作量不足以形成兩個 range 時直接在 caller thread 執行。
- Queue 是 capacity 128 的 bounded ring；worker 上限 8。Queue 無法接受某個 range 時，該 range 改由 caller thread 執行，已排入 queue 的工作仍會 join。任何 callback 回報失敗都會令整個 batch 回傳 false，但不會提早釋放 stack context 或放任其他 ranges 在 owner cleanup 後繼續寫入。
- `silk_jobs_wait` 等待 queued 與 running worker jobs 都歸零；`silk_jobs_shutdown` 在 app owner 停止提交後等待 idle、通知 worker 結束、join 並 close handles，再刪除 synchronization objects。Main 在 renderer destroy 後、scene memory 釋放前 shutdown；所有 dispatch 都是 synchronous，因此正常呼叫返回時沒有 outstanding batch。
- Callback 只處理 CPU memory；不呼叫 D3D11 immediate context、renderer、Present 或 GPU query。Callback 不得巢狀呼叫 `parallel_for`、`wait` 或 `shutdown`；App owner 不得與 dispatch 同時 shutdown pool。每個 callback 必須自行驗證 context 與 range bounds，並只寫入自己的 output range。

`tests/jobs_test.c` checks uninitialized-pool serial fallback, partition remainders, callback-failure completion barriers and post-shutdown fallback using per-element atomic visit counts. It is included in `make test`; the latest Debug regression aggregate passes as recorded in `WORK_STATUS.md`, while the manual log does not publish a separate assertion breakdown for this fixture.

不把 D3D11 immediate context 傳給 worker；所有 immediate-context submission 仍由 renderer-owning thread 執行。此 pool 是專案的 CPU execution core，不是 GPU queue，也不代表所有 solver pass 均可平行化。

### 2.5 初始化工作 DAG：silk_scene_build_geometry

worker pool 不代表把整個 scene build 丟入背景執行緒。先定義 immutable inputs、每個 job 的唯一 output owner 與依賴 barrier；第一個正確版本採保守 DAG：

1. **Caller-thread immutable preparation。** 初始化共用 math、arch offsets、profile landmarks／slopes、scene configuration 與固定 lookup。此階段完成前，body、leg 或 hosiery jobs 不可讀取未完成的表格。
2. **左右 side 的獨立建置工作。** `silk_scene_build_side_range` 以 side index 分派 `-1` 與 `+1`；每個 range 在自己的 `leg_skin[side]` 與 `stockings[side]` slots 建立該側 leg skin、hosiery chart 與 source-mapped rise bridge bands。兩側只讀已完成的 immutable profiles／arch offsets／course map，寫入不同 mesh owners；不在此階段建立跨 chart canonical rise graph、pelvic saddle 或 briefs。
3. **Join barrier。** 等待兩個 job 都完成後才讀取其輸出。若 submit 失敗，先 wait 已提交的工作，再由 caller thread 執行未提交的工作；不可在 job 尚寫入 scene 時對同一 output 啟動同步 fallback。
4. **跨 chart stitching。** Rise bridge bands 已由 hosiery chart builder 建立；barrier 後呼叫 `silk_geometry_build_rise_stitch_graph`，依完成的 rest positions 建立 canonical identities、copies、adjacency、incident faces 與初始 joined normals。不得把 UV seam copies 直接焊接成單一 render vertex。
5. **支撐幾何。** 先呼叫 `silk_geometry_build_pelvic_saddle_mesh` 建立 pelvicSaddle，再建立 fitted modalBriefs；briefs 的 fitted surface 會讀取已完成的 skin／saddle／hosiery 支撐資料，因此不可提早執行，也不可把 saddle 同時列為 body job 的輸出。
6. **Skirt dependency chain。** 以已完成的 legs、hosiery 與 briefs liners 建立 dressHull（分開保存 base／hanging／transient contact fields）；再由 hanging hull 建立 fitted skirt rest mesh、pile／hem／waistband、simulation nodes／links、render-to-simulation map，最後執行 208 個 1/90 s gravity pre-roll steps 並保存 calm pose。
7. **Derived scene data。** 建立 pose rows、leg radial colliders、rest-wale／rise attributes 與其他 shader lookup；其輸入 mesh、pose baseline 及 canonical stitch graph 必須已完成。現況 `silk_geometry_build_leg_colliders` 將左右 radial collider 建置分配到兩個 disjoint outputs；其他仍依賴 shared reductions 或跨 chart graph 的 derived fields 保持序列。
8. **Completeness gate。** 檢查必要 mesh、particle、collider、stitch、skirt simulation、mapping、資產描述與計數；通過後才允許 renderer 建立 GPU buffers／views／states。任何前置 job 或建置階段失敗都禁止依賴階段執行，並保留可由 scene_destroy 回收的 partial state。


#### 本 branch 已落地的 CPU geometry owner

`SilkSceneGeometry`（`src/scene.h`）將 CPU owners 聚合為單一生命週期。Main 在 scene build 前初始化 worker pool；`silk_scene_build_geometry`（`src/scene.c`）仍由 caller thread 控制 phase order，但 profile／arch／course lookup 與 torso yoke／abdomen skin 先完成，左右 side 的 leg skin＋hosiery chart 由 `silk_jobs_parallel_for` 分區建置，join 後才建立 canonical rise graph → pelvic saddle → fitted briefs → skirt collision hull → skirt rest geometry → 208-step skirt simulation initialization；最後 bilateral leg radial colliders 亦以兩個 disjoint side outputs 平行建立。Pool 未建立時所有這些 ranges 同步執行，builder 的依賴次序不變。

`silk_scene_validate_geometry` 驗證目前聚合範圍：cropped torso 的 yoke／abdomen mesh counts、positions／normals／UV、indices 與 height_above_band；左右 leg／stocking arrays、finite values 及 index ranges；rise graph CSR ranges／chart references；skirt hull 與 rest-mesh counts；render-to-simulation 四權重及 node IDs；skirt simulation arrays／neighbor／constraint references；以及雙腿 collider 的 row／radial data。建置使用 temporary aggregate；任一階段失敗即逆序銷毀，不改寫呼叫者輸出。`SilkSkirtSimulation` 借用 rest geometry，aggregate 移交到呼叫者位址後會重新綁定該 pointer，確保 owner lifetime 指向最終 scene 成員。

此 owner **不等於完整 runtime scene**：CPU scene geometry 仍只包含專案指定的 cropped torso yoke／abdomen skin，並非完整 upper-body／full-body skin。Scene builder 已依 DAG 建立 bilateral leg skin／hosiery charts、rise graph、pelvic saddle、briefs、skirt rest／simulation owners 與 colliders；runtime 已接入 current-position hosiery picking、ordinary／rise patch、Win32 drag、CPU stocking solver／release settling、contact→skirt fixed-step、post-substep derived-data、skirt dirty flush／dynamic outer／hem VBs、body reflex／pull-swing／body transform，以及 skin／hosiery／briefs／skirt／torso material passes 與 intact-yarn shadow。Picker 的 body／briefs／saddle 與 waistband blocker 仍使用 rest geometry；picker 仍逐 triangle scan，未建立 BVH/refit。Completeness validation 只涵蓋 CPU owners，renderer resource validation 另由 renderer 建立時執行；完整視覺與數值 acceptance 仍按 `WORK_STATUS.md` 列出的項目判定。


每個 range context 的生命週期必須延續到同步 barrier 完成；stack context 不可提早離開作用域，任何 scene／mesh／profile／collider／stitch buffer 在完成前不可 free 或 realloc。callback 只回傳成功／失敗旗標；批次失敗時呼叫端不得 publish staging outputs，且仍須等待其餘 ranges 結束。foundation 的 jobs source 與文件僅作為 queue／worker lifecycle 的設計參考；dev branch 的 API、ownership、partition granularity 與實際 callback 均依本分支需求重新設計。

#### 本 branch 已接通的 ranges 與保留的 serial phases

- Scene：左右 side 的 leg skin／hosiery builders；rise stitch graph 僅在兩側 join 後執行。Bilateral leg radial colliders 也分側建置。
- Stocking：ordinary leg patch 與 canonical rise patch 的第一個 velocity／force pass 以舊 displacement snapshot 讀取鄰點、各 node 只寫自己的 velocity；同步 join 後才進入 serial integration、collision projection、face correction 與 rise-copy fan-out。
- Stocking derived data：左右 chart 的 normals／bounds 寫入各自 staging buffers；跨 chart joined-rise normals、stretch propagation、finite validation 與 final commit 維持 serial。
- Skirt：render-to-simulation mapping、simulation-to-render vertex interpolation、panel separation 的 final column pass、hem-facing vertex mapping 以 disjoint ranges 執行；各 phase 之間有 synchronous barrier。
- 目前不平行化：stocking face correction 的 shared-vertex rounds、stocking collision／canonical copy fan-out、contact-field max deposit／clear、skirt Verlet in-place integration、三輪 in-place PBD、shared-vertex normals、periodic normal seam reduction、edge-shadow bins/reduction。這些工作不是因為 worker pool 已存在就自動安全；要另做 read/write-set、order-preservation 與 numerical regression 才能調整。

### 2.6 Runtime 工作切分與 barrier

worker 僅處理 CPU memory。每個 task 必須先定義輸入 snapshot、唯一輸出範圍及完成條件；不得讓兩個 worker 同時改寫同一 vertex、particle、stitch node、constraint endpoint 或 contact cell。大型連續陣列使用半開區間分割：

$$begin_k=\left\lfloor\frac{kN}{K}\right\rfloor,\qquad end_k=\left\lfloor\frac{(k+1)N}{K}\right\rfloor,\qquad 0\leq k<K$$

其中 N 是元素數量、K 是實際提交的 partitions；每個工作只寫 [begin_k,end_k)，因此各工作範圍不重疊且聯集為 [0,N)。不得用每粒子一個 job；K 以 worker 數量及量測到的工作粒度決定，避免 queue／lock／wake overhead 大於工作本身。

可採用的 CPU partitions 與限制：

- Geometry grid：先完成 immutable profile／shared lookup；對不同 row 或 vertex range 寫入預先配置的 disjoint vertex slots。Index buffer 也必須先算出每個 cell 的固定 offset，不能讓 workers 同時 push 到同一個 vector。若需要 skip triangles，先做 count/prefix-sum，再各自寫入固定區段。
- Leg collider：所有輸入 surface 完成後，每個 height row 寫自己的 collider row；相鄰 row interpolation 只能讀 immutable geometry，不能讀尚未 commit 的其他 row。
- Stocking per-node force/integration：把 neighbor coupling 所需的舊 displacement／velocity 視為同一 substep snapshot；先計算各 node 的 force 或 coupling term，再以 disjoint output slots 寫 next state。commit barrier 前不可讓任何 node 讀到部分更新的新 state。shared rise stitch 必須以 canonical shared ID 更新一次，再將結果 fan-out 至兩腿 chart copies。
- Contact deposit：它是 max reduction 而非加法。每個 worker 使用自己的 contact scratch field；所有 deposit 結束後逐 cell 做 deterministic max reduction，並同步 periodic seam，barrier 完成後 skirt 才能讀取。
- Skirt render mapping／flush：每個 render vertex 的四個 simulation IDs/weights 是唯讀映射，position 可由 disjoint vertex ranges 計算；完成後才能進入 panel separation。若 panel angle 已預先完成，各 column 的頂點更新可再分區；normal generation 必須另設 face-normal 與 vertex-gather 階段，不能多 worker 對 shared vertex 同時累加而沒有明確 reduction。
- Texture generation：獨立 tile 可分開生成；同一張圖的覆蓋筆劃若彼此重疊，像素 blend 是次序相依，不能任意分批後同時寫入。brushed-wool 的 17,500 strokes 依固定 RNG stream 與 stroke order 合成；未建立可重現的 partition／ordered-composite 前維持單 worker。
- WIC decode：若移到 worker thread，每個 thread 必須先完成自己的 COM apartment 初始化並在該 thread 配對 uninitialize；CPU decode 結果可交給 renderer thread，但 D3D resource/context 操作仍由 renderer owner 執行。

silk_stocking_correct_patch_faces 保留來源指定的 AB、AC、AD、ABD、ACD samples、最多三輪及 row-major dependency。只有 graph coloring／wavefront 已證明同 wave 不共享 vertices、且相鄰 wave 保留原順序時才能併行。silk_skirt_step_cpu_reference 的三輪 in-place PBD constraints 是 serial reference；同一 pass 的 link projection 會讀寫共享 endpoints，不能直接 parallel-for。把 solver 換成 Jacobi ping-pong、改 constraint order 或改成不同 wave schedule 都是演算法變更，必須逐 fixed-step 比對，不是單純效能優化。

### 2.7 Worker pool budget、失敗與生命週期

以 foundation 的 worker pool 作設計參考：queue capacity 128、worker 上限 8、預設 worker 數為 logical processor count 減一且最少 1；正式值仍須依目標機器及 CPU profiling 校準。Pool 未初始化、worker 未成功建立、工作量低於 grain 或 queue 拒絕單一 range 時，`silk_jobs_parallel_for` 由 caller thread 執行對應 range；不可丟棄工作後仍標記 scene success。Callback 失敗會被 batch 記錄，其他 ranges 仍全部完成，最後由 caller 收到 false 並中止 publish／依賴階段。

worker 在 lock 內只 dequeue、更新 queued/running、讀寫 stopping；callback 必須在 lock 外執行；callback 返回後再在 lock 內減少 running 並喚醒 idle waiter。idle 條件是 queued=0 且 running=0，不是只有 queue 空。shutdown 只可由 app owner 在停止新 dispatch 後呼叫；先等待 queued/running 歸零，再標記 stopping、喚醒 workers、join、close handles，最後刪除 synchronization objects。Worker callback 不得遞迴 dispatch、wait 或 shutdown，否則可能使所有 workers 等待包含自己的 batch 而 deadlock。

D3D11 immediate context、swap chain、Present、render targets、GPU query ring 與所有 draw／dispatch command 只由 renderer owner thread 操作。不要把 ID3D11DeviceContext 指標交給 jobs。即使日後建立 deferred context，也必須逐一核對裝置支援、資源 creation flags、command-list state restoration 與 driver 效能；未取得數據前，workers 只產生 CPU data，不建立第二套隱含 GPU command stream。

設計參考：[foundation src/jobs.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/jobs.c) 與 [foundation src/jobs.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/jobs.h)。目前 dev implementation 為 [src/jobs.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/jobs.c)、[src/jobs.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/jobs.h)，並以 [tests/jobs_test.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/jobs_test.c) 驗證 range coverage、failure barrier 與 fallback。


### 2.8 Hosiery intrinsic metric 與 build-time bake

本節區分已接入 source 的 Stage 2 metric intermediate 與仍屬 planned 的 Stage 3 worn-equilibrium bake。**目前沒有 target anisotropic shell/contact solver、worn_rest_v1.bin loader 或 runtime baked-garment owner；不得把 Stage 2 中介產物當成穿著平衡結果。** 數值先驗以 TIGHTS_SHADER_TO_REAL.md §10 為準。

#### Stage 2 intrinsic metric intermediate（source implemented；目前 production geometry bake blocked；目標機驗證 pending）

- Source owner：`src/hosiery_intrinsic.h`、`src/hosiery_intrinsic.c`；CLI/build owner：`tools/hosiery_intrinsic_bake.c`。它只消費現有兩個 `SilkStockingMesh` 和 `SilkRiseStitchGraph`，重用 `silk_profile_initialize`、arch-offset、tights-course-map、stocking geometry 與 rise graph 的 production evaluator；不複製 `silk.html` 或 foundation branch 的 geometry。
- Failure diagnostics：`silk_hosiery_intrinsic_build_ex` 與 `silk_hosiery_intrinsic_validate_ex` 回傳 failure code、chart、vertex／element／rise-record index；element build failure 另保存 failing triangle 的 position、UV、UV edge vectors、3D support area、body/rest metric 與 centroid y。每個 element 開始時先清除前一個 triangle 的數值，尚未計算的欄位標記為 NaN，避免錯把前一個成功元素的 metric 當成失敗元素資料。既有 `silk_hosiery_intrinsic_build`、`silk_hosiery_intrinsic_validate` 均保留為相容 wrapper。
- Rise bridge UV correction：production builder 的第一組 boundary stations 沿固定 saddle angle 排列，且落在同一個 rounded grid column；原 seam interpolation 在 station 0 仍等於 `station[0].u`，因此首個 bridge triangle 的三個 U 完全相同。現在只把 station 0 的 seam target 移至第一個 seam interval 的中點，保留 triangle／vertex count、positions、indices 與 winding，不跳過 face；其餘 UV mapping 不變。這是為 intrinsic material chart 移除 endpoint singularity 的 native geometry 修正，不代表材料參數校準。
- Current production-geometry failure localization（2026-12-22）：使用者本輪輸出中的 chart 0／item 34176 是 base chart 後第一個 rise-bridge triangle。stride=129 解碼為 vertex 15947=(row 123,column 80)、15818=(row 122,column 80)、14916=(row 115,column 81)。bridge vertex 由 station edge position 複製後再套用 x scale 與 normal/bow offset；現有輸出顯示首尾 vertex 幾乎重合，support area 約 1.11e-19，而 UV determinant 已非零。這表示 UV endpoint singularity 修正後，下一層暴露的是 3D support geometry／body metric 的 rank loss。尚未確定這個 apex zero-area face 是否是預期 taper topology，或是 bridge station／bow construction 的錯誤；不得直接跳過 triangle、改 UV、加 epsilon 或扭曲 mesh 來讓 bake 通過。
- Intrinsic diagnostic refinement（2026-12-22）：診斷另列 AB／BC／CA edge lengths、dimensionless support-triangle quality、body metric determinant 與相對 determinant、zone bracket/blend、lambda_course／lambda_wale；每個 vertex 會列出 grid row／column，並由 index range 解碼 rise-bridge band／station interval／triangle half。新增 failure code 40 element-body-metric-not-positive-definite，僅把 body metric determinant 非有限或非正的情況在 zone/rest-prior sampling 前分類；沒有增加 tolerance、沒有略過 element，也沒有更改 metric formula。診斷 struct 為 transient API，不屬於 serialized asset。
- tests/hosiery_intrinsic_diagnostic_test.c 是此 unresolved geometry state 的 temporary failure-localization regression：確認第一個 rise bridge element 因 body metric 非正定而被定位，並確認 zone/rest area 尚未計算。Makefile 讓該測試在 bake asset recipe 前執行。這不是 acceptance test；幾何根因處理後應以正確幾何／element policy 替換此暫時性預期失敗測試。
- Link dependency：`src/geometry.c` 本身包含 `jobs.h`，且 `silk_geometry_build_leg_colliders` 直接引用 `silk_jobs_parallel_for`。即使 intrinsic bake/test 不呼叫 collider builder，這兩個獨立 executable 仍把整個 `geometry.c` translation unit 一併連結；目前 test flags 沒有 function-section／garbage-collection link，故不可省略該外部 symbol。`HOSE_INTRINSIC_SOURCES` 必須同時包含 `src/jobs.c`，`HOSE_INTRINSIC_HEADERS` 必須包含 `src/jobs.h`；`jobs.c` 的 Win32 synchronization/thread symbols 由既有 `-lkernel32` 提供。這是 link-time dependency，不代表工具需要啟動 worker pool；未初始化 pool 的 `silk_jobs_parallel_for` 依 API contract 會 caller-thread fallback。
- 每個 indexed triangle 由三頂點 UV 與 body-support positions 解出 `∂x/∂u`、`∂x/∂v`，形成 body first fundamental form `G_b`。以 provisional diagonal relaxation `A=diag(1/λ_course,1/λ_wale)` 計算 `G_0=A G_b A`，保留 off-diagonal shear metric；同時記錄 triangle rest area、rest course/wale tangent、zone bracket 與 blend。這是 model-space intrinsic metric intermediate，不是 fabric force law。
- Zone table 使用目前 TIGHTS_SHADER_TO_REAL §10 的六組 low-confidence `VISUAL_PRIOR` ranges；每個 element 暫採其位置對應範圍的 midpoint。Body y-anchor 標記 `GEOMETRY_DERIVED`；fit ratios 標記 `VISUAL_PRIOR`。U→course、V→wale 為起始軸假設，asset flags、preset hash、CLI output 均明示 provisional；沒有 metres-per-unit，header 的 `unit_scale_to_m=0` 代表 UNKNOWN。
- Rise data 保存 canonical node support position、chart-copy mapping、adjacency CSR 與 source-face offsets；不是把 saddle rows 當成完整 tube。本 slice 不計算 worn equilibrium。
- Intermediate path：`build/hosiery/intrinsic_rest_v1.bin`。Header 使用 `SILKIM1\0`、schema v1、92-byte little-endian header、geometry/preset FNV-1a64 provenance hashes、count fields、payload length、CRC32；payload 明確逐欄序列化，不 dump C struct。Writer 以 temporary file、flush/close、header/count/hash/CRC read-back 和 byte comparison 驗證後 atomic rename。FNV-1a64 是可重現 provenance hash，不是 cryptographic integrity；payload CRC32 只偵測意外損壞。
- `make test` 編譯 `hosiery_intrinsic_bake.exe` 和獨立 regression，生成中介檔並獨立重建第二組 geometry/rise graph/rest data，再檢查兩次完整 build 的 hash 與 deterministic byte equality、wrong-geometry-hash rejection、payload corruption rejection、positive-definite metric／area 及 rise-copy mapping。這不是普通 `all/package` 的 prerequisite；中介檔不進 `dist/`、不由 runtime 載入、不更動 `silk_body_pose_initialize`。
- **Acceptance status：**source analysis 已定位並修正 rise bridge 第一個 triangle 的 UV singularity；依照 builder 的 grid／station／index 公式獨立枚舉兩側各 34,976 個 triangles，修正後未發現 `abs(det_uv) <= 1.0e-12` 或負向 UV determinant，最小絕對 determinant 約 2.23214e-6。Production geometry regression 現亦逐一檢查兩側所有 indexed triangles 的 signed UV determinant 必須大於 1.0e-12，並測試診斷資料不會沿用前一個 triangle；這些是已加入但尚未在目標端執行的 assertions。公式枚舉不是 production C／UCRT64 執行結果。目標機 `scripts/build.sh debug`／完整 `make test` 仍 pending，未取得前不可標示 Stage 2 PASS。
#### Stage 3 owner 與 build graph（planned；尚未接線）

- 未來新增 CPU-only tool tools/hosiery_bake.c，輸出 build/hosiery/worn_rest_v1.bin；只有 Stage 3 shell/contact solver 與 loader ready 後，才由 Debug/Release 的 package graph 執行。現有 hosiery_intrinsic_bake.exe 是獨立 Stage 2 tool，不可將它改名或冒充這個 solver。Stage 3 tool 不是 runtime executable、不是 HLSL compiler、不是 GCC constant folding，也不建立 HWND／D3D device／immediate context。
- Bake tool 只連結共用 profile、body/leg/pelvis/rise geometry evaluator、target hosiery shell／contact CPU solver、material-prior parser、asset serializer／validator。不得連結 renderer.c、D3D11、Win32 app、shader checker、wool／skirt renderer。
- Scene geometry 的共用 evaluator 應抽成可由 runtime 與 bake tool 共同呼叫的 CPU library／object set；不可複製兩份 profile／rise geometry algorithm，否則 asset 可能與 runtime topology 漂移。
- Bake input 必須包含固定 body/profile version、zone fit preset、material prior version、solver algorithm version、gravity／contact clearance、boundary/seam flags、deterministic iteration controls 及 model-unit metadata。Debug／Release 使用同一 input hash 與數值設定。
- Stage 3 build outputs（future）：build/hosiery_bake.exe 只留 build tree；build/hosiery/worn_rest_v1.bin 經 full solver convergence 與 read-back validation 後才複製到 dist/hosiery/worn_rest_v1.bin。目前 Stage 2 的 intrinsic_rest_v1.bin 是 build/test intermediate，不進 dist；禁止將任何 bake tool 包入 Release。
- Bake 失敗、未收斂、asset validator 失敗、hash mismatch 或必要檔案缺失，都應令 make／package 失敗並列出 stage／region／residual；不得靜默 fallback 到舊 rest_positions 或 runtime dressing solve。

#### 必須保存的兩種 rest state

- intrinsic_material_rest：材料座標、course/wale rest metric、每個 element 的 rest lengths／area metric、RUC/loop phase、zone assignment、材料方向、constitutive internal variables 的基準狀態。它定義「材料未拉伸」的 reference，不需要本身是一個可見的 3D garment mesh。
- worn_equilibrium：在固定 body bind pose、zone fit priors、gravity、boundary/seam 與 body contact 下求得的平衡位置、normal、prestrain、contact binding 及必要的 history state。Runtime current positions 由此初始化。

不得把 worn_equilibrium positions 覆蓋 intrinsic_material_rest。否則穿著預張力會被重設為 zero strain，runtime 只會看到 equilibrium 附近的增量位移，失去 garment negative ease／prestrain 來源。也不得把目前 SilkStockingMesh.rest_positions 當作 intrinsic rest：它是與 body surface 大致同形、約 0.004 model-unit offset 的 support geometry，並非放鬆布片 pattern 或量測厚度。

#### Dressing bake 的可實作步驟

1. **Build target geometry snapshot。** 呼叫與 runtime 共用的 profile／arch-offset／tights-course／leg／pelvic-saddle／rise-graph evaluator，產生兩個 129×141 leg charts、pelvic/rise connectivity 及 canonical stitch representatives。Saddle rows 114–123 不可按完整圓筒處理；U seam endpoint duplicate 要只在 circumference sum 中計一次。
2. **Extract body metrics。** 對完整 leg rings 計算環向 polygonal circumference；沿各 material column 累加 axial meridian lengths；對 saddle/rise 以 canonical stitch graph 和 saddle boundary path 計算連接長度。保存 curvature、zone IDs 與 body topology IDs。這些均是 GEOMETRY_DERIVED model-space values；沒有 metres-per-unit 時不宣稱 cm／SI strain energy。
3. **Construct material metric.** 用視覺先驗 lambda_course/wale 將 body target lengths 反推 intrinsic rest lengths：L0=L_body/lambda。U/V 作為 course/wale 起始假設，依目標 knit direction 及畫面再確認。把 intrinsic_material_rest 儲存為 per-element metric／rest-edge lengths，不能只把同一個縮放值套在所有 vertices，也不能用 normalized UV 當公尺。
4. **Initialize garment outside body.** 以 body surface offset 和 material metric 建立 outward starting shell，保留 leg tube、panty/seat、waistband、rise/gusset 的 zone boundaries。現有約 0.004 model-unit gap 僅是初始 clearance 參考，不是布厚。初始 shell 必須有限、無倒三角、無自交嚴重重疊，且不直接把 garment vertices 焊接到 skin vertices。
5. **Increment fit quasi-statically.** 由小到大啟用各區負鬆量／boundary engagement，每個 load increment 以上一個解 warm-start；求解 homogenized anisotropic shell membrane + in-plane shear + bending + gravity + unilateral body contact + friction + waistband/seam/rise constraints。Body contact 只限制穿透，允許切向 slip 及局部 lift；不可把整片 hosiery 變成 skinned mesh。第一輪只求最終穿著平衡，不模擬穿衣動畫或手部穿著路徑。
6. **Deterministic equilibrium test.** 每個 continuation increment 檢查 maximum penetration、force/constraint residual、energy delta、vertex displacement、element inversion、rise seam gap、duplicate-copy mismatch；達到預設 tolerance 才進下一步。到 iteration cap 仍未通過即 bake failure，不可將最後 iterate 偽裝成 worn rest。
7. **Generate derived material/render data.** canonicalize rise copies；計算 equilibrium normals、course/wale tangent frames、lambda_course、lambda_wale、shear、area ratio、prestrain、zone weights、triangle+barycentric+normal-offset contact binding、projected-coverage LUT coordinates。Derived render LOD 不可回寫 authoritative material state。
8. **Serialize and verify.** 寫 temporary file，flush/close 後重新讀取，以同一 validator 檢查 header、hash、length、counts、indices、finite values、seams、contact與 convergence summary；只有全部成功才 atomic rename 到正式 path。

#### Binary asset contract

建議採明確 little-endian serializer，不可直接 fwrite(sizeof(C struct))。Header/payload 至少包含：

- Magic SILKHOS1、schema version、endianness、float format、payload byte count、CRC32 或 SHA-256。
- Body profile／geometry hash、leg topology hash、pelvic saddle hash、rise graph hash、material preset hash、bake algorithm version。
- unit_scale_to_m 欄位及 provenance：目前未知時寫 unknown/0，不得以 1 model unit = 1m 默認；所有由 body 求得的 material metrics 仍可先以 model-space units 儲存。
- Chart／zone／vertex／element／index／rise node／canonical-copy counts，所有 count 先做 overflow/bounds validation 才允許 allocation。
- intrinsic_material_rest：material coordinates／metric、rest edge lengths、rest area metric、course/wale basis、RUC phase／topology、zone IDs／weights。
- worn_equilibrium：current positions／normals、prestrain、internal state、contact bindings、contact/seam diagnostics 及初始化速度（通常為零，但如保留 solver internal history 要明確序列化）。
- Appearance handoff：cover-factor prior ID、lookup coordinates、thickness provenance／unknown marker、effective transmission／reflectance preset ID；不可將 cover factor 當作可見光 transmission。
- Bake provenance：input/preset hashes、continuation step count、iteration count、residual summary、tool/schema versions。

Validator 必須拒絕 unsupported schema、錯誤 magic、truncated／extra payload、hash mismatch、non-finite floats、index 越界、invalid barycentric weights、rise duplicate disagreement、seam gap 超限、element inversion、contact penetration 超限、required zone 缺失及不一致的 unit metadata。寫檔採 temporary path + atomic rename；讀取採 bounds-checked parsing，避免未驗證 count 直接乘 sizeof 後配置。

#### Runtime loading order 與 solver boundary

最終 startup DAG：

1. 建立 immutable profile／body／skin／pelvic saddle／collider geometry。
2. 從 exe sibling hosiery/worn_rest_v1.bin 載入、校驗 hashes 與 topology。
3. 以 asset 提供的 rise graph／stocking worn geometry／intrinsic material rest 初始化 target hosiery owner。
4. **之後才呼叫 silk_body_pose_initialize**，令 bind snapshot 取得同一套 baked baseline；不能先初始化 pose 再覆寫 stocking rest/current arrays。
5. 做 scene completeness validation，最後才建立 renderer／D3D11 resources 與第一次 GPU upload。

現有 silk_scene_build_geometry 會建 stocking charts/rise graph，最終 integration 應拆出 non-hosiery geometry owner 與 baked hosiery asset owner；不能讓 runtime 每次都先完整重建 legacy stocking geometry 再把它丟掉。過渡期可暫時雙建作 diagnostics，但不得留在 Release startup path。

Runtime 不再執行整件 hosiery 的 global initial dressing／quasi-static fitting；但每個 fixed step 仍須處理 body pose delta、drag handle、local incremental strain、normal non-penetration、friction/slip、skin collision、rise/seam continuity、必要 self-contact 與 release recovery。若直接刪除所有 runtime contact，只留 stretch scalar，移動中的腿會讓 baked garment 穿入或漂離 skin。Intrinsic rest metric 固定不變；worn equilibrium 是 runtime 初始 state；當前 position／velocity/internal state 只表示相對 worn equilibrium 的增量與歷史。

## 3. 數學與 geometry

### 3.1 Primitive 函式

| 目標函式 | 契約 |
|---|---|
| `silk_math_is_finite_float` | 檢查 scalar 是否為 finite；外部資料驗證與幾何建置前置使用。 |
| `silk_math_clamp_float` | 驗證 lo/hi 有序；回傳閉區間 clamp。 |
| `silk_math_smoothstep` | 要求 hi>lo；t=clamp((x-lo)/(hi-lo),0,1)，回傳 t²(3−2t)。 |
| `silk_math_gaussian_weight` | 要求 width>0；回傳 exp(-((x-center)/width)²)。 |
| `silk_math_normalize_vec3` | 非零向量正規化；精確零向量保持零；非 finite 輸入失敗。 |
| `silk_math_cross_vec3`／`silk_math_dot_vec3` | 保持 xyz 分量語意，不隱含 normalize。 |
| `silk_geometry_build_curve_slopes` | 對 row-major 多欄位 landmark 建立端點 secant 與內點 weighted harmonic tangent；輸入無效或輸出不可表示時失敗。 |
| `silk_geometry_sample_curve` | 接收唯讀 SilkCurveView 與欄索引；按 SILK_REF §2.2／§14.2 使用 cubic Hermite，x 超界 clamp 至端點。 |
| `silk_profile_initialize` | 將本 branch 固定 leg／torso／thighArch／seatSections landmark tables 的 weighted-harmonic tangents 建入 profile-owned arrays；全部成功後一次提交完整狀態。 |
| `silk_profile_get_leg_curve`／`silk_profile_get_torso_curve`／`silk_profile_get_thigh_arch_curve`／`silk_profile_get_seat_curve` | 建立指向 immutable landmark/value data 與 profile-owned slope arrays 的 non-owning SilkCurveView；profile owner 必須比 view 活得久。 |
| `silk_geometry_sample_adductor_width` | 依 SILK_REF §14.3.3 取樣 thighArch gap 與 cosine-sign rail，計算 medial blend；非 finite 輸入或不可表示結果失敗，且不改 output。 |
| `silk_geometry_sample_thigh_surface` | 依 SILK_REF §14.3.3 建立單一 body-local thigh point；保留 side-specific profile、pelvis blend、adductor join 與 inguinal recess 的原始順序。 |
| `silk_geometry_prepare_arch_offsets`／`silk_geometry_sample_arch_offset` | 依 SILK_REF §14.3.4 由 thigh/saddle contour 建立 257-entry contour-derived lookup，並按 angular coordinate 線性取樣；lookup 由 legPoint 的 inner-arch correction 消費。 |
| `silk_geometry_sample_leg_point` | 依 SILK_REF §14.3.4 先取 thighSurface，再依序執行 inner arch、anterior fairing／inguinal recess、posterior seat／fold 與可選 garment gap；需要已初始化的 profile 與 arch lookup。 |
| `silk_geometry_sample_leg_section_point` | 依指定 body-local y 反求 legPoint，使用 source-defined initial stance correction 與最多六輪 fixed-point update；不宣稱任意曲面收斂。 |

對 profile 相鄰節點，令左右 secant 為 a、b、區間寬度為 h0、h1；若 a*b<=0，內點 tangent=0，否則使用 weighted harmonic mean。不可換成普通 central difference 或無 limiter spline 而未通過幾何對照。

#### Curve data layout 與失敗語意

`SilkCurveView` 是借用資料的唯讀 view：`landmark_x` 按 point 排列；`values` 與 `slopes` 均採 point-major、column-minor 的 row-major layout，元素索引為 `point_index * column_count + column`。view 不取得或延長這些陣列的生命週期；呼叫期間所有指標及其所指資料必須保持有效。至少有兩個 point、一個 column，landmark 必須 finite 且嚴格遞增，所有 values／slopes 必須 finite。

`silk_geometry_build_curve_slopes` 先在暫存配置中完成全部欄位的斜率，成功後才複製到呼叫者的輸出陣列；輸入不合法、配置失敗或斜率超出 float 可表示範圍時回傳失敗，既有輸出不變。`silk_geometry_sample_curve` 以 binary search 找區間，並以 double intermediate 計算 Hermite polynomial；超出 landmark domain 時回傳端點值，不作 extrapolation。參數、column、資料或計算結果無效時回傳失敗，且不寫入 result。這些是目前 CPU profile slice 的 API 契約，不是 GPU buffer ABI；未來若把資料映射至 HLSL，仍須另行核對 alignment、offset、stride 與 packing。

#### Source-backed immutable profile tables

本 branch 的 profile data 直接對應 silk.html 的 profile[]、torsoSections[] 與 thighArch[]；數值仍以 SILK_REF 及原始 HTML 為準，不在 Plan／Detail 重複維護第二份數值表。

- Leg profile 有 20 個嚴格遞增 height landmarks，每點四個欄位：half width、front boundary、horizontal center、back boundary。
- Torso sections 有 14 個 height landmarks，每點三個欄位：width、front boundary、back boundary。最後的 torsoMeshTop 依原始程式由 navelHeight 4.187、torsoFrameTop offset 0.170、torsoMeshTop offset 0.038 推得 4.395；它不是獨立量測值。
- thighArch 有 12 個 height landmarks，每點三欄：gap、positive-cosine rail、negative-cosine rail，供 adductorWidth 使用。這組曲線不是 §3.2 的 archOffsets lookup；後者仍須從 thighSurface 與 saddleFloor contour 產生。
- Source landmarks／values 以 static const 保存；每個 SilkProfileSet 自己持有計算後的 slope arrays。silk_profile_initialize 先在 temporary object 建好 leg、torso、thighArch 與 seatSections slopes，全部成功後才更新 caller object，避免半初始化狀態。
- silk_profile_get_leg_curve／silk_profile_get_torso_curve／silk_profile_get_thigh_arch_curve 每次建立新的 SilkCurveView；landmark_x／values 指向 static tables，slopes 指向傳入 SilkProfileSet。view 不擁有資料，profile owner 必須保持存活；owner 初始化完成後，在 view 使用期間不可重新初始化。SilkProfileSet 不保存指向自身的 view pointers，因此可複製；複製後須重新呼叫 getter，取得指向目的物件 slope arrays 的 view。
- 呼叫端必須先以零初始化或 silk_profile_initialize 建立有效 owner，再取得 view。這些座標是 source model-space units，不是 SI 人體測量值，也不表示具有人體解剖校準。


#### 已落地的 profile-derived geometry evaluators

adductorWidth 的 gap 取 thighArch column 0；cosine >= 0 時 rail 取 column 1，否則取 column 2。令 q=(1-medial)/(1-sqrt(1/2))，輸出為 gap+(rail-gap)*q+0.075*max(0,q-1)^2。此 helper 不額外 clamp medial 或 q，保留原始函式外插行為；y 超出 thighArch 範圍時只沿用 curve sampler 的 endpoint clamp。


目前已實作的 profile-driven evaluator 僅涵蓋 body／leg 幾何的第一層基礎，不代表 mesh builder 或完整 body／leg geometry 已完成：

- `silk_geometry_sample_torso_section` 從 14-point torso curve 取得 width、front、back，保留 curve domain endpoint clamp。
- `silk_geometry_sample_leg_center` 依來源公式計算分側 center.x／center.z，保留 side=-1 的 stance/bend correction。特別注意：來源 profile 的 horizontal-center 欄位與此函式的 center.z 不是同一資料；原始 `legCenter` 的 z 使用 front／back 的平均值，不能誤改成 horizontal-center 欄位。
- `silk_geometry_sample_half_depth` 依 front/back 邊界計算半深度。
- `silk_geometry_sample_pelvic_surface` 實作 torso section 截面與 anterior／posterior relief；posterior groove、sacrum、cheek 與 anterior belly、iliac 依各自方向權重作用，且 `backArc` exponent 仍依高度變化。
- `silk_geometry_sample_half_pelvis` 依 `atan2(cos_angle, side * sin_angle)` 將左右腿 chart 映射到共同 pelvis surface；超出來源角域時，保留 anterior／posterior boundary closure branch。
- `silk_geometry_sample_adductor_width` 從獨立 thighArch view 取 gap／side-specific rail，依原始 q 與 excess correction 計算 adductor width；此為 scalar evaluator，不建立 archOffsets contour lookup。
- `silk_geometry_sample_thigh_surface` 已實作 `thighSurface(u,v,side)` 的 scalar point mapping，保留 source field 與 pelvis/adductor 修正順序；尚未負責 triangle topology 或 normals。
- `silk_geometry_prepare_arch_offsets` 已由 `thighSurface` 與 `saddleFloor` 建立 257 個 angular offsets；`silk_geometry_sample_arch_offset` 提供 source-style linear lookup。此 lookup 已由 `legPoint` 的 inner-arch correction 消費。

scalar evaluators 的輸入必須 finite；腿側別只接受 -1 或 +1；torso section 必須有正 width 且 front > back。所有 scalar 函式先建構 local result，成功後才寫入 caller output，失敗不留下 partial output。計算使用 double intermediate，結果仍寫入 float model-space data。scalar evaluators 本身不建立 vertex/index buffers 或 collider；§3.3 已新增 cropped torso 與獨立 leg skin chart builders。各 garment／collision owner 的範圍與狀態依 §§3.4–3.7 分別說明。

### 3.2 `silk_geometry_prepare_arch_offsets`

此 lookup 與 §3.1 的 thighArch/adductorWidth 曲線不同；不得用 12-point adductor profile 代替 257-entry contour-derived offsets。目前已實作 `silk_geometry_prepare_arch_offsets`：先以 `thighSurface` 與 periodic `legOpening` curve 取得 saddleFloor，再按 silk.html 的左右 rail／floor 次序產生 321 個不重複 contour samples；接著在 257 個 angular samples 上，以指定橢圓 radius 減去 contour radius 建立 signed offsets。`silk_geometry_sample_arch_offset` 依 `atan2(z,h)` 對 lookup 做相鄰值線性插值，端點沿用 source clamp。原始 JavaScript 的右側 rail 起點已由 floor contour 包含，因此右側 loop 只追加 80 個點；總數為 81+160+80=321。此表現由 `silk_geometry_sample_leg_point` 的 inner-arch correction 消費；呼叫端必須先成功建立 lookup。lookup 建置仍使用 temporary owner，全部 257 個 finite offsets 成功後才一次提交。

### 3.3 `silk_geometry_build_body`／`silk_geometry_build_leg`

- 現有 scalar geometry 已含 profile、torso sections、pelvis、thigh surface、leg center、half depth、adductor、archOffsets、inguinal、seat／gluteal fold fields。cropped torso 與單側 leg skin chart 均已有獨立 mesh builder；完整 upper-body／full-body skin、pose/reflex state 與 runtime garment interaction 仍待實作。hosiery chart、rise graph、briefs、skirt、colliders 與 scene aggregate 已有獨立 builders，細節見 §§3.4–3.7。
- `SilkTorsoGeometry`／`silk_geometry_build_torso_geometry` 建立兩個 source-mapped cropped torso charts：yoke 為 U=168、V=22（3,887 vertices／22,176 indices），覆蓋 y=3.92…4.004；abdomen 為 U=168、V=100（17,069 vertices／100,800 indices），覆蓋 y=4.004…4.395。保留 `abdomenAzimuth` 的 navel-centered parameterization、torso-section ellipse、腹部 relief／navel fields、source triangle winding、periodic normal seam、UV mapping 與 bounding sphere。Abdomen 額外保存與每個 vertex 一一對應的 `height_above_band`，依 source `dressCenterZ`／`waistbandTop` 計算；此 attribute 是後續 waistband／upper-body shader input，不是 mesh UV 或 collision distance cache。Builder 使用 temporary owners，失敗時釋放 partial allocations 並保持 caller output 不變；destroy 可重複呼叫。此 slice 只涵蓋 HTML 實際裁切出的 yoke／abdomen，不宣稱建立完整 torso、胸肩／手臂或完整 body skin。
- 已新增 `silk_geometry_sample_leg_point`：以本 branch 的 `thighSurface` 為底，依序執行 arch lookup、anterior fairing／inguinal recess、seatSections 驅動的 posterior volume／fold，以及可選 garment gap；所有中間結果先保存在 local values，成功後才提交 output。
- 已新增 `silk_geometry_sample_leg_section_point`：按來源 stance-height initial guess 與最多 6 次 fixed-point correction 求指定 body-local y slice；這是有界迭代，不宣稱任意曲面收斂。
- 已新增 `SilkGeometryMesh` 與 `silk_geometry_build_leg_skin_mesh`：依本 branch `createLeg` 的 skin chart 部分建立單側 indexed mesh；依欄預算 `courseOffset`，每列套用 `courseHeight`，並呼叫 `legPoint` 產生位置。結果以 positions／normals／UVs／uint32 indices 表示，另保存 bounding sphere；API 要求 output 零初始化，透過 temporary owner 建構，失敗不改動 caller output，並提供 `silk_geometry_destroy_mesh` 釋放 owner。
- `silk_geometry_build_leg_skin_mesh` 目前為獨立單側 skin chart builder，U=128、V=140；每側建立 18,189 vertices，依 source saddle omission 產生 102,528 indices。左右 side 分別呼叫，position/index/UV 不焊接。這不等於 `createLeg` 已完整移植，也不包含 hosiery 的 `tightsGeometry`、material 或 renderer integration。
- Skin 與 stocking grid topology 分開；後續每腿 hosiery chart 也使用 U=128、V=140，但必須使用獨立的 `tightsGeometry` 支撐面與 attributes，不能重用 skin positions。兩者的 triangle winding、medial saddle exclusion、UV seam 與 normal seam 均須保留。
- Leg skin builder 依 source triangle winding 累加 area-weighted vertex normals，執行 row-wise normal seam averaging 及 side-specific saddle normal.x=0 修正，並以全部 chart positions 計算 bounding sphere；未被任何 triangle 引用的 vertex normal 保持零。這些 normal seam copies 不焊接位置，也不建立物理 adjacency。
- 完整 mesh builders 須依各自 attribute contract 計算 bounds／normals；未被任何 triangle 引用的 vertex normal 保持零。
- 任何 append/allocation failure 都向 scene builder 回傳狀態；不可只寫 log 後繼續使用不完整 arrays。

### 3.4 `silk_geometry_build_stocking_mesh`／rise bridge

目前已落地 hosiery 的 course／support scalar evaluator、每側 rest chart、八條 rise bridge bands 與 canonical rise stitch graph API：

- `SilkTightsCourseMap` 保存 36 個 leg-opening Hermite slopes；`silk_geometry_prepare_tights_course_map` 依來源 landmarks 建立 slopes，並將週期曲線首尾 tangent 設為零。`silk_geometry_sample_tights_course` 重用唯讀 map，依序執行 side-aware `legAzimuth`、`courseOffset`、`courseHeight`、`riseHeight`，回傳角度、course offset 及 model-space height。
- `silk_geometry_sample_tights_support` 依 `tightsForm`／`tightsSupport` 的 source order 取樣：torso height 以下由 side-aware `saddleRail`／`legPoint` 形成支撐點；其上由 `torsoSection`／`pelvicSurface` 形成骨盆支撐面。有限差分、seam／saddle normal、lateral fade、anterior blend、overBrief offset 與 recess 的次序保持來源順序。
- `theta` 的合法 source domain 是 `[-π,π]`；因 `legAzimuth` 結果以 `float` 儲存，兩端點允許 `π` 轉成 `float` 時的實際表示誤差，之後夾回精確 `±π`。其他超界角度仍回報失敗，避免 U seam 邊界被浮點轉型誤拒。
- `SilkStockingMesh`、`silk_geometry_build_stocking_mesh` 與 `silk_geometry_destroy_stocking_mesh` 建立及釋放單側 hosiery mesh。左右側各自保留 U=128、V=140 的 18,189 個 chart slots；來源 saddle cut 的 base chart 有 17,088 個 cells／102,528 個 indices，八條 bridge bands 重用 cut 區內的既有 slots，追加 2,400 個 indices，最終每側為 104,928 個 indices，沒有額外配置 vertex slots。
- 每個 chart vertex 依來源分支選擇下段 `legPoint(..., gap=0.004)`、saddle cut 的零位置，或上段 `tightsSupport`。Index winding 仍為來源的兩個三角形順序；法線使用 area-weighted face cross products，並套用週期 normal seam 及 side-specific saddle normal 修正。
- Rise stations 依來源沿 `+saddleAngle`、start row、`-saddleAngle` 排列；`saddleNormal` 在 cut 邊界沿 `theta+d` 減 `theta-d`，其餘分支沿 `y-d*front` 減 `y+d*front`，不可互換方向。以來源 `saddleSection` normal、crown bow 與八層插值公式更新 cut-region positions／UV，每側採用來源指定的 triangle winding。追加索引後才統一重算 area-weighted normals、normal seam、bounds 與 rest wale。
- `SilkStockingMesh` 擁有 `rest_positions`、`rest_normals`、`rest_wale`、UV、初始為零的 `stretch`、indices 與 bounding sphere。建置函式要求 destination 先零初始化（或先 destroy）；成功後 owner 接管各陣列，失敗時不改寫 caller output。Rest wale 由同一 U column 的相鄰 V rows 差向量單位化而得；zero-length tangent 保持零。這個 owner 尚不包含 solver 的 current/base position、`baseSkin`／`baseCloth` 副本或 GPU resources，這些仍屬後續 scene／solver／renderer 工作。
- 新增 `SilkRiseStitchGraph` 與 `silk_geometry_build_rise_stitch_graph`／`silk_geometry_update_rise_stitch_normals`／`silk_geometry_destroy_rise_stitch_graph`。`left_rise_ids` 對應 side=-1，`right_rise_ids` 對應 side=+1；未參與來源有效三角形的 chart vertex 使用 `SILK_GEOMETRY_INVALID_RISE_ID`。Nodes 依左 chart 再右 chart、三角形 index 順序首次遇見 key 的順序編號；position key 逐分量使用與 JavaScript `Math.round(x*1e5)` 相同的 `floor(x*1e5+0.5)`，並將正負零 canonicalize 為同一 key。
- 每個 node 的 `copies`、`adjacent_ids`、`faces` 以 offset/count ranges 存成 CSR arrays。Copies 保留來源首次遇見順序；adjacency 依來源 triangle edge traversal 建立雙向關係並去除重複無向邊；`faces` 保留全 mesh 第二次 triangle traversal 中每個 corner occurrence，因此重複 node corner 也保留來源的重複 incident-face entry。`chart_index` 0／1 分別表示左／右 mesh，face 的 `index_offset` 指向其三個 indices 的起始位置。
- `joined_stitch_count` 對應 copies 數大於一的 nodes。建圖成功時會先完成所有配置及 face references，再對 joined nodes 累加 incident triangles 的未正規化 cross products、正規化一次並寫回每個 copy；零向量和回傳零 normal。也有 `silk_geometry_update_rise_stitch_normals` 接收 caller 提供的目前 positions／normal arrays，因此可在先完成 chart-local normal 計算後覆寫 joined-copy slots；失敗不部分寫入 normals。Graph build output 必須零初始化或先 destroy；所有失敗路徑保留 caller graph 與 mesh normals。`tests/math_test.c` 已註冊 graph-specific fixtures，涵蓋 source-order IDs／quantized cross-chart copies、invalid IDs、CSR offsets/counts、undirected unique adjacency、incident-face corner order、rest／current joined normals、unjoined-normal preservation、invalid-input failure atomicity 與 destroy；目前 Debug aggregate result 見 `WORK_STATUS.md`。此 graph 已由 scene construction 建立，供 rise patch builder／solver 使用。
- Hosiery rest-chart／stitch slice 不建立 current/base solver state、riseWeave、briefs、colliders 或 renderer integration；獨立 pelvic saddle builder 見 §3.5。Stitch graph 的存在不代表 rise patch 已可執行。不得用直接 weld vertices 取代分離的 UV/render copies 與 physical stitch identity。

### 3.5 `silk_geometry_build_pelvic_saddle_mesh`／briefs／skirt

`silk_geometry_build_pelvic_saddle_mesh` 建立獨立共享支撐面，輸出使用 `SilkGeometryMesh.side=0`。拓樸為 16 columns × 50 rows、867 vertices、4,800 indices；section 取樣順序、反轉後的 grid winding、area-weighted normals、column-edge normal seam 與 bounds 依本 branch `silk.html` 的 `pelvicSaddle`／`grid`／`closeNormalSeam` 路徑。它讀取 profile、arch lookup 與 tights course map，不併入兩側 hosiery charts 或 modalBriefs。Builder 已接入 `scene.c` 的 scene construction，並作為 fitted briefs／skirt support 的共享幾何 owner；regression 已登錄 math test runner，最新 aggregate 結果見 `WORK_STATUS.md`。

`silk_geometry_sample_briefs_surface` 與 private fitted-triangle／pelvic samplers 提供單點 fitted-surface evaluator；其來源取樣順序、skin grid diagonal、barycentric position/normal、welded-normal x-fade、course-height inversion、edge ease、knit relief 與 inguinal recess 依 `modalBriefs.surface` 保留。公開 evaluator 仍只接受 panel azimuth 範圍，private path 另允許取樣 under-seat arc，供 mesh builder 使用。

`silk_geometry_build_briefs_mesh` 現已建立獨立 `SilkGeometryMesh.side=0` owner。它依來源 leg-opening landmark subdivision 建立左右各 64 個高度 intervals（65 rows）與 252 個 angular intervals（253 columns），並產生 fitted panels、pelvic-saddle sew rows、under-seat bridge、waist／leg turned-edge bindings、UV／indices、area-weighted triangle normals、join-normal blending、panel spatial normal smoothing 與 bounds。角度／高度 subdivision 先將 native float landmark 還原為來源 decimal precision，再執行來源 double-precision division／`ceil`，避免浮點表示改變 source tessellation。Builder 使用 temporary mesh，所有輸入、配置、索引及最終資料檢查成功後才交付 owner；失敗路徑釋放 partial allocations 並保留 caller output。

`silk_test_geometry_briefs_surface` 與 `silk_test_geometry_briefs_mesh` 均已登錄 test runner；後者檢查 owner／side、panel fitting reference、UV step、panel／join indices、determinism、finite position／normal／UV、bounds、index ranges、invalid input 與 output preservation。Briefs mesh 已納入 scene construction，並由 renderer slot 5 的獨立 modalBriefs knitted pass 消費；最新 Debug aggregate test result 見 `WORK_STATUS.md`。逐材質 pixel／pose acceptance 仍屬 Stage 3A。

短裙仍使用 `fittedPleat` 建 default rest mesh；保留 sector/fold phase、hip curve、panel sag、support hull、waist fit、hem balance 及 layer separation 的來源順序。不可為了簡化而把短裙替換成圓柱裙或平面裙。

短裙 render mesh 與較低解析 simulation mesh 分離；每個 render vertex 保存四個 simulation node ids 和 bilinear weights。skirt pile layer沿 normal 偏移約 0.0048 model units。hem facing、waistband 及 edge shadow 是獨立 render dependencies。

Native static diagnostic pass 的 opaque 提交順序為 skirt → hem-facing → waistband，作為 silk.html material creation／opaque material-id 排序的 source-parity 對照。三者均啟用 depth write，DepthFunc 為 LESS_EQUAL；此順序可能影響共面像素的最後寫入者，但不構成 skirt／hosiery 幾何無穿透的證明。使用者回報排序調整後畫面與前次完全相同，因此不得把它標示為穿出問題的修正。此排序只作用於 renderer 的 debug mesh array；`silk_renderer_pick_surface()` 直接依 scene geometry fields 執行 picking，不讀取該 array，因此 pick surface enum、tie handling 與 nearest-hit traversal 順序不變。

**Skirt waist cut-edge 驗證限制（2026-12-19）：**實際接縫是 `SilkSkirtRestGeometry.render_mesh` row 36 與 `waistband_mesh` row 0。兩者 row coordinates 在 HTML 與 C 都是直接複製／回傳同一 cut edge；577 個逐點相等及 576 個 segment vector 相等只驗證共享邊，不是獨立的 intersection test。原 seam clearance assertion 取樣離散 `SilkSkirtCollisionHull`，而該 hull 由固定高度的 briefs／hosiery triangle sections rasterize 至 polar grid 後再 bilinear sample，不能單獨證明原始三角面支撐沒有被低估。foldDepth normalization 雖符合 HTML，但在 skirt top row (v=1) 時 `pleating=0` 且 `drop=0`，不影響 waist cut edge。

`tests/math_test.c` 原有 radial triangle diagnostic 僅檢查 row 36 的 577 個頂點與 576 個相鄰 seam segment 中點，共 1,153 個 samples；它從 hull radial center 沿水平徑向射線，對 torso yoke／abdomen、雙腿 skin、pelvic saddle、briefs 與雙側 stocking 的原始 indexed triangles 執行 two-sided Möller–Trumbore query。同高度共面三角形另以 x/z 投影邊線求交，並保留 ray／triangle hit、miss、parallel、coplanar fixtures。

原始 2,973,559-assertion／35,719-point upper-skirt diagnostic 數據屬於 dirty-flush 修改前的歷史 snapshot；原文與取樣細節已完整移至 `WORK_LOG.md`。它不代表目前 source 的驗收結果。最新 Debug regression 與 build／runtime evidence 以 `WORK_STATUS.md` 及兩份人工 logs 為準。

35,719-point skirt diagnostic 的 vertex／edge／triangle sample、128-bucket broadphase 與 70-ray exhaustive cross-check 設計及該次舊 snapshot 結果，已完整歸檔至 `WORK_LOG.md`。這類離散 samples 不等同連續曲面或 GPU rasterization 證明。

### 3.6 `silk_geometry_build_leg_colliders`／`silk_geometry_sample_leg_collider`

- `SilkLegColliders` 是左右兩腿共用的 radial-data owner；`legs[0]` 固定 side=-1、`legs[1]` 固定 side=+1。每腿 257 個高度 rows，每 row 129 個 radial samples；row 高度覆蓋 0…3.92 model units。每 row 保存 bind/current center、pose travel、radial radius 與 broad-phase bound。
- 建置時以來源 `legCenter` 取得 row center；於加入該側 `stanceHeight` 的物理高度，對 `legSectionPoint` 的 U=0…1 取 129 個點，將由 `atan2(dx,dz)` 得到的角度 unwrap，再重採樣至均勻的 0…128 angular bins。Radial samples 以 float 儲存，並以最大 radial radius + 0.032 建立 row bound。
- `silk_geometry_sample_leg_collider` 先扣除該腿 stance height，再在相鄰 height rows 間線性插值 center／radial。角度座標維持 0…128，使用 `min(127,floor(angle))` 及下一 bin 插值；own clearance 為 0.005、peer clearance 為 0.010。回傳相鄰兩 row 的最大 bound 供 broad phase 使用。
- `silk_geometry_update_leg_collider_pose` 只按 §4.9 已定義的 pose travel 平移 row centers；radial samples 與 bound 保持 immutable。建置採 temporary owner，失敗不覆寫 caller output；destroy 釋放兩腿 rows。來源 HTML 同時建立的 `u` 與 `base=radial.slice()` 未在後續 collider query／pose update 讀取，native owner 不另配置這兩份重複資料。
- 新增 `silk_geometry_sample_leg_collider_broadphase`：只做 stance-height row selection、center interpolation 及兩 row maximum bound，不計算角度或 radial samples。完整 sampler 與 height-only API 共用同一個 row-pair helper，避免兩條路徑的 stance／clamp／float-y 語意分歧。
- `silk_stocking_project_radial_collision` 先取得 height-only result，若距離已大於 conservative row bound，直接回傳 no projection；只有可能碰撞時才計算 source `atan2`／angular interpolation，並保留既有 exact surface test、own／peer clearance、previous-direction fallback 與 degenerate fallback。這只刪除舊路徑中為取得 center／bound 而重複執行的 angular sampling；不改 solver node／face traversal。
- 本節只定義 collider cache owner／sampling／pose-center update；實際 node projection、near-center previous-direction fallback 及 face-interior correction仍由 §4.7 的 stocking solver 負責，不在 geometry sampler 內執行。

Acceptance：確認兩腿 row／bin counts、所有 radius／center／bound finite、bound 包含最大 radial radius、0／64／96／128 angle bins、non-uniform angular profile、row interpolation、own／peer padding、pose center update 不改 radial data，以及 invalid input／occupied output／destroy regression。測試的 expected row pair 必須由實際傳入的 float y（含 stance-height subtraction）重新計算；不可假設 nominal row height 經 float round-trip 後仍精確落在該整數 row。

### 3.7 `silk_scene_build_geometry`／`silk_scene_destroy_geometry`

本 branch 的 scene builder 由 caller thread 控制依賴 phase order：`silk_profile_initialize` → arch offsets／tights course map → cropped torso yoke／abdomen → 左右 leg skin 與 hosiery charts（兩側 range 由 jobs pool 執行並 join）→ rise canonical stitch graph → pelvic saddle → fitted modalBriefs → dressHull → fitted skirt rest geometry／simulation mapping／208-step calm pre-roll → bilateral leg radial colliders（左右分區建置）→ scene completeness validation。Renderer 的 skirt outer／hem dynamic VBs 由 simulation-owned current meshes 更新；picker 現在消費相同 CPU owner。只有 scene validation 成功後才建立 GPU resources。destroy 依 consumer、borrowed data、stitch／mesh、torso 的相反依賴順序釋放 owner，最後清零資料結構。

`silk_scene_validate_stocking` 現在對每個 vertex 檢查：rest position finite；rest normal 與 rest wale 為 finite unit-or-zero vectors；UV 的兩個分量皆 finite 且落在 [0,1]；stretch finite 且非負；所有 indices 均在 vertex range。`silk_scene_is_unit_or_zero_vec3` 以 double 累加 length-squared，接受 length-squared ≤ 1e-12 的零向量（保留退化 chart 的合法輸出），或與 1 的差不超過 1e-3 的單位向量。這個檢查是目前 CPU mesh 的 renderer-input precondition，不代表 UV／wale／stretch 已上傳 GPU 或正式 shader ABI 已完成。`silk_test_scene_geometry_owner` 涵蓋 UV < 0、非單位 rest wale、非單位 rest normal、負 stretch 等 malformed-data checks；最新 Debug aggregate PASS 見 `WORK_STATUS.md`，人工 log 未列 fixture-level assertion breakdown。

### 3.8 Geometry evaluator 的數學與退化條件

本節將函式運算順序固定成可實作步驟；完整 profile table、pelvic relief、thigh relief、saddle 與各 field 的逐項參數仍以 SILK_REF §14.2–§14.5 為唯一數值表，不在此複製第二份常數表。

**Profile interpolation。** 對相鄰 landmark x_i、x_(i+1)，令 h_i=x_(i+1)-x_i、d_i=(p_(i+1)-p_i)/h_i。端點 tangent 使用端點 secant；內點若 d_(i-1)d_i≤0，tangent 設為 0，避免穿越局部極值；否則依 shape-preserving weighted harmonic mean：

$$w_0=2h_i+h_{i-1},\quad w_1=h_i+2h_{i-1},\quad m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$

對 x∈[x_i,x_(i+1)]，t=(x-x_i)/h_i，採 cubic Hermite：

$$P(x)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)h_im_i+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)h_im_{i+1}$$

x 必須先 clamp 到 profile domain；不 extrapolate。h_i≤0、非 finite landmark 或非 finite slope 都是 geometry build failure，不可讓除零／NaN 傳入 mesh。

**Body 與腿表面。** 腿的參數化輸入是 u、v、side，其中 y=v×3.92，theta=2πu，周向以 sin(theta)、cos(theta) 表示；profile 提供沿 y 的 width/front/back/center。leg point 不能只取橢圓截面：其合成順序是 thigh base surface → arch-offset correction → anterior fairing／inguinal recess → posterior seat／gluteal-fold correction → garment gap。各 correction 的 center、width、Gaussian falloff、smooth interval 與 side sign 依 SILK_REF §14.3.3–§14.3.4；不得把多個 field 互換順序，也不得用視覺平滑器取代原始 signed offsets。Pelvic surface 同樣依 half-pelvis、front/back depth、sacral／cheek／groove／belly relief 合成；其 field 應在 body-local frame 評估。

**Arch correction。** arch offset table 先建立 256 個 angular intervals、257 個 offsets；contour 由 81 個 left saddle-rail samples、160 個 saddle-floor samples、80 個額外 right-rail samples 組成（共享端點不重複加入，共 321 點）；以 y=3.55、z=-0.035 為 reference center，依來源 half-depth（.454 或 .496）比較目標 ellipse／實際 contour 的 signed radial difference。leg point 只有在來源限定的 medial／height domain 內取得 offset，並以原始 influence 權重混入；不可將 arch 改成全腿一致的 radial expansion。

**網格與 normal。** U/V grid 的頂點 index 固定為 id=j(U+1)+i；每個有效 quad 的兩個 triangle 使用 source winding (a,a+1,b+1)、(a,b+1,b)。saddle cut 外的 triangles 不建立。面積加權 normal 先累積每個 incident triangle 的 cross product，再單位化；零長度 normal 必須使用 source fallback，週期 seam 只平均相對應的 normal，不得因此焊接不同位置或改變 topology。vertex buffer 與 index buffer 應先按上界配置並寫入固定 offset，避免多執行緒 append 造成資料競爭。

**Surface tangent／normal。** tights support 的 across tangent 以 theta±0.002 的兩次 sample 作中心差分，up tangent 以 y±0.001 的兩次 sample 作中心差分；normal 由 side-aware cross product 形成後單位化，再按 source seam／saddle weights 混合。若差分端點落在 profile domain 外，先依來源邊界規則處理，不得悄悄縮小 epsilon 或以零向量 normalize。Rise 使用八個 bridge bands；shared stitch node 的 copies 應得到同一個 rest position 與同一 canonical normal。

**迭代 section point。** silk_geometry_sample_leg_section_point 的求解最多 6 次固定 point iteration；每輪依當前 y 重新取樣 profile／section，再更新 y estimate；若相鄰兩輪的絕對 y 差小於 1e-4 即收斂。六輪後仍未達條件時，記錄失敗／使用明確的 source fallback，不可靜默多做迭代而改變 runtime cost。

**Collider。** 每個 height row 保存 body-local 的中心、半徑／表面 support 及兩腿側資料；azimuth 以 atan2 轉為週期座標後在相鄰 bins 插值，height 方向同樣在相鄰 rows 插值。計算 radial distance 前先扣 collider center，若 radial distance≤1e-6 使用來源 previous radial direction fallback；不能在中心點任意選 +X，否則左右腿與法線方向會不連續。所有 collider row 必須在 surface geometry 完成後才可讀取。

驗收時固定相同 U/V sample、side、profile landmarks 與 pose，逐點比較 position、normal、arch offset、section iteration count、collider radius；報告 max absolute error、RMS error 及失敗點位置。JavaScript double 與 C float 的誤差界線需用實際 build 測量後設定，不應先捏造一個看似精確的容差。

### 3.9 骨盆、雙腿、褲襪與襠底的幾何分區契約

本節將原始頁面的連續表面拆成可獨立建置、索引及驗收的幾何責任。這些名稱是 native module 的責任分區，不代表要將原始連續網格切成互不相接的可見物件。精確 profile landmark 與 scalar-field 常數仍以 SILK_REF §14.3–§14.5 為唯一數值來源；本節定義資料流、mesh ownership、拓樸與失敗條件，不複製第二份參數表。

#### 3.9.1 骨盆皮膚面與大腿上端過渡

- `silk_geometry_sample_pelvic_surface` 以 body-local torso section 為底，分別計算前側與後側的截面深度，再疊加 belly／iliac 與 sacrum／cheek／gluteal groove 等低頻 relief。前後 relief 的權重不能互換；`backArc` 的高度依賴形狀也不能改成固定橢圓。
- `silk_geometry_sample_half_pelvis` 把左右腿 chart 的上端映射至同一骨盆周向面。正常角域依 side 與 theta 映射到 `pelvicSurface`；超出角域時使用前、後表面之間的閉合分支。此分支負責消除半骨盆 chart 的缺口，不可讓左右腿各自延伸成兩個獨立圓柱。
- `silk_geometry_sample_thigh_surface` 在大腿高度仍取腿部 profile 與局部 relief；超過來源指定的高度區間後，才依 `halfPelvis`、saddle 與 medial-join 權重逐步過渡。`legPoint` 之後的 arch、前側 fairing、posterior seat/fold 和 garment gap 必須照來源次序執行，不能先把兩腿焊成一塊再做所有修正。
- 骨盆皮膚、骨盆上方 hosiery support、briefs 上片雖共用 `pelvicSurface` 作為取樣來源，仍各自保留 surface/material/UV/normal ownership；共用 evaluator 不等於共用 vertex buffer 或共用 collision state。
- Body-local profile、所有中心線、截面取樣與姿勢位移均以目前 model-space units 表示。不得把這些常數標成 SI 人體尺寸或物理組織測量值。

#### 3.9.2 左右腿皮膚面與 medial thigh／inguinal transition

- 左右腿各以 side=-1／side=+1 建立獨立 skin chart；兩者共用 profile 與 evaluator，但 stance、center、medial sign、posterior relief 與上端接合條件依 side 計算。不可用單一中心對稱 mesh 事後鏡射，除非逐點證明鏡射後仍符合來源 side-specific terms。
- `silk_geometry_prepare_arch_offsets` 必須在任何依賴它的腿部 mesh job 之前完成。它由 inner saddle rails/floor 的 contour 推導查表偏移，不是從任意 smooth mesh 產生的視覺修飾；輸入幾何未完成、排序失敗或 lookup 非 finite 時，腿部建置應失敗。
- `silk_geometry_sample_leg_point` 是 skin 與褲襪下段共用的幾何映射入口。修正順序固定為 thigh base → inner arch → anterior fairing／inguinal recess → posterior seat → posterior fold → 可選 garment gap。每一步都使用當前已修正的 point；不可將所有 scalar offsets 同時累加到原始 point，否則結果不等價。
- `silk_geometry_sample_leg_section_point` 反求指定 body-local height 的曲面截點，供 radial collider table、裙撐截面等消費者使用。呼叫端必須接受來源最多六輪的 iteration 限制；六輪後仍不符高度誤差時記錄 fallback／驗收差異，不可默默增加迭代輪數。
- Skin normals 由三角形 area-weighted accumulation 產生；週期 U seam、saddle seam 的 normal closure 是 render continuity，不是物理焊接。位置、index、UV、normal seam 和物理 stitch identity 必須各自維護。

#### 3.9.3 褲襪雙腿部：兩個 leg charts 與皮膚支撐的分離

- 每側有獨立 skin mesh 與 hosiery mesh。兩者可使用相同 U/V 參數域，但幾何並不相同：skin 使用 `legPoint`，hosiery 下段使用固定 garment gap 的 `legPoint`，上段使用 `tightsSupport` 的法線偏移與前側／brief overlap 修正。
- Hosiery chart 的固定拓樸為 U=128、V=140，每腿 `(U+1)(V+1)=18,189` 個 chart vertices；兩腿合計 36,378。這個數量不包括任何未來 foot chart，也不應把 rise bridge 的新 vertex count 混入每腿規則網格的計數。
- `courseOffset`、`courseHeight`、`riseHeight` 將襪身 row 對齊 leg-opening cut、saddle course 與 tights top。計算時必須先轉換 side-aware azimuth，再取對應 offset；不可把左右腿共用一份未轉換的 theta lookup。
- `tightsSupport` 以 theta 與 y 的有限差分建立 across/up tangent，再形成 side-aware normal；接近 bifurcation 時依 saddle normal 混合，接著處理 normal.x 淡入、anterior normal blend、overBrief offset 與 inguinal recess。此順序是幾何定義的一部分，不得以固定 radial normal 取代。
- 完整 hosiery scene／solver data contract 應為每個 vertex 分別保存 rest position、base/current position、rest wale、stretch scalar 與 rise weave。
- 目前 `SilkStockingMesh` 只負責建立 rest chart、rest normal／wale、UV 與零初始化 stretch；solver 的 current state、baseSkin／baseCloth copies 及 riseWeave 仍待各自的 scene／solver／material owner 建立，不可由 rest-chart builder 的完成推定為已存在。`restWale` 是初始材料方向，`riseWeave` 是跨胯下連續材料 chart；兩者不是碰撞法線，也不是 rise stitch ID。
- 本專案 no-tear/no-hole。原始 tear mask、hole list、damage gradient、frayed yarn 與 repair state 不建立；但完整 stocking coverage、拉伸回應、opaque/transparent depth ordering 與 intact-yarn shadow 不得因此省略。

#### 3.9.4 胯下襠底、褲襪骨盆部與跨 chart rise

- `tightsForm` 在較低高度取 `saddleRail`，較高高度取 `pelvicSurface`；`tightsSupport` 對此連續支撐面做有限差分與 layer offset。褲襪骨盆部因此是左右 chart 上段加上共同 rise bridge 的連續衣料，不是另造一個覆蓋在腹部的圓柱片。
- `saddleRail` 由左右 legPoint 的內側邊界提供 rails；`saddleCrown` 依 rail tangent 與 section normal 建立橫跨胯下的弧度；`saddleSection` 再保存 rails、width、bow、normal 與淺 relief。`acrossSaddle` 不能改成單純線性 lerp，否則襠底會成為平面或尖 V 形。
- `pelvicSaddle` 是獨立支撐 mesh：按前側弧、saddle floor、後側弧組 section rows，再建立 indexed surface，依來源 winding 反轉並重算 normals。它與 hosiery rise、briefs saddle 具有幾何相依，但三者不是同一張 mesh。
- 左右 hosiery charts 由八條 rise bridge bands 形成可渲染連接。每個 chart copy 保留自己的 UV、index、material coordinate；以 rest position 量化建立 canonical stitch identity（量化尺度依來源），再建立 copies、adjacency 與 incident-face references。
- `riseStitches` 的 canonical identity、render vertex identity、UV chart identity、normal-sharing membership 必須分離。相同位置不代表應刪除重複 vertex；若直接 weld vertices，會破壞左右 chart 的 UV、material mapping 與 index ownership。
- joined rise normal 依所有 incident triangle 的未正規化 cross products 累加後才 normalize，再複製到全部 chart copies。若更新 pose 或 particle position，必須在所有相關 copy 更新後重新計算 canonical normal；不能先各自計算後用平均 unit normal 取代 area-weighted sum。

#### 3.9.5 內褲 panel、襠底縫合與 binding

- `modalBriefs` 是獨立 opaque inner garment，不併入 body skin，也不是 hosiery mesh 的替代物。它由左右 panel、中央 joins、saddle seam、under-seat region、waist/leg-opening binding 組成；各 panel 的 index/winding、UV 與 normal ownership 獨立。
- 兩側 panel 依 leg-opening cut height 與 brief waist profile 建立 64 個高度 rows。下段用 `fittedTriangle` 從相應 skin triangle 取得 barycentric position/normal，再沿局部 normal 加 ease；上段改從 pelvic surface 取樣。不得把整片 briefs 只投影到一個簡化 pelvis ellipse。
- `fittedTriangle` 的 cell 與對角線選擇必須和 skin grid 的 triangle topology 相同；否則 garment panel 在 cell 對角線兩側會取到不同支撐三角形，造成縫線漂移或局部穿面。
- Native 已有 §3.5 所述的 fitted-surface evaluator 與完整 briefs mesh builder；目前 scene construction 建立 briefs owner，renderer 以獨立 modalBriefs knitted material pass 繪製，並提供 nearest-hit blocker／skirt liner source。此整合不代表 briefs 的逐 pixel／所有 pose acceptance 已完成；目前驗收界線見 `WORK_STATUS.md`。
- 左右 panel 透過 saddle stations、sew rows 與中央 binding 連接。binding 需由局部 normal/chord/inward frame 產生 turned edge profile；panel seam normal smoothing 的 spatial neighborhood 是 render normal 修飾，不應寫入物理 stitch graph。
- Briefs 必須維持 opaque depth coverage，並出現在最近命中遮擋集合中。它也參與 `dressHull` 的 skirt liner 建置；但原始 hosiery drag solver 沒有逐粒子對 modalBriefs triangle 執行獨立 mesh projection，不能在移植規格中宣稱已有這種碰撞。

#### 3.9.6 幾何區域的建置與消費關係

| 幾何區域 | CPU 建置／狀態 | 主要消費者 | 不可混淆的邊界 |
|---|---|---|---|
| cropped torso yoke／abdomen skin | profile／pelvic evaluator + `SilkTorsoGeometry` static meshes；abdomen 另存 `heightAboveBand` | 待 renderer 接入後供 solid draw、picking blocker、leg upper transition 與 waistband shader 使用 | 只含 HTML 裁切 torso 區域，不是完整 upper body，也不是獨立布料 solver |
| 左右腿 skin | side-aware legPoint grid、skin normals | solid draw、腿部碰撞採樣基礎、pose 更新 | 與 hosiery positions 分開 |
| 左右 hosiery leg charts | tightsGeometry、rest/current particles、stretch/wale | stocking draw、drag patch、shadow caster | U seam duplicates 不因 normal closure 焊接 |
| rise／襠底 bridge | 8 bridge bands、canonical stitch graph、copies | continuous draw、rise patch、joined normals | render copies 與物理代表點分離 |
| 褲襪骨盆部 | tightsSupport 上段 + rise chart | stocking draw、rise mechanics、shadow caster | 不能用單一 pelvic ellipse 代替 |
| pelvicSaddle | rail/crown/section mesh | opaque support、brief/rise fitting、picking | 不等於 hosiery rise 或 briefs |
| modalBriefs | panel/saddle/binding mesh | opaque draw、picking blocker、dressHull liners | 無專屬 hosiery particle collider |
| skirt hull | polar support/contact/hanging fields | fitted skirt、stocking-to-skirt contact | 不是 body collider 或 hosiery-vs-briefs solver |

### 3.10 Collision proxy 分層與實際接觸邊界

幾何 mesh、pickable surface 與 solver collider 是不同概念。native 不應因某物件能被 ray hit，就假定它一定參與粒子碰撞；也不應因 GPU shader 能讀取 vertex buffer，就假定該 mesh 已成為物理 authoritative state。

1. **腿部 radial support。** 每條腿從 `silk_geometry_build_leg_colliders` 產生 257 個高度 rows，每 row 129 個方位 samples，另保存 center、broad-phase bound、base radius。每個 sample 由 `legSectionPoint` 對指定 body-local height 求截面交點，故已包含 thigh relief、上端 half-pelvis transition 及 side-specific stance。不可將其替換成單一 capsule 或 sphere，否則 knee、calf、medial arch 與 pelvis transition 的方位輪廓都會消失。
2. **Own／peer projection。** `silk_stocking_project_radial_collision` 將 particle 高度映射至相鄰 collider rows，先插值 center，再對方位 samples 插值半徑。Own padding 為 .005，peer padding 為 .010；越過另一腿時使用 previous xz 恢復進入側方向。這個投影只修正 xz，不是完整 3D continuous collision detection。
3. **Face-interior projection。** 一般 leg patch 除 node projection 外，還需檢查兩個 edge midpoints、diagonal midpoint 與兩個 triangle centroids。命中時將相同 xz correction 分配至該 sample 的 participants；最多三輪，每輪後再作 node projection，沒有接觸時 early exit。此處的順序與 in-place dependency 不能被未驗證的 parallel scatter 取代。
4. **Rise 支撐。** Rise particle 以 canonical stitch rest normal 維持 one-sided non-penetration；normal load、lift、tangential shear 與 slide factor 調整拖曳 target，並非對 briefs mesh 做逐三角形碰撞。這是來源的接觸近似模型，文件不得將它升格成經驗證的 garment-to-garment friction solver。
5. **Briefs 與 saddle。** Briefs 是 opaque pick blocker、褲襪 overBrief 幾何偏移的參考面，並提供 `dressHull` liner。`clearLegSurface` 與 hosiery `physics(dt)` 的實際投影對象是 own/peer leg radial colliders；沒有 modalBriefs triangle collider、briefs friction solve 或 briefs particle contact buffer。若未來決定新增，必須標為新演算法並另行做穿透、穩定性與視覺等價驗收。
6. **Skirt support field。** `dressHull` 是裙子的極座標支撐／接觸場：高度範圍 2.39–4.39、144 個垂直 intervals、128 個方位 bins，資料排列為 145×129 並保留週期 seam。`radii` 是基礎支撐，`liners` 從 briefs 與 hosiery rest triangles 取得截面外層限制，`contact` 儲存目前 substep 的 stocking deposit，`hanging` 則描述下垂支撐；四者不可合併成一張通用 collider。
7. **Contact deposit。** `dressHull.deposit` 只接受高度範圍內且沒有落在基礎 hull 內部太多的 hosiery patch positions，更新中心及周圍 ±2 row/azimuth bins 的 max contact，並同步週期 seam。它在同一 fixed substep 的 skirt step 前執行；`sample` 讀取 max(radii,contact)，不能把 `deposit` 與 `sample` 合併或延後至 render frame。

碰撞驗收至少分開記錄 own-leg penetration、peer-leg penetration、face sample penetration、rise one-sided violation、briefs visual overlap、skirt hull contact displacement。若報告只有一個總 penetration 數值，無法判斷是哪個 proxy 或 layer 造成偏差。

### 3.11 未來 geometry extension 的 comment-only 預留

以下程式碼區塊只保留設計註解與可能的責任邊界；不是函式原型、可編譯宣告或本階段工作項目。不得因此新增 foot/head/upper-garment mesh、buffer、texture、collider、draw pass 或 UI。

```c
/*
 * FUTURE EXTENSION RESERVATION — comments only; no current implementation.
 *
 * Foot skin geometry:
 * - Keep left/right foot region IDs separate from leg chart IDs.
 * - Extend from the ankle boundary into heel, sole, dorsum and toe regions.
 * - Define stable rest topology, UV charts, normal seams and ankle attachment
 *   before adding any foot pose or contact state.
 *
 * Hosiery foot geometry:
 * - Continue the hosiery material chart across the ankle with an explicit
 *   ankle transition/seam policy; do not stretch the leg UV chart to fake it.
 * - Reserve foot rest-wale, stretch and yarn-shadow attributes, plus toe/heel
 *   and sole contact proxies; keep these distinct from the leg radial table.
 *
 * Upper body and head:
 * - Reserve separate body-region builders for torso, shoulder, neck and head.
 * - Keep each region's profile, topology, UV/material data and collision proxy
 *   ownership explicit; connect them through named boundary loops.
 *
 * Other upper-body garments:
 * - Give each garment a stable region/layer ID, rest mesh, material set,
 *   pick priority and optional collision proxy.
 * - Keep garment-to-body fitting and garment-to-garment contact as separate
 *   contracts; do not assume every visible layer is a physical collider.
 *
 * Future resource/renderer slots:
 * - Reserve per-region static/dynamic vertex data, index ranges, bounds,
 *   material bindings and shadow invalidation dependencies.
 * - No slot becomes an active resource until a separate plan and tests exist.
 */
```


## 4. Stocking picking 與拖拉

### 4.1 `silk_renderer_pick_surface`

**目前已實作的第一階段（current hosiery positions／nearest-hit reference）：**

- API 位於 `src/renderer_pick.h`／`src/renderer_pick.c`。輸入 `SilkSceneGeometry`、`SilkCamera`、client pointer pixel 與 viewport 尺寸；輸出 disposition、surface enum、mesh-local triangle index、三個 vertex indices、barycentric、UV、position／normal 及 ray distance。
- Orthographic ray 由 `focus - forward × distance` 建立 origin，再加 pointer 對應的 camera right/up offset；orthographic height 使用 `overview_height / zoom_factor`。near/far clipping 與 renderer 共用 camera render constants 0.03／25.0。
- 目前掃描 renderer 的 11 個 scene slots：torso yoke／abdomen、左右 leg skin、pelvic saddle、briefs、左右 hosiery、skirt outer、waistband、hem-facing。左右 hosiery slots 讀取 SilkStockingMesh 的 current positions／normals；skirt outer／hem-facing 在 skirt simulation owner initialized 時讀取 skirt_simulation.render_mesh／hem_facing_mesh，與 renderer dynamic VBs 使用相同 CPU arrays；waistband 與 body／briefs／saddle 等尚未變形的 slots 仍讀 rest geometry。只有 geometry-only test fixture 沒有 initialized skirt simulation 時，outer／hem 才 fallback 到 rest geometry。Triangle intersection 使用 double intermediate 的 Möller–Trumbore；不做 backface culling，與當前 diagnostic rasterizer 的 no-cull state 一致。以實際 ray distance 決定 nearest hit，不以 mesh traversal order 決定；距離相同（1e-7 tolerance）時保守優先 BLOCKED surface。
- disposition：無 hit 為 `NONE`；最近 hit 為非 hosiery surface 時為 `BLOCKED`；最近 hit 為任一 hosiery chart 時為 `STOCKING`。錯誤 index／非有限 hit data 使呼叫失敗，result 保持原值。零長度 vertex-normal interpolation 以 hit triangle geometric normal 作 fallback。
- 每次 `WM_LBUTTONDOWN` 都先建立明確的 `SilkLeftButtonState`，預設為 `CONSUMED`，並立即 `SetCapture`／`SetFocus`；之後才驗證 viewport 並呼叫一次 nearest-hit picker。`silk_renderer_pick_classify_region` 再依 disposition＋surface 的一致組合分類為 `BACKGROUND`、`STOCKING`、`SKIRT`、`OTHER` 或 `INVALID`。`BACKGROUND`（`NONE/NONE`）與 `OTHER`（最近命中為 torso／leg skin／saddle／briefs 等非絲襪、非裙子表面）均視為位於絲襪／裙子區域之外，改為 `CAMERA_ORBIT`；`STOCKING` 只有在 ordinary／rise patch 與 drag 初始化成功後才改為 `STOCKING_DRAG`。`SKIRT` 包含 skirt outer、waistband、hem-facing；native skirt drag 尚未實作，因此目前保持 `CONSUMED` 至 mouse-up，未來必須新增獨立 skirt-drag owner，不可借用 `STOCKING_DRAG`。若 released patch 仍在 settling，新的 nearest STOCKING press 會先 park 舊 patch，再使用該次 press 的 captured hit 建立替代 patch；不重新 raycast。viewport 無效、picker／分類不一致或 patch 建立失敗仍保持 `CONSUMED`。前景 hit 仍先以 nearest distance 決定，不會穿透到後方絲襪。
- `WM_MOUSEMOVE` 不會再執行任何區域判定或 picker：`STOCKING_DRAG` 只更新同一 patch 的 bounded drag target；`CAMERA_ORBIT` 只更新 camera；`CONSUMED` 完全忽略移動。owner 在該次 press 期間不可改變，即使游標跨越絲襪、裙子或背景。第二次左鍵按下與右鍵 pan 起始在左鍵 owner 尚未解除時均被拒絕；wheel zoom 也在 consumed／active left owner 期間被 gate。`WM_LBUTTONUP` 僅結束 left owner；`WM_RBUTTONUP` 僅結束 right PAN。left owner 為 NONE 時，額外的 left-up 必須是 no-op，不能釋放 right PAN 的 capture。`WM_CAPTURECHANGED`、`WM_CANCELMODE`、`WM_KILLFOCUS`、`WM_ACTIVATEAPP(FALSE)`、close／destroy 與 main shutdown 會透過共同 cleanup，明確執行 left-up 與 right-up 兩條 owner-specific release transition，再統一釋放共用 capture。Stocking owner 在此轉移中結束 held drag 並保留 patch 進入 solver settling。Windows capture 使 mouse-up 即使發生在 client area 外仍路由回 capture window；詳見 Microsoft `SetCapture`／`WM_LBUTTONUP` 文件。
- Stocking drag 的 button-up 會將 drag held 設為 false，但保留 patch 進入 release settling；CPU solver park 後才由 main loop 清除 app interaction。Settling 中若 nearest hit 為 STOCKING，Win32 會以同一次 press 捕獲的 hit 先 park released patch，再經 captured-hit builder 建立新 patch；若命中 BACKGROUND／OTHER，則允許 orbit 且不 park 舊 patch；SKIRT／INVALID 仍保持 `CONSUMED`。這個 re-grab 路徑不會同時持有兩個 patch，亦不會穿透 nearest surface。
- hosiery picker 讀取 dynamic current positions／normals，與 stocking diagnostic VB 共用 CPU owner；skirt outer／hem-facing picker 亦讀取 simulation-owned current render meshes，與 renderer dynamic VBs 共用 positions／normals／indices／UV。Waistband、body、briefs 與 saddle 仍是 immutable rest geometry。日後若加入其他可見變形，hit-test owner 必須同步 draw data／transform，保持 triangle／UV／normal owner 對應。
- 原始 2,973,559-assertion／35,719-sample snapshot 已完整歸檔至 `WORK_LOG.md`；不得將其作為目前 source PASS。當前 regression 狀態見 `WORK_STATUS.md`。

正式場景的 11 個 hit-test scene slots 仍以 ray distance 選出唯一 nearest surface，不得穿透前景去選後方絲襪。Nearest STOCKING 才能建立 hosiery patch；nearest skirt／waistband／hem-facing 分類為 `SKIRT`，目前消耗左鍵等待 release；nearest torso／leg skin／saddle／briefs 等其他場景 surface 分類為 `OTHER`，依本輪控制要求視為絲襪／裙子區域之外而啟動 camera orbit；`NONE/NONE` 的空白背景亦啟動 orbit。`OTHER` 的 orbit 是明確的 input mapping，不代表 picker 將該 surface 誤認為背景，也不代表對該 mesh 執行穿透 picking。裙子 hit 不得映射到 stocking solver；待裙子拖拉功能實作時，需新增獨立 state、drag data、solver handoff 與 release lifecycle。

**目前功能界線：**ordinary builder 只接受 `0.02 <= pick.position.y <= 2.72` 的腿段；低於 0.02 的 ankle-end hit 依來源規則忽略；高於 2.72 的 hit 交由 canonical rise-stitch BFS patch。Topology、原始 pick 與 SilkStockingDrag 由 SilkApp.stocking_interaction 持有。Button-down 當刻正規化的 camera forward 是 world-space drag-plane normal，之後不隨 camera 更新。`silk_renderer_build_pointer_ray` 先在 world space 建立 orthographic ray；picker 再依目前 `SilkBodyTransform` inverse-transform 成 body-local ray 與 CPU mesh 相交，`SilkRendererPick.position` 仍為 body-local。`silk_renderer_intersect_ray_plane` 以 double intermediate 求 world-space forward-ray intersection；平行、退化或交點在 camera 後方時失敗且不改寫輸出。`silk_stocking_update_drag_target` 保存 raw delta／tension，將平面內位移依 no-tear project override 限制至 0.918 model units，再套 bounded-length depth offset 並 inverse-transform 為 body-local solver target。`silk_main_update_body_transform` 在 fixed-step batch、post-substep derived data 與 dynamic VB uploads 後、renderer draw 前更新共享 transform；CPU geometry／solver／collider／patch ownership 仍維持 body-local。Current-state hosiery／skirt picking、CPU stocking physics／release settling、derived-data 與 dynamic VBs 均已 source-integrated；picker 仍為逐 triangle CPU scan，未建立 BVH/refit。任何未來 BVH/refit 均須與 reference 比較 hit distance、surface、triangle 與 barycentric。

### 4.2 `silk_stocking_build_leg_patch`

**Ordinary patch builder：**`src/stocking.h`／`src/stocking.c` 提供 `silk_stocking_build_leg_patch` 與 `silk_stocking_destroy_patch`。輸入 initialized profiles、對應 side 的 `SilkStockingMesh`、`SILK_RENDERER_PICK_DISPOSITION_STOCKING` 的 `SilkRendererPick`；驗證 hit triangle、indices、barycentric、UV、position 一致，再依 SILK_REF §14.7.2 建立 ordinary patch 的橢圓支撐區域。實作包含 `reach=min(0.68,2.6*radius)`、U=128/V=140 chart、U seam wrap、row 1…139 範圍、saddle cut exclusion、`(1-d)^2.35` node weight、`(1-d)^1.35` load weight、rest normal、zero displacement／velocity、四向 local neighbor indices、完整 quad 的 xyz-component contact-face offsets，以及 `3*(centerY*(U+1)+centerX)` anchor offset。所有 arrays 由 patch 擁有；建立採 temporary aggregate，失敗不改寫 destination，destroy 可重複呼叫。Regression source 檢查 seam-wrap neighbor、node/load weights、neighbor ranges、contact-face component offsets、anchor component offset、saddle cut row exclusion、low-end y<0.02 rejection、rise-height y>2.72 rejection、side mismatch、invalid input／occupied destination transactionality 與 idempotent destroy。這是 topology builder contract；CPU solver consumption、live positions／normals 與 release lifecycle 另見 §§4.6–4.8。

### 4.3 `silk_stocking_build_rise_patch`

**已建立 topology-only builder，現已接入 static pick path：**`src/stocking.h`／`src/stocking.c` 提供 `silk_stocking_build_rise_patch` 與 `silk_stocking_destroy_rise_patch`。輸入 canonical `SilkRiseStitchGraph`、依序為 side=-1／side=+1 的兩張 `SilkStockingMesh`、及 static rest-chart `SilkRendererPick`。Builder 驗證 pick surface／side、triangle indices、barycentric sum／range、UV／position interpolation 與 rise ID；dominant barycentric vertex 採 source 的 first-maximum tie rule 作 anchor。它從 anchor rise ID 開始，依第一個 stitch copy 讀取代表位置，以 `sqrt(((x-cx)/.68)^2+((y-cy)/.73)^2+((z-cz)/.68)^2)` 決定 traversal；距離 `d>=1` 時不加 node 且不繼續展開。對 `d<1` 的 stitch，先依 adjacency enqueue，再依 source 順序排除 `y>=tightsTop-.012` 的 node；本 branch source 常數為 `tightsTop=4.015`，故納入條件為 `y<4.003`，但被高度排除的 stitch 仍可連通其下方 adjacency。納入的 node 保存 representative chart／vertex／row／rest normal、`(1-d)^2.35` weight、`(1-d)^1.35` load weight、zero displacement／velocity、全部 canonical chart copies，以及只指向 patch-local node 的 neighbor indices。Patch 同時保存 anchor chart／xyz-component offset 與左右 chart bitmask；三組 arrays 由 patch 擁有，建置失敗不改寫 destination，destroy 可重複呼叫。

Regression 在 `tests/math_test.c` 以實際 scene graph 尋找一個 y 位於範圍內且同時有左右 chart copies 的 joined stitch，驗證 anchor、跨 chart mask／copy identity、代表 normal、row、weights、zero dynamics、local adjacency、height cutoff、invalid barycentric input、occupied destination 與 idempotent destroy。該 fixture 已註冊於 math test runner；最新 Debug aggregate PASS 見 `WORK_STATUS.md`。此 API／topology regression 不取代 Win32 message／capture／focus／resize replay。

**Current integration boundary：**ordinary／rise patch 不只是 topology descriptor；CPU solver 以 patch-owned displacement／velocity 與 canonical rise copies 更新 current positions，並在 solver／post-substep transaction 中同步 normals、strain、bounds 與 release settling。Picker 讀取 live hosiery positions／normals；drag plane／target 由同一 captured hit 與 body-local transform 契約建立。Rest geometry、render chart copies 與 canonical physical stitch identities 仍是不同 owner，不可 weld 成單一 vertex。

### 4.4 `silk_stocking_begin_drag`

目前 `SilkStockingDrag` 保存 world anchor、固定 plane normal、raw／bounded world delta、body-local target、raw length／tension、depth offset、`anchor_rest_position`、`age_seconds`、`solver_initialized`、initialized 與 held。Pointer input state 與普通／rise patch 的 node displacement／velocity、neighbors、copies、contact-face offsets 分開擁有；`silk_stocking_step_cpu_reference` 消費 drag target 更新 solver state，並以 scene-owned colliders 與 borrowed skirt contact hull 執行 physics／contact。`SilkStockingDrag` 不等於 patch topology，也不應與 patch nodes／rise copies 合併成同一 ownership object。

### 4.5 `silk_stocking_update_drag_target`

silk_stocking_update_drag_target 先以共用 orthographic pointer ray 與 mouse-down 固定 plane 求交點，得到 world-space delta，再以 body orientation 的 inverse rotation（不套 translation）轉成 body-local target。來源 limit：

`limit = 0.29 + 0.56*(elastic/100) + denier*0.0022`

本專案 elastic=65、denier=120，source limit=`0.918` model units。來源 depth offset 為 `0.016 + min(0.40, length*0.57)`。

**No-tear 專案覆寫：**目前 C input path 保留未截斷的 raw_delta_world、raw_delta_length 與 raw_tension（所以 tension 可大於 1），但先將 drag-plane 平面內的位移長度限制在 0.918，再依 bounded length 計算 depth offset，最後轉成 body-local target_body_local。這讓輸入可持續至 button-up，而 solver input 不會隨 pointer 距離無界增加；depth offset 仍使 target 長度不等於 0.918。tension>=1 不呼叫 tear、rip cue 或 auto-release。這是專案覆寫，不是 HTML 在 tension>=1 後的行為。Target 由 CPU stocking reference solver 消費，並經 collision／contact deposit、release settling 與 post-substep derived-data 更新；真實 Win32 message／capture lifecycle replay 仍列於 `WORK_STATUS.md` 的 pending acceptance。

### 4.6 silk_stocking_step_cpu_reference

**Legacy model notice:** 本節的 spring constants 與 update sequence 是目前 HTML-derived solver 的實作紀錄，不是已校準的 hosiery constitutive law；新 target model 應按 `HOSIERY_PHYSICS_ROADMAP.md` 另立 state／parameters／CPU reference。此函式保留作 legacy regression／A-B comparison，不以 HTML trajectory parity 阻止新模型。

**CPU reference integration／collision contract：**`silk_stocking_step_cpu_reference` 只接受 1/90 s fixed step，要求 ordinary／rise patch 恰有一個 active owner，並明確接收 scene-owned `SilkLegColliders` 與 borrowed `SilkSkirtCollisionHull` contact owner；caller 每個 fixed substep 先 clear contact field，solver 在碰撞修正／chart-copy 同步完成後 deposit，且不自行 clear。Velocity pass 先完整讀取舊 displacement 計算 neighbor coupling；下一 pass 才積分 displacement，執行 one-sided rest-normal constraint 與 collision correction。held spring=760、release spring=180+100×0.65=245，coupling held=70／release=110，damping held=34／ordinary release=12.55／rise release=2×sqrt(245)。Rise force 另依 rest normal 分解 normal load、tangent shear 與 slide/outward components。

Ordinary patch 依序執行 own radial projection、y<3.23 的 peer projection、ordinary face correction；face correction 在每個 complete quad 內依 AB、AC、AD、ABD、ACD 順序取樣，最多三輪，未觸碰時 early exit，每輪有修正後重新執行 node radial projection。Radial projection 使用既有 collider sampler、own／peer padding、peer previous-direction fallback 與退化距離 fallback；collision correction 後依來源閾值同步 x/z displacement 與 velocity（velocity clamp 為 ±4）。U seam 在所有 face corrections 後同步。

**2026-12-19 broadphase source optimization（採納驗證 pending）：**先由 `silk_geometry_sample_leg_collider_broadphase` 取得 height-only interpolated center／row bound；若 candidate 距離大於該 bound，直接保留原位置，跳過 angular `atan2` 與 radial interpolation。其餘 candidate 仍執行完整 sampler，previous-direction fallback 仍可再次依 fallback angle 取樣。Height-only API 與 exact sampler 共用 row-pair calculation；目前未改變 own／peer padding、ordinary/rise node order、face AB／AC／AD／ABD／ACD 次序、三輪限制、U seam 或 displacement/velocity reconciliation。

Rise patch 只對 canonical representative 的 rest position／current position 執行一次積分與 lower-rise collision，再將同一 current position 逐分量寫給所有 chart copies。這是必要語意：rise stitch key 以座標量化建立，copies 的 rest positions 不保證逐位元相同；不可對每個 copy 各自計算 rest_position + displacement。Solver 將上一 substep current position 暫存於 patch node，供 peer fallback 與 collision velocity reconciliation 使用。

silk_stocking_end_drag 會清除 held target，保留 node velocity／displacement 進入 release spring；release tension 以 exp(-9dt) 衰減。release age 嚴格超過 0.98 s 時 park helper 將受影響 chart current positions／normals 恢復 rest、stretch 清零並釋放 patch／drag state。

**本輪新增（2026-12-19）：**silk_stocking_step_cpu_reference 現於 ordinary／rise collision 與 seam／canonical-copy 修正後，對 current patch nodes 中 y>2.54 的點呼叫 silk_skirt_deposit_collision_contact；rise 只從 canonical representative deposit 一次。Contact hull 在 solver 開始前驗證為 initialized、arrays／sample_count 完整且 center_z finite；storage 由 caller 借用，solver 不持有或清除。Deposit 位於 release age 累進與 0.98 s park 之前，最後一個 settling substep 仍會留下 contact field。

**Collision regression contract：**`tests/math_test.c::silk_test_stocking_cpu_collision_regressions` 以獨立 mesh positions、collider rows 與 contact arrays 建立 isolated fixture，不寫回 scene-owned storage。它直接執行 CPU reference，驗證 own +0.005／peer +0.010 padding、非均勻 angular radius 下從 current -X 改採 previous +X 後重新取樣、current／previous near-zero 及 deterministic degenerate fallback；另以 synthetic face quad 分別隔離 AB、AC、AD、ABD、ACD，檢查參與頂點的共同 correction。額外 fixture 驗證 AB correction 對同一 pass 後續 AC sample 的 in-place 影響、三輪上限及 no-contact early exit。既有 `silk_test_geometry_leg_colliders` 覆核 collider height-row／angular interpolation。此 fixture 由 `silk_test_scene_geometry_owner` 呼叫並包含於目前 Debug aggregate PASS；log 不單獨列出 fixture assertion count。
**Derived-data integration：**ordinary／rise strain、current chart normals／seams、joined rise normals 與 current bounds 有 CPU API，並由 main 在 fixed-step batch 後呼叫；兩 chart outputs 先 staging，通過 finite checks 才 atomic commit。Pose/reflex、Win32 release／capture-loss settling lifecycle、skirt solver 同 substep 呼叫與 dynamic renderer upload 均已 source-integrated；完整 Win32 message replay、HTML golden comparison 與 pixel acceptance 仍待完成。Regression source 包含 collision/contact 與 derived-data fixtures；目前 Debug aggregate PASS 見 `WORK_STATUS.md`。

不得以 simultaneous in-place multithread writes 取代先讀舊狀態的流程。若改成 ping-pong，記錄 source/destination state version 並逐步比對 reference。

### 4.7 silk_stocking_project_radial_collision／silk_stocking_correct_patch_faces

**Radial projection contract：**Radial projection 透過既有 `silk_geometry_sample_leg_collider` 取得 height-row／angular interpolation，保留 own／peer padding、peer previous radial direction fallback 及退化距離 fallback。Ordinary patch 先對 own leg 做 radial projection，再於 y<3.23 時投影 peer leg。Rise patch 僅在 canonical representative rest y<=3.00 的 lower-rise nodes 做同樣 own／peer projection；上方 continuous hip panel 不套用腿部圓柱碰撞。

Face correction 只用於 ordinary patch。每個 quad 以第一個 vertex 的 source collider row bound+0.13 做 broadphase，之後依序檢查 AB、AC、AD、ABD、ACD 的 edge midpoint／triangle centroid；穿入 peer collider 時，將同一 x/z correction 加回該 sample 的參與頂點。最多三輪，未觸碰時 early exit；每輪有更動後重新執行所有 patch nodes 的 own／peer radial projection。最後依來源 0.00001 threshold 修正 displacement 與 velocity，velocity 夾限 ±4。這是 source 的離散 face-interior correction，不是 continuous collision detection。

**驗收狀態：**上述 numeric fixtures 已登錄 math test runner；目前人工 Debug suite aggregate result 見 `WORK_STATUS.md`。CPU face correction 仍是 source-order serial in-place implementation。GPU wavefront 只有在 face dependency graph 驗證後才可啟用：同一 wave faces 不共享 vertices；所有共享 vertex face 的 wave order 必須保留 HTML row-major dependency；wave barrier 必須由所有 threads 一致通過。不得只因 workgroup 內不衝突就省略跨 group ordering。

### 4.8 silk_stocking_update_derived_data／silk_stocking_end_drag

**Source implementation（2026-12-19；UCRT64 verification pending）：**silk_stocking_end_drag 清除 held flag／target，保留 velocity／displacement 進入 release integration；silk_stocking_step_cpu_reference 在 release age 嚴格超過 0.98 s 時 park，將 affected chart positions／normals 還原 rest、stretch 清零並釋放 patch／drag。

新增 silk_stocking_update_derived_data 作為 CPU reference 的 post-substep derived-data transaction；呼叫端應在全部 fixed substeps 完成後，且 active patch 尚存在時呼叫。此函式要求 ordinary／rise patch 恰有一個 initialized owner、drag 已 solver-initialized、兩個 chart 與 rise graph 合法。沒有 active patch 時回傳成功 no-op。**已由 main loop 在全部 substeps 完成後接線**；若 patch 在最後 substep park，park 已恢復 rest/current state，main 會略過 derived-data transaction 並同步該 frame 的 stocking VB。

- **Ordinary strain：**以 anchor current-versus-rest displacement length 作 load；對 patch nodes 比較 current/rest tangent frame。area=currentCrossLength/max(1e-6,baseCrossLength)；axial=max(currentAcrossLength/max(1e-4,baseAcrossLength),currentUpLength/max(1e-4,baseUpLength)）。extension=.74×max(0,area−1)+.42×max(0,axial−1)+.95×load×loadWeight×smooth(.50,1,area)。U seam 的最後一欄同步首欄 stretch。
- **Rise strain：**對 graph neighbors 中 rest edge length>.002 的有效邊，計算 current edge length/rest edge length−1 的最大值；每個 chart copy 寫入相同 extension+.95×load×loadWeight。
- **Current normals／bounds：**`silk_geometry_rebuild_stocking_derived_data` 以 candidate current positions 累積 area-weighted triangle normals，套用 leg-chart U seam 與 saddle-boundary normal policy，再產生 current bounding sphere。接著 `silk_geometry_update_rise_stitch_normals` 以 joined rise faces 重算並同步所有 chart copies 的 current normals。
- **Atomic commit：**先為兩 charts 配置 scratch normals／stretch，分別建立 current normals／bounds，再計算 active patch strain 與 joined rise normals；所有計算及 finite checks 成功後，才一起更新兩 chart 的 normals、stretch、bounds。任何一步失敗都不得部分發布 outputs。
- **Rest bounds／release park：**`SilkStockingMesh.rest_bounds_center/rest_bounds_radius` 保存目前 rest-geometry epoch 的 bounding sphere；在該 pose epoch 的 fixed-step simulation 中保持不變，`bounds_center/bounds_radius` 則是 mutable current-state sphere。若未來 `silk_body_apply_leg_pose` 改動 rest chart positions，必須在同一 pose update 中重新計算 rest bounds，並與 rest/current geometry 一起發布；不得沿用舊 pose 的 sphere。ordinary／rise park 還原 affected chart positions、normals、stretch 時，也還原 current bounds 至該 epoch 的 rest bounds，避免 positions 已回 rest 卻留下舊 deformed sphere。

**Regression source：**`tests/math_test.c` 已加入 ordinary／rise derived-data fixtures，檢查 current strain、兩 chart bounds containment、U seam normals、rise-copy stretch／joined normals exact equality、非 finite input 導致失敗時所有 chart outputs 保持不變，以及 ordinary／rise park 後 bounds exact restore。這些 fixtures 由 math test runner 執行；目前 Debug suite aggregate PASS 見 `WORK_STATUS.md`，log 不提供 fixture-specific assertion counts。

Main loop 已在全部 fixed substeps 後呼叫 derived-data transaction，並在 state changed 時更新 dynamic stocking vertex buffers；active release-settling patch 保留至 park。使用者已在 Debug／Release 實機確認 stocking pull 能正確影響 skirt solver 的可見形變。此項 runtime integration 已接線；最新人工 Debug／Release build 及 runtime smoke 見 `WORK_STATUS.md`。本輪 source validation 的剩餘項目為 Win32 message／capture replay、HTML numerical reference 與 renderer pixel/hazard acceptance。

tear、rip sound、tear pulse 與 damage-relief 分支全部移除；但原始 HTML 的非破損 load-induced leg/body pose 並非 tear-only，必須保留。其函式契約補於 §4.9。updateContactSkin 只在存在 holes 且 patch 非-rise 時生效；因本專案永不建立 holes，整個 hole-relief branch 應排除，不可誤刪完整 intact-yarn shadow。

### 4.9 `silk_body_update_pull_pose`／`silk_body_update_reflex_pose`

這是原始 HTML 隨絲襪拉伸產生的非破損姿勢回應，不依賴手模型，也不依賴 tearing。專案不移植 glove mesh，但不能因此刪除這個可見 body/leg response。

1. `silk_body_calculate_pose_travel` 對每條腿、每個 collider row 與 geometry row 計算 rest-relative pose displacement。令 y 為 body-local height，side 為腿側；先計算 w=smooth(0.38,1.61,y)^1.18*(1-smooth(1.66,3.00,y))，再令 available=max(0,abs(legCenter(y,side).x)-sampleProfile(y,1)-0.023)；輸出 x 位移為 min(w*0.162,available)*(-side)，z 位移為 w*0.055。單位仍是 model-space，不轉成 SI。**Native implementation:** `silk_geometry_sample_leg_pose_travel` exposes the source-derived full-load displacement; the 257-row radial-collider builder consumes the same internal sampler while retaining its original double-precision row-height evaluation. `src/body_pose.c` scales this displacement by each leg's current reflex amount and applies the resulting row offsets to the bilateral skin and hosiery charts.

The public pose-travel sampler accepts only y values in the leg curve's closed landmark interval (0…3.92 model units on this branch). This is intentionally stricter than the generic curve sampler's endpoint-clamp behavior: pose travel is undefined outside the leg chart and must fail without changing caller output. The public query and radial-collider row builder share this domain gate.
2. `silk_body_update_reflex_pose(dt)` 只在 stocking grab held 且 tension>0.065 時進入 loaded state。保留 onset、loadRate、excitation、lastLoad、active side、following 與 balance state；excitation 按 max(previous*exp(-dt/0.68),smooth(0.25,1.6,loadRate)) 更新，loaded onset 首次跨過 0.055 s 時設為 1。load 在 onset 已成立後按 smooth(0.065,0.66,tension) 更新。
3. reflex target 僅保留非破損 load term：load*(0.49+0.51*excitation)。原始 pulse／tear pulse 的 0.19 s 觸發及 target 的 pulse max branch 移除。上升時 omega=18，下降時 omega=8.7；採來源的解析 critically-damped update：error=value-target、b=velocity+omega*error、e=exp(-omega*dt)、value=clamp(target+(error+b*dt)*e,0,1)、velocity=(velocity-omega*b*dt)*e。另一側跟隨目標為 active value×0.88、時間係數 8.2/s；body balance 以 6.5/s 跟隨。
4. `silk_body_apply_leg_pose(leg,value)` 依 pose rows 更新 calmRest/rest、可見 stocking positions、skin positions、collider row centers。若該 leg 有 live patch，保留 current-visible position 相對 rest 的 patch displacement；若無 live patch，將 visible stocking position 設為新的 pose rest。每次更新 position 後重算 skin/cloth normals、normal seam、bounds；joined rise stitches 的 normals 在兩腿更新後合併更新。
5. `silk_body_swing_step(dt)` 已 source-integrated：每個 physics fixed substep 以 held stocking target 的 x／y 分量更新 swing velocity／offset，sway scale 為 0.065／0.05，spring／damping 為 62／6；未 held 時 forcing 為零，tension 按 exp(-9dt) 衰減。其 render-frame 消費端由 `silk_main_update_body_transform` 讀取 `swing.x`、`reflex.balance` 與 display elapsed time，委派 `silk_body_pose_evaluate_body_transform` 計算 body Z rotation（先 clamp ±0.045，再加預設 breathing term `sin(elapsed×0.77)×0.0022`）及 body.position.x=`sin(rotation)×0.22`。此 helper 的 source mapping 與 450-frame regression 見 §6.9／`WORK_LOG.md#detail-1437`；Renderer／picker／drag／yarn-shadow 仍使用同一共享 rigid transform。此公式對應 HTML 預設 non-reduced-motion 路徑，不代表人體生物力學或布料材料參數。
6. pose update 同時影響 collider centers、pick surface、skin、stocking rest/current state；不可只旋轉 body transform 或只移動 GPU particles，否則下一次 pick/collision 會和畫面分離。

**Native connection status：**`src/body_pose.h`／`.c` 現已提供 app-owned reflex controller 與 bilateral pose transaction。Main loop 在 display dt clamp 後、fixed-step accumulator 前呼叫一次 `silk_body_pose_advance_reflex`／`silk_body_pose_apply`；不在 1/90 s loop 重複推進 reflex。Controller 保留 onset／excitation／lastLoad／active side／following／balance，使用 source 的 load threshold、0.055 s onset、critically-damped constants 與 contralateral 0.88／8.2 s⁻¹／balance 6.5 s⁻¹；tear pulse branch 排除。Balance state 由 `silk_main_update_body_transform` 轉為 body Z rotation，並與 pull-swing／idle term 合成；目前 target build／runtime smoke 見 `WORK_STATUS.md`，完整 pose／pixel acceptance 仍未完成。

Fixed-step pull-swing 已 source-integrated：`SilkApp.body_swing` 持有 body-local offset／velocity／tension；`silk_main_fixed_substep` 在 contact clear 後、stocking solver 前，每個 1/90 s substep 呼叫 `silk_body_swing_step`，不因沒有 active patch 而跳過。Held target 僅取 body-local x/y，沿用 0.065／0.05 sway scale、spring 62、damping 6 的 velocity-first 更新；released／absent pull 改用零 forcing，tension 按 exp(-9dt) 衰減。Skirt pinch 不移植。Pull-swing state 已由 post-substep `silk_main_update_body_transform` 消費；body transform 接至 renderer／picker／drag，yarn-shadow light direction 亦轉換至 body-local 後依 dirty threshold 更新。最新 Debug regression／runtime smoke 見 `WORK_STATUS.md`，完整逐步 HTML golden comparison 仍未完成。

Pose transaction 將兩側 skin positions／normals／bounds、hosiery rest/current positions／rest wale／rest-current normals／bounds、joined rise normals、rise graph rest anchors 與 radial collider centers 一致更新；candidate arrays 在 commit 前完成 finite、patch index 與 collider data checks。若 ordinary／rise patch 仍 active，保留每個 current vertex 相對舊 rest 的 displacement，並更新該 patch node 的 rest normal／previous position；drag.anchor_rest_position 保持不變，仍供 solver anchor offset compensation。Strain anchor load 已改用 current anchor 相對當前 posed rest anchor。Skin renderer slots 2／3 也已改為 dynamic vertex buffers，與 stocking slot 6／7 在 frame update 中同步。

Regression source 已新增 pose amount scaling、雙側更新、collider center、patch node frame rebasing、zero-pose restore 與 no-op checks。`silk_test_body_pose_reflex_reference`、450-step `silk_test_body_swing` 與 450-display-frame `silk_test_body_transform_animation` 均已由後續人工 Debug log 覆蓋；最新數字及 log scope 見 `WORK_STATUS.md`。這些人工 logs 仍早於 `WORK_LOG.md#detail-1438` 的 camera pointer-delta helper／trajectory change。
Pull-swing numerical checkpoint regression：`tests/math_test.c::silk_test_body_swing_html_reference` 以 1/90 s fixed step 執行 30 個 deterministic inputs，涵蓋兩段 held pull、release、re-grab 及 released 時刻意保留的 stale nonzero target；在 steps 5／10／16／21／30 比對靜態 offset、velocity、tension checkpoints，absolute tolerance 為 1e-12。Checkpoint 依 `silk.html` 的 no-pinch `physics(dt)` velocity-first spring／damping、position advance 與 release tension decay 建立。此 fixture 只釘住 pull-swing recurrence，不代表 stocking／skirt 完整 HTML golden trajectory；新增後尚未執行目標 Debug `make test`，以後續人工 `tests/compile.log` 驗證。

Acceptance：固定 pointer trajectory／fixed-step timestamps，比較 onset、active/contralateral pose、body balance、skin/stocking positions、collider centers、normals 與 bounds。只刪除 tear pulse；不得以 no-tear 為由刪除非破損 load pose。

### 4.10 分區 picking 與 solver collision 的責任界線

`silk_renderer_pick_surface` 應先對可見遮擋集合作 nearest-hit，再決定該命中是否可拖。原始集合包括 skirt、hem-facing、waistband、upper body、yoke、pelvic saddle、briefs 與左右 hosiery charts；hem hit 先映射至 skirt attachment。命中非 stocking 的前景 surface 必須回傳 blocked，而不是略過該物件再抓取後方絲襪。

- Stocking hit 使用 SilkStockingMesh.positions／normals current arrays、對應 index/UV 與 barycentric hit。rest_positions／rest_normals 保留作不可變 rest reference；ordinary／rise patch、collider 與 skirt rest builder 繼續使用 rest state。Builder 配置 current arrays 並複製 rest state；scene 建立 canonical rise graph 後，另以相同 current positions 更新 current rise-copy normals。Main fixed-step solver 寫入 current stocking positions；全部 substeps 完成後，derived-data transaction 更新 strain、current normals、rise-copy normals 與 bounds，再由 renderer 將同一組 current positions／normals 更新至 dynamic stocking VBs。Nearest-hit picker 同樣讀取 current arrays，因此同一 frame 的可見 diagnostic mesh 與 picking 使用一致狀態。Picker 仍是逐 triangle CPU scan，尚未建立 BVH/refit。
- 原始 hit 的低端 y<.02 被忽略；這個過濾屬於 hosiery 可拖曳範圍，不代表應刪除 leg skin geometry 或 ankle collider。
- `pelvicSaddle`、`modalBriefs`、skirt、hem、waistband、body 與 yoke 目前作遮擋／阻擋選取之用，不會因 pickable 而自動進入 hosiery node collision。
- 一般 leg patch 才執行 peer-leg face-interior correction；rise patch 由 canonical stitch graph、one-sided normal 與 rise target 分解處理。兩種 patch 的拓樸與 collision pass 不能共用一個假設「矩形 UV 區域」的 kernel。
- `dressHull` 只供 skirt support/contact。它不代替 radial leg collider，也不能被當成 briefs-vs-hosiery collision cache。

### 4.11 拉扯、回彈與 pose 的完整執行順序

本節串接 §§4.1–4.9 的函式，但必須區分 display clock、fixed-step physics 與 post-substep derived-data；三者在原始 `silk.html` 中不是同一個迴圈。
**Native connection status：**main loop 已接入 display-frame reflex／leg pose transaction（每 frame 一次、在 fixed-step accumulator 之前）、1/90 s accumulator、每 substep transient contact clear → silk_body_swing_step → active stocking solver/contact deposit → skirt CPU solver，以及 post-substep stocking derived-data／skirt flush。Pose transaction 同步 bilateral skin／hosiery rest-current geometry、rest-wale、normals／bounds、joined rise normals／rest anchors、radial collider centers 與 live patch node rest-normal／previous-position；leg skin slots 2／3、stocking slots 6／7 皆為 dynamic VB。Pointer-up／capture-loss／focus-loss 以 held=false 保留 patch 進入 release settling；settling 期間重新命中 STOCKING 時會 park 舊 patch 並從同次 press 的 captured hit 建立新 patch。`silk_body_swing_step` 與 `silk_main_update_body_transform` 均已 source-integrated；body transform 在 fixed-step／post-substep uploads 後、renderer draw 前更新，並供 picker、drag、renderer 與 yarn-shadow light mapping 共用。上述 source／regression 已納入目前人工 build／runtime evidence；完整 Win32 message replay 與 HTML golden comparison 仍待完成。

1. **Pointer／pick（事件階段）。** 對可見場景做 nearest-hit；取得 stocking triangle、barycentric、UV、world point。保存 anchor、owner leg、camera-facing drag plane 與 patch type。前景 skin／briefs／saddle／skirt 等 blocker hit 立即阻擋，不得穿透拾取後方 hosiery。
2. **Patch construction（CPU topology）。** hit 位於普通腿段時建 leg patch，處理 U seam wrap 並排除 saddle cut；hit 位於 rise 時取 dominant barycentric vertex，再沿 canonical stitch adjacency 建立 rise patch，保存所有 chart copies 與 owner legs。patch 完成後才切換 held state。
3. **Target update（display/input state）。** pointer move 以 ray-plane intersection 求 raw delta／tension，再套用本專案 bounded no-tear input policy。上限是 project override，不是 HTML 在 tear threshold 以上的原始定義；不建立 tear、rip、hole、undo 或 repair branch。
4. **Display-frame reflex／pose。** 在 fixed-step accumulator 之前，以 display dt 呼叫 `silk_body_pose_advance_reflex`／`silk_body_pose_apply`，對應 `tickReflex(dt)`／`setLegPose`。這已由 main loop 接線；每 frame 僅推進一次，並將 full-load travel 乘以 current pose amount。Pose transaction 更新兩腿 pose-dependent rest/current positions、skin positions、rest wale、leg collider row centers、normals／bounds、rise normals／rest anchors；live patch 的 current-minus-rest displacement 會保留，patch node cached rest-normal／previous-position 隨 geometry rebase。這是 display-frame 工作，不可錯置成每個 1/90 s substep 重複呼叫。
5. **每一個 fixed substep。**
   1. `dressHull.clear()` 清除 transient contact field；base／hanging hull 不清除。
   2. `physics(step)` 先更新 swing／tension，再以同一份舊 displacement／velocity snapshot 求 neighbor coupling、spring target 與 damping；更新 node displacement／velocity。
   3. 將 nodes 投影回 rest-normal 的允許側，再依來源高度條件執行 own／peer radial collision；普通 patch 依 AB、AC、AD、ABD、ACD sample 順序執行最多三輪 face correction，必要時重做 node projection；rise patch 更新 canonical representative 並同步所有 chart copies，普通 patch 同步 U seam。
   4. 每個 substep 開始由 caller 呼叫 silk_skirt_clear_collision_contact 清除 transient field；stocking solver 僅在上述 collision／copy 修正完成後，對 y>2.54 的活動 patch nodes 呼叫 silk_skirt_deposit_collision_contact，使用 max accumulation，不能改成加總力。Rise 每個 canonical stitch 只 deposit 一次。Deposit 必須先於 release age 累進及超過約 0.98 s 的 park；pointer-up 不會直接把粒子設回 rest。
   5. 呼叫 `drape.step(step, ...)`，使 skirt solver 讀取同一 substep 已完成的 contact field；最後才扣除 accumulator。wind phase 以 display clock 取樣並映射到各 substep。
6. **Post-substep flush／derived data。** 所有 fixed steps 完成後，對 dirty skirt mesh 呼叫一次 `silk_skirt_flush_render_mesh`，依序完成 render mapping、panel separation、normal、hem／waistband 與 bounds 更新；dirty 時同步 skirt outer／hem-facing dynamic VBs。若 ordinary／rise patch 仍 active，呼叫 `silk_stocking_update_derived_data` 一次，更新 strain、兩 chart current normals／U／saddle seams、joined rise normals 與 current bounds，再同步 stocking dynamic VBs。main loop 隨後呼叫 `silk_main_update_body_transform`，將 pull-swing、reflex balance 與 elapsed breathing 映射成共享 rigid transform；renderer 在 draw 前建立 body-composed MVP，picker／drag 以同一 transform 維持 world/body-local 契約，yarn-shadow refresh 依 geometry version／local light direction 判斷。上述工作均已 source-integrated，並有目標 runtime smoke；逐步 HTML golden comparison 與 pixel/hazard acceptance 仍未完成。不可在每個 node 或每個 substep 重複 flush 高解析 render mesh。
7. **No-tear 與 contact-shading 邊界。** 原始 `updateContactSkin()` 的局部 pressure-relief path 依賴 holes；在本專案 no-tear scope 下不構成完整 hosiery coverage 或必要 intact-yarn shadow 的替代物，故可排除 damage-dependent branch。必須保留獨立的 intact-yarn shadow caster／depth／coverage 路徑及必要 garment/skin contact shading。
8. **Release／rebound。** patch 的 velocity、spring 與 damping 持續演進至 park threshold；reflex／balance 依自身 display-frame dynamics 回復。結束時才整理 patch state、rest/current positions、stretch、seam copies 與 normals；不可在 pointer-up 一次清零所有狀態。

CPU reference 是語意基準。任何 jobs 或 GPU candidate 都必須按 §7.11 明確分派 ownership／snapshot／barrier，並用相同 input trajectory、fixed dt 與 substep 數逐步比較；不能只以最終 mesh 或 FPS 證明等價。

## 5. Skirt simulation

### 5.1 `silk_skirt_initialize`

- default skirt rest mesh 由 `fittedPleat` 取樣；保持 panel/fold/waist/hem shape。
- `folds` 有 10 個 landmark（含終點 1.0）；simulation phases 是前 9 個 x 值，因此 N=9×18=162 circumferential columns；M=18 intervals，node count=162×19=3078。
- high-resolution render skirt 為 576 columns × 36 rows，vertex count=577×37=21,349；不得將 render mesh count 與 solver node count 混用。
- 每 node 保存 rest/pos/prev、mobility、hem weight、clearance、area response、air response、left/right/up/down references。
- node base mobility=clamp((0.97-v)*7,0,1)；hem weight=(1-v)^1.27；clearance=0.016*foldDepth(phase)*pleating(v)。再以 mean local cell area / local area 的 clamp 及 air response 修正 mobility；極小 area 必須由 denominator floor 防止除零。注意 `[0,1]` clamp 只作用於 base mobility；之後乘上 area factor（上限 1.32）與 air response（上限 `1/1.22`）後不再 clamp，因此 final mobility 可大於 1，source-derived 上界小於 1.082。Native validation／regression 不得把 final mobility 錯誤限制在 `[0,1]`。
- 建立 circumference 1-hop（0.86）、2-hop（0.21）、pleat-memory（18-columns offset，0.042）、vertical（0.95）、diagonal shear（0.38）、vertical 2-hop bend（0.35）constraints；link order 和 rest length 必須與來源一致。
- 建立每條 link 時同步保存 `edge_constraint_factors[edge] = stiffness/(mobility[a]+mobility[b])`；兩端 mobility 總和為零時 factor=0。原始 `edge_stiffness` 仍保留，作為 source parameter 與驗證依據；新陣列由 simulation owner 單獨配置、scene validator 覆核、destroy 釋放。
- 依 gravity 預模擬 208 個 1/90 s steps 保存 calm pose；初始化的 step 不施風、不施 stocking input，也沒有 skirt pinch。
- 建 render-to-sim 每 vertex 四個 node IDs/weights、hem／waist support、collision hull baseline。
- 初始化過程不得依賴任何 tear／repair 狀態。

Native CPU rest-geometry owner（2026-12-18）：

- silk_skirt_sample_fitted_pleat 依 silk.html 的 fittedPleat 執行 fold Hermite warp、ellipse cut、panel sag／hem balance、hanging hull、layer separation 與 fitted-waist chord fairing。Fold landmarks 與 double-precision Hermite slopes 為 immutable source data；hull 的 pattern-support 與 collision-support 仍走既有 API，不另複製 hull arrays 或 waist profile。
- silk_skirt_build_rest_geometry 建立 576×36 outer render grid（21,349 vertices、124,416 indices）、162×19 simulation rest lattice（3,078 nodes），並為每個 render vertex 保存四個 simulation node IDs、bilinear weights 與 fold clearance。waistband_mesh 依 source waistbandTop／waistSupport／fittedWaistRadius 建立 577×17 grid（9,809 vertices、55,296 indices）；第一列精確接合 outer skirt 的 waist seam。hem_facing_mesh 依 10 個 initial hem-turn landmarks、source rows 3–36 與 terminal row 建立 577×45 grid（25,965 vertices、152,064 indices），保留 reversed winding、normal-inset、tangent-drop 與 UV-V source values。
- 新增的 scene geometry regression 對 577 個 waist-edge 頂點逐點比較 waistband row 0 與 outer render row 36，並對 576 條相鄰 edge 逐線比較方向向量；同時檢查 top edge 相對 collision-support sample 的 seam allowance。這驗證的是 native 幾何資料與 hull field，不等同於對實際 GPU rasterization 或三角形間 hosiery 穿插的證明；此 fixture 已納入 math test suite，最新 Debug aggregate PASS 見 `WORK_STATUS.md`。
- 三個 mesh 均由 temporary owner 管理；area-weighted normals 依 triangle winding 建立，outer mesh 與 hem-facing mesh 的週期 seam copies 依來源規則相加並 normalize，waistband 保留 grid 自身的 normals。Shell bounds 以最終 float positions 與實際儲存的 float center 計算並向上保守取整。任何 sample／allocation／mapping 失敗都釋放 temporary meshes／arrays 且不改寫 caller output。
- `silk_test_skirt_collision_hull` 現檢查 outer render／simulation mapping，以及 waistband／hem-facing counts、top／hem endpoint attachment、U-seam positions／指定 normals、UV、hem reversed winding、finite geometry／normals、indices、bounds、invalid／occupied output preservation 與 destroy。原始 2,121,423-assertion baseline 早於本輪 simulation source／fixtures；該歷史 snapshot 已完整歸檔至 `WORK_LOG.md`。此 regression 現已由目前 Debug math suite 執行，aggregate PASS 見 `WORK_STATUS.md`。
- `SilkSkirtRestGeometry` 只擁有 outer／waistband／hem-facing rest-pose meshes、simulation rest positions 與 render mapping；動態 state 由分離的 `SilkSkirtSimulation` 擁有，避免混淆 immutable rest data 與 runtime data。Simulation initialization 深拷貝 outer／hem mesh，dirty flush 後更新 positions／normals／bounds 與 hem-facing derivative；waistband 仍為 rest baseline。Per-leg collider、stocking contact producer／skirt consumer fixed-step 已接線；dirty flush／dynamic VBs 亦已 source-integrated，並有目標 runtime smoke，pixel/hazard acceptance 仍未完成。

Native CPU dynamic owner（2026-12-18）：

- `silk_skirt_initialize` 接收已建立的 rest geometry 與 collision hull，借用 rest owner、獨立配置動態 arrays；建立 3,078 nodes 的 mobility／hem／clearance／air response／neighbor references，以及依來源 row-major insertion order 建立的 20,736 條 links。Area 與 air-response 中間值遵守 source typed-array 的 Float32 rounding，再執行 208 次 1/90 s gravity-only steps，保存 calm positions。Temporary owner 在所有配置／初始化步驟成功後才交付；失敗釋放 partial allocations 且不覆寫 caller output。
- `silk_skirt_step_cpu_reference` 每次只執行一個固定 1/90 s substep：gust update、gravity／wind／stocking-held force、Verlet-like integration、三輪 forward／reverse serial in-place PBD、每輪後 radial hull projection，以及 quiet-tail 的 pos／prev 同步回復。`awake` 保留 HTML `Number` 的 double 狀態，最後一個活躍 step 可使它降至非正值；之後的 step 仍是成功 no-op，不將此狀態誤判為 owner corruption。`SilkSkirtStockingPull` 的 pointer presence 與 `held` 分離：release settling 期間仍可喚醒 skirt，但只有 held 才施加 pull force。Source pinch／直接 skirt drag 不移植。
- `silk_skirt_reset` 將 pos 與 prev 一併回復 calm pose；`silk_skirt_destroy_simulation` 釋放動態 owner 的 arrays。Simulation 借用 `SilkSkirtRestGeometry`，後者必須存活至 simulation destroy；collision hull 每 step 借用，讓 caller 可在該 substep 先完成 contact clear／stocking deposit。
- Regression assertions 已加入 `silk_test_skirt_collision_hull`：覆蓋 owner arrays、3,078／20,736 counts、link order／stiffness、finite node state、重複初始化 calm-pose determinism、reset、invalid inputs、stocking pointer/held distinction、wind activation、inactive no-op 與 destroy。這些 assertions 已由目前 Debug math suite 執行，aggregate PASS 見 `WORK_STATUS.md`。
- `SilkSkirtSimulation` 已由 scene builder 建立，並整合 fixed-step accumulator／stocking contact producer／render flush。最新 build／runtime evidence 與尚未完成的 skirt visual/hazard acceptance 見 `WORK_STATUS.md`。

### 5.2 `silk_skirt_update_air`

保留來源兩秒 gust cycle、heading、per-column delay/exposure、envelope、variation 與 airResponse。預設採來源 wind strength=1（HTML 的 still-air checkbox 初始未勾）；本專案移除 settings UI，因此固定使用 wind，不提供暫停風或調整風力的控制。gust cycle 為 2 s；heading=0.43+0.49*sin(2.39*cycle)+0.14*sin(0.81*cycle)；flow delay=0.09*(along+1.25)；exposure=0.81-0.19*along/sqrt(x*x+z*z)。按 SILK_REF §14.8.5 的 envelope、variation 與 airSpeed 公式更新各 column。所有分母、rest radius、finite value 均需做有效性檢查。Native `silk_skirt_step_cpu_reference` 已實作此 source gust model；專案 runtime 預設由 caller 傳入 wind_strength=1，零值僅供初始化與靜風 reference 測試。

### 5.3 `silk_skirt_step_cpu_reference`

單一 substep：更新 wind → 驗證 stocking／skirt drag inputs → 決定 awake/forced → gravity、wind、stocking-held force → Verlet-like position/previous update → 三輪 in-place PBD constraints（偶數輪正向、奇數輪反向）；每輪 edge sweep 後先投影獨立 skirt kinematic pins，再執行 radial hull collision → quiet tail 對 pos/prev 同步 blend 至 calmPose。SilkSkirtDrag 是額外、短生命週期的 pointer input owner，不是 constitutive material state，也不與 SilkSkirtStockingPull 合併。silk_skirt_begin_drag 只接受 picker 的 BLOCKED＋SKIRT hit，驗證 current render triangle、indices 與 barycentric，再用四個 render-to-simulation node IDs／weights 把 hit 映射到 simulation lattice；選取 movable nodes（距 mapped anchor ≤0.11 m），pin weight 為 0.62·exp(−d²/0.0048)，沒有 node 落入 radius 時退回最近 movable node、weight 0.70。這些抓取 kernel 值是由原始 interaction semantics 移植而來，不是材料係數。silk_skirt_update_drag_target 以 camera-facing world plane 及現有 pointer ray 做交點，將位移限制在 0.78 m，加入 min(0.30 m, 0.48×distance) 的 depth offset，再轉成 body-local target；tension 僅為 bounded interaction diagnostic，不是布料 stress。拖曳期間 solver 被 forced awake（3.10 s）；silk_skirt_end_drag 釋放 pin allocation 並確保後續 settling。舊 silk_skirt_step_cpu_reference 保留為 drag=NULL 的相容 wrapper。Stocking grab state 即使已 release、仍處於約 0.98 s patch settling 時間內，也會使 skirt awake；stocking force 只在 grab.held 為 true 時施加。這兩個條件不可合併成一個 held bool。

每個 node 在 force/integration 期間若讀寫完全獨立，可先以 CPU jobs 或 GPU ping-pong 測試；PBD link projection 共享 endpoints，必須先保存 source serial traversal 參考。可行候選是依 constraint endpoint conflict 建 wavefront，讓同 wave constraints 不共用 node，並保留來源 link index order 的 wave 序；但每一 wave 間同步／dispatch 的成本也須量測。未經逐 substep 對照前，serial in-place solver 是權威 reference。

Native reference status：`silk_skirt_step_cpu_reference` 現以 serial link traversal 保留此權威順序，並將 PBD projection 後的 radial hull collision 保留在每一輪之後。這是 source-ordered CPU baseline，不代表已完成 display-frame integration 或 GPU migration；之後如改成 parallel／compute solver，仍須逐 fixed-step 比對 state。

**2026-12-19 CPU hot-path candidate：**每條 link 的 `stiffness/(mobility[a]+mobility[b])` 在 initialization 時計算一次，runtime 三輪讀取 immutable double factor，避免每條 link 每輪重複載入兩端 mobility、相加及除法。link endpoints、rest length、stiffness source value、even-forward／odd-reverse traversal、serial in-place positions update、per-round node collision 均不變。移動除法會改變少量 floating-point rounding，故必須由既有 calm-pose／wind／stocking contact regressions 與新係數 invariant test 檢查，並以目標平台逐步數值比較確認可接受差異；未執行前不可標示 PASS。

### 5.4 Stocking contact deposit

Fixed-step contact producer／consumer contract：`silk_stocking_step_cpu_reference` 接收 caller-owned `SilkSkirtCollisionHull *`，在 collision／U-seam／rise-copy 修正後，對 y>2.54 的 ordinary patch nodes 或 rise canonical representatives 執行 contact deposit。ordinary patch 使用 `silk_stocking_deposit_leg_patch_contact`，rise patch 使用 `silk_stocking_deposit_rise_patch_contact`；兩者再呼叫 `silk_skirt_deposit_collision_contact`。Caller 必須在該 fixed substep 開始時先 clear；solver 不清除、不擁有 hull，並在 release park 前完成 deposit。Main loop 已接入 clear → stocking step/deposit → `silk_skirt_step_cpu_reference` 的同一步順序。Skirt CPU simulation 與 post-substep stocking derived-data 已接線；dirty-only render flush 與 outer／hem dynamic VB upload 亦已 source-integrated 並有目標 runtime smoke。

stocking solver 每 substep 對目前已完成碰撞修正的 patch nodes 作 contact deposit；來源只對 y>2.54 的 node 執行 deposit。deposit 是 max accumulation，不是加總力：對有效角／高度 cell 周圍 ±2 個 azimuth bins、±2 個 y rows 計算候選 radius，再以 max(existing,candidate) 更新；azimuth 有 periodic wrap，a=0 時同步 duplicate seam column。詳細 index、padding 與 candidate 公式見 SILK_REF §14.8.5。

**2026-12-19 row-maximum cache：**`SilkSkirtCollisionHull` 新增 `base_row_max_radius[rows+1]` 與 `row_max_radius[rows+1]`。Build 時每列從 collision `radii`（不含重複 seam column）計算最大值，兩陣列初始化相同。每個 contact stencil cell 更新 `contact` 時，同步以 max 擴張該目標 row 的 current maximum；clear contact 時清零 contact，並以 base array 恢復 current maximum。兩者由 hull owner 配置／釋放；empty／usable／scene validator／failed-build regression 均須檢查。

Skirt node collision 的 height coordinate 與既有 sample 共用同一 min/max/row mapping。Bilinear angular interpolation 是相鄰角 samples 的 convex combination；height interpolation 又是相鄰兩列的 convex combination。因此 sample 不會超過兩個 height rows 的 maximum；`max(row_max[r],row_max[r+1]) + effective_padding` 是保守上界。只有當 x/z squared radius 大於等於此上界平方時才 reject；其餘點仍走原始 `atan2`、bilinear sample 與 exact radial projection。Contact maxima 的同步更新與 clear restore 是這個無 false-negative rejection 的必要條件；不可移除任何一項或只追蹤 base radii。

若 CPU 多執行緒化，不同 worker 不得無同步寫同一 contact cell；使用 thread-local contact buffers 並在 skirt step 前 deterministic max reduction。GPU atomic max 僅在所有輸入 finite 且非負、可安全轉成保序 uint key 並定義 NaN policy 時才可採用；不可假定 D3D11 支援一般 float InterlockedMax。contact clear、deposit completion、drape read 之間必須有明確依賴屏障。不得逐粒子 GPU readback。

### 5.5 `silk_skirt_collide`／`silk_skirt_separate_panels`

collide 是固定 y slice radial projection，不是球體 collision。令 r 為 particle 的 x/z radial distance；只有 r<surfaceRadius 且 r>1e-6 時才投影，r<=1e-6 時來源不任意選新方向。simulation node padding 為 0.021+clearance；render vertex padding 為 0.016+renderClearance。其 radius = non-hanging dressHull sample + height-dependent padding。separate panels 的 angular unwrap、六輪鄰接 separation、hem angle bounds、waist seam restoration、由 seam 向下逐列 twist、每頂點 collide 的順序不得重排。

**2026-12-22 direct-drag robustness follow-up：** 實機 Debug log 在多次成功 skirt／stocking gestures 後，於 `silk_skirt_flush_render_mesh(post-substep)` 回傳 E_FAIL；舊 log 未記錄 flush 內部失敗階段，因此不能宣稱已證實唯一根因。Source audit 發現六輪鄰接 separation 後的單向 clamp，遇到局部 hem-angle inversion 時可能令後續 `lower > upper`，把可投影的角度序列誤判為 mesh failure。Native 現改用 transformed-angle pool-adjacent-violators projection，固定週期端點與最小 angular gap，將整段序列投影為單調序列；render vertex radial 長度退化至 1e-6 以下時，使用同一 rest vertex 的有效 radial 長度作方向保持 fallback，而不是直接失敗。Flush 的 panel separation、normal、seam、bounds、hem-facing 與 edge-profile stages 另有分項 Debug log。這些修正尚未經目標 UCRT build／regression／實機拖拉驗證；任何其他 stage failure 仍保留 fail-fast，避免把不完整 mesh 上傳 GPU。

### 5.6 `silk_skirt_flush_render_mesh`

只在 dirty 時執行；先對每個 render vertex 以四個 simulation nodes/weights 加總 sim displacement 到 renderRest，再執行 separatePanels：waist seam restore、六輪 circumferential hem angle separation、每 column 從 waist 向 hem 逐列限制 y ceiling（每列至少低 0.003）、以 smooth(2.96,seamY,y) 轉換 hem angle 至 waist angle，保留當前 radial radius，再做 render clearance collision。隨後更新 position dirty、vertex normals、periodic normal seam、bounding sphere、hem facing 與 192-bin edge shadow。不能每 node 重複 flush，也不能讓 shader 使用新 position 配舊 normal／bounds。

silk_skirt_flush_render_mesh 已實作於 src/skirt.c，並由 SilkSkirtSimulation 擁有獨立 dynamic outer mesh、hem-facing mesh 與 192-bin RGBA edge profile；immutable SilkSkirtRestGeometry 不會被改寫。初始化時以深拷貝取得 positions／normals／UV／indices，simulation destroy 統一釋放；scene completeness gate 驗證兩個 dynamic meshes 的 vertex/index counts 與 mesh arrays。flush 順序如下：

1. 僅在 dirty != 0 時執行；逐 render vertex 讀取四個 node IDs／weights，將 simulation displacement 加到 immutable rest position。每個 node index、weight、current/rest vector 均先驗證，mapping 不合法即失敗。
2. 對每個 circumferential column 還原 waist seam 至 rest seam；取 render-rest waist angles 與當前 hem angles，六輪處理相鄰 panel overlap，wrap rear seam，維持最小角間隔 0.0007。沿 column 從 seam 往 hem 逐列執行 y ceiling（每列至少低 0.003）、smooth(2.96,seamY,y) twist、保持 radial distance，再以 0.016 + renderClearance 及 waist-dependent seam padding 做 radial hull collision。
3. 重建 outer vertex normals、periodic normal seam、bounding sphere；以更新後 outer positions/normals 重建既有 hem-facing topology，最後由 SilkSkirtSimulation owner 更新 192-bin RGBA edge profile。Renderer 不再從 mesh 重新分箱，而是直接上傳這份 CPU-owned bytes。
4. 所有 derivations 成功後才清除 dirty。任何失敗均回傳錯誤，保留 dirty 以便定位；主迴圈會中止該 frame，不會 draw 半更新的 skirt。

2026-12-22 follow-up：hem angular ordering 現採 whole-sequence isotonic projection；render radial collapse 有 rest-geometry fallback。Flush 各個 post-separation stage 會輸出獨立 diagnostic，讓下次人工 log 可區分 panel separation、normal／seam、bounds、hem-facing 或 edge-profile failure。此變更未經 target build/runtime 驗證；若 stage 仍失敗，main 仍 fail-fast，不會將部分更新 mesh 繼續 draw。

2026-12-22 angular-regression correction：PAVA 的 0.0007 rad minimum gap 只約束 height-dependent twist **之前**的 hem-angle control sequence。之後每個 render vertex 以自己的 y 計算 smoothstep，將 hem angle 混合至該欄 waist angle；不同欄位的 blend weights 不同，因此不能要求最終 render row 保留固定 0.00065 rad gap。最終 mesh regression 應檢查相鄰角度的 signed cyclic step 均為正，並檢查最後一欄至第一欄的 seam gap 為正；只在跨越 atan2 的 ±π branch cut 時加／減一整圈。不得用「只要角度小於前一角就加 TAU」掩蓋局部逆序。

Renderer slot 8／9 改為 DYNAMIC outer／hem-facing vertex buffers，於 flush 後以 D3D11_MAP_WRITE_DISCARD 同步一次；slot 10 waistband 保持 immutable，因來源流程明確將 waist seam 還原至 rest positions。11 組 index buffers 全部 immutable。這是 CPU diagnostic geometry 的動態更新路徑，不等同於正式 skirt material、transparency 或 yarn-shadow pass。

### 5.7 `silk_skirt_build_collision_hull`

HTML dressHull 使用 Y=144 height intervals、A=128 azimuth intervals、y 範圍 [2.39,4.39]，以 (Y+1)×(A+1) arrays 保存 base radii 與 transient contact；最後一個 azimuth column 是 periodic duplicate。每個 y slice 由兩腿 skin/stocking polar sections、brief liner triangle sections、support envelope、central bridge 與 height padding 組成。這不是把兩腿各自 radial collider 直接拼接；它另外封閉大腿之間的 central hollow，避免裙褶滑進兩腿間。

sample(x,y,z,false) 對 y/azimuth 作 bilinear interpolation，讀取 max(baseRadius,contactRadius)；sample(...,true) 使用 hanging radius field 供 fittedPleat rest geometry 建模，兩種模式不能混用。collision 時使用 non-hanging sample；fittedPleat 使用 hanging sample 加 0.023 support offset。

deposit(x,y,z) 只接受 y∈[2.39,4.39]。以 x/z 相對 dressCenterZ 的 radial distance 及 atan2(x,z-centerZ) 得到 azimuth cell；若當前 radius 比 base hull 少超過 0.015，忽略該 contact。對 jy±2、ix±2 的 5×5 stencil 寫入候選 radius r+0.013-0.010*max(0,abs(i)-1)-0.012*max(0,abs(j-jy)-1)；每格採 max，不累加。azimuth wrap 必須週期一致，a=0 更新時同步 duplicate column。

CPU baseline 應逐步與 HTML 的 contact field 比對。可平行化 deposit 時用 thread-local bins + max reduction；GPU atomic max 僅在有限、非負 float 可安全轉成保序 uint key 並有 NaN policy 時才可採用。不得假定 D3D11 對一般 float 提供原子 max，也不得讓 drape.step 在 contact reduction 完成前開始。

Native CPU owner 與裙腰 clearance follow-up（2026-12-19）：

- `src/skirt.h` 定義 `SilkSkirtCollisionHull`，獨立擁有 `radii`、`hanging`、`contact` 三個 (144+1)×(128+1) float arrays；y 範圍與中心 Z（-0.048）以 double constants／field 保留 `silk.html` 的 JavaScript 數值精度。`liners` 只在建構時作 scratch，不保留第二份靜態表。
- `silk_skirt_build_collision_hull` 接收已初始化的 profile／arch lookup、side=0 briefs mesh，以及 side=-1/+1 hosiery rest meshes。它先驗證所有 vertex／index，再以 temporary owner 建構；任何失敗都釋放 partial allocations 且不改寫 caller output。三角形 liner 取自 briefs `positions` 與 hosiery `rest_positions`，不是動態 solver state。
- `silk_skirt_sample_collision_hull` 分開支援 collision radius 與 fittedPleat hanging radius；兩者皆按 y／azimuth bilinear interpolation。`silk_skirt_deposit_collision_contact` 依來源 5×5 max stencil 更新暫態 contact，並維持 azimuth duplicate seam；`silk_skirt_clear_collision_contact` 只清 contact，`silk_skirt_destroy_collision_hull` 釋放 owner。
- `SILK_GEOMETRY_TORSO_HEIGHT` 已提升到 `geometry.h`，讓 leg／pelvis transition 使用同一個 3.92 source profile boundary；沒有在 skirt module 另複製一個 torso-height 常數。
- `tests/math_test.c` 已加入 `silk_test_skirt_collision_hull`，覆蓋 145×129 arrays、periodic seam、finite／positive radii、hanging recurrence、pattern／collision sample、triangle liner、contact accepted／rejected、clear、invalid index、occupied output、output preservation 與 destroy；Makefile 已把 `src/skirt.c` 同時加入 app 與 test targets。
- `SILK_SKIRT_HULL_NATIVE_WAIST_MARGIN` 為 0.006 model units，只乘上 `waistFit(y)` 加到 native hull padding；原始 HTML 的 `0.012 - 0.011 * waistFit(y)` 保持不變。這是根據實際 indexed underlay triangles 的 clearance diagnostic 加入的 native-only 保守修正，不是 HTML 原始參數，也不改變 hull owner、sample／deposit API 或資料 layout。其影響會經 hanging field 傳遞到 fittedPleat、outer rest mesh、simulation rest positions、render-to-simulation mapping、waistband 與 hem-facing；不得只檢查 hull array 而忽略這些衍生幾何。
- `tests/math_test.c` 的 upper-skirt diagnostic 對 rows 30–36 取樣 35,719 個 skirt vertices、horizontal edge midpoints 與 triangle interior points；以 128 個 Y buckets 篩選 8 組 underlay meshes，並用 70 條 reference rays 比對 bucket／exhaustive scan。native margin 前的人工 Debug／Release log 均有 35,719 hits、0 misses，bucket reference 對照通過，但最小 clearance 為 -0.000273275128，最大 hull underestimate 為 0.00264084316，最差位置是 skirt row 33／column 235、skirt triangle 38486 對 `stocking_right` triangle 33025。
- 本次新增 regression gates：所有取樣必須命中 underlay、minimum clearance 不得低於 -1e-5，maximum hull underestimate 不得高於 1e-5。這些門檻是在加入 native waist margin 後才寫入；目前 repository 的 `tests/compile.log` 不包含這次 source/test 修改，必須重新執行 Debug／Release 才能確認。
- 最新已提交的 `tests/compile.log`（本次修改前）記錄 Debug／Release 均成功建置、各通過 2,805,270 assertions，並完成 CSO／package／PE import audit；正式 app 無 D3DCompiler／MSYS2／MinGW runtime DLL imports。`tests/debug.log` 記錄 D3D11 Feature Level 11_1、1,379 frames 與正常 shutdown；`renderer.static_geometry` 平均 16.1607 ms 是局部 CPU scope，不是 GPU time、完整 frame time 或 FPS。這些結果只適用於修改前版本。
- `dressHull` 仍是獨立 CPU collision-hull owner；outer／waistband／hem-facing rest geometry 與 simulation state 的 ownership 維持 §5.1–§5.6 所述分離。這次未接通 fixed-step stocking contact、drape solver、dynamic render flush、renderer 或 picking。

## 6. Camera 與 input

### 6.1 `SilkCamera` 與 quaternion orientation

目前實際 API 位於 `src/camera.h`／`src/camera.c`：

- `SilkCamera.orientation` 保存 normalized `SilkQuaternion`；`focus`、`right`、`up`、`forward`、`distance`、`overview_height` 與 `zoom_factor` 是目前 camera state。當前 orthographic view height 為 `overview_height / zoom_factor`。basis 由 quaternion 將 local +X／+Y／−Z 旋轉後正規化取得，不用 world-up × forward 重建 right。
- `silk_camera_initialize` 設定 focus=(0,2.36,0)、distance=7、overview_height=3.96、zoom_factor=1，再套用初始 pitch=0.01 rad；這保留目前診斷構圖的初值。
- `silk_camera_rotate(camera, delta_yaw, delta_pitch)` 先以 world +Y 的 yaw quaternion pre-multiply 現有 orientation，再以 local +X 的 pitch quaternion post-multiply；程式以負 pitch angle 對應目前畫面 y-down input 的方向。每次乘法後 normalize，並以 temporary candidate 計算 basis；任何非有限／退化輸入失敗時不改寫 caller state。沒有 pitch clamp，也沒有把 pitch 摺回 Euler 範圍。
- `silk_camera_rotate_by_pointer_delta(camera, dx, dy, viewport_width)` 集中 Win32 orbit 的 pixel-to-radian mapping：`orbit_width=max(0.9×viewport_width,340)`、`delta_yaw=−dx×2π/orbit_width`、`delta_pitch=dy×0.0021`。以 double 計算及 finite/range checks 後呼叫既有 atomic quaternion rotation；viewport 寬度非正或輸入非有限時不改寫 camera。WndProc 與 CPU regression 共用此 API，避免實作與測試各自維護 mapping。
- `silk_camera_build_orthographic_mvp` 以 camera eye = focus − forward × distance 建立 view matrix，再乘 D3D orthographic projection（depth range [0,1]）。矩陣採 row-vector 組合，符合 `solid.hlsl` 的 `row_major` constant buffer 與 `mul(float4(position,1),mvp)`。near/far、aspect、distance、overview height、zoom factor 及輸出值均先檢查有限性／正值與倍率範圍；失敗不部分覆寫輸出。

### 6.2 `silk_camera_pan`

輸入 pointer delta（pixel）、viewport height（pixel）及目前 `SilkCamera`。令 orthographic world height 為 H、viewport pixel height 為 P，scale = H/P。此處 H 是 `overview_height / zoom_factor`，P 是 viewport pixel height。focus 位移為 `−dx × scale × right + dy × scale × up`，使診斷物件的視覺平移方向跟隨滑鼠拖曳；相機 orientation 與 eye-focus distance 不變。更新先在 double precision 計算及檢查，再一次性提交 focus。回歸測試檢查 right/up 分量、orientation/distance 不變及無效 viewport rejection。若日後變更 input sign，須同時更新測試與實機控制驗收。

### 6.2.1 `silk_camera_zoom_at`／`WM_MOUSEWHEEL`

- WndProc 取得 Win32 signed `zDelta`、screen pointer 與 client viewport；只有 pointer 位於 client area 且 camera gesture 為 `NONE` 時才縮放。WndProc 僅更新 camera state，不建立資源或呼叫 D3D draw。
- `zoom_factor` 初始為 1，限制在 [1,8]；每次輸入先限制於 ±500，再按 `zoom_factor' = clamp(zoom_factor × exp(zDelta × 0.0019), 1, 8)` 更新。正的 Win32 wheel delta 放大，負值縮小。
- `H = overview_height / zoom_factor`。以 client pointer 相對 viewport 中心的 right/up 偏移，在舊 H 下求 view-plane anchor，再移動 focus，使新 H 下同一 anchor 留在相同 pointer 座標。運算以 double intermediate、finite/range checks 及 candidate state 完成後一次提交。
- zoom 不改變 orientation 或 `distance`；`distance=7` 是 eye-focus 半徑，orthographic 縮放由 projection span 控制。pan 的 H/P 亦使用縮放後的 H，MVP 使用同一 H。
- 原始 HTML 的 `zoomAnchor` 會優先 raycast 可檢視物件；本專案 WORK_PROMPT 將 zoom anchor 明確覆寫為穿過 camera focus 的 view plane，因此 native 保留 view-plane anchor。已存在的 static picker 僅供左鍵 nearest-hit classification，並不改變 zoom anchor。此處是專案規格選擇，不宣稱與 HTML 的 scene-hit zoom anchor 完全等價。
- CPU regression 檢查 anchor 不漂移、zoom 上下限、wheel 方向、distance／orientation 不變及 invalid input transactionality。`silk_test_camera_input_trajectory` 已註冊於最新 Debug regression suite；aggregate PASS 見 `WORK_STATUS.md`。**實機驗收 PASS（依使用者 2026-12-18 確認）：**wheel up/down、倍率 1–8、游標 anchor、zoom 後 pan、viewport resize 與非 client pointer 處理。API-level regression 與既有實機驗收都不取代完整 Win32 message／capture/focus replay。

### 6.3 `silk_renderer_pick_surface`

已實作於 `src/renderer_pick.h`／`src/renderer_pick.c`。`silk_renderer_build_pointer_ray` 公開 picker 使用的 orthographic ray 建構，picker 與 drag-plane mapping 共用 camera basis／zoom span；ray 可在 pointer capture 時接受 viewport 外座標，但 viewport 尺寸本身必須有效。`silk_renderer_intersect_ray_plane` 以 double intermediate 計算 forward ray-plane intersection。Picker 逐 triangle 掃描 11 個 scene slots，回傳 nearest surface／triangle／barycentric／UV／position／normal／distance；`silk_renderer_pick_classify_region` 將一致的 disposition／surface pair 分為 BACKGROUND／STOCKING／SKIRT／OTHER，其他無效組合為 INVALID。背景及 OTHER route 到 CAMERA_ORBIT；絲襪 route 到 STOCKING_DRAG（須 patch setup 成功）；只有可見外裙 surface=SKIRT 在 direct pin setup 成功後 route 到獨立 SKIRT_DRAG，waistband／hem-facing 仍為 CONSUMED。Picker 本身仍採 nearest-hit，不穿透前景；仍沒有 BVH/refit。

### 6.4 Win32 pointer state 與正式 `silk_input_process_pointer` 契約

目前 `src/win32_app.c` 的 WndProc 處理 WM_LBUTTONDOWN/UP、WM_RBUTTONDOWN/UP、WM_MOUSEMOVE、WM_MOUSEWHEEL、WM_SIZE、WM_CAPTURECHANGED、WM_CANCELMODE、WM_KILLFOCUS 及 application deactivation。`SilkApp` 持有 `left_button_state`，owner 為 NONE／CONSUMED／STOCKING_DRAG／SKIRT_DRAG／CAMERA_ORBIT，另持有獨立 `SilkSkirtDrag` pin allocation；hit region 則由 `silk_renderer_pick_classify_region` 從 nearest pick 的 disposition＋surface 推導：BACKGROUND、STOCKING、SKIRT、OTHER、INVALID。

每次左鍵 down 先設 CONSUMED 並 capture，再只執行一次 nearest-hit classification。BACKGROUND（無 scene hit）或 OTHER（nearest body／skin／saddle／briefs 等非 hosiery、非 skirt surface）轉為 CAMERA_ORBIT；一般 STOCKING hit 在 ordinary／rise patch 與 drag 建立成功後轉為 STOCKING_DRAG；若舊 patch 正在 release-settling，新的 STOCKING hit 會先驗證並 park 舊 patch，再使用該次 captured hit 建立 replacement patch 與 drag。此分支使用 `_from_captured_hit()` builder 保留 picker 從 current/deformed mesh 取得的 contact，同時核對 rest topology／indices／barycentric／UV；一般 initial-grab builder 仍要求嚴格 rest-position 一致。settling 中 BACKGROUND／OTHER 仍可啟動 CAMERA_ORBIT 而不 park 舊 patch。只有 surface=SKIRT 的可見外裙 hit 在 `silk_skirt_begin_drag` 與 owner transition 均成功後轉為 SKIRT_DRAG；WAISTBAND／HEM_FACING 仍 CONSUMED。Invalid viewport、picker／classification 不一致、pin setup failure 亦 CONSUMED。SKIRT 未來需增加獨立 skirt-drag state，不可重用 STOCKING_DRAG。OTHER 雖非「背景」，但在本專案 control mapping 中屬於 hosiery/skirt region 之外，因此會啟動 orbit；picker 仍只認 nearest surface，不穿透前景。

左鍵 owner 一旦建立，在 WM_LBUTTONUP 前不再執行 picker；WM_MOUSEMOVE 只 dispatch 到 STOCKING_DRAG、SKIRT_DRAG、camera orbit 或 consumed 分支。SKIRT_DRAG update 僅更新 camera-plane target，不在 WndProc 內執行 solver。右鍵選擇 pan；左鍵 owner 活躍時禁止右鍵另開 pan 與 wheel zoom。`WM_LBUTTONUP` 與 `WM_RBUTTONUP` 分別結束 left owner 與 right PAN。Capture／focus loss、cancel、deactivation、resize、close／destroy 與 main shutdown 都透過 shared cleanup 執行兩條 release transition（等同兩個按鍵都已放開），再統一解除 pointer capture；Stocking drag 會結束 held 狀態並保留 patch settling。`WM_SIZE` 只有在 `silk_pointer_state_has_active_owner` 判定存在 left owner、camera gesture 或 held stocking drag 時，才會在更新 minimized／pending viewport 尺寸前呼叫 `silk_win32_cancel_pointer_interaction`；idle resize 不進 shared cleanup，也不呼叫 `ReleaseCapture`，避免干擾系統 non-client move／size modal loop。Active resize 會終止 ROTATE／PAN／CONSUMED／STOCKING_DRAG／SKIRT_DRAG owner；若 hosiery 正被拖曳，則釋放 held 狀態並保留 solver patch settling；若外裙正被抓取，則釋放 pins 並讓裙料進入原有 settling，不重設 camera orientation／focus／zoom。`ReleaseCapture` 後的 `WM_CAPTURECHANGED` 仍走同一 cleanup；因 owner 已先清空，重入不會再次 release drag。left owner 為 NONE 時，正常 left-up 不得終止右鍵 PAN。Context menu 被抑制，Escape 傳送 WM_CLOSE。WndProc 不建立 production mesh、不執行 solver、不直接提交 D3D draw。

目前 picker 仍是逐 triangle CPU scan，尚未建立 dynamic BVH/refit；ray 在 world space 建立後 inverse-transform 為 body-local，`SilkRendererPick.position` 保持 body-local。Display-frame bilateral leg pose、pull-swing、body-group transform 與 transform-aware renderer／picker／drag／yarn-shadow mapping 均已 source-integrated；目前目標 UCRT64 build、19 個 SM5.0 outputs 與 D3D11.1 runtime pipeline smoke 見 `WORK_STATUS.md`。Stocking CPU solver、rise-copy synchronization、contact deposit、release settling 與 post-substep derived-data／dynamic VBs 已接線；skin maps／skin shader、intact-yarn shadow PCF、透明 hosiery far/near back/front draw passes、torso／briefs／skirt materials 亦已 source-integrated。逐材質 pixel/reference acceptance、D3D11 debug-layer hazard audit、physical calibration 與 clean-machine acceptance 仍未完成。



### 6.5 Deterministic camera-control trajectory regression

`tests/math_test.c` 的 `silk_test_camera_input_trajectory` 以固定操作序列呼叫 production camera API，依序組合 pointer-delta orbit、view-plane anchored wheel zoom、screen-right／screen-up pan 與 orthographic MVP。Orbit 覆蓋多種 viewport width（包含 340-pixel orbit-width lower bound）；zoom／pan 改變 viewport dimensions，以檢查 resize 下的 pixel scaling。

Oracle 獨立計算預期 yaw／pitch、zoom factor、pointer anchor 與 focus displacement，再比對 quaternion、basis normalization／orthogonality／handedness、orientation／distance invariants 及 D3D depth range。NaN、Infinity、non-positive viewport width 與 invalid camera state 必須 failure-atomic。

此測試是 camera API／數學 trajectory，不是 Win32 message／capture-state replay；它不測 WM_SIZE、pointer ownership、capture loss、hit-region classification 或實際 client-coordinate conversion。專案覆寫 HTML pitch clamp、RMB pan 與 view-plane zoom anchor 的差異亦不由此 fixture 宣稱等價。最新人工測試是否涵蓋此 fixture，見 `WORK_STATUS.md`。

### 6.6 Deterministic pointer-owner transition regression

`src/pointer_state.h` extracts the pointer ownership state machine into a Win32-independent, header-only C module. The same transition functions are called by `src/win32_app.c` and by `silk_test_pointer_state_transitions` in `tests/math_test.c`; this avoids maintaining a separate test-only model of the interaction rules.

The shared state includes:
- Left-button owner: NONE, CONSUMED, STOCKING_DRAG, SKIRT_DRAG, CAMERA_ORBIT.
- Camera gesture: NONE, ROTATE, PAN.
- Mouse-move dispatch: NONE, CONSUMED, STOCKING_DRAG, SKIRT_DRAG, CAMERA_GESTURE.

The transition contract is:
1. A new left or right gesture is accepted only when both owners are NONE and the existing stocking interaction does not block camera input. Left-down first becomes CONSUMED; only successful background/other-region classification promotes it to CAMERA_ORBIT/ROTATE, and only a successfully initialized hosiery drag promotes it to STOCKING_DRAG; a valid outer-skirt hit with an allocated pin set promotes it to SKIRT_DRAG.
2. CONSUMED remains latched until left-up/cancel; mouse movement cannot reclassify a hit. STOCKING_DRAG and SKIRT_DRAG dispatch only while their independent native drag owners remain held. Camera movement dispatches only for an active camera gesture.
3. Right-down starts PAN only when no left owner or other camera gesture exists. A left-up with no left owner is a no-op and therefore cannot terminate right PAN. Right-up only ends PAN; it does not cancel a left-owned orbit.
4. Camera-orbit completion clears both the orbit owner and camera gesture. Focus/capture/cancel cleanup explicitly resets both state fields. Stocking solver release/settling remains owned by the existing Win32 interaction cleanup, not by the pure state helper.

The Win32 layer still owns `SetCapture`/`ReleaseCapture`, cursor changes, focus, `WM_CAPTURECHANGED`/`WM_KILLFOCUS`/`WM_CANCELMODE`, client-coordinate extraction, `ScreenToClient`, viewport/resize checks, picker calls, drag patch construction and camera math. The helper does not simulate or claim to validate those OS APIs or messages. It also does not change HTML/native camera mapping: native left-drag orbit and right-button pan remain the project override.

The regression covers null state pointers, blocked/new gesture gates, CONSUMED latching, orbit promotion and end, stocking- and skirt-drag promotion and held/not-held move dispatch, PAN start/end, unmatched left-up during PAN, right-up during orbit, and unconditional cancellation. `silk_test_skirt_direct_drag` additionally rejects non-finite barycentrics, creates a synthetic outer-skirt triangle hit, validates pin mapping/ownership, advances the solver with a deterministic nonzero local target, checks node movement, and verifies release cleanup; this is a CPU unit test, not a Win32 message replay or visual acceptance. `silk_test_pointer_state_resize_cancellation` checks the `silk_pointer_state_has_active_owner` gate for idle／null／held fallback states, then verifies valid ROTATE, STOCKING_DRAG and PAN states are classified active, cleared by the shared state-reset operation, and no longer dispatch move events. It is a deterministic state-transition regression, not a Win32 message/capture replay: it does not send `WM_SIZE`, call `SetCapture`／`ReleaseCapture`, or exercise client-coordinate conversion. Actual OS message/capture replay remains target-runtime acceptance.


### 6.7 依 HTML non-tear 分支建立的 reflex trajectory regression

`tests/math_test.c::silk_test_body_pose_reflex_reference` 以 test-only reference recurrence 獨立轉寫 `silk.html` 的 `tickReflex(dt)` non-tear 分支，不共用 production 計算 helper。每個 display-frame update 後比較 reflex balance，並在 phase boundaries 核對 active-side／contralateral collider pose amounts。

固定輸入涵蓋 held+tension >0.065 gate（另測等於 0.065）、0.055 s onset crossing、load-rate excitation、變動 display dt、active-side switching、release stale tension、re-grab、critically-damped response、following／balance decay 與 zero settling。依 no-tear scope，不包含 tear pulse target branch。

此 regression 只驗證 time-domain recurrence 與 pose routing，不是完整 HTML scene golden data、Win32 pointer/capture replay、D3D11 runtime 或 pixel equivalence。執行狀態以 `WORK_STATUS.md` 的最新人工 log reconciliation 為準。

### 6.8 依 HTML `physics(dt)` 建立的 body-swing trajectory regression

`tests/math_test.c::silk_test_body_swing` 以獨立 no-pinch reference trajectory 覆核 450 個 1/90 s fixed steps。輸入含三段 held pull、變動 target／tension、re-grab 與 release tail；released steps 刻意傳入 stale target／tension，以確認它們不會繼續施加 forcing。

每一步依 HTML 順序更新 tension、held x/y forcing（scale 0.065／0.05）、velocity-first spring／damping（62／6），最後以新 velocity 更新 offset；逐步比較 tension、velocity、offset。Z target 不得影響 sway。

此 oracle 不涵蓋 `drape.pinch`（專案排除）、完整 HTML scene state、body-transform pixel equivalence、main-loop message/capture replay 或 D3D11 runtime。實際執行範圍見 `WORK_STATUS.md`；不得由歷史 assertion 數字推定目前 source 之外的覆蓋。

### 6.9 依 HTML `animate(ms)` 建立的 body-transform trajectory regression

HTML 在所有 fixed substeps 與 `drape.flush()` 後、renderer draw 前，以 pull-swing、reflex balance 與 display elapsed time 計算 body Z rotation，並以其 sine 更新 world-X translation。Native pure calculation owner 為 `silk_body_pose_evaluate_body_transform`；Main 在 render 前取得 state、建立 candidate 並一次提交共享 `SilkBodyTransform`。Renderer、picker、drag 與 yarn-shadow consumers 共用此 transform；CPU simulation ownership 仍維持 body-local。

`silk_test_body_transform_animation` 使用獨立 oracle 覆蓋 450 個 display samples、variable display dt、rotation／translation、正負 clamp 與 invalid-input failure atomicity。它只驗證 pure mapping，不證明 main-loop scheduling、Win32 replay、D3D11 runtime 或 pixel equivalence。最新人工 regression 狀態見 `WORK_STATUS.md`。


### 6.10 Display／fixed-step／render clock 整合 regression

`tests/math_test.c::silk_test_body_animation_clock_integration` 以 Win32-independent deterministic driver 核對三個 clock domain 的交界；它呼叫 production `SilkBodyPose`、`SilkBodySwing` API，沒有複製或修改 runtime main loop。

- 每個 display frame 先將未截斷的 raw frame delta 累加到 visual elapsed clock；reflex update 與 fixed-step accumulator 則使用 `min(raw_delta, 0.055 s)`。這保留 `src/main.c` 中 animation clock 與 simulation clock 的不同用途。
- Reflex recurrence 及 bilateral pose apply 每個 display frame 各執行一次；pull-swing 依 accumulator 執行零個、一個或多個 1/90 s substeps。每個 substep 以獨立 recurrence 比對 offset、velocity、tension；每個 display frame 比對 reflex balance、左右 collider pose amount，以及 body transform 的 rotation／translation。
- 固定 240-frame input trajectory 使用變動 raw display deltas（包含 80 ms frame，以觸發 55 ms simulation clamp）、多段 held pull、release／re-grab 與左右側切換。此序列的數值模擬產生 527 個 fixed steps、9 個零步數 frame、144 個多步數 frame；測試檢查三種 frame 情況均有出現，並檢查 release 後 reflex 完全 settle。
- Body transform oracle 直接依 HTML default non-reduced-motion 路徑計算：先 clamp pull／reflex rotation，再加 display-clock breathing term，最後計算 X translation。即使某個 display frame 沒有 fixed substep，仍核對 transform 使用該 frame 的 elapsed time。

來源對照為本 branch `silk.html` 的 `physics(dt)`（pull-swing；約第 43132 行）、`tickReflex(dt)`（約第 43369 行）及 `animate(ms)` display-frame／render 順序；完整 native mapping 見 §8.2。專案排除 `drape.pinch`，此 regression 亦不引入 pinch forcing。

此測試只驗證 production pure-function recurrence、clock-domain 分工及其組合，不直接呼叫 `WinMain`／`silk_main_fixed_substep`，不驗證實際 QPC／Win32 message schedule、stocking／skirt 完整 state trajectory、D3D11 runtime、pixel equivalence 或效能。它是 Stage 5 的一項局部數值閘門，不代表 Stage 5 完成。

## 7. Resources、HLSL 與 renderer

### 7.1 `silk_resources_load_texture`

用 WIC 或可控的 Windows API 載入固定 textures；檢查 decoder/frame/converter、format、尺寸乘法 overflow、GPU format support、mip generation、SRV 建立。任何失敗都記錄 texture path、stage、HRESULT；partial texture／SRV 必須釋放。執行時只由 executable-relative `textures/` 讀取。


#### 7.1.1 HTML texture inventory 與 Runtime 資產分類

source inventory 依「需要從檔案讀入」、「CPU 程序式生成」、「GPU render target」分開，不得把三者統稱為外部貼圖：

| 資源 | HTML 來源與用途 | Native 處理 |
|---|---|---|
| photo | silk.html 第 38775–38776 行的 PNG Data URI；skin material 使用 | 將 Data URI payload 原樣抽出為 textures/skin_photo.png；不重新壓縮 |
| grain | 第 38777–38780 行的 PNG Data URI；RepeatWrapping、anisotropy 上限 4 | 原樣抽出為 textures/skin_grain.png；建立 repeat sampler，anisotropy 上限 4 |
| dermis | 第 38781–38785 行的 JPEG Data URI；其註解說明是 packed、seamless skin fields；RepeatWrapping、anisotropy 上限 8 | 原樣抽出為 textures/skin_dermis.jpg；建立 repeat sampler，anisotropy 上限 8 |
| brushed wool | createTextiles.brushedWool() 於 512×512 Canvas 生成，供 default skirt flannel／pile 使用 | 由 silk_wool_generate CPU 產生，不從檔案載入 |
| fishnet／lace／tartan | 其他 wardrobe/swatches 的 256／512 tile | 本專案固定衣料範圍不使用的 variants 不移植 |
| edgeTexture | 192×1 RGBA DataTexture，依目前 skirt edge 更新 | `silk_skirt_flush_render_mesh` 依 576-segment hem boundary 產生 `SilkSkirtSimulation.edge_shadow_rgba`；Renderer 建立 192×1 R8G8B8A8_UNORM texture／SRV／wrap-U linear sampler，初始化及 dirty flush 後均直接使用同一 CPU-owned bytes。Renderer 不再重複計算 edge bins。它只供 hosiery／skin hem-light，不等同每腿 yarn shadow。 |
| integrity mask | 1024×1536、全白 CanvasTexture；原始 tear/hole 路徑的 mask | no-tear 專案應移除 damage-only map／分支，或以 shader constant intact=1 取代，不必建立全白動態 mask |
| yarn shadow | 每腿 1024×1024 color target + unsigned depth texture，nearest、no mip | GPU render target；不從 textures/ 載入，不呼叫一般 image loader |
| glove knit、tear stamps、audio Data URI | 手套／撕裂印記／聲音路徑 | 不屬於本專案固定範圍，不載入 |

三張 skin image 已由 silk.html 對應 Data URI 原樣抽出並建立為獨立 Git assets；尺寸與 Git blob ID：skin_photo.png 256×512（4818a8d54c882f4fef362b2e88d694533bceef9b）、skin_grain.png 192×192（7c15180926162d95bbdd8f901223abba86613263）、skin_dermis.jpg 768×768（c3954b17635291b5f5066091d72c7212ef326ae1）。PNG/JPEG MIME 與副檔名相符，未重採樣或重壓縮；Makefile 已將三檔 stage 至 build/textures/ 與 dist/textures/。它們目前尚未由 WIC loader 載入，也尚無 skin material consumer。不得把 package staging 誤報為 skin renderer 已完成。source TextureLoader 的相應程式段：[photo/grain/dermis](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38775-L38785)。程序式 textile inventory：[createTextiles](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38342-L38600)。動態 edge texture：[DataTexture](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38645-L38657)；skin mask：[CanvasTexture](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39716-L39729)；yarn targets：[render target setup](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L41457-L41535)。

#### 7.1.2 silk_resources_load_texture：absolute path、WIC decode 與資源建立

Runtime path 必須由 GetModuleFileNameW(NULL,...) 取得 executable 路徑，逐次擴大 buffer 直到確定沒有 truncation，截出 executable directory 後再組合 shader/ 或 textures/ 相對路徑。禁止依賴 GetCurrentDirectory、啟動 shell 的 working directory、source tree 或 MSYS2 安裝路徑。每個路徑組合都檢查長度加總與終止 NUL；錯誤訊息同時記錄 asset logical name、完整 absolute path、Win32 error 或 HRESULT。

WIC image pipeline 的固定順序：

1. 驗證 renderer/device、factory、logical name、filename、輸出 texture/SRV pointer；先將輸出 pointer 設為 NULL。
2. 在負責 decode 的 thread 初始化 COM。若用 worker pool，每個 worker 必須在自己的 thread 呼叫 CoInitializeEx(NULL,COINIT_MULTITHREADED)；只有成功取得該次 initialization ownership 才配對 CoUninitialize。RPC_E_CHANGED_MODE 不代表可以任意 uninitialize。
3. 建立 IWICImagingFactory；以 absolute filename 建立 decoder，讀 frame 0，建立 format converter，轉成 GUID_WICPixelFormat32bppRGBA。
4. 讀取 width/height；width、height 必須大於零。以 uint64_t 計算 row_bytes=width×4、pixel_bytes=row_bytes×height，確認 row_bytes≤UINT_MAX、pixel_bytes≤UINT_MAX 且轉成 size_t 不溢位，再配置 pixel buffer。
5. WIC CopyPixels 使用明確 row pitch／buffer size。若依 HTML UV convention 需要 vertical flip，使用一條 row scratch buffer 原地交換 row y 與 height−1−y；只翻轉一次，並用原圖四角／文字方向比對，避免 decoder、CPU 與 UV 三處重複翻轉。
6. 檢查 DXGI format support：至少 TEXTURE2D、SHADER_SAMPLE；要自動 mipmap 時另檢查 MIP_AUTOGEN。依支援能力建立 Texture2D、SRV，必要時以 UpdateSubresource 載入 mip 0 後 GenerateMips。mip 數量為 1+floor(log2(max(width,height)))；若格式不支援自動 mip，退回單 mip 並配套調整 minification sampler，不得建立不存在的 mip view。
7. Texture2D／SRV 都成功後才將 COM pointer 移交 renderer owner；任一步驟失敗，按建立順序逆向 Release SRV、texture、converter、frame、decoder、factory，free pixel／row buffers，清空輸出 pointer，回報具體 step 與 HRESULT。

若採用 WIC 的 file-based decoder，decoder 負責讀取影像檔；不得又先把整個 compressed file 載入另一個永久 buffer。若要做自訂 file reader，必須檢查 GetFileSizeEx、short read、ReadFile error 及檔案大小上限。CPU decode 可以在 MTA worker 執行；D3D resource creation、UpdateSubresource、GenerateMips、SRV bind 與任何 immediate-context call 仍在 renderer owner thread，worker 結束前不得交付仍指向 worker stack 的 pixel pointer。

foundation branch 的 resources.c 已提供 WIC factory→decoder→frame→converter→RGBA8→尺寸檢查→CreateTexture2D→GenerateMips→SRV→partial cleanup 的參考流程：[resources.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/resources.c#L115-L371)。它不是 dev branch 現有 source；移植時仍須依本節核對 pixel orientation、format、COM ownership 及本專案實際 assets。

#### 7.1.3 Color space、mip 與 sampler 約束

HTML 的 photo、grain、dermis 沒有明確設定 Texture.colorSpace；grain 與 dermis 明確設 RepeatWrapping，anisotropy 上限分別是 4 與 8；photo 沒有額外改寫該兩項屬性。Native 第一版應保留這些可觀察 sampler 行為，不可只因 photo 看起來像色彩貼圖就自行套 sRGB，也不可把 dermis packed fields 當 display RGB 做 gamma correction。先用 UNORM 與 shader 原始 sample semantics 建立 baseline；若後續要採 UNORM_SRGB，必須逐項確認 RGB color channel 與 packed data channel 的語意，再以同一 lighting／UV 比較。

- grain／dermis：U/V repeat、線性取樣、anisotropy cap 分別 4／8；mip chain 若支援，使用與 HTML minification 相同的 mip filtering。
- photo：保留 HTML texture default wrap/filter／anisotropy 行為，不額外推斷為 repeat。
- wool：tile repeat，anisotropy cap 8；其 RGB 三個 channel 共用同一 mip chain。
- edgeTexture：192×1、RGBA8、U repeat、linear min/mag；它是動態高度／半徑影像，沒有 mip chain。
- yarn shadow：nearest、no mip；depth sampling 與 color coverage 使用獨立 SRV／sampler，不得用一般 skin texture sampler 取代。
- 任何 channel-packed map、normal-like field、height field 或 mask 都應使用 linear data path；若一張 texture 混有 color 與 data channels，需先拆圖或以明確 shader decode 處理，不能讓 GPU 自動 sRGB decode 改寫資料 channel。

驗收應使用棋盤／四角方向測試影像、斜向細線與遠距 minification 測試；比較 UV wrap seam、mip transition、anisotropic highlight、channel 值與 skin shader 輸出。若缺少原始對照圖，不可宣稱色彩管理已完成。


### 7.2 `silk_wool_generate`

CPU 一次性生成 default skirt wool RGBA tile：512×512、LCG seed 13259、17,500 fibre strokes（raised fibre subset 約末 1,250）。保持 periodic edge handling、stroke coverage blending、channel semantics。可將 tile generation rows/tiles 平行化，但固定 random stream 次序／每 pixel 輸出需可重現；不可因改 RNG order 造成不同外觀而不記錄。


#### 7.2.1 silk_wool_generate：512² brushed-wool tile 數學

Tile 是 512×512 RGBA、seed=13259 的 deterministic generator。32-bit LCG 每次更新為：

$$s_{n+1}=(1664525s_n+1013904223)\bmod 2^{32},\qquad r_n=\frac{s_n}{2^{32}}$$

對像素 x,y，u=x/512、v=y/512、tau=2π：

$$warp=64u+0.13\sin(\tau(4v+2u)),\quad weft=64v+0.15\sin(\tau(3u-v))$$

$$over=\left((\lfloor warp\rfloor+\lfloor weft\rfloor)\bmod 4\right)<2,\quad crown=-\cos(\tau(over?warp:weft))$$

$$mottle=\sin(\tau(3u-2v)+\sin(4\tau v))$$

Ground pixel RGB 為 clamp-round 到 [0,255] 的 (105+12crown+6mottle+13r, 93+21crown, 0)，A=255；其中 r 依 row-major pixel 順序消耗 LCG state。不能因為每個 pixel 看似獨立，就在多 worker 中各自從同 seed 重新取亂數，否則結果不再等於原始 RNG stream。

之後依同一條 RNG stream 生成 17,500 根 fibre strokes，最後 1,250 根為 raised／proud fibres。每根先取隨機起點 (x,y)，再計算：

$$swirl=0.45\sin\left(\frac{\tau(2x+y)}{512}\right)+0.35\sin\left(\frac{\tau(x-3y)}{512}\right)$$

$$angle=-1.12+swirl+(r-0.5)2.4,\quad length=2+r^2(proud?20:12)$$

令 dx=length cos(angle)、dy=length sin(angle)、bend=(r−0.5)×0.70。Quadratic Bezier 的控制點為 (x+0.55dx−dy×bend, y+0.55dy+dx×bend)，終點為 (x+dx,y+dy)；HTML Canvas 直接 stroke 二次曲線，native CPU reference 可分 16 個線段取樣，但 rasterization 必須以像素差／畫面差核對，不能宣稱 16-segment polyline 與 browser antialias 完全相同。Stroke width 一般為 0.55+r×1.40，proud 為 0.55+r×1.05；顏色 channel 使用來源 random ranges。

Tile 邊界是 periodic：對距離邊界小於 length+2 的 stroke，將完整曲線複製至相鄰 ±512 offset；不是只複製起點或裁掉跨界 fiber。若要多執行緒化，必須保留 RNG 消耗順序與 stroke compositing order；重疊筆劃會讀取前一筆寫入的 pixel，未設計 private tile + stable ordered composite 前，維持單 worker。Ground pass 若要平行化，需用 RNG jump-ahead 或預先 serial 產生 random stream，否則逐 pixel 隨機值也會改變。


### 7.3 `silk_shadercheck_compile`

建置階段對每個 HLSL entry compile，啟用 strictness 與經核實的 compiler optimization 設定；收集 compiler diagnostics、source file、entry、target profile、HRESULT。輸出非空 CSO 到 runtime staging `shader/`。每一個 expected CSO 缺失或 0 byte 都令 build 失敗。Runtime 不呼叫 D3DCompileFromFile。

**前置閱讀與證據閘門：**凡開始評估、選擇或實作 HLSL／D3D11 shader optimization，必須先完整讀取 `docs/D3D_11_1_OPT_GUIDE`；它是快速記憶與風險索引，不取代 Microsoft 官方 API／HLSL 文件。每個 feature、profile、binding、barrier、format 或 resource-update 主張都須回查相對應官方文件；bank conflict、occupancy、register pressure、group size、atomic 或 memory-throughput 等效能主張只能列為候選，依目標 GPU／driver／compiler 實測。HLSL 工作完成時同步維護該指南，修正過時或過度概括的內容。

Entry point naming 遵照 convention，例如 `stocking_vs_main`、`stocking_ps_main`、`solid_vs_main`、`solid_ps_main`、`skirt_vs_main`、`skirt_ps_main`。Compute entrypoints 只有在相應 kernel 實作後才加進正式清單；不可以未使用的 placeholder entry 假裝完整。

### 7.4 `silk_renderer_create_device`

呼叫 D3D11CreateDevice，要求 Feature Level 11_1；處理 E_INVALIDARG 等結果並明確報告實際取得 feature level。是否使用 hardware-only 是政策決策；不得靜默降級到 11_0。讀取 D3D11.1 threading／format capabilities，記錄但不把 capability flag 當作 deferred context 已啟用。

### 7.5 `silk_renderer_create_resources`／`silk_renderer_load_shader_blobs`

建立 swap chain、RTV/DSV、viewport、constant buffers、immutable/static mesh buffers、dynamic mesh buffers、structured particle buffers、SRV/UAV、sampler、blend/depth/rasterizer states。檢查 byte size overflow、stride、alignment、feature support 及所有 HRESULT。載入 exe 同目錄 `shader/*.cso`，建立 VS/PS/CS；缺檔／空檔／shader create failure 必須顯示具體階段。


#### 7.5.1 silk_renderer_load_shader_blobs：CSO 模組讀取與 ABI 驗證

本專案的 C 模組不是 runtime plugin。main.c、geometry.c、scene.c、stocking.c、skirt.c、resources.c、wool.c、renderer.c 等 translation units 由 build script 編譯並 link 進單一 exe；不使用 LoadLibrary 動態載入專案 DLL，也不從磁碟讀取 C source。Runtime 所稱 shader module 是 build-time 編譯的 DXBC CSO，texture module 是 §7.1.1 列出的 image assets。

Shader loader 依 manifest 將每個 entrypoint 對應到固定的單數 runtime folder shader/ 與 CSO filename。每個檔案用 absolute path 開啟；檢查 handle、GetFileSizeEx、size>0、size≤SIZE_MAX、allocation 成功與 ReadFile 完整讀取。不得把 source shaders/ 路徑當 runtime path，也不得在 runtime 呼叫 D3DCompileFromFile。讀取 bytecode 後依 stage 呼叫 CreateVertexShader／CreatePixelShader／CreateComputeShader；成功建立 COM shader object 後即可釋放 temporary bytecode buffer。任何 shader create 失敗要回報檔案名、entrypoint、HRESULT 與 device removed reason（若適用），並 rollback 已建立的 shader objects。

每個 CSO 在 manifest 記錄 stage、entrypoint、profile、預期 input signature、constant buffer 與 SRV/sampler/UAV slot。Build-time 由 `tests/shader_checker.c` 建置 `build/shader_checker.exe`，以 `D3DCompile` 編譯 HLSL；CLI 明確接收 source path、entrypoint、SM5.0 target profile 與 output CSO path，讀取 source bytes 後呼叫 `D3DCompile`，不呼叫 `D3DCompileFromFile` 或外部 FXC。使用 `D3D_COMPILE_STANDARD_FILE_INCLUDE`，並把 absolute source path 傳入 `pSourceName`，使相對 include 依初始 source file 目錄解析。預設 `Flags1` 為 `D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3`，`Flags2=0`；Debug／Release application 的 C optimization level 不改變 HLSL compiler flags，避免 shader CSO 因 build mode 不同而產生不同最佳化層級。編譯 error/warning blob 必須輸出至 stderr；只接受非空 bytecode，先寫入暫存檔、flush，成功後才 replace 目標 CSO，失敗不得破壞既有輸出。`make test` 與 `all/package` 都依賴 shader outputs，確保兩種入口都執行 checker。`shader_checker.exe` 與 `-ld3dcompiler` 只屬 build-time tool，不複製到 `dist/`，正式 app 不連結 D3DCompiler；執行 checker 的 build/test 主機必須能載入 `d3dcompiler_47.dll`。此 DLL 不成為正式 app 的 runtime dependency。目標僅接受 `vs_5_0`、`ps_5_0`、`cs_5_0`；若擴充 shader model／feature profile，須先修改本規則及平台驗收。

`D3DCOMPILE_OPTIMIZATION_LEVEL3` 是 D3DCompiler 提供的最高 HLSL compile optimization level，不等於目標 GPU 最終 ISA，也不構成效能改善證明；API flags、輸出 blob 與 include handler 依 Microsoft 官方文件核對。`shader_checker.c` 目前只負責編譯與 bytecode non-empty gate；獨立 ABI audit 仍須使用 `D3DReflect` 核對 input signature、resource binding 與 constant-buffer size／field offset，並將結果寫入 manifest／測試結果。這項 reflection／manifest ABI audit 尚未實作。Runtime 不需為反射額外引入 D3DCompiler dependency；若使用預先產出的 manifest，載入時核對版本及 layout ID，不一致便在建立 pipeline 前中止。

C/HLSL 共用結構須以 offsetof、sizeof、_Static_assert 與 reflection 結果共同確認欄位 offset、stride、16-byte constant-buffer packing、padding、register slot 及 semantic。命名相同不代表 ABI 相同；不可藉由「欄位看起來一樣」就省略 layout assertion。建立 pipeline 時將 VS/PS、input layout、rasterizer、blend、depth-stencil、sampler、constant buffer、SRV binding 成完整 pass descriptor，避免 draw call 靠前一個 pass 殘留的 context state。

#### 7.5.2 Static geometry diagnostic pass（歷史基線；目前材質狀態見 §7.10.6–§7.10.8）

目前 renderer 已超出本節最初的純 diagnostic snapshot：skirt outer／hem／waistband／pile 走 §7.10.6；slot 5 的 `modalBriefs` 走 §7.10.7；yoke／abdomen／pelvic saddle 走 §7.10.8；leg skin 與 HOSIERY 亦各有獨立 shader／resource paths。本節後續描述的初始化、resource／draw／interaction 限制只記錄早期 snapshot；目前狀態須以 §7.10.5–§7.10.8、§4、§6、§8 與本文件較新的 source-integration notes 為準。不得將本節歷史敘述當成當前功能清單。Torso skin 已 source-integrated；目標 build／runtime／visual acceptance pending。

目前 `src/main.c` 先初始化 `SilkApp.camera`，再建立 CPU scene／HWND／renderer。`SilkApp` 同時持有 CPU `SilkSceneGeometry` 與 `SilkCamera`；camera 不持有 heap／COM resource。Renderer 每 frame 只讀取 camera state，沒有另行複製一份 orientation owner。Shutdown 仍先 `silk_renderer_destroy`、再 `silk_scene_destroy_geometry`；camera state 隨 stack-owned `SilkApp` 結束，不新增清理順序或 GPU resource dependency。

歷史 diagnostic geometry owner 建立 11 組 immutable index buffers；原始 POSITION／NORMAL stream 與 4 組 dynamic vertex streams（左右 stocking、skirt outer、hem-facing）保持既有 layout。Torso material 另為 yoke／abdomen／pelvic saddle（renderer slots 0／1／4）建立獨立 immutable 12-byte TEXCOORD stream：UV float2 + height_above_band float；yoke／saddle height 為 0，abdomen 的 height_above_band 逐 vertex 對應 scene owner。這不取代原始 POSITION／NORMAL buffer，也不改 immutable index ownership。Stocking／skirt dynamic VBs 仍使用 D3D11_USAGE_DYNAMIC 與 CPU write access，post-substep／post-flush 以 D3D11_MAP_WRITE_DISCARD 更新。

`shaders/solid.hlsl` 提供 `solid_vs_main`／`solid_ps_main`；`tests/shader_checker.c` 由 Makefile 建置為 `build/shader_checker.exe`，以 `D3DCompile`、`vs_5_0`／`ps_5_0` 與 `D3DCOMPILE_OPTIMIZATION_LEVEL3` 產生 `build/shader/solid_vs.cso`、`solid_ps.cso`。`make test`、`all` 與 package 都經由這個 checker 生成 CSO；package 只將 CSO 放到執行檔旁單數目錄 `shader/`，不複製 checker。Checker 的 `-ld3dcompiler` 僅是 build-time tool dependency，正式 app 不連結 D3DCompiler。Runtime 仍只讀取 executable-adjacent CSO，不載入 HLSL source，也不執行 `D3DCompile`。 `make verify` 以 PE import table 確認 checker 匯入 D3DCompiler、正式 app 不匯入任何 `d3dcompiler*.dll`，並確認 `dist/` 沒有 checker executable。

C/HLSL preliminary layout checks 為：`SilkVec3` 12 bytes、diagnostic vertex 24 bytes、NORMAL offset 12 bytes、constant buffer 80 bytes，以及其中 `tint` offset 64 bytes；均以 `_Static_assert`／`offsetof` 編譯期檢查。這些 assertion 只覆核目前這個簡單 diagnostic ABI，尚未建立 shader manifest、D3DReflect input／constant-buffer reflection 或正式 ABI version gate；不得把它們視為 §7.5.1 的完整 ABI 驗收。

Diagnostic pass 現由 SilkCamera 提供可變 orthographic MVP；初始值仍為 view height 3.96、camera distance 7、pitch 0.01、focus Y 2.36。使用者可左鍵在 no-hit 區域旋轉、右鍵拖曳 pan，並可用 WM_MOUSEWHEEL 做游標錨定 orthographic zoom（zoom_factor 1–8，eye-focus distance 維持 7）；nearest-hit picker 會阻擋前景 blocker，stocking hit 可進入 ordinary／rise patch drag 與 CPU reference solver。Camera control 只改 view transform，不改 scene geometry／simulation state。本段只記錄初始 static diagnostic pass 的狀態；後續 body-group pose／world transform 已 source-integrated（目標驗證 pending），目前材質 pass 見 §7.10.6–§7.10.8。原有 hemisphere ambient、key directional、fill directional、grazing rim 與低強度 half-vector highlight 仍只用於 rest-mesh visibility。`solid_ps_main` 先依 `SV_IsFrontFace` 翻轉背面 normal，再計算 `hemisphere=saturate(0.5+0.5*normal.y)`、`key=saturate(dot(normal,key_light_direction))`、`fill=saturate(dot(normal,fill_light_direction))`、`rim=pow(saturate(1-abs(dot(normal,view_direction))),2)` 與 `specular=pow(saturate(dot(normal,half_direction)),24)`；最後使用 `min(1.32,0.66+0.10*hemisphere+0.26*key+0.16*fill+0.10*rim+0.04*specular)` 作 diagnostic illumination。固定 key／fill／view vectors 與係數只服務於目前 orthographic rest-mesh inspection；它們不是 silk.html 的正式 light/material model、校準過的 BRDF 或效能最佳化。現有 stocking diagnostic tint 的最低 ambient contribution 因此提高至約 0.036（target conversion 前），目的在分離黑色 tights 與背景，而非宣稱真實透射率。Pipeline 明確綁定 no-cull rasterizer、opaque/no-blend state、LESS_EQUAL depth test、depth write enabled 的 depth-stencil state，與 D24_UNORM_S8_UINT DSV。Resize 時先 ClearState/unbind 並釋放 RTV／DSV／depth texture，ResizeBuffers 後重建；任一初始化階段失敗會由 renderer destroy 逆序回收已建立 COM objects。此 pass 仍是 static opaque diagnostic renderer；可變 camera subsystem 與 static nearest-hit picker 已接通，但正式布料拖拉互動仍未實作。

目前 src/renderer.c 的 back-buffer clear color 依 WORK_PROMPT 暫設純白，目的是在 opaque diagnostic pass 中檢查黑色 rest／dynamic meshes 的 silhouette／contrast。使用者提供的 tests/test_stocking_debug1.png 與 tests/test_stocking_release1.png 已於本輪檢視；兩組態均成功拉起 app window，但截圖不能證明本輪 skirt flush 的動態變形或新 source 已通過 regression。**歷史紀錄：**先前收錄的 `tests/test_scene_debug1.png` 與 `tests/test_scene_release1.png` 是當時的 opaque rest-mesh diagnostic output；當時紅圈內的裙縫在 Debug／Release 對應位置仍可見。這兩張圖已由 `tests/test_scene_debug2.png` 與 `tests/test_scene_release2.png` 取代；後兩張最新實機圖已確認該裙腰交界連續，先前露出褲襪的縫隙已解決。`src/renderer.c` 的 mesh order 為 skirt → hem-facing → waistband，與 `silk.html` object order 一致；不能單憑較早的 debug1/release1 圖推論目前缺陷仍存在。`src/skirt.c` 的 foldDepth normalization 已符合 HTML，且 Debug／Release regression 通過；在 top cut row v=1 時 pleating=0、drop=0，此 correction 本身不影響 waist cut edge。Opaque pass 不能驗收 hosiery transparency、最終 material depth ordering、透射、coverage、正式材質或光學校準。白底只適用於目前 opaque geometry 診斷，不可作為正式透明 hosiery 的中性背景或光學校準條件；後續透明測試必須固定並記錄背景／透射場景。移除時機由使用者決定，依 WORK_PROMPT 不得自行還原。

原始 4,092-frame／2,973,559-assertion build/runtime snapshot 已完整歸檔至 `WORK_LOG.md`；目前人工 logs 的 metrics 與 scope 解讀見 `WORK_STATUS.md`。局部 CPU scope 不是 GPU time／完整 frame time／FPS。

**明確限制：**這不是 `silk.html` faithful material renderer，也不代表 Stage 3A 通過。Per-mesh tint 與上述合成 lighting 僅供 rest-mesh visibility／winding inspection，不是 skin／hosiery／wool material 或物理 BRDF；目前仍沒有 photo／grain／dermis／edge／wool textures、HTML skin／stocking／skirt shader、120D knit／wale／anisotropic response、透明絲襪 alpha blending、far/near leg predicate、每腿 backface/frontface two-pass、intact-yarn shadow、hem／waistband material pass、dynamic stocking patch、skirt outer／hem render flush（本輪 source 已新增，待目標 build／test／runtime）或 pose/reflex。Camera quaternion／orthographic MVP、static nearest-hit picking 與前景 blocker gate 已接通；ordinary／rise patch drag plane、target 與 CPU solver 已由 main／Win32 接線；stocking dynamic VB 與 skirt outer／hem dynamic VB 也有 source update path。新加的 skirt flush 及 renderer VBs 尚未在目標 UCRT64／D3D11.1 驗證。不能把相機可旋轉等同於完整布料互動或材質驗收。Stockings 在此 pass 被當成 opaque diagnostic geometry；不能用這張畫面判定正式透明排序、coverage 或材質等價。`silk_renderer_draw_frame` 的 CPU scope 包含目前 draw submission／Present，不能單獨當成 GPU time。

本切片檢查 CPU rest meshes 建立 GPU buffers 並執行 indexed draw；目前 camera 可旋轉／平移及 wheel zoom，左鍵透過 static nearest-hit picker 分類，只有 no-hit 才 orbit、前景 blocker 阻擋 orbit、stocking hit 已辨識但 drag 未接通。使用者已將 wheel up/down、zoom 1–8、cursor anchor、zoom 後 pan、viewport resize、non-client pointer handling 六項實機驗收標記 PASS；後續不得回歸。先前 `tests/compile.log` 已包含 foldDepth 與 row-36 診斷回歸，但未涵蓋目前上緣 multi-row／triangle-interior diagnostic source；新 source 執行後仍須以同一 camera 視角確認畫面。後續仍須依 §7.6–§7.10 建立正式材質、排序、shadow 與資源 ABI，並依 Plan Stage 3A 的實機 pass／截圖檢查驗收。


### 7.6 `silk_renderer_draw_stocking_leg`

以 HTML predicate `0.78*sin(yaw)+0.10*cos(yaw)>0` 配合兩腿建立時的 side/index mapping 決定 far leg / near leg，遠腿先畫；不要在 renderer 重新推測 side-to-leg index 對應。每腿連續執行 backface pass（rasterizer cull front）及 frontface pass（rasterizer cull back）；使用 alpha blending、LESS_EQUAL depth test、depth write disabled。兩 pass winding convention 需以 runtime screenshot／GPU capture 確認。這是 per-leg object ordering + two-sided passes，不是 per-triangle sorting 或 OIT。

### 7.7 `silk_renderer_draw`／`silk_renderer_present`

依固定 pass order 綁定 shader、CB、SRV、sampler、VB/IB、states；只上傳 dirty dynamic mesh；記錄每個 HRESULT。Present failure 設 fatal state 並查 `GetDeviceRemovedReason`。Resize unbind/release targets，ResizeBuffers 後重建 target；失敗由 main loop 統一 shutdown。不要在 shader／resource failure 後繼續用 null COM pointer。

### 7.8 `silk_renderer_destroy`

`silk_renderer_destroy` 先停止 query collection／recycling，呼叫 `ClearState`／解除 context bindings，再釋放 Debug-only timestamp/disjoint query COM owners；其後按 COM ownership 釋放 SRV/UAV、buffers、shaders、states、textures、RTV/DSV、swap chain、context、device。Partial initialization 與 query creation failure 仍走同一 destroy path；未完成 query 不等待 readback，而以 dropped 統計。每個 COM release 設 pointer null 或透過統一 safe-release helper；可重入而不 double release。

### 7.9 `silk_renderer_update_yarn_shadow`

HTML 的原始流程為每條腿建立獨立 1024×1024 coverage/depth target；caster 使用該腿目前 deformed stocking geometry。Shadow camera 為 orthographic bounds x/y ±2.20、near=0.25、far=9，focus=(0,2.05,0)，eye 位於 focus + normalized direction×5。光方向為 (-0.73,0.52,0.87)。Body-group rigid transform 已完成 source integration：renderer 將固定 world light direction (-0.73,0.52,0.87) 經 body rotation 的 inverse 轉為 body-local；caster、receiver 與 yarn_light_matrix 維持 body-local，body translation 不改變 local shadow projection。最新 Debug runtime log 記錄兩腿 yarn-shadow targets 與 receiver pipeline creation；完整 body-aware shadow pixel comparison 與 D3D11 debug-layer hazard audit 仍未完成。

**已實作：**左右腿各自持有 1024×1024 RGBA8 coverage texture/RTV/SRV 與 R32_TYPELESS depth texture、D32_FLOAT DSV、R32_FLOAT SRV；均 single mip、single sample。新增 `shaders/hosiery_shadow.hlsl` 作獨立 SM5.0 VS/PS。VS 讀取 renderer 既有 position VB 與 hosiery attribute slot 1 的 stretch；PS 寫入 intact yarn coverage `1/(1+2.65*clamp(stretch,0,5))`，G/fray channel 固定 0。這對應固定 black 120D、patterned=0、intact=1 的 no-tear source path；不建立 integrity、tear、hole 或 fray branch。

Renderer 依 HTML bounds ±2.20、near 0.25/far 9、focus (0,2.05,0)、eye offset 5 與固定 source light 建立 row-vector D3D clip matrix；D3D depth 已是 [0,1]，只將 X/Y 映射至 texture UV 並翻轉 Y。Caster 使用當前 dynamic hosiery vertex streams，每腿各 draw 一次、Cull None、depth write enabled；stocking geometry version 改變或 body-local light direction squared difference 超過 0.000018 才刷新兩個 target。offscreen pass 先解除 PS SRV 綁定，再設定 RTV/DSV；完成後恢復 scene RTV/DSV 與 viewport。所有 immediate-context 操作仍在 renderer owner thread。

Shader CSO loader 改用 `GetModuleFileNameW` 取得 executable path，動態擴大 buffer，並從 executable directory 組成絕對路徑，不再依賴 process current working directory。新舊 shader 都使用此 loader。

**後續狀態更新（2026-12-20）：**skin-side consumer、weighted 3×3 PCF、`shadowTap` contact attenuation 及 photo/grain/dermis WIC loading／sampling 已由 §7.10 完成 source integration；backbuffer sRGB RTV 由 `WORK_LOG.md#detail-1429` 接通。這些只代表 source integration，不代表目標平台編譯、D3D11 debug-layer 或視覺驗收已通過；實物 120D 校準仍待取得樣本與量測資料。`yarn_shadow_light_matrix` 與 depth/coverage SRV 已由 skin-side PCF receiver 實際消費；現有 192×1 edge map 仍只服務 hosiery hem-light，不可與 per-leg yarn shadow 混用。

目前 shadow refresh 條件為 stocking geometry version 改變，或 inverse-transformed body-local light direction 與上次快取的 squared difference 超過 0.000018；world translation 不觸發刷新。固定黑色 120D 與固定 world light 不提供其他可變 material/light dirty inputs。若未來加入可變材質或光源，必須將相應版本／參數納入 dirty contract。

**No-tear 保留條件：**完整絲襪 yarn coverage 與 depth shadow 必須保留；frayed contribution 固定為零，tear mask／opening／repair 狀態分支不可新增。
### 7.10 `silk_shadercheck_validate_material_contracts`／HLSL entrypoint

Shader pipeline 至少按責任分開：solid/body/skin VS+PS、stocking VS+PS、skirt VS+PS、skirt pile VS+PS、hem／waistband 專用 PS；yarn shadow caster 使用獨立 VS+PS 或明確可重用的 stocking shadow variant。D3D11.1 shader target 應以 VS/PS/CS Shader Model 5.0 profile 編譯；每個 entrypoint 必須明確 input signature、constant-buffer packing、SRV/sampler slot 與 raster/blend/depth state。

Stocking VS 負責讀取 current particle/position、normal/stitch、rest wale、rise chart 與 stretch/elongation，輸出 world/local position、UV、normal 及材質 varying。Stocking PS 保留 black dye、view-angle coverage、wale/course tangent frame 與 anisotropic GGX reflection；damage-only fray 分支可移除，但 intact coverage 不可移除。當前 black 120D shader 不將 solver stretch 換算成 alpha／porosity；保留低振幅、pixel-footprint-filtered 的 knit／filament／wale diffuse microstructure，不恢復舊 slub noise、獨立 rib lane 或高振幅週期色帶。Stretch 只影響鬆弛 wale frame 與即時 UV tangent 的混合。Yarn caster 使用獨立 `hosiery_shadow.hlsl` VS/PS，不複製 solid shader 或 foundation GPU particle architecture；VS 讀取 current POSITION 與 stretch attribute，PS 寫入 intact coverage 與 depth。

Skin PS 保留 skin layer inputs、micro-normal/roughness、body light、cavity/contact 及 §7.9 yarn shadow；skirt PS 保留 flannel、ribbon/selvage/groove、pile grazing；pile pass 以來源 0.0048 model-unit normal offset 與 wool channels 控制 fibre silhouette。不能將 skin, stocking, skirt 三種 shading 合併成單一 generic Blinn-Phong shader 後宣稱等價。

120D 的來源 coverage 是視覺 heuristic，不是物理校準結果。HOSIERY_DENIER_AND_RENDERING §6 描述 foundation branch 的舊 native shader 問題，不是本 branch 的 C/HLSL audit；其 §7 建議的新材料模型全部是候選研究方向。該研究文件 §6.10 新增 Laplanche et al. (2014) 五款黑色 class II compression stockings 的穿著式反射色度測量：這可支援未來黑色樣本的外觀比較 protocol，但 T_v 是黑／白背條的相對 CIE L* 比值，不是光譜透射率，也不是本專案 120D 的 shader alpha／coverage。§6.11 的 Lozo et al. (2022) 提供醫療壓力襪 ground／inlaid yarn 與伸長力學的研究數據，但未報告可用的黑色光學參數；該文的 120 dtex 等於 108 denier，不是本專案 120D（133.333 dtex）。兩篇研究只能協助定義後續向供應商索取或實測的結構／力學欄位，不能用作目前 shader constants。先實作 HTML shader baseline，再依該文件 Phase 0 建立同光源／相機／尺度的比較；只有取得目標產品的材料資料與受控光學量測後，才評估 §7 的 layered BSDF、pore/transmittance separation 或 multi-scale aggregation。


#### 7.10.1 Stocking coverage baseline 與 solver-strain／optics 分離

以下先保留 silk.html 的歷史公式作為來源追溯；它們不是當前 native shader 的完整行為。令 d=120、N 為 surface normal、V 為 view direction、e 為 native solver stretch proxy：

$$b=0.246+0.0060d=0.966,\quad f=\max(0.20,|N\cdot V|^{0.71})$$

$$\rho_0=1-(1-b)^{1/f},\quad R(e)=\frac{1}{1+2.65\min(5,\max(0,e))}$$

$$\rho_{sheet}=1-\left(1-\min(0.992,\max(0.001,\rho_0))\right)^{R(e)}$$

$$rib=band(189u+0.13\cos(82\tau v)),\quad K=mix(0.53\,knit+0.47\,rib,rib,0.55\,smooth(0.65,1.8,e))$$

$$\rho_{legacy}=\rho_{sheet}+0.094K(1-R(e))\sqrt{R(e)},\quad \alpha_{legacy}=\min(0.98,\max(0,\rho_{legacy}))$$

這組 stretch-retention／stretched-knit 公式把 solver patch 的局部 stretch 直接轉成透明度與週期 pattern。它不只依賴未校準的 fabric response，還會把 patch 範圍映射成局部 coverage 區域。對 facing=1、baseDensity=0.966 而言，未加入 K 項前，e=0.25／0.5／1.0 時的 $\rho_{sheet}$ 約為 0.869／0.766／0.604；這是公式的數學結果，不是布料量測。native solver 的 stretch 是幾何／求解器輸出，不等於 fabric biaxial strain、yarn spacing 或 pore-area fraction。

**Current native black 120D path（2026-12-22）：** 暫停 $R(e)$、$\rho_{sheet}$ 與 K contribution。當前 alpha 只使用 view-angle baseline：

$$\rho_{native}=1-(1-b)^{1/f},\quad \alpha=\min(0.98,\max(0,\rho_{native}))$$

input.stretch 不再改變 density、alpha 或 dye；它只控制 restWale 向當前 UV-derived wale tangent 的鬆弛混合。這是待實測前的保守顯示策略，不表示真實拉伸布料的透射率不變。未取得目標黑色 120D 的 covering construction、course／wale spacing、fabric extension、光譜透射與反射資料前，不應以任意 solver scalar 製造 patch-shaped transparency。

原始 silk.html 的 knit、filament、slub、wale 與獨立 189×82 rib 週期訊號保留作 legacy visual source。舊 native shader 將多個高頻 lane 以較高振幅疊加至 diffuse color，近距時形成規律色帶；上一輪把全部 microstructure 移除雖降低了週期對比，也同時抹去紗線／線圈資訊。2026-12-22 follow-up 恢復低振幅 knit／filament／wale diffuse modulation，使用 pixel-stage fwidth attenuation；ordinary／rise chart UV 先 lerp 成單一 microUv，再計算一次 microstructure，避免 phase-offset pattern 疊加與 non-uniform derivative branch；不恢復 slub noise 與額外 rib lane。Microstructure 不改變 coverage、solver stretch、normal 或 GGX distribution，alpha 仍只使用 view-angle baseline。

當前 shader 的各向異性 GGX 使用 wale／course tangent frame，並保留 provisional F0／roughness 候選；這些數值仍未經本專案樣本量測。ddx／ddy／fwidth 只在 pixel shader 建立 tangent frame 與 microstructure footprint，不移入 VS／CS。新的紋理振幅仍是 uncalibrated appearance candidate，須以固定 camera／lighting／background 的 close-up、mid-distance 與 minified views 驗收；這不構成已完成的纖維／孔隙 microgeometry、multi-scattering、spectral absorption 或 optical calibration。

本專案可移除 damage mask、holes、tear opening 與 fray contribution，但必須保留 intact coverage、wale/course tangent frame、skin contact 與 §7.9 yarn shadow。日後若恢復 stretch-dependent coverage，必須先取得 fabric strain 對透射率／反射率的量測曲線，並加上跨 patch 邊界的 shader regression；不得直接恢復 HTML heuristic 或以 denier 推算孔隙率。

#### 7.10.2 HLSL stage math：skin、hosiery 與 skirt

本節區分兩種證據：silk.html 的 WebGL GLSL 是視覺移植基準；native-d3d11-foundation/shaders/*.hlsl 是另一 branch 的 D3D11 port 參考，不是本 branch 已有的 shader，也不自動構成數值等價證明。GLSL 的 gl_Position 對應 HLSL 的 SV_POSITION，gl_FragColor 對應 SV_TARGET，dFdx/dFdy 對應 pixel shader 的 ddx/ddy，texture2D 對應 Texture2D.Sample。SV_IsFrontFace、rasterizer culling、blend 與 depth state 共同決定雙面顯示；不可只改寫 fragment function 而忽略 pipeline state。

**共用 vertex contract**

- 靜態 body／briefs／skirt mesh 的 IA input 至少提供 POSITION、NORMAL、TEXCOORD0；需要 detail／stretch 時使用明確額外 semantic。VS 輸出 SV_POSITION、world position、world normal、UV 及 PS 所需 varying。
- foundation HLSL 的 camera CB 使用 row_major float4x4 mvp、row_major float4x4 world、float4 camera（以及需要時的 float4 tint），採 row-vector 慣例：mul(float4(position,1),world) 與 mul(float4(position,1),mvp)。CPU 必須採相同矩陣慣例；若 world transform 含 non-uniform scale，normal 應用 inverse-transpose，不可仍直接乘 world。
- world_position 提供 view、shadow 與 world-space lighting；local_position 提供 HTML 原始 hem／seat／profile 函式。不可混用兩種空間。若 camera.xyz 是世界相機位置，透視 view direction 為 normalize(camera.xyz-world_position)；若採 orthographic camera，應使用固定 view direction，不能由每個 pixel 的 world position 假裝成透視視線。
- skin／skirt 雙面 shader 使用 SV_IsFrontFace 翻轉 backside shading normal；絲襪每腿 back-face／front-face 分開 draw 時，則依已固定的 winding 與 cull state 驗證結果。不可對同一面重複翻轉 normal。

**Skin layer 與光照**

令 F 為 dermis texture 細座標 RGB，B 為低頻座標 RGB，G 為 grain texture RGB。細座標 C=(u·tiles,1.55y)+offset+0.023(sin(2az+2.6y),cos(az+3.2y))；低頻座標 W=(u,0.61y)+0.37offset；az=2πu，y 是 body-local height。這是來源 shader 的雙頻輸入，不是物理皮膚層厚度。

$$blood=0.98(F_r-0.50)+0.78(B_r-0.50)+warmth$$

$$pigment=0.69(F_g-0.50)+0.42(B_g-0.50),\quad follicle=\max(0,0.535-F_b)$$

albedo 從 (0.931,0.745,0.660) 開始，依序加 blood·(0.044,-0.076,-0.059)，減 pigment·(0.084,0.110,0.099)，再加 golden·(0.021,0.011,-0.044)-follicle·(0.19,0.23,0.20)。grain 再加入 (G_b-0.55)·0.025。局部 normal slope 為 (G_rg-0.502)·0.49-0.83·ridge；ridge 是 dermis 紋理沿 U/V 一個 texel 的 B-channel 前向差分。slope 在 tangent／bitangent frame 內擾動 outward normal 後再單位化。roughness 為 clamp(0.48+dryness+0.23(F_b-0.52)+0.14(B_g-0.5),0.37,0.64)。

Skin specular 使用來源的簡化 dielectric microfacet lobe。令 H=normalize(V+L)、n_l=max(N·L,0)、n_v=max(N·V,0.025)、n_h=max(N·H,0)、a²=roughness⁴+0.017、q=n_h²(a²-1)+1：

$$D=\frac{a^2}{\pi q^2},\quad Vis=\frac{0.5}{\max(0.001,n_v\sqrt{n_l^2(1-a^2)+a^2}+n_l\sqrt{n_v^2(1-a^2)+a^2})}$$

$$F=0.031+0.969(1-\min(1,\max(0,V\cdot H)))^5,\quad specular=D\cdot Vis\cdot F\cdot n_l$$

此 lobe 僅是來源 shader 的簡化視覺項。這是來源 shader 的經驗式，不宣稱採用完整且能量守恆的通用 BRDF。Diffuse、scatter、back-light wrap、edge light、fill、cavity 依來源係數逐項保留；不可把 skin reflection 合併成單一 Blinn-Phong 高光後宣稱等價。

hemLight 使用 edge texture 的 192 angular bins：az=atan2(x,z+0.048)/(2π)，取樣得 edge.rg，hem=2.1+1.9·edge.r，air=min(0.55,max(0,1.95·edge.g-√(x²+(z+0.048)²)))，below=hem-y。低區 legacy 與高區 opening 依來源 smoothstep 混合。HLSL smoothstep(a,b,x) 的定義為 t=min(1,max(0,(x-a)/(b-a)))、結果 t²(3-2t)，且要求 a<b。seatCavity 與 seatContact 也是 body-local contact shading；它們不能取代 §7.9 的完整 yarn depth shadow。

**Stocking VS／PS 的幾何與 shading 資料**

- Stocking VS 的 SV_VertexID 對應 particle ID；由 grid_stride=(grid_u+1)(grid_v+1) 分解 leg／row／column，從相鄰 particle 取得 current/rest across 與 vertical tangent。一般 grid normal 候選為 normalize(across×vertical)；若有 rise stitch face list，改以相同 stitch ID 的 incident deformed face cross-product sum 取得 canonical normal，避免 UV seam 兩側法線分裂。零長度或面積接近零時回退至可用 rest/grid normal。
- 一般 patch stretch 先計算 areaRatio=|across×vertical|/max(10⁻⁶,|restAcross×restVertical|)，axialRatio=max(|across|/max(10⁻⁴,|restAcross|),|vertical|/max(10⁻⁴,|restVertical|))。由 patch 橢圓距離取得 loadWeight=(1-d)^1.35，load 為 anchor displacement 長度；extension 為下式，最後限制在 [0,5]。

$$e=\min(5,\max(0,0.74\max(0,areaRatio-1)+0.42\max(0,axialRatio-1)+0.95\cdot load\cdot loadWeight\cdot smoothstep(0.50,1,areaRatio)))$$

- Rise mode 不使用單腿矩形 UV 估計，而沿 shared stitch adjacency 取有效 neighbor edge 的最大正伸長，再加 anchor load term。這是 foundation reference 的 vertex-time 方案；若改為 compute prepass，每個 canonical stitch node 只輸出一次，再把結果分發到所有 chart copies。
- Pixel shader 的 band(phase) 是 cos(2πphase)·exp(-3.2·fwidth(phase)²)，用 screen footprint 衰減高頻條紋；fwidth 在 HLSL pixel shader 對應 |ddx(phase)|+|ddy(phase)| 的導數幅度語意。不得把該計算搬到 VS／CS 後仍假設得到相同 pixel derivative。
- Wale/course tangent 由 UV 對 screen-space position derivatives 建立：Traw=ddx(u)·ddy(P)-ddy(u)·ddx(P)，依 UV Jacobian determinant 符號調整，再投影到 normal 平面並正規化；course direction 由 cross(wale,normal) 建立。rest wale 在拉伸較低且高度足夠時逐漸混入，維持鬆弛狀態的紗線方向。stripReflection 以 half-vector 在 wale/course 兩方向的投影除以不同寬度，取 exp(-|slope|²)，再乘 light／half-vector smooth gates，形成沿紗線方向拉長的 softbox reflection。
- knitDetail 的 chart scale 為 U×242、V×660；knit pattern 由 wale/course band 混合，loop filament 由 Gaussian path、slub 由 filtered noise、wale 由 U band 得出。遠距時 resolved=1-smoothstep(0.19,0.58,max(fwidth(yarn.x),fwidth(yarn.y))) 使 filament relief 衰減。這些是 screen-space appearance filters，不是 yarn cross-section 或 filament count。
- 固定 black 120D／no-tear 路徑移除 integrity、tear、hole、fray 分支；保留 §7.10.1 的 view-angle coverage、stretch retention、rib／knit term、wale/course reflection、hemLight、seatContact 及 §7.9 intact yarn shadow。damage mask 全白不能成為保留每 pixel mask fetch 的理由。

**Skirt flannel、pile、hem 與 waistband**

Skirt VS 與 solid VS 共用 world_position、normal、UV contract；pile pass 的 source vertex position 沿 normal 外推 0.0048 model units。這是 overlay 幾何分離量，需在實際世界尺度及 depth precision 下驗證 z-fighting 和視覺 gap。

$$pileUV=(14u,2.6v)+0.058(\sin(2\pi(3u+0.71v)),\cos(2\pi(4u-0.67v)))$$

Wool tile 在 pileUV 取樣；G channel 以 U/V 各偏移 1/512 texel 的差分建 slope，轉成 local across／along 方向並以 normal-0.46·pile·(slope_u·across+slope_v·along) 擾動 normal。低頻 loft 由另一組較低 tile frequency 取樣，marl 由 fibre R 與 loft 組成，tufts 由 chart-space periodic noise 產生。

$$light=0.48+0.49\max((N\cdot L+0.18)/1.18,0)+0.11\max(N\cdot L_2,0)$$

$$grazing=(1-\min(1,|N\cdot V|))^2(0.27+0.73\max(N\cdot L,0))$$

最後把 dye、marl、tufts、fibre B 與 pile grazing 依來源係數組合並乘 occlusion。這是 procedural flannel shading heuristic，不是纖維方向分布的物理 BSDF。

Opaque skirt PS 使用 d=uv.y·1.36 與 p=frac(uv.x·18) 建立兩段 ribbon bands、selvage、groove AO；base yarn 在 dark/light ribbon 顏色間插值。Hem PS 另用 uv.y 的窄 band 和 pile flannel；waistband PS 以兩個 stitch bands 調制同一 wool model。Pile overlay alpha 為：

$$alpha=smoothstep(0.10,0.72,fibre_b)(0.23+0.65\cdot edge^2)(1-smoothstep(2.0,5.5,width))$$

其中 width=512·max(fwidth(uv.x),fwidth(uv.y))；alpha 小於 0.015 才 discard。Pile pass 必須配置正確 alpha blend/depth-write state，並確保 opaque skirt 已先畫。SV_IsFrontFace 翻轉 backside normal；不得只靠兩面共用同一個未翻轉 normal。

**Shader resource slots 與 pass scope**

以下是 foundation branch HLSL 的實際參考 binding；dev branch 尚無對應 .hlsl 檔案。實作時可沿用此 slot map，但須以 build-time reflection 對實際 entrypoint 驗證，不得假定每個 shader 都綁定所有資源。

| Shader/pass | Constant buffer | SRV | Sampler | Output |
|---|---|---|---|---|
| solid/body/skin | b0: SilkCameraCB | t0 edge_shadow、t1 dermis、t2 grain、t3 photo | s0 edge_shadow、s1 skin | SV_TARGET |
| stocking VS | b0 SilkCameraCB、b1 SilkClothCB | t0 particles、t1 stitch_particle_nodes、t2 stitch_nodes、t3 stitch_faces、t4 stock_attributes、t5 stitch_adjacency | 無 | SV_POSITION + TEXCOORD varyings |
| stocking PS（foundation baseline） | b0 SilkCameraCB | 無；材質由 VS varyings 與常數計算 | 無 | SV_TARGET |
| skirt／hem／waistband／pile | b0 SilkCameraCB | t0 wool_texture | s0 wool_sampler | SV_POSITION／SV_TARGET |
| cloth compute reference | b0 SilkClothCB | t0 particles、t1 stitch_nodes、t2 particle_to_node、t3 adjacency、t4 faces、t5 leg_colliders、t6 correction_state | 不需要 | u0 destination_particles、u1 correction_state |
| yarn shadow caster | per-pass camera/light CB，依 caster entrypoint 定義 | 僅 caster 真正使用的 position／coverage inputs | 僅 caster 實際 texture sampler | color target + depth target |

silk.html 明確設定 renderer output color space 為 sRGB。Native 選擇：swap chain 保持 DXGI_FORMAT_R8G8B8A8_UNORM，backbuffer RTV 明確使用 DXGI_FORMAT_R8G8B8A8_UNORM_SRGB；RTV 寫入時作一次 linear-to-sRGB encoding，不另加 HLSL gamma encoding。Device 初始化檢查 sRGB format 的 D3D11_FORMAT_SUPPORT_RENDER_TARGET 與 D3D11_FORMAT_SUPPORT_BLENDABLE；Feature Level 11_1 對 sRGB render target 的 alpha blending 在 linear space 執行。Data／normal／depth／coverage 不因 backbuffer 是 sRGB 就改成 sRGB SRV；photo／grain／dermis 依 §7.1.3 保留各自 UNORM sampling 語意。最新 Debug runtime log 記錄 UNORM_SRGB render-target format；output pixel/reference comparison 仍未完成。

#### 7.10.3 Geometry vertex data、index data 與 GPU ownership

- Body、briefs、skirt、hem、waistband 的 rest geometry、UV chart、index topology 及 collider lookup 先由 CPU 依 §3、§5 的來源曲線／拓樸建置。靜態 VB/IB 使用 default／immutable resource；每 frame 不重建 topology。HLSL VS 負責 transform、normal transform 與 varying preparation；PS 負責 material shading。
- Hosiery grid 的來源參數為 grid_u=128、grid_v=140；每條腿有 129×141=18,189 粒子，兩腿合計 36,378。每 cell 由兩個 triangles 組成；若採 16-bit index，需確認合併後 vertex index（含 seam duplicate column）沒有超過 65,535。
- Stocking render pass 可用 UV vertex stream 加 SV_VertexID 讀 structured particle buffer，避免每 substep 再上傳一次全部 deformed positions；index buffer 仍是固定 topology。若 CPU ray-picking 依賴 deformed vertex positions，GPU-only simulation 後不能繼續使用舊 CPU mesh；GPU picking 或經驗證的低頻 proxy 必須另立方案，見 §7.11.6。
- Dynamic skirt render vertex 可由 CPU solver 寫入 staging array，等 CPU job barrier 完成後一次 Map／upload。若採 buffer ring，使用 WRITE_DISCARD／WRITE_NO_OVERWRITE 的精確區間契約，參照 D3D_11_1_OPT_GUIDE；不可覆寫 GPU 尚在讀取的區域。
- HLSL input/output semantics、buffer stride、CB offsets、SRV/UAV slots、sampler slots 都應在 build-time D3DReflect test 與 C sizeof／offsetof／_Static_assert 中驗證。VS／PS varying count、interpolation mode、precision、SV_IsFrontFace 使用逐 pass 核對；欄位名稱相同不代表 ABI 相同。

#### 7.10.4 HOSIERY denier、紗線結構與光學校準輸入

本節是 Stage 3A material parameter data／校準 contract。HOSIERY shader／transparent pass、獨立 skin WIC maps、per-leg intact-yarn caster 與 skin-side PCF receiver 已完成 source integration（§7.10.5、§§7.9–7.10）；目前仍無實物測量值，亦不表示完整 skirt material 或目標平台 acceptance 已完成。

**SI physical inputs**
- 保留 `declared_yarn_denier=120` 作為固定產品／供應鏈規格；依 denier 定義轉換為 `yarn_linear_density_kg_per_m=1.333333×10⁻⁵`。若採 yarn-beam model，segment mass 使用 `m_e=λΔs`；不得把 120 直接放入以 kg、m、s 為單位的 mass／force equation。
- 若採 hosiery shell／patch solver，需取得 `yarn_length_per_fabric_area`（m/m²），才能計算 `areal_mass_density_kg_per_m2=λ(L_y/A)`。其值受 stitch length、course/wale density、腿部周長、knit topology 與伸長狀態影響；未量測前不得把 line density 當成 surface density。
- Yarn metadata 至少區分 total yarn、ground/core yarn、cover yarn、filament count／DPF、fiber material、yarn construction、covering level、截面與各組分 linear density。covering level 只在供應商資料或實驗確認時填入，禁止從總 denier 推算。

**Mechanical／geometric measurements**
- 建立放鬆與各受控 biaxial／uniaxial extension state 的 yarn stress–strain、fabric force–extension、loop length、course／wale density、fabric dimensions、areal mass、thickness、friction、bending／torsional response 與 leg surrogate radius。
- 研究中的 3D monofilament nonlinear beam 只可作 yarn-level model／validation 方法參考；其工程 3D knit 數值不可直接移植至黑色 120D fashion hosiery。
- 對 shell model，先以實測 areal mass 與 biaxial／shear response 建 constitutive baseline；若未取得 yarn-level data，不可只因 denier 已知便聲稱 shell solver 的 inertial／bending parameters 物理正確。

**Optical／appearance measurements**
- 以同一腿模、同一 knee-to-ankle sample zones、已記錄的 leg circumference／extension、照明光譜／方向、camera response、exposure、color space 與背景建立 repeatable image/calibration set；保留樣本批次、重複次數、mean／standard deviation。
- lightness difference mean/stddev 與黑／白 backing 的 CIE L* ratio 可作 pantyhose appearance／reflection comparison；不是 spectral transmittance、BTDF、porosity 或 alpha。需要透射模型時必須另量 wavelength-dependent transmission／angular distribution，並獨立記錄 sample stretch。
- 若樣本為 covered yarn，covering level 必須作為獨立 metadata／experimental factor。Pantyhose-specific peer-reviewed research 顯示 covering level 會改變 sheerness；這證明總 denier 不足以唯一決定 visual result，但不提供本專案材質常數。

**Renderer integration gate**
- solid.hlsl 僅保留給未分配專用材質的 diagnostic geometry；目前 yoke／abdomen／pelvic saddle 由 §7.10.8 torso skin passes 消費，briefs 由 §7.10.7 消費，skirt 由 §7.10.6 消費；skin shader、獨立 WIC skin maps、每腿 1024² intact-yarn caster／depth＋coverage targets、weighted 3×3 PCF receiver，以及 HOSIERY transparent pass 均已完成 source integration（§7.9、§7.10.5、§§7.9–7.10）。120D base=0.966 仍只是 HTML legacy empirical term；實物材料量測／校準、skirt wool/pile pipeline 已於 §7.10.6 source-integrated；目標平台 acceptance 尚未完成。反射、吸收、transmission、pore coverage 與 shadow contribution 必須使用不同語意欄位。
- 原始 `base=0.246+0.0060×120=0.966` 只標示 legacy empirical visual term。不可將其改稱物理 coverage／opacity；也不可把 CIE L* ratio 或 covering-level trend 直接塞入 alpha。任何 calibration 需記錄來源樣本、量測幾何、stretch、illumination、background、reference image、parameter fit 及 uncertainty。
- `docs/HOSIERY_DENIER_AND_RENDERING.md` §§2、6.10–6.13、7 與 References [18]–[27] 是 research/data provenance；缺少實物 COA／樣本和測量時，本節的參數只可標為 unknown／uncalibrated。



### 7.10.5 Native HOSIERY shader／alpha renderer：dev branch source integration

本節記錄實際加入的 source，不宣稱通過編譯或 runtime acceptance。

**HLSL／material path**

- Makefile 現已加入 hosiery_vs_main／hosiery_ps_main 的 shader_checker build rules，目標 profiles 為 vs_5_0／ps_5_0；本輪沒有執行 checker。D3DCompiler 仍只供 build-time checker 使用，不加入應用程式 link。
- VS／PS ABI 分成兩個 vertex slots：slot 0 是既有 position／normal（24 bytes）；slot 1 是新增 UV／restWale／restPosition／stretch（36 bytes）。C 以 sizeof／offsetof static assertions 固定欄位 offsets；每次 stocking upload 同步兩個 dynamic VBs。
- 固定 path 為 black dye RGB=(0.092,0.091,0.098)、denier=120、legacy base=0.246+0.0060×120=0.966、patterned=0、ivory=0、intact=1。保留 view-angle coverage、rise chart、rest-wale tangent frame、anisotropic GGX、hemLight 與 seatContact；solver stretch 不進 alpha，也不恢復 HTML fiber-retention／stretch-to-alpha。現行 `silkKnitMicrostructure` 回傳兩個相干 knit／loop harmonics 與 filament：`silkBand` 分別依各 phase 的 `fwidth` 過濾 knit harmonics；雙軸 `filament_resolved` 僅套用 filament lane；固定 filament profile width=0.090 UV units。獨立 U×157 wale harmonic、slub noise、rib 與 damage／pattern-only branches 不移植。5.5%／3.5% provisional modulation 只乘 black dye diffuse，不影響 GGX、grazing／edge light 或 alpha。UV 242×660 是 visual frequency，不是實測 course／wale count。0.966 是 legacy visual heuristic，並非 physical opacity／porosity。
- HLSL 使用 fwidth／ddx／ddy 的衍生量只在 PS 執行；VS 僅傳遞 attributes 並產生 rise chart。Shader model 固定 SM5.0。
- HOSIERY `phase[0]` 已接上 display clock：native 以獨立累積、未受 physics 55 ms clamp 影響的 display clock，按 `0.68 rad/s` 換算 HTML 的 `(ms * 0.00068) % TAU`，驅動 HLSL softbox 方向；此路徑已納入目前 Debug／Release build 與 Debug runtime material-pipeline smoke。HTML 的 `reduced` 分支會停用 phase；native 尚未接入等價的 reduced-motion preference，因此目前在 app 前景執行時持續動畫。

**D3D11 pass／resource ownership**

- HOSIERY 使用獨立 VS／PS、input layout、128-byte constant buffer、alpha blend state（SRC_ALPHA／INV_SRC_ALPHA）、LESS_EQUAL depth test、depth-write disabled。每腿先 Cull Front 再 Cull Back，兩腿先後依 HTML predicate 0.78*sin(yaw)+0.10*cos(yaw)>0 排 far／near；沒有使用 OIT 或 per-triangle sorting。
- 192×1 edge map 從當前 skirt render mesh hem boundary（576 segments）CPU 產生，RGBA8 texture、SRV 與 wrap-U linear sampler 在 renderer initialize 建立；silk_renderer_update_skirt_meshes 完成 dirty mesh upload 後更新 texture；draw 後 unbind SRV，避免後續 UpdateSubresource 的 resource hazard。
- Renderer cleanup 釋放 hosiery second VB、VS／PS、input layout、constant buffer、rasterizer／blend／depth states、edge texture／SRV／sampler；partial initialization 仍走既有 renderer destroy path。

**Assets**

- textures/skin_photo.png（256×512）、skin_grain.png（192×192）、skin_dermis.jpg（768×768）保持三個獨立檔案；Makefile stage 至 executable-adjacent build tree 與 dist package。src/resources.c 以 WIC 分別載入，shaders/skin.hlsl 消費三張 map；它們仍是 skin maps，不是 yarn pattern tile。Fixed black hosiery 的 patterned=0，不建立 pattern-only yarnTile；brushedWool 仍是 skirt 的 CPU procedural tile。

**仍未完成的 hosiery appearance acceptance**

- 最新 `tests/compile.log` 已記錄 Debug／Release build、19 個 SM5.0 runtime entries、Debug regression 與 package／PE import audit；`tests/debug.log` 已記錄 FL 11_1、skin／hosiery/yarn-shadow pipeline creation 及正常 shutdown。Skin-map top-down orientation、UV、packed-channel semantics 與 minification sampling 的 pixel/reference acceptance 仍未完成。
- Skin map 的 top-down orientation、UV、packed-channel 語意與 minification sampling 尚未用目標畫面／測試圖核實；不可只憑 source 推論視覺相等。
- sRGB backbuffer 已在 source 使用 UNORM swap-chain + UNORM_SRGB RTV，並檢查 render-target／blend support；實際 RTV 建立、sRGB output 與透明混合結果仍待 D3D11.1 runtime acceptance。
- 120D empirical shader constants 尚未以實物樣本校準；不得推定物理 opacity、孔隙率或纖維尺寸。default skirt wool source 已於 §7.10.6 integrated；目標平台 acceptance pending。
- Body quaternion／world transform 對 yarn-shadow light direction 的更新與 dirty key 擴充仍待 body transform integration；Stage 3A 不得標為 complete。



#### 7.10.6 Native default skirt wool／flannel／pile pipeline：source integration（2026-12-20）

本節記錄 dev branch 新增的來源程式，不代表 target compiler、D3D11.1 runtime 或畫面驗收已通過。原始數學與視覺契約仍以本章 §7.10.2 及 silk.html 的 createTextiles.brushedWool() 為準。

**CPU wool tile**

- 新增 src/wool.h／src/wool.c。產物為 512×512 RGBA8；LCG seed=13259；17,500 fibre strokes，其中最後 1,250 條採 raised-fibre 參數。Ground／stroke channel roles 與 shader 的 R/G/B 消費一致；alpha 固定為 255。
- 保留 periodic edge copy、stroke coverage compositing 及來源 RNG 呼叫順序。Quadratic Bézier 由 16 個 line segments 近似，再以 segment-distance coverage rasterize；這不是 Canvas renderer 的逐像素相同實作，必須保留 target screenshot 比對這項驗收。
- 新增 `tests/wool_test.c`，檢查兩次生成逐 byte deterministic、alpha 全為 255、raised-fibre B channel 非空、ground channels 非空與 G-channel range。Makefile 的 `wool_test` 已加入 `make test`，並已由最新 Debug compile log 執行通過；輸出摘要見 `WORK_STATUS.md`。

**HLSL／C ABI**

- 新增 shaders/skirt.hlsl，entrypoints 為 skirt_vs_main、skirt_pile_vs_main、skirt_ps_main、skirt_hem_ps_main、skirt_waistband_ps_main、skirt_pile_ps_main；Makefile 以既有 D3DCompile checker 編譯六個 SM5.0 CSO。Runtime 只載入 executable-adjacent shader/ CSO，不讀 HLSL，也不增加 D3DCompiler runtime dependency。
- SilkRendererSkirtConstants 由 mvp、view、key、fill 組成 112-byte／7-register b0；src/renderer.c 以 offsetof／sizeof assertions 固定 view/key/fill offsets 及總大小。Input layout 的 POSITION／NORMAL 在 slot 0，TEXCOORD0 在 slot 1；slot 1 stride 為兩個 float。
- UV immutable vertex buffers 由 CPU current skirt outer render mesh、hem-facing mesh，以及 rest waistband mesh 分別建立。Skirt position／normal buffers 保留既有 dynamic outer／hem、immutable waistband ownership；不改 simulation-to-render flush 或 index ownership。

**Pipeline／resource lifecycle**

- src/renderer.c 初始化時呼叫 silk_wool_generate_rgba8，檢查 RGBA8 texture／shader-sample support，建立 512×512 SRV texture；硬體支援 MIP_AUTOGEN 與 RENDER_TARGET 時建立自動 mip chain，否則使用一層。Sampler 使用 WRAP 與 8× anisotropic filtering。
- Outer skirt、hem-facing、waistband 各使用專用 pixel shader，作 opaque／depth-writing draws；outer skirt pile 再以 pile VS 沿 normal offset 0.0048 model units，pile PS 按 fibre B、grazing angle 與 screen footprint 輸出 alpha。Overlay 使用 SRC_ALPHA／INV_SRC_ALPHA、LESS_EQUAL 與 depth-write disabled。
- 新增 COM resources 均由 SilkRenderer 擁有；partial initialization failure 交由既有 destroy path 回收。Renderer destroy 先 ClearState，再釋放 pile depth/blend states、sampler、SRV／texture、CB、input layout 與各 shader。Draw 完成後解除 t0 SRV binding，避免後續 resource hazard。Immediate context 仍只由 renderer owner thread 操作。
- 本節當時的 renderer snapshot：skirt slots 8／9／10 已從 solid diagnostic loop 排除；briefs slot 5 由 §7.10.7 專用 knitted pass 繪製；在本節 commit 當時，yoke／abdomen／pelvic saddle 仍為 solid diagnostic。後續 §7.10.8 已將 slots 0／1／4 改由 torso skin passes 消費；現況以 §7.10.8 為準。Skirt 仍沿 body-local normal／view／lighting contract，MVP 使用既有 body-composed matrix；沒有改動 camera、fixed-step、CPU solver、picker 或 worker pool。
- Backbuffer clear 仍為白色 diagnostic background。No-tear HOSIERY contract、fixed black 120D／elastic 65、skin maps／shadow PCF、GPU profiler schedule 與原始 silk.html 均未在此切片修改。

**尚待驗收**

- 本節當時尚未執行目標 build／shader／package／runtime；該 historical source-only snapshot 已完整歸檔於 `WORK_LOG.md`。目前 19-entry Debug／Release compilation、package／PE audit 與 Debug D3D11.1 pipeline smoke 見 `WORK_STATUS.md`；skirt wool／pile pixel acceptance 仍未完成。
- 本節當時的 GPU timing／visual baseline 已完整歸檔於 `WORK_LOG.md`；目前 Debug runtime scope 及使用者視覺 smoke report 見 `WORK_STATUS.md`。新 skirt material 的逐 pixel reference comparison 仍未完成。
- 需在目標機核對 wool tile UV／orientation／mip、flannel appearance、raised fibre silhouette、pile z-fighting／depth gap、hem／waistband continuity、camera angle 與 body pose 下 lighting，以及 hosiery／skin／shadow non-regression。通過前不得標示 Stage 3A complete，亦不宣稱與 Canvas／WebGL output 逐像素等價。

#### 7.10.7 Native modalBriefs knitted material：source integration（2026-12-20）

本節依本 branch `silk.html` 的 `modalBriefs` vertex／fragment shader 實作；原始位置／UV／材質公式以 [silk.html modalBriefs](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40315-L40387) 為準。這是 source integration，不代表新 CSO 已由目標 D3DCompile 產生或已在 GPU 顯示正確。

**Shader 與數學**

- 新增 `shaders/briefs.hlsl`：`briefs_vs_main`（`vs_5_0`）及 `briefs_ps_main`（`ps_5_0`）。PS 對照 HTML 的 `band`／`hash`／`noise`／`bell`、azimuth yarn chart、wale/course frequencies、marl、tangent／bitangent normal perturbation、binding、stitch、lilac dye、key／fill／silk reflection、enclosure、seat cavity 與 `hemLight`。Pixel-footprint `fwidth` 只在 PS 執行，符合本文件 §7.10.2 與 D3D_11_1_OPT_GUIDE 的 shader-stage 限制。
- HTML vertex shader 以 `vLocal = position`、`vUv = uv`，並令 `vNormal = mat3(modelMatrix) * normal`；因此 fragment normal 是 world-space，而 local position 仍用於周向 yarn／hem function。Native VS 使用 body rotation 將輸入 local normal 轉至 world-space，將 local position 與 UV 分別傳給 PS。這使 tangent frame 的建立也發生在 world-space，避免只轉換 dot-product vectors 卻留下 body Z rotation 下的 tangent mismatch。
- Source 的 `sightLine()` 是 camera view +Z 轉到 world-space；native 以 `-camera.forward` 提供相同方向。Key／fill vectors 保留 HTML 的 world-space 常數 `(-.81,.70,.65)` 與 `(.67,.58,-.84)`，不再套用 body inverse。Local position 的 `hemLight` 仍採樣 native 既有 192×1 edge-shadow SRV，wrap／linear sampler 亦沿用 hosiery／skirt edge map owner。

**C／HLSL ABI 與資源生命週期**

- 新增獨立 `SilkRendererBriefsConstants`：`mvp[16]`、`body_rotation[16]`、`view_direction[4]`、`key_light_direction[4]`、`fill_light_direction[4]`，總計 176 bytes／11 個 16-byte registers；C 以 `offsetof`／`sizeof` assertions 對齊 HLSL `row_major` cbuffer。它使用專屬 dynamic constant buffer，不更動 skirt 的 112-byte `SilkRendererSkirtConstants`。
- Input layout 的 POSITION／NORMAL 為 slot 0 的既有 24-byte vertex，TEXCOORD0 為 slot 1 的 immutable UV stream。Mesh 是 renderer debug-mesh array slot 5（`scene->briefs`）；不重新產生 geometry，也不改 CPU scene ownership。
- Opaque／double-sided HTML material 對應 no-cull rasterizer、opaque blend、depth-write enabled。於本節 commit 當時，draw 位於 pelvic saddle diagnostic 後、skirt material 前；slot 5 自 solid diagnostic loop 排除，slot 0／1／4 當時仍為 diagnostic。後續 §7.10.8 已將 slots 0／1／4 改由 torso skin passes 消費，現行整體排序以 §7.10.8 為準。
- Renderer 建立／持有 briefs VS／PS／input layout／constant buffer；draw 使用既有 edge-shadow SRV／sampler，完成後解除 t0 binding。初始化失敗和正常 shutdown 均由既有 destroy path 釋放新增 COM owners。Makefile 新增 `briefs_vs.cso`／`briefs_ps.cso`，由既有 `tests/shader_checker.c` 在 build-time 產生，package 依 `SHADER_OUTPUTS` staging。

**遞迴影響與驗收界線**

- 本節當時的 briefs slice 沒有修改 geometry／UV generator、picker／drag、camera、body-transform owner、skirt／stocking solver、skin／hosiery shader、yarn-shadow caster／receiver、CPU jobs 或 GPU query schedule。後續 §7.10.8 新增 torso entrypoints，但不更動腿部 skin ABI。白色 diagnostic clear 未改；也沒有將 foundation branch renderer 整段複製進本 branch。
- 已完成 source-level checks：shader entrypoint／semantics、176-byte C/HLSL packing、world normal／view／light coordinate mapping、CB create／map／bind／release、input stream、slot exclusion、draw order、SRV unbind、Makefile CSO output／package path。這些不是 target compiler 或 D3D11 runtime PASS。
- 本節當時 briefs source-only snapshot 已完整歸檔於 `WORK_LOG.md`。最新 Debug／Release builds、briefs shader entrypoints、package／PE audit 與 runtime pipeline smoke 見 `WORK_STATUS.md`；knit／stitch／seat-cavity／hem-light 的 pixel/reference comparison 仍待完成，截圖規則見 §10.1。

#### 7.10.8 Native torso yoke／abdomen／pelvic saddle skin：source integration（2026-12-20）

本節依本 branch `silk.html` 的 torso material／geometry contracts；原始位置以 [yoke](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39893-L39920)、[pelvic saddle](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39922-L40030)、[abdomen／heightAboveBand](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40845-L40920) 為準。此節原先記錄 source integration；後續目標 Debug／Release build、19 個 SM5.0 outputs 與 D3D11.1 runtime smoke 的更新狀態見 `WORK_STATUS.md`。

**Mesh／vertex input contract**

- Renderer debug-mesh slots 0／1／4 分別是 `scene->torso.yoke`、`scene->torso.abdomen`、`scene->pelvic_saddle`。三者保留獨立 mesh／index owners；HTML 的 pelvic saddle 明確重用 yoke material，不代表兩張 mesh 可以合併。
- 原有 slot 0 POSITION／NORMAL stream（`SilkRendererDebugVertex`，24 bytes）及 immutable 32-bit index buffers 不變。新增 `SilkRendererTorsoVertex`：UV float2 + height_above_band float，12 bytes；TEXCOORD0 位於 slot 1 offset 0，TEXCOORD1 位於 slot 1 offset 8，stride 12。C 以 `offsetof`／`sizeof` static assertions 固定 layout；renderer upload 邊界另要求 `height_above_band` 非 null 且 count 必須等於 abdomen vertex_count，不接受 null／zero-count 作為 optional stream。
- Yoke／pelvic saddle 只需要 UV，height input 設 0；abdomen 的 height stream 逐 vertex 讀取 `scene->torso.height_above_band`，並要求其 count 等於 abdomen vertex_count。CPU scene validator 已檢查 torso owner、array count 與 finite values；renderer upload 另檢查 UV／height finite，且在建立 stream 前獨立要求 abdomen height pointer 非 null、count exact-match。geometry builder、UV chart、picker 與 scene ownership 不在本節重建。

**Source-derived shader behaviour**

- `shaders/skin.hlsl` 新增 `torso_skin_vs_main`（`vs_5_0`）、`pelvic_skin_ps_main` 與 `abdomen_skin_ps_main`（`ps_5_0`）。VS 傳遞 body-local position、UV、height，並以 `body_rotation` 將 normal 轉到 world space；因此 PS 的 skin tangent／bitangent frame、view／key／fill、`lightTorso` 均在 world space，與 HTML `vNormal = mat3(modelMatrix) * normal` 相符。
- 共用 `silk_skin_sample_surface` 依 HTML `skinAtUV` 取得 dermis fine／broad coordinates、blood、pigment、follicle、albedo、grain、ridge slope、TBN 與 roughness；ridge 使用 HLSL `Sample(sampler, uv, int2(1,0／0,1))` integer texel-offset overload，對應 GLSL `textureOffset` 的 selected-mip texel offset，而非以 base-level texture 尺寸近似 UV delta。仍使用既有 dermis／grain／edge-shadow textures 與 sampling／lighting functions；不把 hosiery per-leg yarn-shadow t4／t5 綁入 torso pass。
- Yoke／pelvic saddle 用 `u = 0.5 + atan2(local.x, local.z + 0.05) / tau`、5 tiles、offset (0.51, 0.31)、warmth 0.04、golden 0.22；在 local y>3.93 時按 HTML 的 smoothstep 以 mesh UV.x 混入 waist sample。最後套用 `hemLight`。
- Abdomen 使用 `navelY=4.187`，`deltaX = local.x - 0.085 * deltaY`，按 HTML bell fields 建立 navel hollow／inner fold、warmth／golden，呼叫 `sampleSkin(UV.x, dryness=-0.016)`，並以 `height_above_band` 及 smoothstep(-0.072,-0.008,·) 控制 waistband concealment。最後套用 `lightTorso` 與 `hemLight` 的 under-cloth mix；不套用 leg-only yarn shadow 或 seat-contact term。

**Renderer resources／draw order／cleanup**

- `SilkRenderer` 新增 torso VS、pelvic／abdomen PS、torso input layout owners；每個 `SilkRendererDebugMesh` 新增 optional torso vertex buffer owner。三個 stream 為 immutable D3D11 vertex buffers。Torso pipeline reuse existing `SilkRendererSkinConstants` 224-byte b0（MVP、yarn matrix、body rotation、view、skin parameters）；沒有新增或改動 leg skin cbuffer ABI。
- Makefile 新增三個 CSO targets：`torso_skin_vs.cso`、`pelvic_skin_ps.cso`、`abdomen_skin_ps.cso`；沿用 `tests/shader_checker.c` build-time D3DCompile 與既有 package shader staging，不增加正式 app 的 D3DCompiler dependency。
- Draw order：leg skin → yoke slot 0 → pelvic saddle slot 4 → briefs → skirt outer／hem-facing／waistband／outer pile → abdomen slot 1 → HOSIERY。Slots 0／1／4 自 solid diagnostic loop 排除。Torso pass 綁定並於 draw 後解除 PS t0–t3；不觸碰 hosiery shadow t4／t5 owners。Renderer destroy 釋放新 PS／VS／input layout 與 mesh torso stream；partial initialization failure 沿用同一 cleanup path。

**Recursive impact and verification boundary**

- Source review 覆核 HTML UV／height／navel constants、world/local coordinate split、input semantics／stream stride、224-byte CB reuse、SRV binding／unbind、slot exclusion、draw order、resource lifetime 及 Makefile output list。Leg skin shader、hosiery shadow、briefs／skirt cbuffer、CPU geometry／picker／camera／solver、workers、GPU profiler schedule 與白色 diagnostic clear 未改。
- 本節當時 torso source-only snapshot 已完整歸檔於 `WORK_LOG.md`。最新 19-entry Debug／Release compile、package／PE audit 與 torso pipeline runtime smoke 見 `WORK_STATUS.md`；yoke／saddle seam、abdomen navel detail、waistband concealment 及 body-rotation lighting 的逐材質 pixel/reference acceptance 仍待完成。
- 目前目標 build／shader／package／PE audit 與 D3D11.1 pipeline creation／正常 shutdown 均見 `WORK_STATUS.md`。仍需檢查 yoke／saddle seam、abdomen navel detail、waistband concealment、body Z rotation 下 world-space tangent／lighting、briefs／skirt／hosiery 與 camera／picker／drag 的逐項 pixel/reference acceptance。最新 logs 沒有 D3D11 debug-layer hazard audit、pixel diff 或材料校準，因此不據此宣稱 visual equivalence 或 Stage 3A complete。

### 7.11 Compute solver

### 7.11 Compute solver：候選 GPU 資料流、碰撞與 Dispatch 規格

本節是 native GPU solver 候選設計，不是目前 dev branch 功能。silk.html 原始 stocking physics、collision、rise stitch、dressHull.deposit、skirt PBD 及 render-geometry update 都在 CPU 執行；原 GPU 工作主要是 VS／PS、texture sampling 與 shadow rasterization。foundation branch 的 cloth_cs.hlsl、stocking.hlsl 與 renderer dispatch 可提供具體 D3D11 參考，但其演算法差異仍須逐 fixed-step 對照 §4、§5 CPU reference；能 compile 或 FPS 上升都不足以證明等價。

#### 7.11.1 Candidate resource ABI 與 buffer 用途

| Resource | 元素與用途 | CPU／GPU owner |
|---|---|---|
| particle_buffer[2] | ping-pong；每筆 SilkParticle 含 float4 position、float4 velocity、float4 rest，foundation stride 48 bytes | GPU authoritative state；CPU 初始化／測試 snapshot |
| stitch_node_buffer | representative、adjacency offset/count、face offset/count、copy count、weight、load_weight；foundation stride 32 bytes | CPU 建 topology，GPU read-only |
| stitch_particle_node_buffer | 每 chart particle 對應 canonical stitch node ID；0xFFFFFFFF 表示無 shared node | CPU 建立，GPU read-only |
| stitch_adjacency_buffer | stitch graph adjacency flat uint list | CPU 建立，GPU read-only |
| stitch_face_buffer | incident triangles 的 uint a,b,c index list；foundation stride 12 bytes | CPU 建立，GPU read-only |
| leg_collider_buffer | 每腿 257 rows；每 row 有 center float4 與 129 radial floats；foundation stride 532 bytes | CPU 由 profile 建表，GPU read-only |
| stock_attribute_buffer | 每 particle 的 rest wale 與 rise chart attributes；欄位 layout 必須明確 | CPU 建立，GPU read-only |
| face_correction_state_buffer | 至少兩個 uint flags：本輪是否需 node projection、三輪內是否曾觸碰而需 final velocity clamp | CPU 初始化，GPU 寫入 |
| SilkClothCB | dt/time/wind/drag、grid、anchor、stiffness、patch bounds、pass flags；foundation C/HLSL layout 128 bytes | CPU 每 substep／pass 更新 |

Structured buffer 使用 D3D11_RESOURCE_MISC_BUFFER_STRUCTURED 與明確 StructureByteStride；SRV/UAV view 使用相應 element count。Particle ping-pong resource 需同時建立 SRV 與 UAV；static node／face／adjacency／collider／attribute resources 只需要 SRV。上表 stride 是 foundation branch layout reference，不是本 branch 已驗證 ABI；最終仍須以 C sizeof／offsetof／_Static_assert 與 shader reflection 驗證。

SilkClothCB 使用 b0；render camera CB 在不同 shader stage 可使用相同 register index，卻不代表同一 bound resource。每個 Dispatch 前明確綁定當次 SRV／UAV；Dispatch 後解除下一 pass 會改變角色的 binding，避免同一 resource 同時以 SRV 與 UAV 使用。D3D11.1 單次 Dispatch 沒有跨 group rendezvous；跨 group phase 必須拆成不同 Dispatch。

#### 7.11.2 Thread ID、group size 與 Dispatch mapping

Hosiery grid 數值為 U=128、V=140、columns=U+1=129、grid_stride=129×141=18,189、particle_count=2×18,189=36,378。對每個 global particle ID id：

- leg=floor(id/grid_stride)
- local=id-leg·grid_stride
- row=floor(local/columns)
- column=local-row·columns

若採 foundation 的 [numthreads(64,1,1)]，main cloth kernel 使用 Dispatch(ceil(36,378/64),1,1)=Dispatch(569,1,1)。每個 thread 以 SV_DispatchThreadID.x 取得 id；id>=particle_count 的 38 個尾端 thread 直接 return。64 threads 是 reference setting，不是理論最佳；benchmark 至少比較 64／128／256，記錄 registers、groupshared bytes、dispatch cost 與 GPU timestamp。

Patch projection 使用 SV_DispatchThreadID.xy 對應 row-local rectangle：columnOffset=dispatch.x、rowOffset=dispatch.y；每 row 處理 patch_column_count+1 個欄位，最後一欄保留 duplicate seam column=grid_u。64-thread X group 的 dispatch 為 Dispatch(ceil((patch_column_count+1)/64),patch_row_count,1)。HLSL 必須驗證 row、columnOffset 與 wrapped signed column，並在 columnOffset>patch_column_count 或 row 超界時 return。

Face correction 若採 vertex-disjoint wavefront，reference 用一個 64-thread group：Dispatch(1,1,1)。定義 face key wave=2·row+rawColumn，同一 wave 的 faces 不共享 vertices；共享 vertex 的 faces 依 HTML row-major face order 進入不同 wave。每 lane 處理當前 wave 的 face；wave 完成後所有 lanes 一致執行 DeviceMemoryBarrierWithGroupSync()，再進下一 wave。這個單-group 設計使 barrier 覆蓋整個依賴序列；不能把 faces 任意分到多個 groups 後仍假設 group barrier 可同步它們。若 patch 大到單 group loop 不可接受，必須改為一個 wave 一次 Dispatch 或另一個已證明的依賴分解，不能直接增加 group 數。

#### 7.11.3 Compute physics、radial collision 與 face correction

**Ordinary leg patch force**

令 particle i 位移 d_i=p_i-p_i_rest，patch target 為 T，patch weight 為 w_i，四鄰接集合為 N(i)。來源 force 為：

$$F_i=k(w_iT-d_i)+c\sum_{j\in N(i)}(d_j-d_i)$$

held 時 k=760、c=70、damping=34；release 時 elastic=0.65，k=180+100·0.65=245、c=110、damping=11.5+3(1-0.65)=12.55。每個 fixed step 依來源次序先讀取鄰居舊 displacement，再計算：

$$v_i^+=(v_i+F_i\Delta t)\exp(-\gamma\Delta t),\quad p_i^+=p_i^{rest}+d_i+v_i^+\Delta t$$

GPU 必須 source SRV／destination UAV ping-pong；同一 Dispatch 不能在寫 p_i^+ 後讓相鄰 thread 讀到它，否則從舊狀態 gather 變成非確定的部分 in-place update。

Patch weight 來自 legPatch 橢圓度量：reach=min(0.68,2.6·radius)、dx=wrappedDeltaU·2π·radius、dy=(row/V-dragV)·3.92、d=√((dx/reach)²+(dy/0.73)²)。Node 不在 anchor leg、位於上下邊界或 d≥1 時權重為零；否則 w=(1-d)^2.35、loadWeight=(1-d)^1.35。U seam duplicate column 映射 canonical column 0 計算權重，mesh 仍保留 duplicate seam vertex。

**Rise shared stitch graph**

Rise patch 以 canonical stitch ID 做 BFS，不是單腿 UV rectangle。以 anchor 的 dominant barycentric vertex 對應 stitch ID 作 queue 起點；每個 node 記 representative particle、所有 chart copies、adjacency、incident faces、weight/loadWeight。令 anchor center 為 C、node representative rest point 為 R，distance 使用 body-local 3D ellipsoid：

$$d=\sqrt{((R_x-C_x)/0.68)^2+((R_y-C_y)/0.73)^2+((R_z-C_z)/0.68)^2}$$

當 d≥1、node 高度低於 tightsTop−0.012、或有效 neighbor rest-edge 長度不大於 0.002 時不納入連通 patch；否則 weight=(1-d)^2.35、loadWeight=(1-d)^1.35，並將符合距離的相鄰 canonical nodes 加入 BFS。Rest normal 由 incident rest faces 的 cross-product sum 正規化；沒有 faces 或 cross-product sum 近零時回退 rest-grid normal。令 normal n、target T、loadNormal=T·n、lift=max(0,loadNormal)、slide=0.08+0.60·smoothstep(0.09,0.44,lift)、shear=|T-loadNormal·n|、outward=(1-slide)·lift+0.25·shear；修正 target 為 slide·T+outward·n。每個 canonical node 只算一次新狀態，再把 position／velocity 複製至所有 copies，不能讓左右腿各自更新同一 stitch ID。

**Radial collider projection**

每條腿 collider table 有 257 height rows，每 row 有 center 及 129 angle samples。令 shift=stanceHeight(y,leg)，h=min(255.99999,max(0,(y-shift)/3.92·256))、row=floor(h)、t=h-row。Center 由 row 與 row+1 線性插值。令 dx=x-centerX、dz=z-centerZ、r=√(dx²+dz²)：

$$a=\min(128,\max(0,(atan2(dx,dz)/(2\pi)+0.5)\cdot128)),\quad i=\min(127,\lfloor a\rfloor),\quad q=a-i$$

各 height row 先對 radial[i] 與 radial[i+1] 依 q 插值，再按 t 混合。Surface radius 加 own padding 0.005 或 peer padding 0.010。若 r 小於 surface radius，沿 radial 方向將 x/z 推回 surface radius。r 近零時不得除零；用碰撞前 previous_xz 建立 fallback radial direction。Peer collision 若 previous direction 與目前 delta 指向反側，也採 previous direction，避免節點穿過對側表面。Collider row bound 先作 broad-phase；超出 bound 時不做 radial lookup。

**Face-interior collision**

每個 quad corners 為 a,b,c,d，sample 順序固定為 (a+b)/2、(a+c)/2、(a+d)/2、(a+b+d)/3、(a+c+d)/3。四角都屬 patch、cell 高度不超過 3.23，且 peer broad-phase 通過才執行 sample projection。若 sample 穿入 peer radial surface，計算 projectedSample.xz-sample.xz，並把相同 x/z correction 分配至該 sample 的所有 participants。單一 face 的五個 sample 必須保留原順序與前一 sample 更新後的頂點狀態；每輪結束再對 patch nodes 作 own projection，y<3.23 時再作 peer projection。最多三輪；整輪沒有 sample 被修正時 early exit。這不是 continuous collision detection，也不保證任意大 dt 下零穿透。

Wavefront key 2·row+rawColumn 必須使用 unwrapped signed column；C 端先計算 patch bounds 並驗證 span 小於 U，才能 wrap 到實際 mesh column。若 patch 跨越整個 circumference，兩個 raw columns 可能 alias 同一 vertex，vertex-disjoint proof 失效。Barrier 必須位於所有 lanes 一致執行的位置；不能讓 lane-level if、return 或不同 loop bounds 跳過 barrier。

#### 7.11.4 Contact field、skirt PBD 與不可拆分的 GPU migration

原始 dressHull.deposit 對目前 stocking patch nodes（高度超過 2.54）投影到 torso contact grid，更新當格及周圍 5×5 stencil 的 max contact；同一 fixed substep 的 skirt step 緊接著讀取該 contact field。若 stocking solver 搬到 GPU，不能每 substep 把全部 particles 或 contact grid 同步 readback 後再由 CPU skirt 消耗；這會引入每步 GPU→CPU stall，亦違反不做 per-particle readback 的專案限制。

可行路徑有二：

1. **保留整段耦合 solver 在 CPU。** CPU stocking、collision、contact deposit、skirt PBD 依 §8.1 有序執行；GPU 只接收 dirty render vertices，執行 VS／PS／shadow。這是移植初期 baseline，最容易維持 HTML sequential semantics。
2. **整段耦合 solver 同步搬至 GPU。** GPU stockings dispatch 完成 collision／face correction 後，在 GPU contact buffer 做 max reduction；GPU skirt kernel 在同一 command stream 的後續 Dispatch 讀取 contact，再執行 skirt constraints，最後由 GPU 產生 render vertices。此路徑必須同時遷移 contact field、skirt PBD、collision、normals 與 render mapping；只搬 stocking 而保留 CPU skirt 會造成同步邊界。

Contact max reduction 可先用每 group partial maxima 再做第二階段 reduction，再評估 atomic max。若將非負 finite float 轉 uint bits 後用 InterlockedMax，必須限制負數／NaN／infinity，並證明該值域內編碼保持排序；不能只憑 IEEE float bits 可比較而忽略 NaN 與 sign bit。CPU reference 可用 per-worker local max field，再逐格 max 合併，作 GPU reduction 基準。

Skirt PBD 的三輪 in-place constraints 及 odd round reverse edge order 是來源可觀察行為；不能把所有 links 任意分派給 threads。候選 GPU parallelization 需先把 constraint graph 轉成互不共享 nodes 的 edge colors/waves，證明 wave order 與每輪來源順序的關係。若 graph coloring 改變共享 node 更新次序，必須標成 solver approximation，通過固定測試集的每步誤差與視覺驗收；未證明前維持 CPU serial PBD。

#### 7.11.5 Normal、strain 與 render attributes 的並行化

- 每個 render vertex 可由獨立 thread gather left/right/up/down particle positions，計算 across、vertical、area ratio、axial ratio 與 normal，寫入唯一 output vertex slot。這種 gather→unique output 不需 vertex scatter；boundary rows、U seam、degenerate cross product 必須採相同 CPU reference fallback。
- Rise stitch normals 以 canonical node ID 為工作單位：單一 thread 對 node incident faces gather cross products，輸出 node normal buffer；下一 Dispatch 把 canonical normal 寫至所有 chart-copy indices。不可讓每個 UV copy 各自 scatter 到共同 normal memory。
- Stretch／elongation 可每 vertex 或每 canonical stitch node 計算，再由 VS 讀 StructuredBuffer<float>／vertex attribute。若在 VS 動態計算，重複 load、adjacency loops、face-normal loops 可能因同一 particle 對應多個 draw invocation 而重複；比較 prepass 的額外 Dispatch／buffer traffic 與 VS 重算成本後再選。
- Mesh bounds 若只供 GPU rendering culling，可用 group partial min/max + 第二階段 reduction。若 CPU ray-picking／camera framing 需要 bounds，須以低頻 readback 或 CPU proxy 明確維護，不能假設 GPU bounds 自動在 CPU 可見。

#### 7.11.6 CPU／GPU ownership、picking 與驗收界線

CPU 無論採何方案都保留：Win32 input／pointer capture、camera 與 ray-plane drag target、fixed-step clock、scene／profile／mesh topology 初始化、stitch graph 與 collider table 產生、texture decode／procedural wool、GPU resource lifetime、reference solver、test data 及 renderer submission policy。GPU 可擁有：current particle ping-pong、collision projection、normal/stretch prepass、contact reduction、（若完整遷移）skirt state、render VS／PS、shadow raster 與 render-only derived buffers。每份 state 只能有一個 authoritative owner；CPU reference snapshot 僅供測試／批次診斷，不可 production 每粒子同步讀回。

D3D11 thread rule：ID3D11Device 與 device-child resource interfaces 可由多個 threads 同時呼叫；每個 ID3D11DeviceContext 同一時間只能由一個 thread 呼叫。Immediate context 與 Present 維持 renderer thread owner；CPU workers 可計算 buffer data，不能同時對同一 immediate context 呼叫 Map／Unmap／Dispatch／Draw。Deferred context 可由 worker thread 各自錄製 command list，但同一 context 同時仍只能由一個 thread 使用；是否採用需量測 recording、ExecuteCommandList、resource ownership 及 driver cost。除非明確採用 D3D11_CREATE_DEVICE_SINGLETHREADED，不可把 device object free-threaded 與 context free-threaded 混為一談。

GPU-only deformed geometry 也會改變 picking：HTML raycaster 對實際 deformed meshes 作 nearest-hit 與 triangle barycentric query。若 GPU 成為 authoritative particle owner，CPU 不能用舊 rest vertices 假裝 hit 相同位置。候選方案為 GPU ID/depth/barycentric picking pass，對 cursor pixel 做非阻塞 staging/readback 並在後續 frame 消費；或保留可驗證的 CPU picking proxy 並量測誤差。兩者尚未決定，不得寫成已完成方案。拖曳 anchor、UV、triangle、barycentric 與 world hit 取得後，仍由 CPU 建立 drag plane、target，更新 CB 並提交下一 fixed-step input。

GPU solver 驗收須以相同 initial state、input event、fixed dt 與 substep 次數比較 CPU/GPU：逐 step 比較每 particle position／velocity、patch weight、collision touched flags、own／peer clearance、face sample corrections、stitch copies、contact grid、skirt nodes、render normals／vertices。報告 max／RMS error、最大碰撞穿透、anchor drift、no-tear invariants、視覺 pixel difference；另記 CPU simulation time、CPU submission time、GPU timestamp、readback latency、present interval 與 GPU memory footprint。只有 correctness threshold 通過且 end-to-end frame cost 實際下降，才可稱為採納的最佳化；單一 kernel timestamp 下降不代表整體收益。


#### 7.11.7 解剖／衣物區域到 GPU resource 的對應

本節只定義候選 resource mapping；凡標為 foundation reference 的 stride、entrypoint 或 HLSL 結構都不是 native-d3d11-dev 已驗證 ABI。

| 區域／資料 | CPU 建置與變更 | GPU candidate | 生命週期與邊界 |
|---|---|---|---|
| 骨盆、腹部與腿部 skin | Profile/evaluator、rest mesh、index/UV、pose rows 與 collider samples | Static/default VB/IB；solid VS/PS；pose update 後更新對應 skin stream 或由 GPU pose pass 重建 | skin 不是 hosiery particle buffer；pose 更新要與 collider centers 同步 |
| 左右 hosiery charts | U/V topology、rest/current 初值、rest wale、stretch、UV、固定 index | Particle ping-pong SRV/UAV；stocking VS/PS；shadow caster 使用當前 deformed geometry | 兩條腿可共用 shader，但保留 leg owner、index range 與 chart identity |
| Rise canonical graph | Quantized rest-position keys、copies、adjacency、incident faces、canonical rest normals | Stitch/node/adjacency/face SRVs；rise compute 以 canonical node ID 工作，再 scatter 到 chart-copy indices | 不以焊接 render vertices 代替 identity graph |
| `pelvicSaddle` 與 briefs | 獨立 rest mesh、opaque index、panel/saddle/binding normals | Static VB/IB + solid material pass；pick pass 的 blocker IDs | 原始 solver 沒有 briefs particle collider；不得自動添加 UAV collision state |
| Leg radial collider | CPU 從 pose-aware section samples 建 257×129 table | Structured SRV 供 own/peer projection；pose changed 時由唯一 owner 更新 | collider layout 與 §7.11.1 ABI/stride 需 `sizeof`/`offsetof`/D3DReflect 驗證 |
| Skirt hull/contact | CPU 建 radii/liners/hanging；fixed substep 更新 contact max field | CPU reference 初期保留 contact/skirt solver；整段 GPU migration 才可使用 GPU contact/skirt buffers | 不可每 substep readback contact grid；不可只移植 stocking kernel |

靜態幾何、solver state、collision proxy 與 rendering-derived attributes 要分別記錄 owner。render vertex buffer 可以讀 particle state，但不能因為共享一個 D3D buffer 就把 skin、hosiery、briefs、saddle 與 skirt 的邏輯生命週期合併。

#### 7.11.8 GPU collision passes 的區域分流與同步

候選 compute schedule 應依 patch type 與 region ownership 分開，不可將全部可見 surfaces 當成同一 collider array：

1. **Ordinary leg patch pass。** 以 leg owner、patch bounds、unwrapped column 與 particle ID 限定輸出範圍。讀取 source particle ping-pong、neighbor displacement、rest normal 與本腿/對腿 radial table；寫 destination particle state。先完成全體 particle integration，再進 projection。
2. **Ordinary node projection。** 對普通 patch node 依序執行 own radial projection，並在來源高度條件成立時執行 peer projection。保留 previous xz fallback、own/peer padding 與 collider bound broad-phase；不能在 GPU 端用不一致的 `atan2` sample mapping。
3. **Ordinary face-interior correction。** 只對四 corner 都在 patch 的 contact faces 執行五個 sample。依 source row-major face order 或已證明等價的 vertex-disjoint wavefront 執行；每輪後重新 node-project，最多三輪。face pass 不適用於 rise patch。
4. **Rise canonical pass。** 以 canonical stitch ID 唯一更新代表 particle；normal load／slide/shear 由 canonical rest normal 得到。更新後再以 copies map 寫回所有 leg/chart vertex slots，後續 normal 與 stretch pass 才可讀取。
5. **Derived attributes。** 所有 positions 完成後，先 gather incident faces 或固定鄰點計算 normals，再產生 stretch、rest-wale/rise-weave 相關 render attributes 與 bounds。不可讓每個 copy 各自計算 canonical normal，也不可將 normal buffer 同時當 position correction buffer。
6. **Skirt contact boundary。** Stocking node 的 contact deposit 與 skirt PBD 必須同一 substep 有序消費。若 GPU 擁有 stocking state，後續 contact reduction、skirt solver、collision與 render mapping 必須一起 GPU 化；否則維持整段 CPU reference solver，GPU 僅接收 dirty render data。

GPU compute 不能直接讀取 `modalBriefs` 的 mesh 並視為原始碰撞行為；除非新增專門 briefs collision algorithm、資料布局、兩面/單面規則、法線與摩擦模型，並以 CPU 對照驗證。這一點同樣適用於未來 foot/head/upper-garment placeholders。

#### 7.11.9 Non-tear pose、reflex 與 rebound 的 GPU ownership

- **CPU baseline。** 在 GPU solver 尚未通過逐 fixed-step 對照前，CPU 同時擁有 reflex scalar state、pose amount、skin/stocking rest/current state、collider row centers、contact deposit 與 skirt solver；GPU 只負責 render、shadow 與已驗證的 derived shading。這是最容易維持來源語意的初始方案。
- **完整 GPU dynamic-state candidate。** 若要進一步侵略性遷移，pose/reflex amount 可由 CPU fixed-step input 轉成 per-leg constants，但 GPU pose pass 必須一次更新該 pose 所影響的 skin positions、hosiery rest/current positions、collider centers 與相關 bounds；後續 stocking solver、collision、stitch-copy、strain、contact、skirt 與 render passes 使用同一 authoritative GPU state。
- 不可在 CPU 更新 `rest`、GPU 更新 `current position`，同一 fixed-step 又讓 CPU 使用舊 collider center 做 picking/collision，卻宣稱 GPU state 是唯一 authoritative。任何 mixed ownership 都必須有版本號、更新方向及明確同步點；否則先不採用。
- Release/rebound 的 velocity 與 displacement 必須留在同一 solver owner 中連續演進至 park threshold。CPU 不可在 pointer-up 時覆寫 GPU position 為 rest；GPU 也不可清除 CPU 持有的 patch/pose state 而不經 release transition。
- Pose changes invalidate skin/hosiery normals、normal seams、joined rise normals、bounds、collider centers、picking proxy 與 yarn-shadow caster data。dirty flags 應依 geometry/version dependency 傳播，不能只 dirty particle buffer。
- 若 GPU geometry 成為 authoritative，picking 必須採 GPU ID/depth/barycentric result 或經逐 trajectory 驗證的 CPU proxy；不允許用舊 rest mesh 靜默代替實際 deformed surface。
- GPU adoption 的 acceptance 要同時比較 reflex onset/response、雙腿 pose、body balance、rest/current preservation、collider center、rebound duration、patch park state、shadow/pick invalidation 與 end-to-end frame cost。只比較粒子 position 不足以證明整條 interaction path 等價。

## 8. Fixed-step main loop 與資料同步

`silk_app_run_frame` 必須把 display clock、fixed-step simulation clock 與 post-substep render preparation 分開；原始 `silk.html` 的順序是本專案語意依據：

1. 分派 Win32 messages；若 minimized，使用 `MsgWaitForMultipleObjectsEx(0, NULL, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE)` 等待，確保 queue 中已存在但尚未取出的 input 也能喚醒主執行緒；恢復／收到訊息後重設 last QPC，避免產生巨大 dt。Microsoft 文件指出 `MWMO_INPUTAVAILABLE` 會在 queue 中已有 input 時返回，即使 input 已被 queue inspection 看見但尚未移除；相較之下，`WaitMessage` 不會因先前 queue inspection 已標記為 old 的未處理訊息而返回。API 語意見 [Microsoft Learn: MsgWaitForMultipleObjectsEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex) 與 [WaitMessage](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-waitmessage)。WM_CLOSE 將 running 清零，故不論一般 frame 或 minimized wait，下一次 message-pump wake 都必須進入統一 shutdown。
2. 以 QPC 取得 display dt，限制上限 0.055 s；更新 camera／pointer-derived target，並在 accumulator 之前以 display dt 執行 reflex／pose state（對應來源 `tickReflex(dt)`）。pose 改變時同步更新 leg geometry、collider row centers、normals／bounds 及 rise normal copies。
3. 將 display dt 累加至 accumulator；按 1/90 s 執行零個或多個 substeps。每 substep 嚴格執行：`dressHull.clear` → `physics(step)`（stocking coupling／integration／collision／face correction／rise copy，最後 deposit contact）→ `drape.step(step)`（讀同一步 contact）→ accumulator decrement。
4. 全部 substeps 結束後才對 dirty skirt 執行一次 `drape.flush`；接著更新 body swing transform／world matrix、活動 patch strain／derived normals／seams／bounds 與 yarn-shadow dirty state。
5. renderer-owning thread 更新必要 dynamic GPU resources、執行 draw passes、Present，並非阻塞地回收已完成的 GPU queries。

`tickReflex(dt)` 使用 display dt，而 `physics`／`drape.step` 使用固定 dt；不得把兩者不加說明地合併。當 frame 沒有 fixed substep，不清 transient contact、不推進 stocking／skirt solver；當一個 frame 有多個 substeps，每個 substep 都獨立 clear／deposit／consume contact，但 skirt render mesh 只 flush 一次。

同一份 solver state 必須有單一 authoritative owner。CPU reference 初期由 CPU 同時擁有 stocking、pose/reflex、contact field 與 skirt state，GPU 僅處理 render／shadow。若 stocking state 在 GPU，裙 solver 必須避免逐粒子 readback；要嘛整段 contact reduction、skirt solver、collision、derived data 與 render mapping 也留在 GPU，要嘛保留完整耦合 reference 在 CPU。任何跨 CPU/GPU 資料流都要標出 state version、同步點與 resource hazard／unbind ordering。D3D11 immediate context 由單一 renderer thread 擁有；worker jobs 只處理獨立 CPU data。

### 8.1 Fixed-step CPU/GPU job schedule

以下是可供候選最佳化使用的 phase／barrier 排程；第一個可驗證版本仍以 serial `silk_stocking_step_cpu_reference` 與 serial in-place skirt PBD 為 authoritative baseline。平行化不得改變來源的相依次序：

1. caller thread 在 substep boundary 固定 dt=1/90、active patch、pose version、scene version 及 contact-field version；所有 worker 共用 immutable snapshot。
2. 清除本 substep transient contact field；此時 skirt step 尚未開始。
3. Stocking force／neighbor coupling 可拆成 read-only snapshot、per-node force、per-node next state。若採 parallel-for，所有輸出寫入 disjoint scratch slots；所有 next state 完成後才 commit positions／velocities。shared rise node 只更新 canonical ID 一次，隨後同步到所有 leg copies。
4. 依來源次序執行 one-sided／radial projection、face correction 與 final node projection；face correction 保留 source ordered samples／rounds，不能讓不同 worker 同時更動共享 triangle vertices。
5. 等所有碰撞修正完成後才 deposit contact。CPU workers 使用 thread-local max buffers，deterministic max reduction 完成後 skirt 才可讀 contact。
6. skirt integration 可評估 per-node force/prepass；但三輪 in-place PBD constraint projection、每輪 collision projection 及其正反向 link order，先維持 caller-thread serial。未來若以 graph coloring／wavefront parallelize，需把每 wave 的 node conflict、wave order、barrier 與數值誤差列成獨立回歸。
7. 所有 fixed substeps 結束後才 flush render mesh。render vertex 的四點 interpolation 可平行；panel angle separation、normal rebuild、hem／waist update 依序或依已證明 disjoint 的 phase 分割；GPU upload 與 draw 僅在所有 CPU write 完成後執行。

每次 job barrier 同時是資料可見性與生命週期界線；不能只用「預期 workers 已經跑完」代替 wait。當本 frame 沒有 substep 時，不得清 contact 或更新 solver state；只允許 display-clock reflex／camera 與 render-only uniform 更新。當 frame 有多個 substeps，contact field 每 substep 重新 clear／deposit，而 skirt render mesh 只在最後一個 substep 後 flush。GPU migration 另受 §§7.11.4–7.11.9 的完整 ownership 與耦合條件約束。

### 8.2 全專案逐函式執行鏈與責任邊界

Plan §12.1 是此執行鏈的圖形索引；本節規定 target function 的呼叫順序、條件與資料 owner。本節同時涵蓋已 source-integrated functions 與尚待實作的 target functions；每項狀態以具體 source／acceptance 註記為準，不可把計畫節點當作已實作。公式與單函式契約仍以 §§1–7 為準。

#### 8.2.1 Build-time

1. 入口仍為 `scripts/build.sh debug`／`release`／`clean`。目前一般 Debug／Release app build 不依賴 hosiery metric intermediate；`make test` 額外編譯並執行 `build/hosiery_intrinsic_bake.exe`，生成 `build/hosiery/intrinsic_rest_v1.bin`，再執行專用 metric regression。只有未來 Stage 3 target solver／asset loader 完成後，Debug／Release package 才能依賴 `build/hosiery_bake.exe` 產生 `worn_rest_v1.bin`。兩者均為 CPU-only data generation，不建立 HWND／D3D device、不連結 renderer／shader checker，也不是 compiler constant folding。
2. 目前 Stage 2 的 intrinsic metric intermediate 只在 `make test` 中執行；其 schema/hash/count/CRC、deterministic rebuild 與 topology regression 失敗時應令 test target fail，但不阻斷一般 Debug／Release app package。現行 production geometry 在首個 rise-bridge element 34176 被 body-metric positive-definiteness check 阻擋；asset 尚未成功產生。新增 diagnostic regression 會先確認並定位此已知 failure，再執行真正 bake；此 regression 只鎖定診斷輸出，不代表幾何或 asset acceptance。未來 Stage 3 的 worn-equilibrium asset 才必須在寫檔後 read-back validate，並以 input hashes／topology／finite values／seam/contact/convergence 全部通過作為 package prerequisite；不得把 body-conforming support rest_positions 靜默當成已穿著的 target rest，也不可於 Release fallback 至 runtime global dressing。
3. silk_shadercheck_validate_material_contracts 與 silk_shadercheck_compile 仍按既有順序在 link 前執行；核對 HLSL entrypoint、CSO 非空、input signature、CB offsets／sizes、resource slots，並以 D3DReflect 結果對照 C sizeof／offsetof／_Static_assert。
4. C translation units 靜態 link 為單一 app exe；CSO staging 至 exe sibling shader/，必要 image assets staging 至 textures/。目前 Stage 2 intermediate 與其 bake executable 都只留 build/，不進 dist/；目前 runtime 不載入 hosiery asset。未來 Stage 3 完成後，才將經驗證的 worn_rest_v1.bin staging 至 sibling hosiery/；Stage 3 bake executable 仍只留 build/，不進 dist/。Runtime 不讀 HLSL source，也不載入專案 DLL／plugin。未來 HLSL optimization 前仍須先讀 docs/D3D_11_1_OPT_GUIDE 並回查 Microsoft 官方文件。

#### 8.2.2 Runtime startup 與場景建置

1. `WinMain` → `silk_debug_initialize`（debug only）→ `silk_win32_set_executable_directory`；驗證 exe sibling `shader/`、`textures/`。Debug build 隨後呼叫 `silk_debug_open_log`：保留 inherited stderr redirect，否則開啟 exe sibling `tests/debug.log`。路徑或資產失敗即進入統一 cleanup，不可依賴啟動 shell 的 working directory 解析 runtime assets。
2. Current legacy scene-builder order (historical baseline): silk_geometry_prepare_arch_offsets → silk_jobs_init → body jobs + hosiery jobs (silk_geometry_build_stocking_mesh) → barrier → rise stitch graph → pelvic saddle → briefs → skirt hull/rest/simulation → leg colliders → pose travel → completeness gate. This path is what current source does; do not describe it as already loading the planned bake asset.
3. Target baked startup order: build immutable profile、body/skin、pelvic saddle、collider 與 non-hosiery scene owners → load／validate hosiery/worn_rest_v1.bin → publish baked hosiery intrinsic rest、worn positions、rise canonical topology 與 bind metadata → call silk_body_pose_initialize (must capture baked baseline) → completeness gate → window／D3D11 renderer creation。The eventual scene builder must split out runtime stocking/rise generation so it does not rebuild and then discard the legacy charts on every startup. A transitional diagnostic may build both and compare, but it must not remain in Release path.
4. Worker-pool failure still falls back to caller-thread serial work for geometry phases actually scheduled; if only partial jobs were submitted, wait for them before caller fallback. silk_body_calculate_pose_travel remains a build-time pose-row/collider-travel precompute, not frame-time work. Bake asset validation is a hard prerequisite; there is no silent runtime dressing fallback.
5. Only after the completeness gate succeeds does silk_win32_create_window → silk_renderer_create_device (Feature Level 11_1) → silk_renderer_create_resources; latter loads CSO and image assets, then creates procedural wool tile. Finally start QPC and enter message/frame loop.

#### 8.2.3 Pointer event 與互動狀態

1. `silk_win32_window_proc` 對左／右鍵、mouse move、capture／focus／activation loss 及 `WM_SIZE` 更新 SilkApp 的 camera gesture、stocking interaction 與 pointer state。左鍵先做一次 nearest-hit classification：STOCKING 且 patch／drag 初始化成功才進 STOCKING_DRAG；BACKGROUND／OTHER 進 CAMERA_ORBIT；SKIRT／INVALID／錯誤路徑 CONSUMED。Settling 時再次 nearest-hit STOCKING 會 park 舊 released patch，並以同次 press 的 captured hit 重建 patch。Nearest surface 不被穿透；OTHER 啟動 orbit 是明確 input mapping。右鍵選 PAN。`WM_SIZE` 只有在 `silk_pointer_state_has_active_owner` 判定有 active left／camera owner 或 held stocking drag 時，才在記錄新 viewport 尺寸前走 shared pointer cleanup；idle resize 不釋放 capture，避免干擾系統 non-client sizing loop。Held hosiery drag 轉為 release settling，active camera／pointer gesture 不跨 resize 延續。WndProc 只更新 input／target，不執行 solver、不提交 D3D draw；renderer resize 仍由 renderer-owning thread 在 frame boundary 處理。
2. silk_main message/frame loop 將同一份 SilkApp.camera 傳給 silk_renderer_draw_frame；orbit pointer move 使用 silk_camera_rotate_by_pointer_delta，right-PAN 使用 silk_camera_pan，renderer 每 frame 重建 MVP。Picker 與 drag 共用 silk_renderer_build_pointer_ray；silk_renderer_intersect_ray_plane 只負責幾何相交。
3. Stocking capture 期間的 move 會更新 SilkStockingDrag raw／bounded delta、raw_tension／tension、depth offset 與 body-local target。Picker ray 與 drag anchor／plane 使用 world space，命中點及 target 透過目前 `SilkBodyTransform` 在 world／body-local 間轉換；body transform 由 `silk_main_update_body_transform` 於每個 display frame、renderer draw 前更新。Win32 button-up／capture-loss／cancel／focus loss 會呼叫 `silk_stocking_end_drag`，釋放 held 狀態但保留 patch／drag 進入 release settling；若 settling 期間再次命中 STOCKING，則 park 舊 patch 並用同次 press 的 captured hit 建立新 patch。BACKGROUND／OTHER 仍依明確 region mapping orbit；right button 只走 camera basis／`silk_camera_pan`。
4. `silk_body_pose_advance_reflex`／`silk_body_pose_apply` 已在 main.c display-frame pre-step 接線；pose CPU transaction 與 leg-skin／stocking dynamic VBs 均在固定步批次後完成同步。`silk_stocking_step_cpu_reference`、`silk_stocking_update_derived_data` 與 fixed-step connection 亦已接線：每 frame accumulator、每 substep clear contact→stocking solve/contact deposit→skirt solve；全部 substeps 後 dirty skirt flush 一次，再對 active stocking patch 更新 derived data 並同步 stocking dynamic VBs。Skirt outer／hem dynamic VBs 於 flush 後同步；waistband 靜態。此處只定義 fixed-step／pose transaction 的整合順序；舊 assertion snapshot 與當時 log coverage 已歸檔於 `WORK_LOG.md`，最新 suite result 見 `WORK_STATUS.md`。

#### 8.2.4 Display-frame pre-step

1. `silk_app_run_frame` 分派 message；minimized 時 WaitMessage 並重設 QPC baseline。正常 frame 取得 display dt、clamp 至 `[0,0.055]` s，`silk_app_update` 消費 input 並更新 camera／drag target。
2. Fixed-step accumulator 前只呼叫一次 `silk_body_pose_advance_reflex(display_dt)`，接著呼叫 `silk_body_pose_apply`，對應 HTML `tickReflex(dt)`／`setLegPose`；已接線。它更新 reflex state，將 full-load row travel 乘以 current amount，再更新雙腿 skin／hosiery rest-current positions、rest wale、collider row centers、normals／bounds、rise graph rest anchors 與 joined rise normals。更新時保留 live patch displacement，並 rebase active patch nodes 的 rest_normal／previous_position。
3. `silk_body_update_reflex_pose` 不得放進 fixed-step loop；`silk_body_calculate_pose_travel` 是初始化預計算；`silk_body_swing_step` 則在每個 physics fixed substep 執行，兩種 clock 不可混用。

#### 8.2.5 Fixed substep transaction（每步 1/90 s）

1. silk_skirt_clear_collision_contact(&scene.skirt_hull) 只清 transient contact field，不清 base／hanging hull。**已由** silk_main_fixed_substep 在每個固定步開頭呼叫。
2. silk_body_swing_step(step) 更新 body-local swing velocity／offset 與 tension decay；此步驟對應 HTML physics(step) 開頭，即使沒有 active stocking patch 也要執行。**已 source-integrated**：silk_main_fixed_substep 在 contact clear 後、stocking solver 前呼叫；目標 UCRT64 regression 尚待執行。
3. 若 patch held 或仍在 release settling，執行 silk_stocking_step_cpu_reference。其舊 displacement snapshot coupling、spring／damping、velocity／displacement integration、one-sided rest-normal constraint、own／peer radial projection、ordinary face correction、collision velocity reconciliation、ordinary U seam、rise canonical-copy sync、contact deposit 與約 0.98 s release park，**已由** silk_main_fixed_substep 接入 main loop；沒有 active patch 時略過 stocking solver。
4. Stocking solver 必須在碰撞修正及 seam／canonical-copy 同步後才執行 contact deposit：ordinary patch 經 silk_stocking_deposit_leg_patch_contact，rise patch 經 silk_stocking_deposit_rise_patch_contact；兩者均呼叫 silk_skirt_deposit_collision_contact，對 y>2.54 的 ordinary patch nodes／rise canonical representatives 以 max accumulation 寫入本 substep contact field。此 producer 在 solver 內執行；main helper 先 clear、後 stocking step/deposit，才呼叫 skirt step，故同一步讀取順序已接通。
5. silk_skirt_step_cpu_reference(step, ...) 消費同一步 contact；內部依序 silk_skirt_update_air、Verlet-like integration、三輪 in-place PBD constraints 與 silk_skirt_collide。**已由** main helper 在每個 1/90 s substep 呼叫，即使沒有 active stocking patch 也會執行。PBD endpoint 共用相依未經 graph coloring／wavefront 驗證前維持 serial。
6. 扣除 accumulator 後重複。若本 frame 沒有足夠 accumulator 執行 substep，不得 clear contact 或推進 stocking／skirt solver。Win32 pointer-up／capture-loss／focus-loss 會呼叫 silk_stocking_end_drag 保留 patch、改為 held=false；release-settling 期間仍執行 stocking 與 skirt step，直到 stocking solver park。park 後清除 app interaction，並於該 display frame 更新兩側 stocking VB。

#### 8.2.6 Post-substep、render 與 diagnostics

1. 所有 fixed substeps 完成後，若 skirt render data dirty，呼叫一次 silk_skirt_flush_render_mesh：simulation-to-render mapping、panel／waist／hem separation、render clearance、normals／periodic seam／bounds、hem-facing 與 192-bin CPU edge profile。Renderer 隨後將 outer／hem VBs 與同一份 `edge_shadow_rgba` 分別上傳；不得再從 hem geometry 重新計算第二份 profile。
2. 若 ordinary／rise patch 仍 active，呼叫 `silk_stocking_update_derived_data` 一次更新 strain、current chart normals／U／saddle seams、joined rise normals 與 bounds；其 API 先 staging 兩 chart outputs，通過 finite checks 才 atomic commit。接著更新兩側 leg-skin dynamic VBs（pose dirty 時），再以 `D3D11_MAP_WRITE_DISCARD` 將 stocking current positions／normals 同步至左右 stocking dynamic VBs。release park 時即使 patch 已清除，仍需同步該 frame 的 rest-state buffers。
3. 所有 post-substep dynamic uploads 完成後，`silk_main_update_body_transform` 將 `SilkBodySwing.offset_x`、reflex balance 與 elapsed breathing 項映射至 body Z rotation，並依 `sin(rotation) * 0.22` 設定 world-X translation。此函式在 `silk_renderer_draw_frame` 前執行；renderer、picker、drag 與 yarn-shadow light mapping 共用同一 `SilkBodyTransform`，CPU solver state 不離開 body-local。Body transform 已 source-integrated；最新目標 build/runtime smoke 見 `WORK_STATUS.md`，逐步 HTML golden comparison 與 pixel equivalence 仍未完成。
4. Body transform 與 current stocking derived data 完成後，若 geometry version 或 body-local light direction dirty，呼叫 `silk_renderer_update_yarn_shadow`。固定黑色 120D／elastic 65 的 hosiery material、skin WIC maps／`skin.hlsl` 與每腿 intact-yarn caster／depth＋coverage 的 skin-side weighted 3×3 PCF receiver均已 source-integrated；來源 coverage `base=0.966` 仍是 empirical visual term，不是實測 opacity／孔隙率。多尺度 knit、pore/transmittance 分離與 layered BSDF 仍是需實物資料／量測校準的研究候選，不是假定已採用的材質模型。目標 HLSL／C build、D3D11.1 debug-layer 與視覺驗收尚未完成；skirt wool／pile material 已於 §7.10.6 source-integrated，待目標 acceptance。
5. Renderer 目前已 source-integrate 11-slot material pass：先清除白色 diagnostic background；leg-skin slots 2／3 使用 `skin.hlsl`、各自 skin maps 與 per-leg yarn-shadow PCF；再繪製 yoke slot 0／pelvic-saddle slot 4 的 torso pelvic-skin pass、briefs slot 5 knitted pass、skirt slots 8／9／10 的 outer／hem／waistband opaque passes 與 outer pile alpha overlay、abdomen slot 1 torso-skin pass；最後依 HTML yaw predicate 將 HOSIERY slots 6／7 far-to-near 排序，每腿依序執行 Cull Front／Cull Back 透明 passes，採 alpha blend、LESS_EQUAL 與 depth-write disabled。Hosiery caster pass 以兩組 1024×1024 intact coverage／depth targets 更新 leg-skin receiver。上述專用材質 owners 自 solid diagnostic loop 排除；renderer destroy 負責其資源生命週期。11 組 index buffers 全 immutable；七組 base POSITION／NORMAL streams 與六組 dynamic leg-skin／hosiery／skirt streams 保持各自 owner。Debug-only 8-slot timestamp/disjoint ring 已 source-integrated：`renderer.scene_draw_gpu` 量測 back-buffer clear／scene material draws（不含 yarn-shadow 或 Present），`renderer.yarn_shadow_gpu` 只量測實際 dirty refresh 的 caster redraw。結果以 disjoint Frequency 換算，延遲至少 3 frames、使用 DONOTFLUSH 非阻塞輪詢；目前 GPU sample counts 與 scope interpretation 見 `WORK_STATUS.md`。這些 metrics 不是完整 frame time／FPS。

#### 8.2.7 Shutdown

1. WM_CLOSE、fatal error 或 loop exit 進入 `silk_app_shutdown`：結束 active drag、釋放 pointer capture，停止接受新工作。
2. `silk_renderer_destroy` 先停止新增 query／poll，對 immediate context 呼叫 `ClearState`，再釋放 GPU query ring 的 COM owners；尚未回收的 slots 計入 dropped，禁止 shutdown 等待 GPU readback。其後按既有 COM ownership 釋放 render／shader／texture resources、context 與 device。
3. `silk_scene_destroy` 先 `silk_jobs_shutdown` 並 join workers，再釋放 skirt／stocking solver、stitch、collider、mesh 與 profile arrays；不能在 worker 持有 scene pointer 時 free/realloc。
4. 最後 `silk_debug_write_summary` → `silk_debug_shutdown`；summary 只輸出一次，shutdown 可安全重入。

#### 8.2.8 HTML function mapping 與 foundation 差異

| HTML operation | Native target mapping | 執行階段 |
|---|---|---|
| `animate(ms)` | `silk_app_run_frame` | display frame |
| `tickReflex(dt)`／`setLegPose` | `silk_body_update_reflex_pose`／`silk_body_apply_leg_pose` | accumulator 前，每 frame 一次 |
| `physics(step)` | `silk_body_swing_step` + `silk_stocking_step_cpu_reference` + contact deposit | 每 fixed substep |
| `drape.step`／`drape.flush` | `silk_skirt_step_cpu_reference`／`silk_skirt_flush_render_mesh` | 同步 contact 後／全部 substeps 後 |
| `hitCloth`／`beginGrab`／patch builders／`targetFromVector`／`release` | `silk_renderer_pick_surface`、patch builders、`silk_stocking_begin_drag`／`update_drag_target`／`end_drag` | pointer event |
| `createTextiles` | `silk_wool_generate` + `silk_resources_load_texture` | resource initialization |
| `yarnShadows`／`renderer.render` | `silk_renderer_update_yarn_shadow`／`silk_renderer_draw`／`silk_renderer_present` | post-substep |

foundation branch 的舊 native frame 是先 CPU `silk_skirt_update`、再於 `silk_renderer_draw` 執行 GPU stocking compute，且以 drag-path approximation 產生 skirt contact；詳見 [foundation IMPLEMENT_DETAIL §1.3–1.4](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md#L39-L62) 與 [§8.1](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md#L387-L402)。那是另一 branch 的歷史取捨，不是本 branch `dressHull.clear → physics/contact → drape.step` 語意，不得直接複製。GPU migration 仍受 §7.11 與 Plan §8 的完整 ownership／contact／skirt／derived-data／no-readback 閘門約束。

Debug CPU timing scopes：main loop 輸出 `simulation.fixed_step_batch`、`stocking.fixed_step`、`skirt.fixed_step`、`skirt.contact_clear`、`stocking.derived_data`、`skirt.render_flush`、`skirt.render_upload`、`stocking.render_upload`。其目的在 drag path 中區分 stocking integration／collision、skirt PBD／collision、post-substep mapping 與 dynamic VB upload；batch scope 與子 scope 有巢狀關係，不可相加。這些 scopes 只在 `SILK_DEBUG` 編譯為 QPC measurement，Release 為 no-op。最新 `tests/debug.log` 已包含 CPU QPC scope metrics；實際平均值及解讀見 `WORK_STATUS.md`，renderer CPU Present scope 不代表 GPU time 或 FPS。

## 9. Error handling 與 cleanup

所有建立函式使用一致慣例：成功回傳 true／S_OK；失敗回傳明確 status，寫入可顯示的 error context；呼叫端統一 cleanup。錯誤內容包括 operation、resource/file、HRESULT、Win32 error、device removed reason（如適用）。錯誤訊息至少送 stderr/OutputDebugString；視窗可顯示時以 MessageBox 告知使用者。

必須測試：
- exe sibling shader/ 或 textures/ 缺失；
- 單一 CSO 缺失／空檔／版本不符；
- texture image 格式錯誤、尺寸溢位、WIC failure；
- D3D11 device／feature level／swap chain／render target／buffer／shader create failure；
- resize/minimize/restore、device removed、Present failure；
- job thread creation／queue full；
- scene allocation partial failure；
- pointer capture loss、window close during drag；
- GPU query ring 尚未完成時退出。

## 10. Build、test、debug 交付條件

`scripts/build.sh` 需支援：

- `debug`：clean build、SILK_DEBUG instrumentation、stderr／tests/debug.log、CPU/GPU metrics；在同一腳本內自動執行完整 `make test` regression suite，接著 package 及 PE import audit。未來測試不需另外要求或手動執行 `make test`。
- `release`：application 以 GCC `-O3` 建置，不啟用 `SILK_DEBUG` instrumentation，也不建置／執行 math、jobs、wool regression executables；仍須建立 build-time `shader_checker`，預編譯所有必要 runtime CSO，並完成 package 及 PE import audit。
- `clean`：刪除 build/dist/generated objects/CSO staging；不得刪除 source assets 或 tests/debug.log（除非清楚分離為獨立 clean-log 操作）。

Build script 應檢查 UCRT64 compiler／make／shader compiler 工具可用；缺少工具時報具體訊息而非執行半套流程。所有 compiler flags、link libraries 及 output path 集中管理。

GCC optimization level 由 Makefile 的 `OPT_LEVEL` 與 `TEST_OPT_LEVEL` 管理。Debug application 使用 `OPT_LEVEL=-O3` 並加 `-g3`；Debug regression tests 使用 `TEST_OPT_LEVEL=-O2` 並由 `scripts/build.sh debug` 自動執行。Release application 使用 `OPT_LEVEL=-O3`；Release 不建置／執行 regression suite，`TEST_OPT_LEVEL=-O3` 僅供必要的 shader checker helper C compilation。Shader D3DCompile optimization flags 獨立維持 `D3DCOMPILE_OPTIMIZATION_LEVEL3`。不加入 `-Ofast`、`-ffast-math`、`-ffinite-math-only` 或其他放寬浮點語意的旗標。`-O3` 的正確性與效能收益仍須以 Debug regression、固定輸入數值對照及 end-to-end profiling 驗證。

人工 debug 優先路徑：debug 模式 compile-time 定義 SILK_DEBUG（或等價且一致的 project macro），所有 test-only counters/assertions/profiling path 由 macro 包裹；log 預設寫 tests/debug.log，診斷同時送 stderr，正常 WM_CLOSE/fatal shutdown 結算一次。CPU timing 用 QPC；Debug source 已接入 8-slot GPU timestamp/disjoint ring，延遲至少 3 frames、每 frame 單次 DONOTFLUSH poll，彙總 scene draw／dirty yarn-shadow GPU scope。Release application runtime 不應建立 query objects 或執行 profiler／debug-only instrumentation；Release 仍執行 build-time shader compilation、package 及 PE audit，但不執行獨立 regression suite。任何 debug 測試先確認 log 欄位足以回答問題，再決定是否需要獨立 test executable。

### 10.1 實機測試截圖與視覺證據

實機截圖是視覺驗收證據，不是每次工作的例行附件。只有在驗收項目必須觀察目標 Windows／D3D11 實際執行畫面，而且 source review、CPU regression、debug log 或可取得的數值／GPU diagnostics 仍不足以判定時，才要求使用者提供。典型情況包括透明材質重疊與 draw order、實際 GPU rasterization／shadow、120D hosiery 外觀、skirt 動態輪廓／hem-facing，以及 camera／picking／interaction 的可見結果。純編譯、ownership、fixed-step 數值或 state-transition 測試不得只為了形式而索取截圖。

需要截圖時，助理必須在回覆中先說明要確認的具體 acceptance question，並一次列明：
- 測試目標與需要的畫面數量；
- 執行條件：對應 build／commit、必要 scene／pose／input 操作、相機角度／距離、光源或解析度（只列該測試真正需要固定的條件）；
- 每張圖的用途，以及各自唯一且確切的檔名。

使用者不必預先準備或上傳截圖。助理應等到實作／驗收進入確實需要真實畫面證據的階段才提出要求；如果既有程式、數值測試或 log 已足以回答問題，就不要求截圖。多個視角應分成多張原始圖片，不要求拼貼。

檔案統一放在 repository root 的 tests/，遵守指定格式：

```text
tests/test_<測試目標簡寫>_<圖片編號>.png
```

其中測試目標簡寫使用小寫 ASCII snake_case，圖片編號使用兩位十進位流水號（01、02……）；同一目標新增圖片時續號，不覆蓋既有檔案。例如：

```text
tests/test_skirt_calm_01.png
tests/test_skirt_wind_02.png
tests/test_hosiery_front_01.png
tests/test_yarn_shadow_side_01.png
```

截圖應由目標實機執行中的 native application 直接擷取並保留原始 PNG；畫面須足以辨識應用程式內容與被驗收的幾何／材質／互動狀態。不要事後美化、加註、合成或以壓縮格式替代。若需要比較多個 view／state，逐張存檔並以檔名區分。將圖片提交到目前工作 branch 的 tests/ 後，助理才可讀取並引用該畫面作為已檢視的證據；未收到或未能開啟的圖片不得描述成已檢查。

截圖只能支持它實際顯示的視覺判斷，不能單獨證明 solver state、fixed-step 數值等價、沒有 race、GPU precision 或效能提升。這些仍須搭配 CPU reference／regression、debug log、GPU capture／timestamp 或對應數值檢查；若截圖與數值證據回答不同問題，須分別記錄，不互相替代。

### 10.2 Debug-mode Win32 integration replay 與 Direct3D core diagnostics

`scripts/build.sh debug` 會執行 `make test`；該 regression suite 現在額外建置並執行 `build/win32_input_test.exe`。測試入口為 `tests/win32_input_test.c`，測試實作位於 `src/win32_app.c`，直接重用 production `silk_win32_window_proc`，但建立隔離的 temporary HWND 與零初始化 `SilkApp`，不初始化 scene／renderer，也不改動正式視窗的 camera 或 interaction state。

Win32 integration replay 覆蓋：
- press-scoped left owner、`SetCapture` acquisition、left/right gesture exclusion、各自 release 與不相干 button-up 不可終止另一手勢；
- capture 持有期間的 client-area 外 pointer move、wheel screen-to-client conversion、client boundary 外 wheel 忽略；
- 真正呼叫 `ReleaseCapture` 觸發 `WM_CAPTURECHANGED`，以及真正呼叫 `SetFocus` 將 focus 移至 child EDIT control 觸發 `WM_KILLFOCUS`；
- `WM_CANCELMODE` 與 `WM_ACTIVATEAPP(FALSE)` 的 handler cleanup；
- 真正呼叫 `SetWindowPos` 產生 `WM_SIZE`，驗證 active gesture cancellation，及沒有 Silk pointer owner 時不因 resize 釋放既有 capture。

`SetCapture` 只允許 foreground window 完整擷取滑鼠；因此測試視窗會短暫顯示並要求 foreground activation，測試結束後隱藏及銷毀。Windows 若拒絕 foreground activation，測試明確失敗，不會略過 capture assertions。參考：[Microsoft Learn — SetCapture function](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setcapture)。

**驗證界線：**LMB／RMB／move／wheel、`WM_CANCELMODE` 與 `WM_ACTIVATEAPP(FALSE)` 使用 `SendMessage` 注入指定訊息至 production WndProc；`WM_CAPTURECHANGED`、`WM_KILLFOCUS`、`WM_SIZE` 分別由 `ReleaseCapture`、`SetFocus`、`SetWindowPos` 實際 API 呼叫觸發。因此這是 Win32 window-procedure／OS API integration regression，不是實體滑鼠硬體輸入測試，也不是跨 process 的真正 Alt+Tab/deactivation 測試。此項須以目標 Windows 執行為 PASS；有測試 source 不等同已執行。

Regression policy：目前所有已註冊的 math／geometry／camera／picking／physics／jobs／wool／Win32 tests 都對應仍存在的功能與 invariants。PASS 只證明該次 source 與環境；除非功能已移除，或有明確替代測試完整覆蓋，否則不得因曾通過便從 Debug suite 退役。`scripts/build.sh debug` 因 WORK_PROMPT 規定持續執行完整 `make test`；Release 不執行獨立 regression executables。

**D3D11 runtime／SDK dependency boundary：**一般 Debug 與 Release 都只使用 Direct3D core runtime。
SILK_DEBUG 保留專案自己的 HRESULT／Win32 error／device-removed diagnostics、stderr／tests/debug.log、QPC CPU timing，以及既有非同步 D3D11 timestamp/disjoint query ring；device flags 維持 D3D11_CREATE_DEVICE_BGRA_SUPPORT，不設定 D3D11_CREATE_DEVICE_DEBUG，不 QueryInterface 取得 ID3D11InfoQueue，也不包含 d3d11sdklayers.h。因此 D3D11 Debug Layer／SDKLayers runtime 不再是 app 啟動、Debug build 或 regression 的必要條件；Feature Level 11_1 仍是硬性要求，不作靜默降級。

Microsoft 將 Core Layer 定義為預設層，額外的 Debug Layer 提供較深入的參數及資源一致性檢查；啟用 D3D11_CREATE_DEVICE_DEBUG 才需要相符的 D3D11*SDKLayers.dll，缺少或版本不符會使 device creation 回報 DXGI_ERROR_SDK_COMPONENT_MISSING。Microsoft 的 Windows 10 說明列出 Graphics Tools optional feature；其他 Windows 版本須依各版本文件配對 SDK／SDKLayers runtime。這是額外的開發診斷，不是本專案 Windows SDK／runtime prerequisite；本專案以 MSYS2 UCRT64／MinGW-w64 提供建置 headers、import libraries 與 compiler。D3DCOMPILER_47.dll 則是 build-time shader_checker.exe 的獨立需求，不能與 SDKLayers 混為一談；application 本身不得匯入 D3DCompiler。

自有 diagnostics 並不等價取代 Debug Layer 的 API-parameter／resource-binding validation；本專案選擇不讓這項可選驗證阻塞一般 Debug 啟動。若日後需要額外 Debug Layer audit，應在獨立驗證環境明確安裝 matching SDKLayers／Graphics Tools 並另行執行，不得改回預設強制依賴。參考：[Microsoft Learn — D3D11_CREATE_DEVICE_FLAG enumeration](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_create_device_flag)、[D3D11CreateDevice function](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-d3d11createdevice)、[Software Layers](https://learn.microsoft.com/en-us/windows/win32/direct3d11/overviews-direct3d-11-devices-layers)。

Stage 5 的完整 HTML golden states **沒有在本輪產生或接入**。目前既有 `silk_test_body_swing_html_reference`、mixed display/fixed-step clock regression 與 serial/parallel trajectory 各自只覆蓋局部 recurrence、時鐘 composition 或兩條 native execution paths；serial/parallel 相同不表示兩者都符合 HTML。完整 oracle 必須從獨立 HTML reference execution 凍結確定初始 state、固定步長／input／wind trajectory，並逐 substep 保存 stocking nodes、velocity、collision/copy/seam、contact field、skirt state 及必要 derived data 與 tolerances。沒有這份獨立 reference dataset 前，不得把 native-generated values 當 HTML golden，也不得宣稱 Stage 5 完成。這些是數值測試，不需要視覺截圖。


### 10.3 HTML test profiler

`tests/html_test/silk_M.html` 附有測試專用 WebGL／JavaScript profiler；它不是 native Debug QPC／D3D11 timestamp profiler，也不改變原始 `silk.html` 的 solver。錄製窗為 30 秒，按 RAF callback 記錄 callback CPU duration／frame interval、clamped display dt、fixed-step accumulator remainder 與 `animate()` 迴圈實際執行的 substep count。不得以 RAF delta 推算 substep 數。

分段 CPU scopes 對應 HTML 原函式邊界：camera update、`tickReflex`、每步 contact clear、`physics(step)`、`drape.step`、fixed-step transaction、`drape.flush`、body transform、stocking derived data、UI/uniform、`yarnShadows` 與 `renderer.render` CPU submission。Transaction 包含其內部 stages；所有 stage 亦包含 profiler 計時成本，不能重複相加。Renderer scope 仍只是 CPU-side WebGL command submission，不代表 GPU execution/completion。

**CPU substage timing（`profilerVersion=2026-12-21-substage-interaction-v1`）：**為定位上一輪 `skirtStep`、`skirtFlush` 與 `reflexPose` 的較高成本，test page 在既有函式內增加只讀計時，沒有更動運算式、迴圈順序、資料 owner 或 solver state transition：
- `reflexStateUpdate` 計時 `tickReflex` 的 reflex state 更新；`reflexPoseApply` 計時兩腿 `setLegPose` 呼叫；其巢狀子階段 `reflexNormalRebuild` 包含每個 geometry 的 `computeVertexNormals` 與 `closeNormalSeam`，`reflexBoundsRebuild` 計時 `computeBoundingSphere`，`reflexJoinedNormals` 計時 `joinKnitNormals`。
- `skirtAir` 計時 `updateAir`；`skirtIntegration` 計時 skirt node 的 force／Verlet integration loop；`skirtConstraints` 計時三輪 in-place PBD links、pin application 及每輪 collision projection；`skirtQuietTail` 計時 calm-pose recovery。
- `skirtFlushMapping` 計時 simulation-to-render vertex mapping；`skirtFlushSeparation` 計時 `separatePanels`（包含其周向 separation 與 collision）；`skirtFlushNormalsBounds` 計時 skirt normals／normal seam／bounding sphere；`skirtFlushHemFacing` 與 `skirtFlushEdgeShadow` 分別計時對應 derived geometry／texture 更新。
- 子階段累加至同一 rendered RAF frame，會跨該 frame 的所有 fixed substeps 累加。子階段均巢狀於其既有 parent scope（reflex 子階段在 `reflexPose` 內，step 子階段在 `skirtStep` 內，flush 子階段在 `skirtFlush` 內）；不可將 parent 與 child 相加。只在 profiler 有 active frame 時呼叫 `performance.now()`，仍會增加少量測量成本。

WebGL counters 統計 indexed／non-indexed／range／instanced draw calls，依 TRIANGLES／TRIANGLE_STRIP／TRIANGLE_FAN 推估 triangle primitives，並量測 `bufferSubData`／typed-array `bufferData` uploads 的 calls／bytes；numeric `bufferData` allocation bytes 另列。每個被 wrapper 的 draw 與 buffer API methods 另記錄單次 CPU call duration；`glMethodCpuMs.draw`／`buffer` 是每 rendered frame 的累計值。`glApiCalls[]` 保存前 8192 筆逐次原始樣本；超出者不再保存於 timeline，但仍納入獨立的 per-method duration accumulator。故 `summary.glApiCpuMs` 的 count／mean／p50／p95／max／totalMs，以及線上保留的全程最慢 12 筆 `summary.slowestGlApiCalls`，均涵蓋錄製期間所有被 wrapper 的 draw／buffer API calls，而非只計 raw sample 前綴；`glApiRawSamplesStored`／`glApiRawSamplesDropped` 與 `glApiOverflow` 明示 timeline 保留情況。這些時間只量到被 wrapper 的 WebGL entrypoint 從 JavaScript 呼叫到返回的時間，不代表 GPU execution/completion，也不涵蓋未包裝的 GL API。Multi-draw extensions 不在 draw counter 範圍；triangle primitives 仍是估計值。

**Renderer draw attribution：**錄製期間包裝目前 Three.js renderer 的 `renderBufferDirect()`，逐次保存 CPU duration、當前 pass（`yarnShadow` 或 `sceneRender`）、object／material 名稱與型別、material side／transparency／depth-write、position／index 規模及 group 範圍；`renderCalls[]` 最多保存前 4096 筆逐次原始樣本。每個 pass 另有完整 duration accumulator，且線上保留整段 capture 最慢 16 筆，因此 `summary.renderBufferDirect.count`／`durationMs`／`byPass`／`slowest` 都涵蓋所有 intercepted calls；`rawSamplesStored`／`rawSamplesDropped` 與 `renderCallOverflow` 明示 timeline 保留情況。Wrapper 使用原 method 的 receiver／arguments／return value，若原 method 丟出例外仍會傳播。這個 scope 位於 renderer 的 CPU draw submission 內；它不包括整個 scene traversal／render-list preparation，也不是 GPU timestamp。單次 `renderBufferDirect`、內部 GL API call、外層 `renderer.render()` 是巢狀計時，不可直接相加。

每個 RAF callback 另保存 read-only `frame.interaction` snapshot：`stockingHeld`、`stockingSettling`、`skirtActive`、`skirtPinched`、`skirtPinned`、`cameraOrbit`、`pointerCaptured` 與 `keyboard`。`renderCalls[]`／`glApiCalls[]` 的 frame index 可對回該狀態，用於判斷慢呼叫發生於哪一種互動時段；這只記錄既有 state，不代表 raycast 命中後拖曳必定成功，也不更動互動路徑。

**Interaction-conditioned CPU summary（`profilerVersion=2026-12-21-substage-interaction-v1`）：**`finishReport()` 在 30 秒錄製結束後，依 rendered frame 的 callback-entry `frame.interaction` snapshot，分別對 `stockingHeld`、`stockingSettling`、`skirtActive`、`skirtPinched`、`skirtPinned`、`cameraOrbit`、`pointerCaptured`、`keyboard` 的 boolean true／false 群組產生 `summary.stageByInteraction`。每組記錄 `frameCount`、`callbackMs`、`fixedSteps` 與所有 `STAGE_NAMES` 的 mean／p50／p95／max；缺少 boolean snapshot 的 frame 計入 `unclassifiedFrameCount`，無樣本的 stage 回傳 null。這是從既有 frame／stage samples 衍生的 capture-end summary，不增加 RAF 內 `performance.now()` 呼叫、不改 stage timing scope 或 solver state transition；interaction 是 callback entry 的狀態快照，不保證整個 callback 期間狀態不變。分組後仍須檢查樣本數與實際操作軌跡，不可把 unscripted groups 當成 matched A/B workload。Parent／child timing 的巢狀規則保持不變。舊 `2026-12-21-substage-v1` JSON 沒有 `summary.stageByInteraction`，不能聲稱已被重新生成。

**GPU timer query：**query pool 容量固定為 64 個 reusable slots，配合 30 秒 capture 增加非同步結果的容納空間；若目前 WebGL2 context 支援 `EXT_disjoint_timer_query_webgl2`，profiler 以 `TIME_ELAPSED_EXT` 分別包住 `yarnShadows()` 與主場景 `renderer.render()`，並在後續 RAF 只以 `QUERY_RESULT_AVAILABLE` 檢查；只有結果 ready 才讀取 `QUERY_RESULT`。遇到 `GPU_DISJOINT_EXT` 則丟棄受影響的 pending samples。不得呼叫 `gl.finish`、同步 readback、Flush 或等待 query；結束時仍未 ready 的結果列為 pending/drop boundary，不等待它們完成。回報的 GPU elapsed time 是該 scope 所提交 GPU commands 的計時，不包含 HTML／CPU submission 時間，也不量測 Present 到實際顯示器 scan-out。若 extension 不存在，`gpuTimer.supported=false`，不能推定 GPU time。CPU renderer pass marker 即使 GPU extension 不支援仍會記錄。

每次 `gpuTimer.start()` 都會清空 `yarnShadow`／`sceneRender` 樣本陣列，並重設 dropped／disjoint／errors／skipped counters；因此同一頁面連續錄製時，每份 JSON 仍代表單次 capture。沒有這個 reset 的舊版會在同一頁面第二次及之後的錄製累加前次 GPU samples，這種報表的 GPU count／distribution 不能解讀為單次 capture；CPU frame/stage 資料不受該 GPU accumulator 影響。

**Input／picking：**window capture listener 量測 pointerdown／pointermove／pointerup／pointercancel／lostpointercapture／wheel 的三段時間：handler entry 的 `performance.now() - Event.timeStamp`（`eventTimestampAgeMs`，僅是 DOM event timestamp age estimate）、事件 dispatch 到後續 microtask 的 elapsed time，以及事件到下一個 rendered RAF callback 返回的時間。第一項不保證等同 OS queue latency／physical device timestamp；最後一項不是 OS hardware latency，也不是實際 display presentation timestamp。profiler 包裝 `THREE.Raycaster.intersectObjects()`，記錄候選 object 數、hit 數及 CPU duration；此數值涵蓋所有呼叫位置（例如 `hitCloth` 與 zoom-anchor picking）。原始 `hitCloth()` 由 `capturePointer(e)` 傳入 `e.type`，再把 pointer event type 寫入該次 Raycaster sample，避免只依賴 capture listener 的暫存事件關聯；其他 Raycaster call 仍標示 `other`。原始 `hitCloth()` 路徑另標記 nearest-hit region（skirt、hemFacing、waistband、upperBody、yoke、pelvicSaddle、briefs、hosiery、mask/cutoff rejection 或 miss），hosiery 另記 side。這是 HTML 測試頁的 hit classification，不表示 native 專案支援 skirt grabbing。事件與 raycast 原始樣本有固定筆數上限，summary 另列 overflow／未等到下一次 render 的事件。

比較不同報表須固定 viewport／DPR、camera、lighting、browser／GPU／driver 與 interaction trajectory，並查看 sample count、p50／p95／max；低樣本或背景分頁節流不可宣稱為穩態 FPS。Profiler wrapping、事件觀測、GPU query 建立與 poll 本身都會增加少量測量成本；per-draw/per-API raw samples 有固定上限，完整 summary 另保留 duration arrays 與 bounded top-K records，這些額外配置、push、排序及比較亦會增加 profiler overhead。因此同一 profiler version、同一測試條件的報表才可直接比較。

**Fixed-step HTML reference capture（test-only）：**

tests/html_test/silk_M.html 現提供兩種獨立 capture：ordinary（一般 hosiery leg patch）與 rise（hip/rise stitch patch）。兩者都由測試頁現有 hitCloth() 取得最近可見 hit，再呼叫原有 beginGrab()、targetFromVector()、release()；不另行複製 physics()、drape.step()、collision 或 derived-data 演算法。ordinary 保留固定 10×11 NDC grid，並維持原本 body-local hit 高度範圍 0.02≤y≤2.72。rise 不再沿用該稀疏螢幕格點：先從兩側 hosiery mesh 中具有效 riseIds anchor 的非退化三角形取 barycentric interior samples（sample.y > 2.72），依八個 yaw views 投影到 NDC，按 320×320 screen cells 去重並由畫面中心向外測試。每個候選仍經 hitCloth() nearest-hit query；前景 skin／briefs／其他 blocker 不會被穿透。命中後再以實際 hit face 與 barycentric anchor 預先執行 risePatch()，只有 anchor stitch 有效且 patch nodes 非空才接受，避免 capture 啟動後才因空 patch 失敗。metadata 保存 searchMethod 與 candidate／visibility／patch 計數；搜尋失敗則回報候選數、投影 cell、ray test、可見 hosiery／高位 hit 及有效 patch 數。這修正的是自動搜尋的 false negative，不變更 silk.html 的 hitCloth()、beginGrab()、risePatch() 或 solver 語意。預設場景重設為 wardrobe index 0、120D、elastic 65、wind enabled，並在 capture 期間暫時覆寫 prefers-reduced-motion 的模擬差異為標準 motion，原始偏好仍寫入 metadata。

`animate()` 在 capture 期間由 harness 提供明確的 `fixedDtSeconds=1/90`，以及當步 `fixedWindTimeSeconds=(stepIndex + 1) / 90`。不得再以 `windEpoch + n×1/90×1000` 產生絕對 timestamp，再由 `(ms-lastClock)/1000` 反推 reference `dt`：IEEE-754 rounding 可能使相減結果略小於 `1/90`；當 accumulator 從 0 開始時，原始嚴格條件 `accumulator >= step` 便會在該 frame 執行 0 個 substep。Harness 直接提供與 solver `step=1/90` 相同的浮點值；capture mode 將指定的 wind step time 直接傳給 `drape.step()`，並略過一般 idle-RAF gate，確保每個 harness frame 都執行更新。每步驗證 `fixedSteps===1`、`displayDtSeconds===STEP_SECONDS`、`accumulatorSeconds===0` 及 wind time 正確；JSON `meta.clockMode` 記錄此 clock contract，repeatability utility 也把它列為相容性欄位，拒絕缺少或不同 clock mode 的舊資料。一般 RAF 執行時仍沿用 `(ms-lastClock)/1000`、display-time wind clock、idle gate 與原本嚴格 accumulator 條件；沒有加入 epsilon 或修改 solver gate。這是 `silk_M.html` test-only clock adapter，不修改 authoritative `silk.html` 的時鐘或物理語意。

單步更新順序仍為：`dressHull.clear()` → `physics(step)` → `drape.step(...)` → `drape.flush()`／derived data → render。輸入軌跡前 45 個 frame 執行固定 world-space delta（由測試頁實際 `targetFromVector()` 路徑套用），step index 45 呼叫 `release()`，其後 104 個 frame 觀察 release settling。Capture 暫停一般 RAF callback 的 solver 執行，只允許 harness 手動執行 150 個 timestamp；完成後恢復正常 RAF 排程。

**Initial drape wind-state normalization（V2 capture contract）：**

`drape.reset()` 會把 `position`／`previous` 設為 `calmPose` 並將 `awake` 清零，但依 HTML 原函式不重設 `windX`、`windZ`、`lastGust`、`airSpeed`、`flowDelay` 或 `exposure`。測試頁持續運作時，這些 wind-derived 欄位可能已由一般 display clock 推進；若在固定 wind clock 啟動前直接 `captureState(true)`，ambient page time 便會被誤存成 `initial.drape`，即使後續 150 個 fixed steps 已使用明確 `(stepIndex+1)/90`。

`silk_M.html` 因而只在 test-only drape object 暴露 `prepareReferenceWind(time, strength)`，其內容僅呼叫原有 `updateAir()`。`runCapture()` 在 initial snapshot 前，以第一步的 `STEP_SECONDS` 與固定 `strength=1` 預先計算 wind-derived arrays，再保存 initial state；並檢查 `lastGust`、`airSpeed`、`flowDelay`、`exposure` 的基本一致性。這次 pre-evaluation 不執行 `step()`、Verlet integration、PBD constraints、collision、`awake` transition 或 `flush()`；第一個實際 substep 仍用完全相同的 wind time／strength 呼叫原 `updateAir()`，之後再按原順序執行 solver。authoritative `silk.html` 與正常 RAF 路徑均不修改。

V2 metadata 新增 `windInitialization='pre-evaluated-first-fixed-step-before-initial-snapshot'` 與 `initialWindTimeSeconds=1/90`；repeatability utility 將兩欄列入 compatibility keys，並要求 V2 capture 符合該 contract。先前未正規化的 V2 JSON 缺少這些欄位，會被拒絕，不得與新 V2 capture 混比。V1 reader 保持原格式相容性；V1／V2 本來即不可混比。此修正只處理 initial snapshot 的環境時間污染，仍須實際重跑 ordinary／rise，不能從 synthetic test 推定 Chrome capture 已通過。

Initial snapshot 保存 patch topology／neighbor／copy 關係、腿部 rest／calmRest／pose／collider 資料、dress-hull radii／hanging／contact、drape rest／calm pose／exposure／constraint／render mapping，以及 skirt／hem／edge-shadow 初值。V2 每個 fixed substep 仍保存全部 solver 動態狀態：stocking 每個 patch node 的 displacement／velocity／previous position（8 個 Float32）、grab 的 anchorIndex／anchorRest／contactNode／held／releaseLift／target／origin、tension、leg pose／collider centers、reflex／swing／body matrix、contact-hull sparse field，以及 drape 的 position／previous／airSpeed／flowDelay／exposure／wind／awake 狀態。Topology、rest values、constraint links、render-to-simulation mapping 與其它固定資料只在 initial 保存一次。

為避免 150 次重複序列化大 mesh，V2 將 hosiery patch 的 position／normal／stretch／stitch-copy outputs，以及 skirt render position／normal、hem-facing position／normal、edge-shadow pixels，改為只在 step indices 0、44、45、46、74、119、132、133、149 保存完整 derived checkpoints；initial 仍保存完整起始幾何。這 9 點涵蓋首次更新、拖曳末段、release、release 後第一步、settling 中段，以及 patch park 前一個有效 frame（step 132）與觸發 park 後的 frame（step 133）；150 個 fixed substeps 本身沒有減少，也沒有抽樣或跳過 simulation state。V2 的 schemaVersion=2、captureLayout、derivedCheckpointIndices 會明確標示此格式，並在下載狀態顯示原始 JSON 與 gzip 大小。

這是一項有意識的輸出覆蓋取捨：V2 仍可逐步比較完整 solver/contact/drape 動態 state，但完整 render-derived arrays 不再逐步保存，而是在上述 checkpoints 比較。原 IMPLEMENT_PLAN.md §8.1 的「每一步 render vertex」要求尚未因此視為完成；若 native acceptance 證明需要每步 render vertex oracle，仍須增加不重複靜態資料的 streaming／binary trajectory export，或恢復 per-step render output。不得僅憑 9 個 checkpoints 宣稱 Stage 5 已 freeze。Typed arrays 以 little-endian base64 編碼；優先輸出 gzip JSON，瀏覽器不支援 CompressionStream 時輸出未壓縮 JSON。檔案 metadata 帶有 authoritative silk.html blob SHA 與本 test-page base blob SHA，便於追溯來源版本。

此工具只直接呼叫現有 high-level HTML input functions，不派送 DOM PointerEvent，也不代表 Win32 pointer／capture／focus／Alt+Tab input integration 已獲驗證。輸出明確設定 `comparisonReady=false`、`tolerances=null`：它是待重複性驗證的 reference capture 候選資料，不是已接受的 golden baseline。仍須在相同環境重複 ordinary／rise capture、比較可重現性、決定每個 state field 的容許誤差，並接入 native regression，Stage 5 才能 freeze；不可用這個 exporter 的存在代替上述驗收。


**V3 per-step derived-render reference（2026-12-22）：**

V2 將完整 derived render arrays 限定在九個 checkpoint，未滿足 IMPLEMENT_PLAN §8.1 每一步 render vertex 的資料要求。為保留 150 個 fixed steps 的完整 render oracle，又避免把數百 MB JSON／typed-array payload 全部累積在記憶體，tests/html_test/silk_M.html 新增 schemaVersion=3 的 JSON Lines（JSONL）capture。輸出由一行 header 加 150 行 frame 組成；meta.captureFormat='json-lines'、captureLayout='dynamic-solver-state-and-derived-render-state-every-step'、derivedFrameCount=150 與完整 derivedCheckpointIndices=[0..149] 明確標記格式。V1／V2 的單一 JSON 格式不會被改寫或冒充為 V3。

每個 fixed step 除保留 V2 的 stocking patch node/copy dynamic state、leg pose／collider centers、reflex、swing、body matrix、sparse contact field 及完整 drape dynamic arrays，亦逐步輸出：
- 兩側 hosiery cloth mesh 的 position／normal／stretch，以及對應 skin mesh 的 position／normal。
- 活動 stocking patch 的 node／canonical-copy position、normal、stretch derived outputs。
- skirt render position／normal、hem-facing position／normal 與 edge-shadow pixels。

Initial header 另保存兩腿 cloth／skin 的 static topology／index、rest／calm pose、restWale／riseWeave、stretch、collider 與起始 render arrays，以及 skirt／hem render mesh 的 static index buffers。V3 的 `initial.skirtRenderIndex` 與 `initial.hemFacingIndex` 是唯一的 skirt／hem index owners；frame 的 `derivedCheckpoint` 只保存每步變化的 positions／normals／edge-shadow pixels，不得重複保存 static indices。Comparator 會驗證兩組 index descriptor、triangle-list 長度及每個 index 均小於對應 position array 的 vertex count，並拒絕 frame 內出現重複 static indices。這使 initial topology 可供 150 個 frame 共用，避免將相同 index buffers 再序列化 150 次。上述資料直接讀取既有 geometry／solver owners，不另建 solver 或重算 derived data。captureFrame() 在該次原始 animate()／render callback 完成時複製 arrays；JSON.stringify、UTF-8 encoding 與檔案寫入由 capture loop 在該 callback 返回後逐行執行，下一 fixed step 開始前完成，不插入 physics()、drape.step()、drape.flush() 或 render pass 的內部呼叫順序。若頁面支援 CompressionStream('gzip')，以 .jsonl.gz 寫入；否則直接 .jsonl。只保留目前 header／frame 的暫存序列化資料，不保存 150-frame aggregate。

tests/html_test/reference_repeatability.html 新增 V3 JSONL／gzip streaming reader：先驗證 header、source／test-page blob SHA、browser／viewport、scenario／pick、clock／wind／input contract 與 initial topology，再逐對讀取兩份檔案的 150 個 frame，檢查 per-frame dynamic／derived layouts、typed-array type／length，並逐欄比較所有 numeric arrays；最後檢查兩份檔案均恰有 150 frames。Comparator 保留 V1／V2 full-JSON reader，V3 必須與 V3 配對，不可跨 schema 混比。比較器只保留當前兩個 frame 與累積 metrics，不載入整份 JSONL；仍不自動選擇 tolerances 或宣告 native equivalence。

V3 讓 HTML oracle candidate 具備每一步的 render-derived output coverage；capture metadata 仍保持 comparisonReady=false、tolerances=null。2026-12-22 已提交 ordinary 與 rise 的 V3 paired-comparison 摘要，兩者均完成 header／150-frame streaming comparison，且各自所有數值完全相同；當前結果及限制見 WORK_STATUS.md。這完成同一 scenario 內的 HTML capture repeatability gate，但不構成 accepted golden、native equivalence 或 Stage 5 freeze。原始 JSONL／JSONL.GZ capture pairs 尚未提交到 repository，因此 native decoder／per-field comparator 仍不能從目前 branch 取得完整輸入；仍須取得原始檔、建立 per-field tolerances 並接入 native regression。

**Per-run frame index ownership（2026-12-22）：**V3 exporter 的 `runCapture(kind)` 在每次 capture invocation 內宣告 `let nextFrameIndex=0`；`silkReferenceCapture.afterFrame` closure 只讀寫這個 invocation-local counter。Callback 先驗證恰好一個 fixed step、精確的 `1/90` display dt、零 accumulator remainder 及預期 wind time，再以當前 counter 建立 0-based frame，完成 snapshot 後才遞增。外層 150-step loop 另驗證 counter 等於 `i+1` 且 frame.stepIndex 等於 `i`。每次 ordinary／rise capture 都重新建立 counter，避免 retry 或前一次失敗後沿用舊索引。若漏掉此 lexical declaration，第一個 `afterFrame` callback 會因未定義識別字觸發 `ReferenceError`，既有 catch path 隨即 abort 未完成 JSONL 檔案；本次修正只補足 test harness 的計數器 ownership，不改 simulation clock、fixed-step trajectory 或 solver。


**HTML capture repeatability utility：**tests/html_test/reference_repeatability.html 是與 silk_M.html 分離的 test-only 工具。V1／V2 使用者選取同一 scenario 的兩份 .json／.json.gz；V3 選取兩份 .jsonl／.jsonl.gz。各格式不得互相比較。工具先驗證 schema、source／test-page blob SHA、browser／platform／DPR／viewport、固定 120D／elastic 65／default-skirt overrides、wind、picked surface、picker searchMethod／rise searchDiagnostics（rise 須有 validRisePatches>0；ordinary 不帶 rise diagnostics）、150 個 1/90 s frames、clockMode=explicit-fixed-dt-and-step-wind-time、45-step drag／release boundary 及 per-frame clock。V2／V3 另驗證 first-fixed-step wind initialization；V2 驗證九個 derived checkpoints，V3 驗證 150 個 derived frames、initial leg static topology／arrays 與每步 hosiery／skin／skirt／hem／edge render arrays。缺少 contract、layout 不符或 type／length 錯誤時停止比較，避免將不同初始 hit 或不同執行條件混為 repeatability evidence。

V1（schemaVersion=1）與 V2（schemaVersion=2）仍以舊 single-JSON path 解碼後比較 initial state、全部 150 個 dynamic frames 及 V2 derived checkpoints；V3（schemaVersion=3）採逐行 streaming reader，先讀取並比較 header／initial state，再同時讀取 A／B 的相應 frame，解碼 little-endian base64 typed arrays，逐欄位輸出 sample count、exact-value count、typed-array byte-equal count、maximum absolute／relative difference、first differing index，以及 structural／categorical mismatch，並檢查恰有 150 frames、無多餘資料。V3 同時支援 gzip DecompressionStream；此路徑不把兩份完整 JSONL materialize 到記憶體。V1／V2／V3 因 schemaVersion／format 不同不可混比。此工具只檢查 HTML captures 的 repeatability；不自動選擇 tolerances、不產生 accepted goldens、不比較 native state、不接入 native regression，也不會將 comparisonReady=false 的資料提升為 accepted baseline。ordinary／rise 的 V3 paired comparisons 已有摘要結果（見 WORK_STATUS.md）；剩餘工作是保留可供 native importer 讀取的原始 JSONL／JSONL.GZ、建立經論證的 per-field tolerances、native decoder／comparator 並接入 regression，才可完成 Stage 5。

此 comparator 位於獨立 HTML，不會載入或執行 silk_M.html／silk.html，因此本身不進入 profiler、RAF、solver、renderer 或 native app 的 runtime path。V3 paired-comparison 已有 target-capture 結果摘要；但原始 JSONL／JSONL.GZ 未提交在 repository，不能由摘要重建 native regression input。synthetic fixtures 與 syntax parsing 仍不可替代真實 native-vs-HTML comparison。

**JSON 檔案輸出位置：**效能 profiler 與 fixed-step reference capture 共用 window.__silkTestOutputDirectory。第一次按下 capture 按鈕時，透過 showDirectoryPicker({mode:'readwrite'}) 要求使用者選擇輸出資料夾；請選擇 tests/html_test（即本 HTML 所在資料夾）。同一頁面工作階段共用 FileSystemDirectoryHandle；重新載入頁面後須再次選取。Profiler 維持既有 capture-end JSON／gzip 寫檔流程。V3 reference capture 則建立帶 timestamp 的 .jsonl.gz（支援 CompressionStream 時）或 .jsonl 檔案，先寫一行 header，再於每個 animate() callback 返回後、下一 fixed step 開始前寫入一行 frame；gzip path 以 CompressionStream／DecompressionStream 串流處理，避免建立整份報表 Blob 或同時保留 150 個 frames。Capture status 的 `rawBytes` 是 UTF-8 未壓縮 JSONL bytes，`storedBytes` 是實際送入 FileSystemWritableFileStream 的輸出 bytes；gzip 模式下兩者不同是壓縮結果，不是 stream truncation 指標。這些序列化及檔案 I/O 不在 physics()、drape.step()、drape.flush() 或 render pass 內執行，但寫入耗時會延長 reference capture 的步間隔；它不改變固定 dt=1/90、wind time、solver input 或 update order。檔案寫入失敗時會 abort 未完成檔案並將 capture 標示為失敗，不會顯示成功或把部分 JSONL 當成完整資料；使用者須重新執行 capture。若 API 不可用、權限被拒或使用者取消選取，capture 不會開始或會明確回報未儲存。選取資料夾須由使用者操作觸發，並要求 read/write 權限；參考 [Chrome Developers — The File System Access API: simplifying access to local files（Pete LePage、Thomas Steiner，2024-08-19）](https://developer.chrome.com/docs/capabilities/web-apis/file-system-access?hl=en)。

**HTML capture 的驗收定位修正（2026-12-22）：**本節記錄的 V1／V2／V3 exporter、comparator、schema 與 historical Stage 5 references，均屬 legacy HTML capture／repeatability／source-compatibility 工具。V3 ordinary／rise paired summaries 證明各 scenario 的 HTML initial + 150 frames 可重複，不證明 native equivalence 或 physical validity。完整 raw captures、native importer 與逐欄 HTML parity regression 只有在明確需要舊行為相容性時才排程；它們不再是新 constitutive model、target CPU reference 或 material shader design 的前置 gate。新模型 acceptance 依 HOSIERY_PHYSICS_ROADMAP.md 及 IMPLEMENT_PLAN.md §§1、8、12、13 執行。

## 11. 本文件未宣稱的事項

本文件中的函式契約、source-integration 描述與 regression 設計，必須分別解讀；「有 API／有測試 source」不等同「已在目標平台執行」，使用者視覺 smoke report 亦不等同逐材質 pixel equivalence。

最新 build／runtime PASS、人工 log 的數字、source commit 覆蓋範圍及未完成 acceptance，只在 `WORK_STATUS.md` 維護；逐次實作原因、impact review 與歷史 snapshots 只在 `WORK_LOG.md` 保存。本文件不複製測試數字，也不以歷史 appendix 充當目前狀態。

## 12. 來源與定位

- [silk.html — textile generation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38342-L38600)
- [silk.html — material/shader](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38601-L39103)
- [silk.html — profile and geometry](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L39886)
- [silk.html — briefs and skirt geometry](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39887-L40920)
- [silk.html — skirt drape](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40922-L41348)
- [silk.html — camera/picking/input](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L41749-L42783)
- [silk.html — collision/physics](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43033-L43324)
- [silk.html — strain/animation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43325-L43895)
- [silk.html — yarn shadow pass](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L41457-L41555)
- [本 branch SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)
- [foundation branch 原始 SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)
- [本 branch HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md)
- [foundation source HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)
- [foundation jobs.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/jobs.c#L1-L159)
- [foundation scene.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/scene.c#L104-L181)
- [foundation resources.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/resources.c#L115-L371)
- [foundation wool.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/wool.c#L1-L209)
- [foundation skirt render-flush partitions](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/skirt.c#L771-L830)
- [foundation solid／skin HLSL](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/solid.hlsl)
- [foundation stocking VS／PS HLSL](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/stocking.hlsl)
- [foundation skirt／hem／waistband／pile HLSL](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/skirt.hlsl)
- [foundation cloth compute HLSL](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl)

上述 src/*.c 與 shaders/*.hlsl 連結皆是 foundation branch 的實際參考實作；native-d3d11-dev 目前仍是規格與 silk.html source branch，不能把這些檔案描述成 dev branch 已有功能。
- [foundation branch Reference IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)
- [HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)

### 12.1 本次分區細化的原始碼定位

- [骨盆、腿部、arch offsets、tights geometry 與 rise stitches](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L39886)
- [Saddle、pelvicSaddle、modalBriefs、dressHull 與 skirt support](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39887-L40920)
- [Leg radial collision、face correction、fixed-step stocking physics 與 contact deposit](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43033-L43324)
- [Pose/reflex、leg pose、stretch attributes 與 animation ordering](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43325-L43895)
- [函式級幾何與衣料模型](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md#L821-L1302)
- [foundation branch native geometry/stitch/compute 參考](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md#L116-L442)

以上 `silk.html` 才是本 branch 的原始行為依據；foundation 的 `src/*.c` 與 `shaders/*.hlsl` 僅用於核對 native data layout、拓樸與候選 GPU pass，不代表 dev branch 已有其實作。

## 13. 歷史變更紀錄

日期化 source slices、設計取捨、遞迴影響檢查與當時驗證界線已集中移至 [WORK_LOG.md](WORK_LOG.md)。本文件 §§0–12 僅保留可持續引用的函式、資料 owner、演算法、資源生命週期、錯誤與 acceptance 契約；目前完成狀態以 [WORK_STATUS.md](WORK_STATUS.md) 為準。

