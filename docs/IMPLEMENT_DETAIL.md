# Native D3D11 逐函式實作規格

狀態：**規格與實作狀態文件；各節須依目前標示區分已落地 source 與待實作契約。**  
目標 branch：`native-d3d11-dev`；起始來源為 `main`。  
本文件定義預期函式責任、輸入輸出、資料擁有權、錯誤路徑及驗收條件。實作前仍須在相關函式工作項目中重讀 `SILK_REF.md` 對應段落與 `silk.html` 原始碼。

## 0. 共通契約

### 0.1 語意來源

- 本專案要求優先於 HTML；HTML 的原始功能若與固定 scope 不同，按本文件明列的專案覆寫執行。
- `SILK_REF.md` 保存完整幾何與 solver 公式。此處只列實作時必須掌握的函式契約與依賴，不以函式名稱相似當成等價證據。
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
| 0. 規格／source audit | §§0.1–0.3、§12；原始函式及 HTML anchor 以 SILK_REF 對應段落為準 |
| 1. Build／platform skeleton | §§1、2.1–2.3、7.3–7.5、9–10 |
| 2. Static scene／CPU geometry | §§2.5–2.7、3.1–3.11、7.1.1–7.2.1 |
| 3A. Renderer baseline | §§7.1–7.10 |
| 3B. Camera／interaction／CPU reference | §§4.1–4.11、6 |
| 4. Skirt／fixed-step integration | §§4.11、5.1–5.7、8–8.2（逐函式 call schedule） |
| 5. Correctness baseline freeze | §§4–8、10 |
| 6–8. Profiling／optimization／candidate acceptance | §§2.6–2.7、7.3、7.11.1–7.11.9、8–8.2、10 |
| 9. Release | §§9–10 |

若 Plan 階段與單一函式細節看似衝突，先回到本 branch `silk.html` 與 `SILK_REF.md` 核實來源語意，再依 WORK_PROMPT 的優先序修正；foundation branch 的 native code 只可用於對照資料布局、排程或測試經驗。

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
- Query 初始化失敗會停用 GPU profiler、保留 renderer；查詢錯誤停用後續 poll；Release 不建立 query objects，也不執行 profiler callbacks。此為 source integration，尚待目標 UCRT64 build／實機執行。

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

`tests/jobs_test.c` 對 pool 未初始化時的 serial fallback、32771（partition remainder 2）與 32770（remainder 1）範圍覆蓋、callback failure 時的 completion barrier、shutdown 後 fallback 作逐元素 atomic visit-count 檢查。測試已納入 `make test`，但目前尚未在目標 UCRT64 執行。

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

此 owner **不等於完整 runtime scene**：目前只新增 cropped torso yoke／abdomen skin，並非完整 upper-body／full-body skin。Camera／current-position hosiery picking、ordinary／rise patch builders、Win32 drag target、CPU stocking solver／release settling、stocking contact→skirt fixed-step、post-substep derived-data 與 D3D11 opaque diagnostic renderer 已有 source connection；本輪再新增 skirt dirty flush 與 dynamic outer／hem VBs。Body pull-swing 與 display-frame reflex／bilateral leg-pose 已 source-integrated，尚待目標 build／test／runtime；body world transform 尚未接線；skirt outer／hem blocker picker 已讀 simulation-owned dynamic render meshes，waistband 與 body／briefs／saddle 仍讀 rest geometry；正式 material／transparent draw passes 與 GPU edge-shadow consumer 尚未建立。Completeness validation 只涵蓋 CPU owners，renderer resource validation 另由 renderer 建立時執行。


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
- `joined_stitch_count` 對應 copies 數大於一的 nodes。建圖成功時會先完成所有配置及 face references，再對 joined nodes 累加 incident triangles 的未正規化 cross products、正規化一次並寫回每個 copy；零向量和回傳零 normal。`silk_geometry_update_rise_stitch_normals` 接收 caller 提供的目前 positions／normal arrays，因此可在先完成 chart-local normal 計算後覆寫 joined-copy slots；失敗不部分寫入 normals。Graph build 的 output 必須零初始化或先 destroy；所有失敗路徑保留 caller graph 與 mesh normals。已在 `tests/math_test.c` 新增 graph-specific fixtures，涵蓋 source-order IDs／quantized cross-chart copies、invalid IDs、CSR offsets/counts、undirected unique adjacency、incident-face corner order（包含重複 corner 及第二輪仍收集首頂點低於 1.95 的 faces）、rest／current joined normals、unjoined-normal preservation、invalid-input failure atomicity 與 destroy；**本次尚未執行編譯或測試，故 fixtures 尚未驗證**。此程式仍未接入 scene／solver。
- Hosiery rest-chart／stitch slice 不建立 current/base solver state、riseWeave、briefs、colliders 或 renderer integration；獨立 pelvic saddle builder 見 §3.5。Stitch graph 的存在不代表 rise patch 已可執行。不得用直接 weld vertices 取代分離的 UV/render copies 與 physical stitch identity。

### 3.5 `silk_geometry_build_pelvic_saddle_mesh`／briefs／skirt

`silk_geometry_build_pelvic_saddle_mesh` 已建立獨立共享支撐面，輸出使用 `SilkGeometryMesh.side=0`。拓樸為 16 columns × 50 rows、867 vertices、4,800 indices；section 取樣順序、反轉後的 grid winding、area-weighted normals、column-edge normal seam 與 bounds 依本 branch `silk.html` 的 `pelvicSaddle`／`grid`／`closeNormalSeam` 路徑。它讀取 profile、arch lookup 與 tights course map，不併入兩側 hosiery charts 或 modalBriefs。新增 saddle fixtures 涵蓋拓樸、來源 rail／floor junctions、winding、normal seam、bounds、invalid／occupied output preservation 與 destroy；UCRT debug／release 各以 364,586 assertions 通過，PE import audit 亦通過。此 builder 尚未接入 scene；數值與索引契約以 SILK_REF §14.5.1 為準。

`silk_geometry_sample_briefs_surface` 與 private fitted-triangle／pelvic samplers 提供單點 fitted-surface evaluator；其來源取樣順序、skin grid diagonal、barycentric position/normal、welded-normal x-fade、course-height inversion、edge ease、knit relief 與 inguinal recess 依 `modalBriefs.surface` 保留。公開 evaluator 仍只接受 panel azimuth 範圍，private path 另允許取樣 under-seat arc，供 mesh builder 使用。

`silk_geometry_build_briefs_mesh` 現已建立獨立 `SilkGeometryMesh.side=0` owner。它依來源 leg-opening landmark subdivision 建立左右各 64 個高度 intervals（65 rows）與 252 個 angular intervals（253 columns），並產生 fitted panels、pelvic-saddle sew rows、under-seat bridge、waist／leg turned-edge bindings、UV／indices、area-weighted triangle normals、join-normal blending、panel spatial normal smoothing 與 bounds。角度／高度 subdivision 先將 native float landmark 還原為來源 decimal precision，再執行來源 double-precision division／`ceil`，避免浮點表示改變 source tessellation。Builder 使用 temporary mesh，所有輸入、配置、索引及最終資料檢查成功後才交付 owner；失敗路徑釋放 partial allocations 並保留 caller output。

`silk_test_geometry_briefs_surface` 與新加入的 `silk_test_geometry_briefs_mesh` 均已登錄 test runner；後者檢查 owner／side、panel fitting reference、UV step、panel／join indices、determinism、finite position／normal／UV、bounds、index ranges、invalid input 與 output preservation。**本次新增的 builder 及其 regression fixtures 尚未執行編譯或測試**，因此目前只能確認程式與 fixtures 已寫入 branch，不能標示為通過。

短裙仍使用 `fittedPleat` 建 default rest mesh；保留 sector/fold phase、hip curve、panel sag、support hull、waist fit、hem balance 及 layer separation 的來源順序。不可為了簡化而把短裙替換成圓柱裙或平面裙。

短裙 render mesh 與較低解析 simulation mesh 分離；每個 render vertex 保存四個 simulation node ids 和 bilinear weights。skirt pile layer沿 normal 偏移約 0.0048 model units。hem facing、waistband 及 edge shadow 是獨立 render dependencies。

Native static diagnostic pass 的 opaque 提交順序為 skirt → hem-facing → waistband，作為 silk.html material creation／opaque material-id 排序的 source-parity 對照。三者均啟用 depth write，DepthFunc 為 LESS_EQUAL；此順序可能影響共面像素的最後寫入者，但不構成 skirt／hosiery 幾何無穿透的證明。使用者回報排序調整後畫面與前次完全相同，因此不得把它標示為穿出問題的修正。此排序只作用於 renderer 的 debug mesh array；`silk_renderer_pick_surface()` 直接依 scene geometry fields 執行 picking，不讀取該 array，因此 pick surface enum、tie handling 與 nearest-hit traversal 順序不變。

**Skirt waist cut-edge 驗證限制（2026-12-19）：**實際接縫是 `SilkSkirtRestGeometry.render_mesh` row 36 與 `waistband_mesh` row 0。兩者 row coordinates 在 HTML 與 C 都是直接複製／回傳同一 cut edge；577 個逐點相等及 576 個 segment vector 相等只驗證共享邊，不是獨立的 intersection test。原 seam clearance assertion 取樣離散 `SilkSkirtCollisionHull`，而該 hull 由固定高度的 briefs／hosiery triangle sections rasterize 至 polar grid 後再 bilinear sample，不能單獨證明原始三角面支撐沒有被低估。foldDepth normalization 雖符合 HTML，但在 skirt top row (v=1) 時 `pleating=0` 且 `drop=0`，不影響 waist cut edge。

`tests/math_test.c` 原有 radial triangle diagnostic 僅檢查 row 36 的 577 個頂點與 576 個相鄰 seam segment 中點，共 1,153 個 samples；它從 hull radial center 沿水平徑向射線，對 torso yoke／abdomen、雙腿 skin、pelvic saddle、briefs 與雙側 stocking 的原始 indexed triangles 執行 two-sided Möller–Trumbore query。同高度共面三角形另以 x/z 投影邊線求交，並保留 ray／triangle hit、miss、parallel、coplanar fixtures。

目前 `tests/compile.log` 的目標 UCRT64 Debug／Release 記錄仍是前一版測試程式：兩種 build 各有 2,973,559 assertions PASS，裙身 rows 30–36 診斷為 samples=35719、hits=35719、misses=0、candidate_triangles=51640759、min_clearance=0.00567703593（row=33、column=235、skirt_triangle=38486、underlay=stocking_right triangle=33025）、max_penetration=0、max_hull_underestimate=0。Debug／Release 均記錄此結果；這是修改前 source 的離散三角形取樣基線，不是本輪 flush regression。

本次已將 `tests/math_test.c` 的 diagnostic 擴至 skirt render rows 30–36：七列逐一取樣 vertices 與水平 edge midpoints，共 8,071 點；六個 row bands 的每個實際 indexed triangle 再取 centroid 及三個內部 barycentric points，共 27,648 點，合計預期 35,719 samples。底層八組 mesh triangle 先按其 y interval 建立 128 個 buckets，query 時仍以原始 triangle y bounds 精確複核；另在 rows 30–36 各選 10 個 columns（共 70 條 reference rays），將 bucket query 的 candidate count、support radius、underlay mesh／triangle 與 exhaustive triangle scan 比對，避免索引漏列造成假陰性。診斷輸出最小 radial clearance、最大 penetration、hull support underestimate，並定位 skirt row／column／triangle、sample 類型／序號／座標及 underlay mesh／triangle。此變更只擴充 test-side measurement，沒有改動 skirt rest geometry、collision hull、renderer 或 shader。**驗證紀錄：**目前 tests/compile.log 的 Debug／Release 均已執行 35,719-point diagnostic 並記錄 35,719 hits／0 misses；math_test 各 2,973,559 assertions。70-ray bucket／exhaustive 比對由 regression source 執行，但 compile log 沒有獨立列印該 fixture 的摘要。此結果仍只代表離散樣本與測試涵蓋，不是連續曲面或 GPU rasterization 的完整證明；且 log 早於本輪新增的 skirt flush source。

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

`silk_scene_validate_stocking` 現在對每個 vertex 檢查：rest position finite；rest normal 與 rest wale 為 finite unit-or-zero vectors；UV 的兩個分量皆 finite 且落在 [0,1]；stretch finite 且非負；所有 indices 均在 vertex range。`silk_scene_is_unit_or_zero_vec3` 以 double 累加 length-squared，接受 length-squared ≤ 1e-12 的零向量（保留退化 chart 的合法輸出），或與 1 的差不超過 1e-3 的單位向量。這個檢查是目前 CPU mesh 的 renderer-input precondition，不代表 UV／wale／stretch 已上傳 GPU 或正式 shader ABI 已完成。`silk_test_scene_geometry_owner` 新增四項 malformed-data checks：UV < 0、非單位 rest wale、非單位 rest normal、負 stretch；每次都在 validation 後恢復原始 owner buffer。新增 assertions 尚未反映於人工 compile.log，需在目標 UCRT64 重跑 regression。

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
- Native 已有 §3.5 所述的 fitted-surface evaluator 與完整 briefs mesh builder；但 builder 尚未接入 scene、renderer、picking 或 `dressHull`，且本次新增 fixtures 尚未執行。因此目前不能宣稱整體 briefs pipeline 已通過驗收或已可在畫面中 draw／pick／提供 liner triangles。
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
- Earlier tests/compile.log snapshot 曾記錄 Debug／Release 各 2,973,559 assertions PASS，以及 rows 30–36 共 35,719 samples、35,719 hits、0 misses、min clearance 0.00567703593、max penetration 0 與 max hull underestimate 0。這是舊 baseline，已由 WORK_STATUS §29 所列較新的 3,258,511-assertion snapshot 取代；兩者均早於 body-transform integration／本次 include 修正，不得視為目前 source PASS。

正式場景的 11 個 hit-test scene slots 仍以 ray distance 選出唯一 nearest surface，不得穿透前景去選後方絲襪。Nearest STOCKING 才能建立 hosiery patch；nearest skirt／waistband／hem-facing 分類為 `SKIRT`，目前消耗左鍵等待 release；nearest torso／leg skin／saddle／briefs 等其他場景 surface 分類為 `OTHER`，依本輪控制要求視為絲襪／裙子區域之外而啟動 camera orbit；`NONE/NONE` 的空白背景亦啟動 orbit。`OTHER` 的 orbit 是明確的 input mapping，不代表 picker 將該 surface 誤認為背景，也不代表對該 mesh 執行穿透 picking。裙子 hit 不得映射到 stocking solver；待裙子拖拉功能實作時，需新增獨立 state、drag data、solver handoff 與 release lifecycle。

**目前功能界線：**ordinary builder 只接受 `0.02 <= pick.position.y <= 2.72` 的腿段；低於 0.02 的 ankle-end hit 依來源規則忽略；高於 2.72 的 hit 交由 canonical rise-stitch BFS patch。Topology、原始 pick 與 SilkStockingDrag 由 SilkApp.stocking_interaction 持有。Button-down 當刻正規化的 camera forward 是 world-space drag-plane normal，之後不隨 camera 更新。`silk_renderer_build_pointer_ray` 先在 world space 建立 orthographic ray；picker 再依目前 `SilkBodyTransform` inverse-transform 成 body-local ray 與 CPU mesh 相交，`SilkRendererPick.position` 仍為 body-local。`silk_renderer_intersect_ray_plane` 以 double intermediate 求 world-space forward-ray intersection；平行、退化或交點在 camera 後方時失敗且不改寫輸出。`silk_stocking_update_drag_target` 保存 raw delta／tension，將平面內位移依 no-tear project override 限制至 0.918 model units，再套 bounded-length depth offset 並 inverse-transform 為 body-local solver target。`silk_main_update_body_transform` 在 fixed-step batch、post-substep derived data 與 dynamic VB uploads 後、renderer draw 前更新共享 transform；CPU geometry／solver／collider／patch ownership 仍維持 body-local。Current-state hosiery／skirt picking、CPU stocking physics／release settling、derived-data 與 dynamic VBs 均已 source-integrated；picker 仍為逐 triangle CPU scan，未建立 BVH/refit。任何未來 BVH/refit 均須與 reference 比較 hit distance、surface、triangle 與 barycentric。

### 4.2 `silk_stocking_build_leg_patch`

**目前已建立 topology-only builder：**`src/stocking.h`／`src/stocking.c` 提供 `silk_stocking_build_leg_patch` 與 `silk_stocking_destroy_patch`。輸入 initialized profiles、對應 side 的 `SilkStockingMesh`、`SILK_RENDERER_PICK_DISPOSITION_STOCKING` 的 `SilkRendererPick`；驗證 hit triangle、indices、barycentric、UV、position 一致，再依 SILK_REF §14.7.2 建立 ordinary patch 的橢圓支撐區域。實作包含 `reach=min(0.68,2.6*radius)`、U=128/V=140 chart、U seam wrap、row 1…139 範圍、saddle cut exclusion、`(1-d)^2.35` node weight、`(1-d)^1.35` load weight、rest normal、zero displacement／velocity、四向 local neighbor indices、完整 quad 的 xyz-component contact-face offsets，以及 `3*(centerY*(U+1)+centerX)` anchor offset。所有 arrays 由 patch 擁有；建立採 temporary aggregate，失敗不改寫 destination，destroy 可重複呼叫。Regression source 檢查 seam-wrap neighbor、node/load weights、neighbor ranges、contact-face component offsets、anchor component offset、saddle cut row exclusion、low-end y<0.02 rejection、rise-height y>2.72 rejection、side mismatch、invalid input／occupied destination transactionality 與 idempotent destroy。既有 UCRT64 Debug／Release math_test log 曾涵蓋當時的 ordinary／rise topology regressions；該人工紀錄不涵蓋本輪新加的 Win32／app lifecycle。

### 4.3 `silk_stocking_build_rise_patch`

**已建立 topology-only builder，現已接入 static pick path：**`src/stocking.h`／`src/stocking.c` 提供 `silk_stocking_build_rise_patch` 與 `silk_stocking_destroy_rise_patch`。輸入 canonical `SilkRiseStitchGraph`、依序為 side=-1／side=+1 的兩張 `SilkStockingMesh`、及 static rest-chart `SilkRendererPick`。Builder 驗證 pick surface／side、triangle indices、barycentric sum／range、UV／position interpolation 與 rise ID；dominant barycentric vertex 採 source 的 first-maximum tie rule 作 anchor。它從 anchor rise ID 開始，依第一個 stitch copy 讀取代表位置，以 `sqrt(((x-cx)/.68)^2+((y-cy)/.73)^2+((z-cz)/.68)^2)` 決定 traversal；距離 `d>=1` 時不加 node 且不繼續展開。對 `d<1` 的 stitch，先依 adjacency enqueue，再依 source 順序排除 `y>=tightsTop-.012` 的 node；本 branch source 常數為 `tightsTop=4.015`，故納入條件為 `y<4.003`，但被高度排除的 stitch 仍可連通其下方 adjacency。納入的 node 保存 representative chart／vertex／row／rest normal、`(1-d)^2.35` weight、`(1-d)^1.35` load weight、zero displacement／velocity、全部 canonical chart copies，以及只指向 patch-local node 的 neighbor indices。Patch 同時保存 anchor chart／xyz-component offset 與左右 chart bitmask；三組 arrays 由 patch 擁有，建置失敗不改寫 destination，destroy 可重複呼叫。

Regression 在 `tests/math_test.c` 以實際 scene graph 尋找一個 y 位於範圍內且同時有左右 chart copies 的 joined stitch，驗證 anchor、跨 chart mask／copy identity、代表 normal、row、weights、zero dynamics、local adjacency、height cutoff、invalid barycentric input、occupied destination 與 idempotent destroy。先前目標 UCRT64 Debug／Release math_test log 涵蓋當時這組 topology regression；該紀錄不代表本輪新增的 Win32／app lifecycle 已通過編譯或實機測試。

**刻意保留的後續界線：**目前 pick 與圖表都使用 rest positions；app 只持有 topology 與 copy descriptors，沒有把代表 position 寫回各 chart copy，也沒有 deformed-position picking、drag plane／target、dynamic normal update 或 solver。所有 copies 的 position／normal 同步屬於後續 particle update／solver transaction，不能把 topology selection 誤認為已完成動態 rise simulation。

### 4.4 `silk_stocking_begin_drag`

目前 SilkStockingDrag 保存 world anchor、固定 plane normal、raw／bounded world delta、body-local target、raw length／tension、depth offset、initialized 與 held。silk_stocking_begin_drag 只接受 nearest-hit picker 判定的左／右 hosiery hit；以 mouse-down 當刻 camera forward 正規化後固定 drag plane，並採 temporary aggregate 成功後才提交。Triangle、barycentric、UV 與 patch owner 仍分開保存在 SilkRendererPick／SilkStockingPatch。source solver 所需的 origin、age、anchor-rest、contact-node 或 release velocity state 尚未實作，不得把規格欄位視為已落地。現階段不建立 glove／hand mesh。

### 4.5 `silk_stocking_update_drag_target`

silk_stocking_update_drag_target 先以共用 orthographic pointer ray 與 mouse-down 固定 plane 求交點，得到 world-space delta，再以 body orientation 的 inverse rotation（不套 translation）轉成 body-local target。來源 limit：

`limit = 0.29 + 0.56*(elastic/100) + denier*0.0022`

本專案 elastic=65、denier=120，source limit=`0.918` model units。來源 depth offset 為 `0.016 + min(0.40, length*0.57)`。

**No-tear 專案覆寫：**目前 C input path 保留未截斷的 raw_delta_world、raw_delta_length 與 raw_tension（所以 tension 可大於 1），但先將 drag-plane 平面內的位移長度限制在 0.918，再依 bounded length 計算 depth offset，最後轉成 body-local target_body_local。這讓輸入可持續至 button-up，而 solver input 不會隨 pointer 距離無界增加；depth offset 仍使 target 長度不等於 0.918。tension>=1 不呼叫 tear、rip cue 或 auto-release。這是專案覆寫，不是 HTML 在 tension>=1 後的行為。**目前只產生 target，尚無 solver 消費 target、vertices deformation、release settling 或實機連續拖拉驗收；新 regression source 尚待目標 UCRT64 build。**

### 4.6 silk_stocking_step_cpu_reference

**已落地的 CPU reference integration／collision slice（2026-12-19，尚待目標平台驗證）：**silk_stocking_step_cpu_reference 只接受 1/90 s fixed step，要求 ordinary／rise patch 恰有一個 active owner，並明確接收 scene-owned SilkLegColliders 與 borrowed SilkSkirtCollisionHull contact owner；caller 每個 fixed substep 先 clear contact field，solver 在碰撞修正／chart-copy 同步完成後 deposit，且不自行 clear。Velocity pass 先完整讀取舊 displacement 計算 neighbor coupling；下一 pass 才積分 displacement，執行 one-sided rest-normal constraint 與 collision correction。held spring=760、release spring=180+100×0.65=245，coupling held=70／release=110，damping held=34／ordinary release=12.55／rise release=2×sqrt(245)。Rise force 另依 rest normal 分解 normal load、tangent shear 與 slide/outward components。

Ordinary patch 依序執行 own radial projection、y<3.23 的 peer projection、ordinary face correction；face correction 在每個 complete quad 內依 AB、AC、AD、ABD、ACD 順序取樣，最多三輪，未觸碰時 early exit，每輪有修正後重新執行 node radial projection。Radial projection 使用既有 collider sampler、own／peer padding、peer previous-direction fallback 與退化距離 fallback；collision correction 後依來源閾值同步 x/z displacement 與 velocity（velocity clamp 為 ±4）。U seam 在所有 face corrections 後同步。

**2026-12-19 broadphase source optimization（採納驗證 pending）：**先由 `silk_geometry_sample_leg_collider_broadphase` 取得 height-only interpolated center／row bound；若 candidate 距離大於該 bound，直接保留原位置，跳過 angular `atan2` 與 radial interpolation。其餘 candidate 仍執行完整 sampler，previous-direction fallback 仍可再次依 fallback angle 取樣。Height-only API 與 exact sampler 共用 row-pair calculation；目前未改變 own／peer padding、ordinary/rise node order、face AB／AC／AD／ABD／ACD 次序、三輪限制、U seam 或 displacement/velocity reconciliation。

Rise patch 只對 canonical representative 的 rest position／current position 執行一次積分與 lower-rise collision，再將同一 current position 逐分量寫給所有 chart copies。這是必要語意：rise stitch key 以座標量化建立，copies 的 rest positions 不保證逐位元相同；不可對每個 copy 各自計算 rest_position + displacement。Solver 將上一 substep current position 暫存於 patch node，供 peer fallback 與 collision velocity reconciliation 使用。

silk_stocking_end_drag 會清除 held target，保留 node velocity／displacement 進入 release spring；release tension 以 exp(-9dt) 衰減。release age 嚴格超過 0.98 s 時 park helper 將受影響 chart current positions／normals 恢復 rest、stretch 清零並釋放 patch／drag state。

**本輪新增（2026-12-19）：**silk_stocking_step_cpu_reference 現於 ordinary／rise collision 與 seam／canonical-copy 修正後，對 current patch nodes 中 y>2.54 的點呼叫 silk_skirt_deposit_collision_contact；rise 只從 canonical representative deposit 一次。Contact hull 在 solver 開始前驗證為 initialized、arrays／sample_count 完整且 center_z finite；storage 由 caller 借用，solver 不持有或清除。Deposit 位於 release age 累進與 0.98 s park 之前，最後一個 settling substep 仍會留下 contact field。

**本輪新增 collision regression source（2026-12-19，尚未執行）：**tests/math_test.c 的 silk_test_stocking_cpu_collision_regressions 以獨立 mesh positions、collider rows 與 contact arrays 建立 isolated fixture，不寫回 scene-owned storage。它直接執行 CPU reference，驗證 own +0.005／peer +0.010 padding、非均勻 angular radius 下從 current -X 改採 previous +X 後重新取樣、current／previous near-zero 及 deterministic degenerate fallback；另以 synthetic face quad 分別隔離 AB、AC、AD、ABD、ACD，檢查參與頂點的共同 correction。額外 fixture 驗證 AB correction 對同一 pass 後續 AC sample 的 in-place 影響、三輪上限及 no-contact early exit。既有 silk_test_geometry_leg_colliders 覆核 collider height-row／angular interpolation；這些均為 regression source，尚無本輪執行結果。
**Derived-data source 已新增（細節見 §4.8，尚待目標平台驗證）：**ordinary／rise strain、current chart normals／seams、joined rise normals 與 current bounds 已有 CPU API；此 API 尚未由 main fixed-step loop 呼叫。Pose/reflex、Win32 release／capture-loss settling lifecycle、skirt solver 同 substep 呼叫、dynamic renderer upload 與 visible deformation 仍未完成。Regression source 已含 collision/contact fixtures，並新增 derived-data fixtures；兩者都不可在未執行目標 UCRT64 前標示 PASS。

不得以 simultaneous in-place multithread writes 取代先讀舊狀態的流程。若改成 ping-pong，記錄 source/destination state version 並逐步比對 reference。

### 4.7 silk_stocking_project_radial_collision／silk_stocking_correct_patch_faces

**Source 已實作（2026-12-19，尚待目標平台驗證）。**Radial projection 透過既有 silk_geometry_sample_leg_collider 取得 height-row／angular interpolation，保留 own／peer padding、peer previous radial direction fallback 及退化距離 fallback。Ordinary patch 先對 own leg 做 radial projection，再於 y<3.23 時投影 peer leg。Rise patch 僅在 canonical representative rest y<=3.00 的 lower-rise nodes 做同樣 own／peer projection；上方 continuous hip panel 不套用腿部圓柱碰撞。

Face correction 只用於 ordinary patch。每個 quad 以第一個 vertex 的 source collider row bound+0.13 做 broadphase，之後依序檢查 AB、AC、AD、ABD、ACD 的 edge midpoint／triangle centroid；穿入 peer collider 時，將同一 x/z correction 加回該 sample 的參與頂點。最多三輪，未觸碰時 early exit；每輪有更動後重新執行所有 patch nodes 的 own／peer radial projection。最後依來源 0.00001 threshold 修正 displacement 與 velocity，velocity 夾限 ±4。這是 source 的離散 face-interior correction，不是 continuous collision detection。

**驗收狀態：**上述 numeric fixtures 已寫入 tests/math_test.c，並納入 silk_test_scene_geometry_owner。修改前人工 tests/compile.log 的 Debug／Release math_test 各為 2,973,559 assertions；該 log 含 upper-skirt 35,719-point geometry diagnostic，但早於本輪 dirty skirt flush regression，不能宣稱新 flush 已通過。此次環境未執行本輪目標 MSYS2 UCRT64 Debug／Release build 或 math_test。CPU face correction 仍是 source-order serial in-place implementation。GPU wavefront 只有在 face dependency graph 驗證後才可啟用：同一 wave faces 不共享 vertices；所有共享 vertex face 的 wave order 必須保留 HTML row-major dependency；wave barrier 必須由所有 threads 一致通過。不得只因 workgroup 內不衝突就省略跨 group ordering。

### 4.8 silk_stocking_update_derived_data／silk_stocking_end_drag

**Source implementation（2026-12-19；UCRT64 verification pending）：**silk_stocking_end_drag 清除 held flag／target，保留 velocity／displacement 進入 release integration；silk_stocking_step_cpu_reference 在 release age 嚴格超過 0.98 s 時 park，將 affected chart positions／normals 還原 rest、stretch 清零並釋放 patch／drag。

新增 silk_stocking_update_derived_data 作為 CPU reference 的 post-substep derived-data transaction；呼叫端應在全部 fixed substeps 完成後，且 active patch 尚存在時呼叫。此函式要求 ordinary／rise patch 恰有一個 initialized owner、drag 已 solver-initialized、兩個 chart 與 rise graph 合法。沒有 active patch 時回傳成功 no-op。**已由 main loop 在全部 substeps 完成後接線**；若 patch 在最後 substep park，park 已恢復 rest/current state，main 會略過 derived-data transaction 並同步該 frame 的 stocking VB。

- **Ordinary strain：**以 anchor current-versus-rest displacement length 作 load；對 patch nodes 比較 current/rest tangent frame。area=currentCrossLength/max(1e-6,baseCrossLength)；axial=max(currentAcrossLength/max(1e-4,baseAcrossLength),currentUpLength/max(1e-4,baseUpLength)）。extension=.74×max(0,area−1)+.42×max(0,axial−1)+.95×load×loadWeight×smooth(.50,1,area)。U seam 的最後一欄同步首欄 stretch。
- **Rise strain：**對 graph neighbors 中 rest edge length>.002 的有效邊，計算 current edge length/rest edge length−1 的最大值；每個 chart copy 寫入相同 extension+.95×load×loadWeight。
- **Current normals／bounds：**`silk_geometry_rebuild_stocking_derived_data` 以 candidate current positions 累積 area-weighted triangle normals，套用 leg-chart U seam 與 saddle-boundary normal policy，再產生 current bounding sphere。接著 `silk_geometry_update_rise_stitch_normals` 以 joined rise faces 重算並同步所有 chart copies 的 current normals。
- **Atomic commit：**先為兩 charts 配置 scratch normals／stretch，分別建立 current normals／bounds，再計算 active patch strain 與 joined rise normals；所有計算及 finite checks 成功後，才一起更新兩 chart 的 normals、stretch、bounds。任何一步失敗都不得部分發布 outputs。
- **Rest bounds／release park：**`SilkStockingMesh.rest_bounds_center/rest_bounds_radius` 保存目前 rest-geometry epoch 的 bounding sphere；在該 pose epoch 的 fixed-step simulation 中保持不變，`bounds_center/bounds_radius` 則是 mutable current-state sphere。若未來 `silk_body_apply_leg_pose` 改動 rest chart positions，必須在同一 pose update 中重新計算 rest bounds，並與 rest/current geometry 一起發布；不得沿用舊 pose 的 sphere。ordinary／rise park 還原 affected chart positions、normals、stretch 時，也還原 current bounds 至該 epoch 的 rest bounds，避免 positions 已回 rest 卻留下舊 deformed sphere。

**Regression source（尚未執行）：**tests/math_test.c 已加入 ordinary／rise derived-data fixtures，檢查 current strain、兩 chart bounds containment、U seam normals、rise-copy stretch／joined normals exact equality、非 finite input 導致失敗時所有 chart outputs 保持不變，以及 ordinary／rise park 後 bounds exact restore。現有人工 compile.log 不含這些新增 assertions。

Main loop 已在全部 fixed substeps 後呼叫 derived-data transaction，並在 state changed 時更新 dynamic stocking vertex buffers；active release-settling patch 保留至 park。使用者已在 Debug／Release 實機確認 stocking pull 能正確影響 skirt solver 的可見形變。此項 runtime integration 已接線，但本輪新增的 Win32 input-state 與 render-collision broadphase source 尚未完成目標 UCRT64 regression／實機驗證；此句為該舊 snapshot 的待辦狀態；HOSIERY material／shadow 已由後續 §§7.10.5、14.28–14.31 source-integrate，目標驗證仍待完成。

tear、rip sound、tear pulse 與 damage-relief 分支全部移除；但原始 HTML 的非破損 load-induced leg/body pose 並非 tear-only，必須保留。其函式契約補於 §4.9。updateContactSkin 只在存在 holes 且 patch 非-rise 時生效；因本專案永不建立 holes，整個 hole-relief branch 應排除，不可誤刪完整 intact-yarn shadow。

### 4.9 `silk_body_update_pull_pose`／`silk_body_update_reflex_pose`

這是原始 HTML 隨絲襪拉伸產生的非破損姿勢回應，不依賴手模型，也不依賴 tearing。專案不移植 glove mesh，但不能因此刪除這個可見 body/leg response。

1. `silk_body_calculate_pose_travel` 對每條腿、每個 collider row 與 geometry row 計算 rest-relative pose displacement。令 y 為 body-local height，side 為腿側；先計算 w=smooth(0.38,1.61,y)^1.18*(1-smooth(1.66,3.00,y))，再令 available=max(0,abs(legCenter(y,side).x)-sampleProfile(y,1)-0.023)；輸出 x 位移為 min(w*0.162,available)*(-side)，z 位移為 w*0.055。單位仍是 model-space，不轉成 SI。**Native implementation:** `silk_geometry_sample_leg_pose_travel` exposes the source-derived full-load displacement; the 257-row radial-collider builder consumes the same internal sampler while retaining its original double-precision row-height evaluation. `src/body_pose.c` scales this displacement by each leg's current reflex amount and applies the resulting row offsets to the bilateral skin and hosiery charts.

The public pose-travel sampler accepts only y values in the leg curve's closed landmark interval (0…3.92 model units on this branch). This is intentionally stricter than the generic curve sampler's endpoint-clamp behavior: pose travel is undefined outside the leg chart and must fail without changing caller output. The public query and radial-collider row builder share this domain gate.
2. `silk_body_update_reflex_pose(dt)` 只在 stocking grab held 且 tension>0.065 時進入 loaded state。保留 onset、loadRate、excitation、lastLoad、active side、following 與 balance state；excitation 按 max(previous*exp(-dt/0.68),smooth(0.25,1.6,loadRate)) 更新，loaded onset 首次跨過 0.055 s 時設為 1。load 在 onset 已成立後按 smooth(0.065,0.66,tension) 更新。
3. reflex target 僅保留非破損 load term：load*(0.49+0.51*excitation)。原始 pulse／tear pulse 的 0.19 s 觸發及 target 的 pulse max branch 移除。上升時 omega=18，下降時 omega=8.7；採來源的解析 critically-damped update：error=value-target、b=velocity+omega*error、e=exp(-omega*dt)、value=clamp(target+(error+b*dt)*e,0,1)、velocity=(velocity-omega*b*dt)*e。另一側跟隨目標為 active value×0.88、時間係數 8.2/s；body balance 以 6.5/s 跟隨。
4. `silk_body_apply_leg_pose(leg,value)` 依 pose rows 更新 calmRest/rest、可見 stocking positions、skin positions、collider row centers。若該 leg 有 live patch，保留 current-visible position 相對 rest 的 patch displacement；若無 live patch，將 visible stocking position 設為新的 pose rest。每次更新 position 後重算 skin/cloth normals、normal seam、bounds；joined rise stitches 的 normals 在兩腿更新後合併更新。
5. `silk_body_swing_step(dt)` 已 source-integrated：每個 physics fixed substep 以 held stocking target 的 x／y 分量更新 swing velocity／offset，sway scale 為 0.065／0.05，spring／damping 為 62／6；未 held 時 forcing 為零，tension 按 exp(-9dt) 衰減。其 render-frame 消費端由 `silk_main_update_body_transform` 讀取 `swing.x`、`reflex.balance` 與 display elapsed time，委派 `silk_body_pose_evaluate_body_transform` 計算 body Z rotation（先 clamp ±0.045，再加預設 breathing term `sin(elapsed×0.77)×0.0022`）及 body.position.x=`sin(rotation)×0.22`。此 helper 的 source mapping 與 450-frame regression 見 §6.9／§14.37；Renderer／picker／drag／yarn-shadow 仍使用同一共享 rigid transform。此公式對應 HTML 預設 non-reduced-motion 路徑，不代表人體生物力學或布料材料參數。
6. pose update 同時影響 collider centers、pick surface、skin、stocking rest/current state；不可只旋轉 body transform 或只移動 GPU particles，否則下一次 pick/collision 會和畫面分離。

**Native connection status（2026-12-20）：**`src/body_pose.h`／`.c` 現已提供 app-owned reflex controller 與 bilateral pose transaction。Main loop 在 display dt clamp 後、fixed-step accumulator 前呼叫一次 `silk_body_pose_advance_reflex`／`silk_body_pose_apply`；不在 1/90 s loop 重複推進 reflex。Controller 保留 onset／excitation／lastLoad／active side／following／balance，使用 source 的 load threshold、0.055 s onset、critically-damped constants 與 contralateral 0.88／8.2 s⁻¹／balance 6.5 s⁻¹；tear pulse branch 排除。Balance state 已由 `silk_main_update_body_transform` 轉為 body Z rotation，並與 pull-swing／idle term 合成；transform source 尚待目標 build／runtime 驗證。

Fixed-step pull-swing 亦已 source-integrated：SilkApp.body_swing 持有 body-local offset／velocity／tension；silk_main_fixed_substep 在 contact clear 後、stocking solver 前，每個 1/90 s substep 呼叫 silk_body_swing_step，不因沒有 active patch 而跳過。Held target 僅取 body-local x/y，沿用 0.065／0.05 sway scale、spring 62、damping 6 的 velocity-first 更新；released／absent pull 改用零 forcing，tension 按 exp(-9dt) 衰減。Skirt pinch 不移植。pull-swing state 已由 post-substep `silk_main_update_body_transform` 消費；body transform 接至 renderer／picker／drag，yarn-shadow light direction 亦轉換至 body-local 後依 dirty threshold 更新。這些均為 source integration，尚待目標 build／runtime 驗證。

Pose transaction 將兩側 skin positions／normals／bounds、hosiery rest/current positions／rest wale／rest-current normals／bounds、joined rise normals、rise graph rest anchors 與 radial collider centers 一致更新；candidate arrays 在 commit 前完成 finite、patch index 與 collider data checks。若 ordinary／rise patch 仍 active，保留每個 current vertex 相對舊 rest 的 displacement，並更新該 patch node 的 rest normal／previous position；drag.anchor_rest_position 保持不變，仍供 solver anchor offset compensation。Strain anchor load 已改用 current anchor 相對當前 posed rest anchor。Skin renderer slots 2／3 也已改為 dynamic vertex buffers，與 stocking slot 6／7 在 frame update 中同步。

Regression source 已新增 pose amount scaling、雙側更新、collider center、patch node frame rebasing、zero-pose restore 與 no-op checks。`silk_test_body_pose_reflex_reference`、450-step `silk_test_body_swing` 與 450-display-frame `silk_test_body_transform_animation` 均已由後續人工 Debug log 覆蓋；最新數字及 log scope 見 §14.36。這些人工 logs 仍早於 §14.38 的 camera pointer-delta helper／trajectory change。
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
**Native connection status（2026-12-20）：**main loop 已接入 display-frame reflex／leg pose transaction（每 frame 一次、在 fixed-step accumulator 之前）、1/90 s accumulator、每 substep transient contact clear → silk_body_swing_step → active stocking solver/contact deposit → skirt CPU solver，以及 post-substep stocking derived-data／skirt flush。Pose transaction 同步 bilateral skin／hosiery rest-current geometry、rest-wale、normals／bounds、joined rise normals／rest anchors、radial collider centers 與 live patch node rest-normal／previous-position；leg skin slots 2／3、stocking slots 6／7 皆為 dynamic VB。Pointer-up／capture-loss／focus-loss 以 held=false 保留 patch 進入 release settling；settling 期間重新命中 STOCKING 時會 park 舊 patch 並從同次 press 的 captured hit 建立新 patch。`silk_body_swing_step` 與 `silk_main_update_body_transform` 均已 source-integrated；body transform 在 fixed-step／post-substep uploads 後、renderer draw 前更新，並供 picker、drag、renderer 與 yarn-shadow light mapping 共用。上述新 source／regression 尚待目標 UCRT64 build／run。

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
6. **Post-substep flush／derived data。** 所有 fixed steps 完成後，對 dirty skirt mesh 呼叫一次 `silk_skirt_flush_render_mesh`，依序完成 render mapping、panel separation、normal、hem／waistband 與 bounds 更新；dirty 時同步 skirt outer／hem-facing dynamic VBs。若 ordinary／rise patch 仍 active，呼叫 `silk_stocking_update_derived_data` 一次，更新 strain、兩 chart current normals／U／saddle seams、joined rise normals 與 current bounds，再同步 stocking dynamic VBs。main loop 隨後呼叫 `silk_main_update_body_transform`，將 pull-swing、reflex balance 與 elapsed breathing 映射成共享 rigid transform；renderer 在 draw 前建立 body-composed MVP，picker／drag 以同一 transform 維持 world/body-local 契約，yarn-shadow refresh 依 geometry version／local light direction 判斷。這些皆為 source integration，目標 build／test/runtime 尚待驗證。不可在每個 node 或每個 substep 重複 flush 高解析 render mesh。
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
- 新增的 scene geometry regression 對 577 個 waist-edge 頂點逐點比較 waistband row 0 與 outer render row 36，並對 576 條相鄰 edge 逐線比較方向向量；同時檢查 top edge 相對 collision-support sample 的 seam allowance。這驗證的是 native 幾何資料與 hull field，不等同於對實際 GPU rasterization 或三角形間 hosiery 穿插的證明；尚待目標 UCRT64 regression 執行。
- 三個 mesh 均由 temporary owner 管理；area-weighted normals 依 triangle winding 建立，outer mesh 與 hem-facing mesh 的週期 seam copies 依來源規則相加並 normalize，waistband 保留 grid 自身的 normals。Shell bounds 以最終 float positions 與實際儲存的 float center 計算並向上保守取整。任何 sample／allocation／mapping 失敗都釋放 temporary meshes／arrays 且不改寫 caller output。
- silk_test_skirt_collision_hull 現檢查 outer render／simulation mapping，以及 waistband／hem-facing counts、top／hem endpoint attachment、U-seam positions／指定 normals、UV、hem reversed winding、finite geometry／normals、indices、bounds、invalid／occupied output preservation 與 destroy。開工時人工 tests/compile.log 的 2,121,423-assertion baseline 已包含 shell source／fixtures，但早於本輪 simulation source／fixtures；本輪新增的 shell 之後 assertions 與 simulation assertions 均尚未執行，不能以該 baseline 宣稱 PASS。
- `SilkSkirtRestGeometry` 只擁有 outer／waistband／hem-facing rest-pose meshes、simulation rest positions 與 render mapping；動態 state 由分離的 `SilkSkirtSimulation` 擁有，避免混淆 immutable rest data 與 runtime data。Simulation initialization 深拷貝 outer／hem mesh，dirty flush 後更新 positions／normals／bounds 與 hem-facing derivative；waistband 仍為 rest baseline。Per-leg collider、stocking contact producer／skirt consumer fixed-step 已接線；本輪 flush／dynamic VBs 尚待目標環境驗證。

Native CPU dynamic owner（2026-12-18）：

- `silk_skirt_initialize` 接收已建立的 rest geometry 與 collision hull，借用 rest owner、獨立配置動態 arrays；建立 3,078 nodes 的 mobility／hem／clearance／air response／neighbor references，以及依來源 row-major insertion order 建立的 20,736 條 links。Area 與 air-response 中間值遵守 source typed-array 的 Float32 rounding，再執行 208 次 1/90 s gravity-only steps，保存 calm positions。Temporary owner 在所有配置／初始化步驟成功後才交付；失敗釋放 partial allocations 且不覆寫 caller output。
- `silk_skirt_step_cpu_reference` 每次只執行一個固定 1/90 s substep：gust update、gravity／wind／stocking-held force、Verlet-like integration、三輪 forward／reverse serial in-place PBD、每輪後 radial hull projection，以及 quiet-tail 的 pos／prev 同步回復。`awake` 保留 HTML `Number` 的 double 狀態，最後一個活躍 step 可使它降至非正值；之後的 step 仍是成功 no-op，不將此狀態誤判為 owner corruption。`SilkSkirtStockingPull` 的 pointer presence 與 `held` 分離：release settling 期間仍可喚醒 skirt，但只有 held 才施加 pull force。Source pinch／直接 skirt drag 不移植。
- `silk_skirt_reset` 將 pos 與 prev 一併回復 calm pose；`silk_skirt_destroy_simulation` 釋放動態 owner 的 arrays。Simulation 借用 `SilkSkirtRestGeometry`，後者必須存活至 simulation destroy；collision hull 每 step 借用，讓 caller 可在該 substep 先完成 contact clear／stocking deposit。
- Regression assertions 已加入 `silk_test_skirt_collision_hull`：覆蓋 owner arrays、3,078／20,736 counts、link order／stiffness、finite node state、重複初始化 calm-pose determinism、reset、invalid inputs、stocking pointer/held distinction、wind activation、inactive no-op 與 destroy。這些新 assertions 尚未執行；開工時人工 log 的 2,121,423 assertions 不涵蓋本次 source／fixtures。
- 此切片尚未執行目標 UCRT64 compiler／runtime；不得標示 solver tests PASS。`SilkSkirtSimulation` 尚未由 scene builder 建立，亦未整合 fixed-step accumulator／stocking contact producer／render flush。

### 5.2 `silk_skirt_update_air`

保留來源兩秒 gust cycle、heading、per-column delay/exposure、envelope、variation 與 airResponse。預設採來源 wind strength=1（HTML 的 still-air checkbox 初始未勾）；本專案移除 settings UI，因此固定使用 wind，不提供暫停風或調整風力的控制。gust cycle 為 2 s；heading=0.43+0.49*sin(2.39*cycle)+0.14*sin(0.81*cycle)；flow delay=0.09*(along+1.25)；exposure=0.81-0.19*along/sqrt(x*x+z*z)。按 SILK_REF §14.8.5 的 envelope、variation 與 airSpeed 公式更新各 column。所有分母、rest radius、finite value 均需做有效性檢查。Native `silk_skirt_step_cpu_reference` 已實作此 source gust model；專案 runtime 預設由 caller 傳入 wind_strength=1，零值僅供初始化與靜風 reference 測試。

### 5.3 `silk_skirt_step_cpu_reference`

單一 substep：更新 wind → 決定 awake/forced → gravity、wind、stocking-held force → Verlet-like position/previous update → 三輪 in-place PBD constraints（偶數輪正向、奇數輪反向）→ 每輪後 radial hull collision → quiet tail 對 pos/prev 同步 blend 至 calmPose。本專案不建立 skirt pinch 或 direct skirt drag input；因此 source 的 pinch pins、pinPosition、drape.begin、drape.release pin branch 不移植。但 stocking grab state 即使已 release、仍處於約 0.98 s patch settling 時間內，也會使 skirt awake；stocking force 只在 grab.held 為 true 時施加。這兩個條件不可合併成一個 held bool。

每個 node 在 force/integration 期間若讀寫完全獨立，可先以 CPU jobs 或 GPU ping-pong 測試；PBD link projection 共享 endpoints，必須先保存 source serial traversal 參考。可行候選是依 constraint endpoint conflict 建 wavefront，讓同 wave constraints 不共用 node，並保留來源 link index order 的 wave 序；但每一 wave 間同步／dispatch 的成本也須量測。未經逐 substep 對照前，serial in-place solver 是權威 reference。

Native reference status：`silk_skirt_step_cpu_reference` 現以 serial link traversal 保留此權威順序，並將 PBD projection 後的 radial hull collision 保留在每一輪之後。這是 source-ordered CPU baseline，不代表已完成 display-frame integration 或 GPU migration；之後如改成 parallel／compute solver，仍須逐 fixed-step 比對 state。

**2026-12-19 CPU hot-path candidate：**每條 link 的 `stiffness/(mobility[a]+mobility[b])` 在 initialization 時計算一次，runtime 三輪讀取 immutable double factor，避免每條 link 每輪重複載入兩端 mobility、相加及除法。link endpoints、rest length、stiffness source value、even-forward／odd-reverse traversal、serial in-place positions update、per-round node collision 均不變。移動除法會改變少量 floating-point rounding，故必須由既有 calm-pose／wind／stocking contact regressions 與新係數 invariant test 檢查，並以目標平台逐步數值比較確認可接受差異；未執行前不可標示 PASS。

### 5.4 Stocking contact deposit

Native connection status（2026-12-19）：silk_stocking_step_cpu_reference 接收 caller-owned SilkSkirtCollisionHull *，在 collision／U-seam／rise-copy 修正後，對 y>2.54 的 ordinary patch nodes 或 rise canonical representatives 執行 contact deposit。ordinary patch 使用 silk_stocking_deposit_leg_patch_contact，rise patch 使用 silk_stocking_deposit_rise_patch_contact；兩者再呼叫 silk_skirt_deposit_collision_contact。Caller 必須在該 fixed substep 開始時先 clear；solver 不清除、不擁有 hull，並在 release park 前完成 deposit。**Main loop 已接入** clear → stocking step/deposit → silk_skirt_step_cpu_reference 的同一步順序。Skirt CPU simulation 與 post-substep stocking derived-data 已接線；本輪亦新增 skirt dirty-only render flush 與 outer／hem dynamic VB upload source，尚待目標環境驗證。

stocking solver 每 substep 對目前已完成碰撞修正的 patch nodes 作 contact deposit；來源只對 y>2.54 的 node 執行 deposit。deposit 是 max accumulation，不是加總力：對有效角／高度 cell 周圍 ±2 個 azimuth bins、±2 個 y rows 計算候選 radius，再以 max(existing,candidate) 更新；azimuth 有 periodic wrap，a=0 時同步 duplicate seam column。詳細 index、padding 與 candidate 公式見 SILK_REF §14.8.5。

**2026-12-19 row-maximum cache：**`SilkSkirtCollisionHull` 新增 `base_row_max_radius[rows+1]` 與 `row_max_radius[rows+1]`。Build 時每列從 collision `radii`（不含重複 seam column）計算最大值，兩陣列初始化相同。每個 contact stencil cell 更新 `contact` 時，同步以 max 擴張該目標 row 的 current maximum；clear contact 時清零 contact，並以 base array 恢復 current maximum。兩者由 hull owner 配置／釋放；empty／usable／scene validator／failed-build regression 均須檢查。

Skirt node collision 的 height coordinate 與既有 sample 共用同一 min/max/row mapping。Bilinear angular interpolation 是相鄰角 samples 的 convex combination；height interpolation 又是相鄰兩列的 convex combination。因此 sample 不會超過兩個 height rows 的 maximum；`max(row_max[r],row_max[r+1]) + effective_padding` 是保守上界。只有當 x/z squared radius 大於等於此上界平方時才 reject；其餘點仍走原始 `atan2`、bilinear sample 與 exact radial projection。Contact maxima 的同步更新與 clear restore 是這個無 false-negative rejection 的必要條件；不可移除任何一項或只追蹤 base radii。

若 CPU 多執行緒化，不同 worker 不得無同步寫同一 contact cell；使用 thread-local contact buffers 並在 skirt step 前 deterministic max reduction。GPU atomic max 僅在所有輸入 finite 且非負、可安全轉成保序 uint key 並定義 NaN policy 時才可採用；不可假定 D3D11 支援一般 float InterlockedMax。contact clear、deposit completion、drape read 之間必須有明確依賴屏障。不得逐粒子 GPU readback。

### 5.5 `silk_skirt_collide`／`silk_skirt_separate_panels`

collide 是固定 y slice radial projection，不是球體 collision。令 r 為 particle 的 x/z radial distance；只有 r<surfaceRadius 且 r>1e-6 時才投影，r<=1e-6 時來源不任意選新方向。simulation node padding 為 0.021+clearance；render vertex padding 為 0.016+renderClearance。其 radius = non-hanging dressHull sample + height-dependent padding。separate panels 的 angular unwrap、六輪鄰接 separation、hem angle bounds、waist seam restoration、由 seam 向下逐列 twist、每頂點 collide 的順序不得重排。

### 5.6 `silk_skirt_flush_render_mesh`

只在 dirty 時執行；先對每個 render vertex 以四個 simulation nodes/weights 加總 sim displacement 到 renderRest，再執行 separatePanels：waist seam restore、六輪 circumferential hem angle separation、每 column 從 waist 向 hem 逐列限制 y ceiling（每列至少低 0.003）、以 smooth(2.96,seamY,y) 轉換 hem angle 至 waist angle，保留當前 radial radius，再做 render clearance collision。隨後更新 position dirty、vertex normals、periodic normal seam、bounding sphere、hem facing 與 192-bin edge shadow。不能每 node 重複 flush，也不能讓 shader 使用新 position 配舊 normal／bounds。

silk_skirt_flush_render_mesh 已實作於 src/skirt.c，並由 SilkSkirtSimulation 擁有獨立 dynamic outer mesh、hem-facing mesh 與 192-bin RGBA edge profile；immutable SilkSkirtRestGeometry 不會被改寫。初始化時以深拷貝取得 positions／normals／UV／indices，simulation destroy 統一釋放；scene completeness gate 驗證兩個 dynamic meshes 的 vertex/index counts 與 mesh arrays。flush 順序如下：

1. 僅在 dirty != 0 時執行；逐 render vertex 讀取四個 node IDs／weights，將 simulation displacement 加到 immutable rest position。每個 node index、weight、current/rest vector 均先驗證，mapping 不合法即失敗。
2. 對每個 circumferential column 還原 waist seam 至 rest seam；取 render-rest waist angles 與當前 hem angles，六輪處理相鄰 panel overlap，wrap rear seam，維持最小角間隔 0.0007。沿 column 從 seam 往 hem 逐列執行 y ceiling（每列至少低 0.003）、smooth(2.96,seamY,y) twist、保持 radial distance，再以 0.016 + renderClearance 及 waist-dependent seam padding 做 radial hull collision。
3. 重建 outer vertex normals、periodic normal seam、bounding sphere；以更新後 outer positions/normals 重建既有 hem-facing topology，最後由 SilkSkirtSimulation owner 更新 192-bin RGBA edge profile。Renderer 不再從 mesh 重新分箱，而是直接上傳這份 CPU-owned bytes。
4. 所有 derivations 成功後才清除 dirty。任何失敗均回傳錯誤，保留 dirty 以便定位；主迴圈會中止該 frame，不會 draw 半更新的 skirt。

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
- CPU regression 檢查 anchor 不漂移、zoom 上下限、wheel 方向、distance／orientation 不變及 invalid input transactionality。2,973,559 assertions 是較早的歷史 log snapshot，不是目前最新數字；目前人工 log 與測試範圍見 §14.36。該歷史 log 不涵蓋 source/test revision 634ba47a473cabf43d83f561546dcd76978f3b3c 的 upper-skirt multi-row／triangle-interior diagnostic。**實機驗收 PASS（依使用者 2026-12-18 確認）：**wheel up/down、倍率 1–8、游標 anchor、zoom 後 pan、viewport resize 與非 client pointer 處理。後續修改只需保持原行為，不再列為待驗收。

### 6.3 `silk_renderer_pick_surface`

已實作於 `src/renderer_pick.h`／`src/renderer_pick.c`。`silk_renderer_build_pointer_ray` 公開 picker 使用的 orthographic ray 建構，picker 與 drag-plane mapping 共用 camera basis／zoom span；ray 可在 pointer capture 時接受 viewport 外座標，但 viewport 尺寸本身必須有效。`silk_renderer_intersect_ray_plane` 以 double intermediate 計算 forward ray-plane intersection。Picker 逐 triangle 掃描 11 個 scene slots，回傳 nearest surface／triangle／barycentric／UV／position／normal／distance；`silk_renderer_pick_classify_region` 將一致的 disposition／surface pair 分為 BACKGROUND／STOCKING／SKIRT／OTHER，其他無效組合為 INVALID。背景及 OTHER route 到 CAMERA_ORBIT；絲襪 route 到 STOCKING_DRAG（須 patch setup 成功）；裙面目前 CONSUMED，待獨立 skirt drag state。Picker 本身仍採 nearest-hit，不穿透前景；仍沒有 BVH/refit。

### 6.4 Win32 pointer state 與正式 `silk_input_process_pointer` 契約

目前 `src/win32_app.c` 的 WndProc 處理 WM_LBUTTONDOWN/UP、WM_RBUTTONDOWN/UP、WM_MOUSEMOVE、WM_MOUSEWHEEL、WM_CAPTURECHANGED、WM_CANCELMODE、WM_KILLFOCUS 及 application deactivation。`SilkApp` 持有 `left_button_state`，owner 為 NONE／CONSUMED／STOCKING_DRAG／CAMERA_ORBIT；hit region 則由 `silk_renderer_pick_classify_region` 從 nearest pick 的 disposition＋surface 推導：BACKGROUND、STOCKING、SKIRT、OTHER、INVALID。

每次左鍵 down 先設 CONSUMED 並 capture，再只執行一次 nearest-hit classification。BACKGROUND（無 scene hit）或 OTHER（nearest body／skin／saddle／briefs 等非 hosiery、非 skirt surface）轉為 CAMERA_ORBIT；一般 STOCKING hit 在 ordinary／rise patch 與 drag 建立成功後轉為 STOCKING_DRAG；若舊 patch 正在 release-settling，新的 STOCKING hit 會先驗證並 park 舊 patch，再使用該次 captured hit 建立 replacement patch 與 drag。此分支使用 `_from_captured_hit()` builder 保留 picker 從 current/deformed mesh 取得的 contact，同時核對 rest topology／indices／barycentric／UV；一般 initial-grab builder 仍要求嚴格 rest-position 一致。settling 中 BACKGROUND／OTHER 仍可啟動 CAMERA_ORBIT 而不 park 舊 patch。SKIRT（outer／waistband／hem-facing）目前仍 CONSUMED，因 native skirt drag 尚未建立；invalid viewport、picker／classification 不一致、park／patch／drag setup failure 亦 CONSUMED。SKIRT 未來需增加獨立 skirt-drag state，不可重用 STOCKING_DRAG。OTHER 雖非「背景」，但在本專案 control mapping 中屬於 hosiery/skirt region 之外，因此會啟動 orbit；picker 仍只認 nearest surface，不穿透前景。

左鍵 owner 一旦建立，在 WM_LBUTTONUP 前不再執行 picker；WM_MOUSEMOVE 只 dispatch 到既有 stocking drag／camera orbit／consumed 分支。右鍵選擇 pan；左鍵 owner 活躍時禁止右鍵另開 pan 與 wheel zoom。`WM_LBUTTONUP` 與 `WM_RBUTTONUP` 分別結束 left owner 與 right PAN。Capture／focus loss、cancel、deactivation、close／destroy 與 main shutdown 都透過 shared cleanup 執行兩條 release transition（等同兩個按鍵都已放開），再統一解除 pointer capture；Stocking drag 會結束 held 狀態並保留 patch settling。left owner 為 NONE 時，正常 left-up 不得終止右鍵 PAN。Context menu 被抑制，Escape 傳送 WM_CLOSE。WndProc 不建立 production mesh、不執行 solver、不直接提交 D3D draw。

目前 picker 仍是逐 triangle CPU scan，尚未建立 dynamic BVH/refit；ray 在 world space 建立後 inverse-transform 為 body-local，`SilkRendererPick.position` 保持 body-local。Display-frame bilateral leg pose、pull-swing、body-group transform 與 transform-aware renderer／picker／drag／yarn-shadow mapping 均已 source-integrated，目標 UCRT64／D3D11.1 build／runtime 尚待驗證。Stocking CPU solver、rise-copy synchronization、contact deposit、release settling 與 post-substep derived-data／dynamic VBs 已接線；skin maps／skin shader、intact-yarn shadow PCF、透明 hosiery far/near back/front draw passes亦已 source-integrated。此段為較早 renderer snapshot；目前 torso yoke／abdomen／pelvic saddle 已由 §7.10.8 source-integrate，briefs 已由 §7.10.7 source-integrate；其他尚未列出專用 pass 的 geometry 仍依其各自 acceptance 狀態處理；skirt wool/pile 已於 §7.10.6 source-integrated，待目標 acceptance；此處不得稱為正式 material renderer 完成。使用者先前確認的 Debug／Release stocking-to-skirt visual response 僅適用舊 source snapshot，不代表本次 source 已通過 build／runtime。



### 6.5 Deterministic camera-control trajectory regression

tests/math_test.c adds silk_test_camera_input_trajectory as a deterministic CPU regression over the project camera API. It composes actual pointer-delta orbit mapping through silk_camera_rotate_by_pointer_delta, view-plane anchored wheel zoom, screen-right／screen-up pan, and orthographic MVP construction in one ordered sequence. Orbit samples use several viewport widths, including the 340-pixel minimum orbit-width clamp, while zoom／pan samples change viewport dimensions to exercise resize-sensitive pixel scaling.

The orbit helper test independently derives the expected yaw／pitch from dx／dy and viewport width, then compares the production helper's quaternion against direct silk_camera_rotate output; invalid NaN／infinity／non-positive-width inputs must fail atomically. The trajectory checks quaternion normalization and basis orthogonality／handedness after rotations; for every zoom step it independently computes the expected exponential zoom factor and verifies that the view-plane point under the pointer does not drift; for every pan step it independently computes the expected focus displacement from the pre-operation camera basis and current orthographic height; it also checks that zoom／pan preserve camera radius and orientation as required. At the end, the world-space focus must project to the orthographic viewport center with depth inside the D3D [0,1] range.

This is a camera-math trajectory, not a Win32 message／capture-state replay. It does not test WM_SIZE, pointer ownership, capture loss, hit-region classification, or actual client-coordinate conversion; those remain target-runtime acceptance. It also does not claim HTML camera equivalence: the project intentionally overrides HTML's pitch clamp／right-button orbit, and native zoom uses the camera-facing view plane rather than HTML's scene-hit-first anchor.

### 6.6 Deterministic pointer-owner transition regression

`src/pointer_state.h` extracts the pointer ownership state machine into a Win32-independent, header-only C module. The same transition functions are called by `src/win32_app.c` and by `silk_test_pointer_state_transitions` in `tests/math_test.c`; this avoids maintaining a separate test-only model of the interaction rules.

The shared state includes:
- Left-button owner: NONE, CONSUMED, STOCKING_DRAG, CAMERA_ORBIT.
- Camera gesture: NONE, ROTATE, PAN.
- Mouse-move dispatch: NONE, CONSUMED, STOCKING_DRAG, CAMERA_GESTURE.

The transition contract is:
1. A new left or right gesture is accepted only when both owners are NONE and the existing stocking interaction does not block camera input. Left-down first becomes CONSUMED; only successful background/other-region classification promotes it to CAMERA_ORBIT/ROTATE, and only a successfully initialized hosiery drag promotes it to STOCKING_DRAG.
2. CONSUMED remains latched until left-up/cancel; mouse movement cannot reclassify a hit. STOCKING_DRAG dispatches only while the native drag remains held. Camera movement dispatches only for an active camera gesture.
3. Right-down starts PAN only when no left owner or other camera gesture exists. A left-up with no left owner is a no-op and therefore cannot terminate right PAN. Right-up only ends PAN; it does not cancel a left-owned orbit.
4. Camera-orbit completion clears both the orbit owner and camera gesture. Focus/capture/cancel cleanup explicitly resets both state fields. Stocking solver release/settling remains owned by the existing Win32 interaction cleanup, not by the pure state helper.

The Win32 layer still owns `SetCapture`/`ReleaseCapture`, cursor changes, focus, `WM_CAPTURECHANGED`/`WM_KILLFOCUS`/`WM_CANCELMODE`, client-coordinate extraction, `ScreenToClient`, viewport/resize checks, picker calls, drag patch construction and camera math. The helper does not simulate or claim to validate those OS APIs or messages. It also does not change HTML/native camera mapping: native left-drag orbit and right-button pan remain the project override.

The regression covers null state pointers, blocked/new gesture gates, CONSUMED latching, orbit promotion and end, stocking-drag promotion and held/not-held move dispatch, PAN start/end, unmatched left-up during PAN, right-up during orbit, and unconditional cancellation. It is a deterministic state-transition regression, not a Win32 message/capture replay. Actual capture acquisition/loss, WM_SIZE, coordinate conversion and end-to-end pointer replay remain target-runtime acceptance items.


### 6.7 依 HTML non-tear 分支建立的 reflex trajectory regression

tests/math_test.c 的 silk_test_body_pose_reflex_reference 新增 test-only reference recurrence，獨立轉寫 silk.html 的 tickReflex(dt) non-tear 分支，不共用 src/body_pose.c 的計算 helper。每個 display-frame update 後，比對 silk_body_pose_get_reflex_balance；在各階段邊界呼叫正式 silk_body_pose_apply，核對左右 collider 的 pose_amount 是否符合 reference 的 active-side／contralateral target。

固定輸入序列涵蓋 held 且 tension 嚴格大於 0.065 的 load gate（另測恰好等於 0.065）、0.055 s onset crossing、上升與下降 load rate、最高 0.055 s 的變動 display dt、held 期間切換 active side、release 時仍傳入非零 stale tension、另一側 re-grab、critically-damped decay、following／balance decay，以及最終 zero settling。依本專案 no-tear scope，oracle 明確不包含 reflex.pulse target branch；非破損的 load-induced pose 仍完整保留。

此 regression 驗證的是 time-domain recurrence 與 pose amount routing，不是完整 HTML scene 的 golden dataset、Win32 pointer／capture replay、D3D11 runtime test 或 pixel equivalence。既有 silk_test_body_pose 負責 pose geometry／collider integration；本 fixture 補足獨立的時間序列參考。最新 `tests/compile.log` 已涵蓋此 fixture；本輪新增的 body-swing trajectory extension 則晚於該 log，尚未執行。

### 6.8 依 HTML `physics(dt)` 建立的 body-swing trajectory regression

`tests/math_test.c::silk_test_body_swing` 在既有固定 target／release settle／failure-atomicity checks 之外，新增 450 個 1/90 s fixed steps 的獨立 no-pinch reference trajectory。輸入分成三段 held pull，段間及最後 release；held 期間 x／y target 與 tension 每步變化，z target 同時變化但不應影響 sway。

每步先依 HTML `physics(dt)` 順序更新 expected tension（held 時取新 tension，released 時乘 `exp(-9dt)`），再以 `target.x×0.065`／`target.y×0.05` 計算 forcing，velocity-first 更新 spring／damping，最後用新 velocity 更新 offset。Released steps 故意傳入非零 stale target 與 stale tension，確認 no-pinch 專案路徑不把它們當成 forcing；re-grab 後重新消費當前 target。

此 oracle 不呼叫 production 計算 helper，並逐 step 比對 offset、velocity、tension。`drape.pinch` 是明確排除的 HTML 分支；fixture 不涵蓋 skirt pinch、body transform／renderer pixel equivalence，也不替代 main-loop message／capture replay。3,263,968 assertions 是先前 log snapshot；後續 3,265,333-count log 已包含此 450-step extension 及 450-sample body-transform fixture，最新測試證據見 §14.36。Release 依建置政策不執行獨立 math regression。

### 6.9 依 HTML `animate(ms)` 建立的 body-transform trajectory regression

HTML source 位於 `silk.html:43865–43869`：每個 render frame 先以 pull-swing x 與 reflex balance 組合 Z rotation，將該來源項 clamp 至 ±0.045，再加上預設 breathing term；world-X translation 使用最終 rotation 的 sine。此更新發生於所有 fixed substeps 與 `drape.flush()` 後、renderer draw 前，使用 display elapsed clock 而非 1/90 s physics clock。

Native 的純數學 owner 為 `src/body_pose.c::silk_body_pose_evaluate_body_transform`，宣告位於 `src/body_pose.h`。它驗證 swing offset、reflex balance、elapsed time 與 output pointer，先在 local candidate 計算再一次提交，因此 invalid input 不會部分改寫呼叫者的 transform。 `silk_main_update_body_transform` 仍在原本 render 前時點讀取 reflex balance，並將 candidate 發布到 app-owned `SilkBodyTransform`。結構 layout、renderer／picker／drag／yarn-shadow consumer 與 fixed-step order 均未改。

`tests/math_test.c::silk_test_body_transform_animation` 以 450 個 display-frame samples 建立獨立公式 oracle，display dt 在 1/120、1/60、1/30 與 0.055 秒間變化；每個 sample 比對 rotation 與 translation，另檢查正負 clamp 邊界、NaN／infinity／negative elapsed rejection 及 failure atomicity。測試涵蓋 HTML 預設 non-reduced-motion breathing path；Native 尚未實作瀏覽器 `prefers-reduced-motion` 的平台偏好偵測。

這是 pure transform mapping regression，不驗證 Win32 message/capture replay、main loop 逐 frame 排程、D3D11 runtime 或 pixel equivalence。現有人工 logs 早於此 source/test change，故此 fixture 尚未宣稱 PASS；目標 UCRT64 Debug regression 與 Release build/package audit 仍待執行。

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

repository 目前保存的人工 tests/compile.log 記錄 UCRT64 Debug／Release build、D3DCompile VS／PS CSO、package 與 PE import audit；兩次 math_test 均為 2,973,559 assertions PASS，另有 35,719／35,719 upper-skirt samples hit、0 misses、minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。tests/debug.log 記錄 D3D11 FL 11_1、4,092 frames、stocking drag／release-settling 與正常 shutdown；renderer.diagnostic_pass mean 4.6669 ms 包含 draw submission／Present，是局部 CPU scope，不是 GPU time／完整 frame time／FPS。這些 log 均早於本輪新增的 skirt flush source。

**明確限制：**這不是 `silk.html` faithful material renderer，也不代表 Stage 3A 通過。Per-mesh tint 與上述合成 lighting 僅供 rest-mesh visibility／winding inspection，不是 skin／hosiery／wool material 或物理 BRDF；目前仍沒有 photo／grain／dermis／edge／wool textures、HTML skin／stocking／skirt shader、120D knit／wale／anisotropic response、透明絲襪 alpha blending、far/near leg predicate、每腿 backface/frontface two-pass、intact-yarn shadow、hem／waistband material pass、dynamic stocking patch、skirt outer／hem render flush（本輪 source 已新增，待目標 build／test／runtime）或 pose/reflex。Camera quaternion／orthographic MVP、static nearest-hit picking 與前景 blocker gate 已接通；ordinary／rise patch drag plane、target 與 CPU solver 已由 main／Win32 接線；stocking dynamic VB 與 skirt outer／hem dynamic VB 也有 source update path。新加的 skirt flush 及 renderer VBs 尚未在目標 UCRT64／D3D11.1 驗證。不能把相機可旋轉等同於完整布料互動或材質驗收。Stockings 在此 pass 被當成 opaque diagnostic geometry；不能用這張畫面判定正式透明排序、coverage 或材質等價。`silk_renderer_draw_frame` 的 CPU scope 包含目前 draw submission／Present，不能單獨當成 GPU time。

本切片檢查 CPU rest meshes 建立 GPU buffers 並執行 indexed draw；目前 camera 可旋轉／平移及 wheel zoom，左鍵透過 static nearest-hit picker 分類，只有 no-hit 才 orbit、前景 blocker 阻擋 orbit、stocking hit 已辨識但 drag 未接通。使用者已將 wheel up/down、zoom 1–8、cursor anchor、zoom 後 pan、viewport resize、non-client pointer handling 六項實機驗收標記 PASS；後續不得回歸。先前 `tests/compile.log` 已包含 foldDepth 與 row-36 診斷回歸，但未涵蓋目前上緣 multi-row／triangle-interior diagnostic source；新 source 執行後仍須以同一 camera 視角確認畫面。後續仍須依 §7.6–§7.10 建立正式材質、排序、shadow 與資源 ABI，並依 Plan Stage 3A 的實機 pass／截圖檢查驗收。


### 7.6 `silk_renderer_draw_stocking_leg`

以 HTML predicate `0.78*sin(yaw)+0.10*cos(yaw)>0` 配合兩腿建立時的 side/index mapping 決定 far leg / near leg，遠腿先畫；不要在 renderer 重新推測 side-to-leg index 對應。每腿連續執行 backface pass（rasterizer cull front）及 frontface pass（rasterizer cull back）；使用 alpha blending、LESS_EQUAL depth test、depth write disabled。兩 pass winding convention 需以 runtime screenshot／GPU capture 確認。這是 per-leg object ordering + two-sided passes，不是 per-triangle sorting 或 OIT。

### 7.7 `silk_renderer_draw`／`silk_renderer_present`

依固定 pass order 綁定 shader、CB、SRV、sampler、VB/IB、states；只上傳 dirty dynamic mesh；記錄每個 HRESULT。Present failure 設 fatal state 並查 `GetDeviceRemovedReason`。Resize unbind/release targets，ResizeBuffers 後重建 target；失敗由 main loop 統一 shutdown。不要在 shader／resource failure 後繼續用 null COM pointer。

### 7.8 `silk_renderer_destroy`

`silk_renderer_destroy` 先停止 query collection／recycling，呼叫 `ClearState`／解除 context bindings，再釋放 Debug-only timestamp/disjoint query COM owners；其後按 COM ownership 釋放 SRV/UAV、buffers、shaders、states、textures、RTV/DSV、swap chain、context、device。Partial initialization 與 query creation failure 仍走同一 destroy path；未完成 query 不等待 readback，而以 dropped 統計。每個 COM release 設 pointer null 或透過統一 safe-release helper；可重入而不 double release。

### 7.9 `silk_renderer_update_yarn_shadow`

HTML 的原始流程為每條腿建立獨立 1024×1024 coverage/depth target；caster 使用該腿目前 deformed stocking geometry。shadow camera 為 orthographic bounds x/y ±2.20、near=0.25、far=9，focus=(0,2.05,0)，eye 位於 focus + normalized direction×5。光方向為 (-0.73,0.52,0.87)。截至 §14.33，body-group rigid transform 已完成 source integration：renderer 將固定 world light direction (-0.73,0.52,0.87) 經 body rotation 的 inverse 轉為 body-local；caster、receiver 與 yarn_light_matrix 維持 body-local，body translation 不改變 local shadow projection。目標 UCRT64／D3D11.1 runtime 與視覺驗收尚未執行。

**已實作：**左右腿各自持有 1024×1024 RGBA8 coverage texture/RTV/SRV 與 R32_TYPELESS depth texture、D32_FLOAT DSV、R32_FLOAT SRV；均 single mip、single sample。新增 `shaders/hosiery_shadow.hlsl` 作獨立 SM5.0 VS/PS。VS 讀取 renderer 既有 position VB 與 hosiery attribute slot 1 的 stretch；PS 寫入 intact yarn coverage `1/(1+2.65*clamp(stretch,0,5))`，G/fray channel 固定 0。這對應固定 black 120D、patterned=0、intact=1 的 no-tear source path；不建立 integrity、tear、hole 或 fray branch。

Renderer 依 HTML bounds ±2.20、near 0.25/far 9、focus (0,2.05,0)、eye offset 5 與固定 source light 建立 row-vector D3D clip matrix；D3D depth 已是 [0,1]，只將 X/Y 映射至 texture UV 並翻轉 Y。Caster 使用當前 dynamic hosiery vertex streams，每腿各 draw 一次、Cull None、depth write enabled；stocking geometry version 改變或 body-local light direction squared difference 超過 0.000018 才刷新兩個 target。offscreen pass 先解除 PS SRV 綁定，再設定 RTV/DSV；完成後恢復 scene RTV/DSV 與 viewport。所有 immediate-context 操作仍在 renderer owner thread。

Shader CSO loader 改用 `GetModuleFileNameW` 取得 executable path，動態擴大 buffer，並從 executable directory 組成絕對路徑，不再依賴 process current working directory。新舊 shader 都使用此 loader。

**後續狀態更新（2026-12-20）：**skin-side consumer、weighted 3×3 PCF、`shadowTap` contact attenuation 及 photo/grain/dermis WIC loading／sampling 已由 §14.28 完成 source integration；backbuffer sRGB RTV 由 §14.29 接通。這些只代表 source integration，不代表目標平台編譯、D3D11 debug-layer 或視覺驗收已通過；實物 120D 校準仍待取得樣本與量測資料。`yarn_shadow_light_matrix` 與 depth/coverage SRV 已由 skin-side PCF receiver 實際消費；現有 192×1 edge map 仍只服務 hosiery hem-light，不可與 per-leg yarn shadow 混用。

目前 shadow refresh 條件為 stocking geometry version 改變，或 inverse-transformed body-local light direction 與上次快取的 squared difference 超過 0.000018；world translation 不觸發刷新。固定黑色 120D 與固定 world light 不提供其他可變 material/light dirty inputs。若未來加入可變材質或光源，必須將相應版本／參數納入 dirty contract。

**No-tear 保留條件：**完整絲襪 yarn coverage 與 depth shadow 必須保留；frayed contribution 固定為零，tear mask／opening／repair 狀態分支不可新增。
### 7.10 `silk_shadercheck_validate_material_contracts`／HLSL entrypoint

Shader pipeline 至少按責任分開：solid/body/skin VS+PS、stocking VS+PS、skirt VS+PS、skirt pile VS+PS、hem／waistband 專用 PS；yarn shadow caster 使用獨立 VS+PS 或明確可重用的 stocking shadow variant。D3D11.1 shader target 應以 VS/PS/CS Shader Model 5.0 profile 編譯；每個 entrypoint 必須明確 input signature、constant-buffer packing、SRV/sampler slot 與 raster/blend/depth state。

Stocking VS 負責讀取 current particle/position、normal/stitch、rest wale、rise chart 與 stretch/elongation，輸出 world/local position、UV、normal 及材質 varying。Stocking PS 保留 black dye、facing compensation、fiber retention、knit/loop/slub/wale footprint attenuation、wale/course tangent frame 及 strip reflection；damage-only fray 分支可移除，但 intact coverage 不可移除。Yarn caster 使用獨立 `hosiery_shadow.hlsl` VS/PS，不複製 solid shader 或 foundation GPU particle architecture；VS 讀取 current POSITION 與 stretch attribute，PS 寫入 intact coverage 與 depth。

Skin PS 保留 skin layer inputs、micro-normal/roughness、body light、cavity/contact 及 §7.9 yarn shadow；skirt PS 保留 flannel、ribbon/selvage/groove、pile grazing；pile pass 以來源 0.0048 model-unit normal offset 與 wool channels 控制 fibre silhouette。不能將 skin, stocking, skirt 三種 shading 合併成單一 generic Blinn-Phong shader 後宣稱等價。

120D 的來源 coverage 是視覺 heuristic，不是物理校準結果。HOSIERY_DENIER_AND_RENDERING §6 描述 foundation branch 的舊 native shader 問題，不是本 branch 的 C/HLSL audit；其 §7 建議的新材料模型全部是候選研究方向。該研究文件 §6.10 新增 Laplanche et al. (2014) 五款黑色 class II compression stockings 的穿著式反射色度測量：這可支援未來黑色樣本的外觀比較 protocol，但 T_v 是黑／白背條的相對 CIE L* 比值，不是光譜透射率，也不是本專案 120D 的 shader alpha／coverage。§6.11 的 Lozo et al. (2022) 提供醫療壓力襪 ground／inlaid yarn 與伸長力學的研究數據，但未報告可用的黑色光學參數；該文的 120 dtex 等於 108 denier，不是本專案 120D（133.333 dtex）。兩篇研究只能協助定義後續向供應商索取或實測的結構／力學欄位，不能用作目前 shader constants。先實作 HTML shader baseline，再依該文件 Phase 0 建立同光源／相機／尺度的比較；只有取得目標產品的材料資料與受控光學量測後，才評估 §7 的 layered BSDF、pore/transmittance separation 或 multi-scale aggregation。


#### 7.10.1 Stocking coverage、stretch retention 與 yarn relief 數學

以下是 silk.html 黑色 hosiery shader 的視覺方程，不是物理透射模型。令 d=120、N 為當前 surface normal、V 為 view direction、e 為 source stretch extension：

$$b=0.246+0.0060d=0.966,\quad f=\max(0.20,|N\cdot V|^{0.71})$$

$$\rho_0=1-(1-b)^{1/f},\quad R(e)=\frac{1}{1+2.65\min(5,\max(0,e))}$$

$$\rho_{sheet}=1-\left(1-\min(0.992,\max(0.001,\rho_0))\right)^{R(e)}$$

黑色固定路徑的 patterned=0，因此 yarn pattern coverage 分支不執行；no-tear 的 intact=1、frayed contribution=0。source stretched knit term 為：

$$rib=band(189u+0.13\cos(82\tau v)),\quad K=mix(0.53\,knit+0.47\,rib,rib,0.55\,smooth(0.65,1.8,pull))$$

$$\rho=\rho_{sheet}+0.094K(1-R(e))\sqrt{R(e)},\quad alpha=\min(0.98,\max(0,\rho))$$

這個 base=0.966 是 HTML 將 denier 直接代入的 empirical term；不能解讀為 96.6% 真實纖維覆蓋率或實測孔隙率。120D 的物理意義是 yarn linear density；沒有總絲數／DPF、纖維密度與截面、紗線結構、course/wale、stitch length、穿著伸長與 finish 資料，就不能從 120D 推導 opacity、fiber diameter 或 transmission。foundation branch 的 HOSIERY_DENIER_AND_RENDERING.md 頂端 50D temporary runtime override 僅是該 branch 歷史比較設定；不得覆蓋本 branch 120D。

Yarn relief 以 open coverage 的 screen derivatives 建立 slope：令 P 為 surface point、C 為 yarn coverage：

$$A=P_y\times N,\quad B=N\times P_x,\quad q=P_x\cdot A$$

$$g=\frac{(A\,C_x+B\,C_y)\,sign(q)}{\max(|q|,10^{-10})},\quad slope=g\cdot\frac{0.0014}{\max(1,\lVert g\rVert\cdot0.0035)}$$

$$N_f=\widehat{N-slope}$$

其中 P_x/P_y、C_x/C_y 分別是 screen-space derivatives；A、B 只是導數投影中間量，不是材質方向參數。這個細節是 filtered coverage 的 sub-millimetre relief approximation；在遠距 minification 時必須保留 derivative filtering，不能用固定 vertex normal bump 直接代替。

本專案可移除 damage mask、holes、tear opening 與 fray contribution，但必須保留 intact coverage、stretch retention、knit/rib response、wale/course tangent frame、skin contact 與 §7.9 yarn shadow。HOSIERY_DENIER_AND_RENDERING.md §7 的多尺度紗線／孔隙／BSDF 只屬待校準研究方向；未取得實物 COA、顯微影像及受控透射／反射量測前，不得寫入假精確 DPF、IOR、roughness、孔隙率或纖維直徑。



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

silk.html 明確設定 renderer output color space 為 sRGB。Native 選擇：swap chain 保持 DXGI_FORMAT_R8G8B8A8_UNORM，backbuffer RTV 明確使用 DXGI_FORMAT_R8G8B8A8_UNORM_SRGB；RTV 寫入時作一次 linear-to-sRGB encoding，不另加 HLSL gamma encoding。Device 初始化檢查 sRGB format 的 D3D11_FORMAT_SUPPORT_RENDER_TARGET 與 D3D11_FORMAT_SUPPORT_BLENDABLE；Feature Level 11_1 對 sRGB render target 的 alpha blending 在 linear space 執行。Data／normal／depth／coverage 不因 backbuffer 是 sRGB 就改成 sRGB SRV；photo／grain／dermis 依 §7.1.3 保留各自 UNORM sampling 語意。Source 尚待目標 runtime 驗證。

#### 7.10.3 Geometry vertex data、index data 與 GPU ownership

- Body、briefs、skirt、hem、waistband 的 rest geometry、UV chart、index topology 及 collider lookup 先由 CPU 依 §3、§5 的來源曲線／拓樸建置。靜態 VB/IB 使用 default／immutable resource；每 frame 不重建 topology。HLSL VS 負責 transform、normal transform 與 varying preparation；PS 負責 material shading。
- Hosiery grid 的來源參數為 grid_u=128、grid_v=140；每條腿有 129×141=18,189 粒子，兩腿合計 36,378。每 cell 由兩個 triangles 組成；若採 16-bit index，需確認合併後 vertex index（含 seam duplicate column）沒有超過 65,535。
- Stocking render pass 可用 UV vertex stream 加 SV_VertexID 讀 structured particle buffer，避免每 substep 再上傳一次全部 deformed positions；index buffer 仍是固定 topology。若 CPU ray-picking 依賴 deformed vertex positions，GPU-only simulation 後不能繼續使用舊 CPU mesh；GPU picking 或經驗證的低頻 proxy 必須另立方案，見 §7.11.6。
- Dynamic skirt render vertex 可由 CPU solver 寫入 staging array，等 CPU job barrier 完成後一次 Map／upload。若採 buffer ring，使用 WRITE_DISCARD／WRITE_NO_OVERWRITE 的精確區間契約，參照 D3D_11_1_OPT_GUIDE；不可覆寫 GPU 尚在讀取的區域。
- HLSL input/output semantics、buffer stride、CB offsets、SRV/UAV slots、sampler slots 都應在 build-time D3DReflect test 與 C sizeof／offsetof／_Static_assert 中驗證。VS／PS varying count、interpolation mode、precision、SV_IsFrontFace 使用逐 pass 核對；欄位名稱相同不代表 ABI 相同。

#### 7.10.4 HOSIERY denier、紗線結構與光學校準輸入

本節是 Stage 3A material parameter data／校準 contract。HOSIERY shader／transparent pass、獨立 skin WIC maps、per-leg intact-yarn caster 與 skin-side PCF receiver 已完成 source integration（§7.10.5、§14.27–§14.29）；目前仍無實物測量值，亦不表示完整 skirt material 或目標平台 acceptance 已完成。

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
- solid.hlsl 僅保留給未分配專用材質的 diagnostic geometry；目前 yoke／abdomen／pelvic saddle 由 §7.10.8 torso skin passes 消費，briefs 由 §7.10.7 消費，skirt 由 §7.10.6 消費；skin shader、獨立 WIC skin maps、每腿 1024² intact-yarn caster／depth＋coverage targets、weighted 3×3 PCF receiver，以及 HOSIERY transparent pass 均已完成 source integration（§7.9、§7.10.5、§14.27–§14.29）。120D base=0.966 仍只是 HTML legacy empirical term；實物材料量測／校準、skirt wool/pile pipeline 已於 §7.10.6 source-integrated；目標平台 acceptance 尚未完成。反射、吸收、transmission、pore coverage 與 shadow contribution 必須使用不同語意欄位。
- 原始 `base=0.246+0.0060×120=0.966` 只標示 legacy empirical visual term。不可將其改稱物理 coverage／opacity；也不可把 CIE L* ratio 或 covering-level trend 直接塞入 alpha。任何 calibration 需記錄來源樣本、量測幾何、stretch、illumination、background、reference image、parameter fit 及 uncertainty。
- `docs/HOSIERY_DENIER_AND_RENDERING.md` §§2、6.10–6.13、7 與 References [18]–[27] 是 research/data provenance；缺少實物 COA／樣本和測量時，本節的參數只可標為 unknown／uncalibrated。



### 7.10.5 Native HOSIERY shader／alpha renderer：dev branch source integration

本節記錄實際加入的 source，不宣稱通過編譯或 runtime acceptance。

**HLSL／material path**

- Makefile 現已加入 hosiery_vs_main／hosiery_ps_main 的 shader_checker build rules，目標 profiles 為 vs_5_0／ps_5_0；本輪沒有執行 checker。D3DCompiler 仍只供 build-time checker 使用，不加入應用程式 link。
- VS／PS ABI 分成兩個 vertex slots：slot 0 是既有 position／normal（24 bytes）；slot 1 是新增 UV／restWale／restPosition／stretch（36 bytes）。C 以 sizeof／offsetof static assertions 固定欄位 offsets；每次 stocking upload 同步兩個 dynamic VBs。
- 固定 path 為 black dye RGB=(0.092,0.091,0.098)、denier=120、legacy base=0.246+0.0060×120=0.966、patterned=0、ivory=0、intact=1。保留 view-angle coverage、stretch retention、knit／loop／slub／wale screen filtering、rise chart、rest-wale tangent frame、softbox／silk／rim elongated reflection、hemLight 與 seatContact。0.966 是 legacy visual heuristic，並非 physical opacity／porosity。Integrity mask、tear／hole／fray、pattern-only open-weave branches 不移植。
- HLSL 使用 fwidth／ddx／ddy 的衍生量只在 PS 執行；VS 僅傳遞 attributes 並產生 rise chart。Shader model 固定 SM5.0。
- HOSIERY `phase[0]` 已接上 display clock：native 以獨立累積、未受 physics 55 ms clamp 影響的 display clock，按 `0.68 rad/s` 換算 HTML 的 `(ms * 0.00068) % TAU`，驅動 HLSL softbox 方向；source 已接通，尚待 UCRT64／實機驗證。HTML 的 `reduced` 分支會停用 phase；native 尚未接入等價的 reduced-motion preference，因此目前在 app 前景執行時持續動畫。

**D3D11 pass／resource ownership**

- HOSIERY 使用獨立 VS／PS、input layout、128-byte constant buffer、alpha blend state（SRC_ALPHA／INV_SRC_ALPHA）、LESS_EQUAL depth test、depth-write disabled。每腿先 Cull Front 再 Cull Back，兩腿先後依 HTML predicate 0.78*sin(yaw)+0.10*cos(yaw)>0 排 far／near；沒有使用 OIT 或 per-triangle sorting。
- 192×1 edge map 從當前 skirt render mesh hem boundary（576 segments）CPU 產生，RGBA8 texture、SRV 與 wrap-U linear sampler 在 renderer initialize 建立；silk_renderer_update_skirt_meshes 完成 dirty mesh upload 後更新 texture；draw 後 unbind SRV，避免後續 UpdateSubresource 的 resource hazard。
- Renderer cleanup 釋放 hosiery second VB、VS／PS、input layout、constant buffer、rasterizer／blend／depth states、edge texture／SRV／sampler；partial initialization 仍走既有 renderer destroy path。

**Assets**

- textures/skin_photo.png（256×512）、skin_grain.png（192×192）、skin_dermis.jpg（768×768）保持三個獨立檔案；Makefile stage 至 executable-adjacent build tree 與 dist package。src/resources.c 以 WIC 分別載入，shaders/skin.hlsl 消費三張 map；它們仍是 skin maps，不是 yarn pattern tile。Fixed black hosiery 的 patterned=0，不建立 pattern-only yarnTile；brushedWool 仍是 skirt 的 CPU procedural tile。

**仍未完成的 hosiery appearance acceptance**

- 目標 Windows toolchain 尚未編譯 WIC／skin／hosiery／shadow HLSL，亦未執行 Debug／Release build、shader checker、math tests、package／PE import audit。
- Skin map 的 top-down orientation、UV、packed-channel 語意與 minification sampling 尚未用目標畫面／測試圖核實；不可只憑 source 推論視覺相等。
- sRGB backbuffer 已在 source 使用 UNORM swap-chain + UNORM_SRGB RTV，並檢查 render-target／blend support；實際 RTV 建立、sRGB output 與透明混合結果仍待 D3D11.1 runtime acceptance。
- 120D empirical shader constants 尚未以實物樣本校準；不得推定物理 opacity、孔隙率或纖維尺寸。default skirt wool source 已於 §7.10.6 integrated；目標平台 acceptance pending。
- Body quaternion／world transform 對 yarn-shadow light direction 的更新與 dirty key 擴充仍待 body transform integration；Stage 3A 不得標為 complete。



#### 7.10.6 Native default skirt wool／flannel／pile pipeline：source integration（2026-12-20）

本節記錄 dev branch 新增的來源程式，不代表 target compiler、D3D11.1 runtime 或畫面驗收已通過。原始數學與視覺契約仍以本章 §7.10.2 及 silk.html 的 createTextiles.brushedWool() 為準。

**CPU wool tile**

- 新增 src/wool.h／src/wool.c。產物為 512×512 RGBA8；LCG seed=13259；17,500 fibre strokes，其中最後 1,250 條採 raised-fibre 參數。Ground／stroke channel roles 與 shader 的 R/G/B 消費一致；alpha 固定為 255。
- 保留 periodic edge copy、stroke coverage compositing 及來源 RNG 呼叫順序。Quadratic Bézier 由 16 個 line segments 近似，再以 segment-distance coverage rasterize；這不是 Canvas renderer 的逐像素相同實作，必須保留 target screenshot 比對這項驗收。
- 新增 tests/wool_test.c，檢查兩次生成逐 byte deterministic、alpha 全為 255、raised-fibre B channel 非空、ground channels 非空與 G-channel range。Makefile 的 wool_test 已加入 make test，但尚未執行。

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

- 本工作環境沒有目標 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 runtime 或可用 HLSL compiler；本節當時尚未執行 Debug／Release build、make test、六個 skirt shader entries、package／PE audit 或 D3D11.1 hardware runtime。現行完整 shader output list 已於後續增加 briefs 與 torso entries；目前驗收清單見 §7.10.7–§7.10.8。
- 現有 tests/compile.log、tests/debug.log 未修改；其 GPU timing baseline 不代表新增 skirt pass 的 GPU cost。使用者提供的 Debug／Release 畫面正常回報是本次 source 修改之前的基線，不能代替新 skirt material 畫面檢查。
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
- Existing tests/compile.log 與 tests/debug.log 早於這個 slice，不含 briefs CSOs。需在目標機重跑 Debug／Release build、`make test`、shader checker、package／PE audit；並以 D3D11.1 檢查 front view 的 knit／stitch／seat cavity／hem light，以及 body／camera rotation 下的 lighting／tangent response。必要截圖依 §10.1 保存為 `tests/test_briefs_front_01.png`。通過前不宣稱 pixel equivalence 或 Stage 3A complete。

#### 7.10.8 Native torso yoke／abdomen／pelvic saddle skin：source integration（2026-12-20）

本節依本 branch `silk.html` 的 torso material／geometry contracts；原始位置以 [yoke](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39893-L39920)、[pelvic saddle](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39922-L40030)、[abdomen／heightAboveBand](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40845-L40920) 為準。此節原先記錄 source integration；後續目標 Debug／Release build、19 個 SM5.0 outputs 與 D3D11.1 runtime smoke 的更新狀態見 §14.36。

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
- Existing tests/compile.log／debug.log 早於這三個新 entrypoints；使用者回報的 Debug／Release 畫面正常亦是 source change 前的基線。未修改人工 logs。此輪未執行 Debug／Release build、`make test`、三個新增 entrypoints 的 SM5.0 compile、package／PE audit 或 D3D11.1 runtime／visual test。
- 目前這些目標 build／shader／package／PE audit 已由最新 `tests/compile.log` 記錄，D3D11.1 pipeline creation／正常 shutdown 亦見最新 `tests/debug.log`，使用者另回報 Debug／Release 畫面功能正常；精確紀錄見 §14.36。仍需保留 yoke／saddle seam、abdomen navel detail、waistband concealment、body Z rotation 下 world-space tangent／lighting、briefs／skirt／hosiery 與 camera／picker／drag 的逐項 reference acceptance。最新 log 沒有獨立記錄 D3D11 debug-layer hazard audit、pixel diff 或材料校準，因此不據此宣稱 visual equivalence 或 Stage 3A complete。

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

1. 入口為 `scripts/build.sh debug`／`release`／`clean`。debug／release 在 link 前執行 `silk_shadercheck_validate_material_contracts` 與 `silk_shadercheck_compile`；核對 HLSL entrypoint、CSO 非空、input signature、CB offsets／sizes、resource slots，並以 `D3DReflect` 結果對照 C `sizeof`／`offsetof`／`_Static_assert`。
2. C translation units 靜態 link 為單一 exe；CSO staging 至 exe sibling `shader/`，必要 image assets staging 至 `textures/`。Runtime 不讀 HLSL source，也不載入專案 DLL／plugin。未來 HLSL optimization 前仍須先讀 `docs/D3D_11_1_OPT_GUIDE` 並回查 Microsoft 官方文件；本次未進行 shader optimization。

#### 8.2.2 Runtime startup 與場景建置

1. `WinMain` → `silk_debug_initialize`（debug only）→ `silk_win32_set_executable_directory`；驗證 exe sibling `shader/`、`textures/`。Debug build 隨後呼叫 `silk_debug_open_log`：保留 inherited stderr redirect，否則開啟 exe sibling `tests/debug.log`。路徑或資產失敗即進入統一 cleanup，不可依賴啟動 shell 的 working directory 解析 runtime assets。
2. `silk_scene_build` 順序：`silk_geometry_prepare_arch_offsets` → `silk_jobs_init` → body job（`silk_geometry_build_body`／`silk_geometry_build_leg`）與 hosiery job（左右側 `silk_geometry_build_stocking_mesh`，含 bridge bands）→ `silk_jobs_wait` barrier → `silk_geometry_build_rise_stitch_graph`（initial joined normals）→ `silk_geometry_build_pelvic_saddle_mesh` → `silk_geometry_build_briefs`（modalBriefs）→ `silk_skirt_build_collision_hull` → `silk_geometry_build_skirt`／`silk_skirt_initialize`（rest mesh、sim mapping、208-step calm pre-roll）→ `silk_geometry_build_leg_colliders` → `silk_body_calculate_pose_travel` → rest-wale／rise attributes → completeness gate。
3. 若 worker pool 初始化失敗，改由 caller thread serial build。若只成功提交部分 jobs，先 wait 已提交工作，再執行未提交工作；不得對仍被 worker 寫入的 output 啟動同步 fallback。`silk_body_calculate_pose_travel` 在此處建立 pose rows／collider travel，非 frame-time 工作。
4. Completeness gate 通過後，`silk_win32_create_window` → `silk_renderer_create_device`（要求 Feature Level 11_1）→ `silk_renderer_create_resources`；後者載入 CSO（`silk_renderer_load_shader_blobs`）、image assets（`silk_resources_load_texture`）並建立程序式 wool tile（`silk_wool_generate`）。最後啟動 QPC，進入 message／frame loop。

#### 8.2.3 Pointer event 與互動狀態

1. `silk_win32_window_proc` 對左／右鍵、mouse move、capture／focus／activation loss 更新 SilkApp 的 camera gesture、stocking interaction 與 pointer state。左鍵先做一次 nearest-hit classification：STOCKING 且 patch／drag 初始化成功才進 STOCKING_DRAG；BACKGROUND／OTHER 進 CAMERA_ORBIT；SKIRT／INVALID／錯誤路徑 CONSUMED。Settling 時再次 nearest-hit STOCKING 會 park 舊 released patch，並以同次 press 的 captured hit 重建 patch。Nearest surface 不被穿透；OTHER 啟動 orbit 是明確 input mapping。右鍵選 PAN。WndProc 只更新 input／target，不執行 solver、不提交 D3D draw；resize 仍由 renderer-owning thread 在 frame boundary 處理。
2. silk_main message/frame loop 將同一份 SilkApp.camera 傳給 silk_renderer_draw_frame；orbit pointer move 使用 silk_camera_rotate_by_pointer_delta，right-PAN 使用 silk_camera_pan，renderer 每 frame 重建 MVP。Picker 與 drag 共用 silk_renderer_build_pointer_ray；silk_renderer_intersect_ray_plane 只負責幾何相交。
3. Stocking capture 期間的 move 會更新 SilkStockingDrag raw／bounded delta、raw_tension／tension、depth offset 與 body-local target。Picker ray 與 drag anchor／plane 使用 world space，命中點及 target 透過目前 `SilkBodyTransform` 在 world／body-local 間轉換；body transform 由 `silk_main_update_body_transform` 於每個 display frame、renderer draw 前更新。Win32 button-up／capture-loss／cancel／focus loss 會呼叫 `silk_stocking_end_drag`，釋放 held 狀態但保留 patch／drag 進入 release settling；若 settling 期間再次命中 STOCKING，則 park 舊 patch 並用同次 press 的 captured hit 建立新 patch。BACKGROUND／OTHER 仍依明確 region mapping orbit；right button 只走 camera basis／`silk_camera_pan`。
4. `silk_body_pose_advance_reflex`／`silk_body_pose_apply` 已在 main.c display-frame pre-step 接線；pose CPU transaction 與 leg-skin／stocking dynamic VBs 均在固定步批次後完成同步。`silk_stocking_step_cpu_reference`、`silk_stocking_update_derived_data` 與 fixed-step connection 亦已接線：每 frame accumulator、每 substep clear contact→stocking solve/contact deposit→skirt solve；全部 substeps 後 dirty skirt flush 一次，再對 active stocking patch 更新 derived data 並同步 stocking dynamic VBs。Skirt outer／hem dynamic VBs 於 flush 後同步；waistband 靜態。此段紀錄的是 fixed-step／pose integration 初次接線時的歷史驗證狀態；當時 2,973,559 assertions 的 log 不能證明該時點之後的 source。後續人工 log 已更新為 3,265,333 Debug assertions，涵蓋 reflex、body-swing 與 body-transform fixtures；但仍早於 §14.38 的 camera pointer-delta helper／trajectory，該新 slice 尚未 build／run。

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
3. 所有 post-substep dynamic uploads 完成後，`silk_main_update_body_transform` 將 `SilkBodySwing.offset_x`、reflex balance 與 elapsed breathing 項映射至 body Z rotation，並依 `sin(rotation) * 0.22` 設定 world-X translation。此函式在 `silk_renderer_draw_frame` 前執行；renderer、picker、drag 與 yarn-shadow light mapping 共用同一 `SilkBodyTransform`，CPU solver state 不離開 body-local。這是 source integration，目標平台 build／test／runtime 尚待驗證。
4. Body transform 與 current stocking derived data 完成後，若 geometry version 或 body-local light direction dirty，呼叫 `silk_renderer_update_yarn_shadow`。固定黑色 120D／elastic 65 的 hosiery material、skin WIC maps／`skin.hlsl` 與每腿 intact-yarn caster／depth＋coverage 的 skin-side weighted 3×3 PCF receiver均已 source-integrated；來源 coverage `base=0.966` 仍是 empirical visual term，不是實測 opacity／孔隙率。多尺度 knit、pore/transmittance 分離與 layered BSDF 仍是需實物資料／量測校準的研究候選，不是假定已採用的材質模型。目標 HLSL／C build、D3D11.1 debug-layer 與視覺驗收尚未完成；skirt wool／pile material 已於 §7.10.6 source-integrated，待目標 acceptance。
5. Renderer 目前已 source-integrate 11-slot material pass：先清除白色 diagnostic background；leg-skin slots 2／3 使用 `skin.hlsl`、各自 skin maps 與 per-leg yarn-shadow PCF；再繪製 yoke slot 0／pelvic-saddle slot 4 的 torso pelvic-skin pass、briefs slot 5 knitted pass、skirt slots 8／9／10 的 outer／hem／waistband opaque passes 與 outer pile alpha overlay、abdomen slot 1 torso-skin pass；最後依 HTML yaw predicate 將 HOSIERY slots 6／7 far-to-near 排序，每腿依序執行 Cull Front／Cull Back 透明 passes，採 alpha blend、LESS_EQUAL 與 depth-write disabled。Hosiery caster pass 以兩組 1024×1024 intact coverage／depth targets 更新 leg-skin receiver。上述專用材質 owners 自 solid diagnostic loop 排除；renderer destroy 負責其資源生命週期。11 組 index buffers 全 immutable；七組 base POSITION／NORMAL streams 與六組 dynamic leg-skin／hosiery／skirt streams 保持各自 owner。Debug-only 8-slot timestamp/disjoint ring 已 source-integrated：`renderer.scene_draw_gpu` 量測 back-buffer clear／scene material draws（不含 yarn-shadow 或 Present），`renderer.yarn_shadow_gpu` 只量測實際 dirty refresh 的 caster redraw。結果以 disjoint Frequency 換算，延遲至少 3 frames、使用 DONOTFLUSH 非阻塞輪詢；現有 log 的 GPU 數值僅為 386-frame 舊 snapshot，不能替代新 torso pass 的 runtime evidence，也不是完整 frame time／FPS。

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

Debug CPU timing scopes（2026-12-19 source candidate）：main loop 將輸出 `simulation.fixed_step_batch`、`stocking.fixed_step`、`skirt.fixed_step`、`skirt.contact_clear`、`stocking.derived_data`、`skirt.render_flush`、`skirt.render_upload`、`stocking.render_upload`。其目的在 lift path 中區分 stocking integration／collision、skirt PBD／collision、post-substep mapping 與 dynamic VB upload；batch scope 用來與子 scope 比較，不可將兩者相加。這些 scope 只在 `SILK_DEBUG` 編譯為 QPC measurement，Release 為 no-op。既有 `tests/debug.log` 沒有這批 scopes，必須由新 binary 執行相同 drag trajectory 才有資料；renderer 的 CPU Present scope 不代表 GPU time 或 FPS。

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

## 11. 本文件未宣稱的事項

既有人工 build／runtime evidence 見 §14.36：目前 `tests/compile.log` 記錄 Debug regression **3,265,455 assertions PASS**、113-step serial／parallel trajectory、jobs／wool tests、Debug／Release 各 19 個 SM5.0 outputs 與 package／PE audit；Release 依現行 policy 不執行獨立 regression executables。`tests/debug.log` 最新 shutdown summary 為 **508 frames**、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。使用者回報最新 Debug／Release 畫面功能正常，但未提交本次原始 screenshot／pixel diff；上述 build/runtime logs 不等同逐材質 pixel acceptance.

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


## 13. 2026-12-19 release-settling input and render-collision follow-up

**Historical input state:** the pointer description below records the 2026-12-19 revision and is superseded by the region-aware current contract in §14.20.

### Pointer ownership versus retained solver state

A retained non-NONE stocking interaction kind means the solver patch still exists; it does not mean the pointer is still held. The current input owner is tracked separately by `SilkLeftButtonState`. The original 2026-12-19 implementation used NONE→CAMERA_ORBIT and treated other blocked surfaces as CONSUMED; this historical mapping was superseded by §14.20. At the 2026-12-19 snapshot, the mapping validated each nearest pick into BACKGROUND／STOCKING／SKIRT／OTHER／INVALID: BACKGROUND and OTHER→CAMERA_ORBIT; successfully initialized STOCKING→STOCKING_DRAG; SKIRT, invalid input and settling-time STOCKING→CONSUMED. The press-scoped owner remained immutable until release. No mouse-move path called the picker or changed region. A settling patch remained solver-owned after mouse-up, and a later left click on that hosiery was consumed until its own mouse-up. This historical settling rule was later superseded by §14.20's immediate park/re-grab path.

This only fixes pointer gating. Main-loop CPU phases remain synchronous and can still delay the message pump; frame drop and input ownership are separate acceptance questions.

### Render-vertex collision broadphase

`silk_skirt_collide_render_vertex` now uses the existing two-adjacent-row current maximum plus the same effective waist-dependent padding as a conservative squared-radius rejection. Because the exact collision sampler uses bilinear angular and height interpolation, a candidate support radius cannot exceed the maximum support in either adjacent height row. Definite misses skip the exact angular sample; candidates preserve the original exact sampler, padding and radial projection. The current maxima include stocking contact deposits and return to base maxima when contact is cleared. This does not change simulation-node collision, face correction order, render mapping, panel separation, or flush scheduling.

Regression samples fractional positions within every hull height interval and non-grid azimuths; it checks the invariant for base hull, after contact deposit, and after contact clear. This regression is source-only until executed by the target UCRT64 test binary.

### Baseline and limits

Latest pre-change Debug CPU profiles: fixed-step batch avg 44.3564 ms; render flush avg 24.4366 ms; stocking derived-data avg 12.8031 ms; skirt fixed-step avg 6.9016 ms; stocking fixed-step avg 3.7740 ms. Batch timing contains nested solver scopes; do not add nested averages to it. These are CPU measurements, not GPU timings or before/after evidence. No claim of performance gain can be made before identical UCRT64 Debug/Release tests and the same lift/release hardware scenario are rerun.


## 14. 2026-12-19 synchronous CPU jobs and settling hit-test correction

### CPU job system is a core execution pillar

`src/jobs.c`／`src/jobs.h` now provide a bounded Windows worker pool and synchronous fork-join `silk_jobs_parallel_for`. The caller thread participates; up to eight background workers receive disjoint half-open ranges. The queue capacity is 128. Default worker count is logical processors minus one, clamped to [1,8]. A missing pool, small workload, or rejected enqueue runs the affected range on the caller thread. Every submitted range is joined before return; callback failure is aggregated without abandoning other ranges. This API intentionally does not expose detached/asynchronous jobs.

Runtime lifetime: WinMain initializes the pool before scene construction. Every dispatch returns before its caller can continue to the next dependent phase. Shutdown occurs after renderer destruction and before CPU scene owners are freed. Worker callbacks access CPU memory only; all D3D11 immediate-context calls remain on the renderer owner thread.

### Actual parallel ranges

| Module / function | Independent range | Join / serial dependency retained |
|---|---|---|
| `silk_scene_build_geometry` | Left/right leg skin + hosiery chart builders | Join before canonical rise graph and all dependent scene geometry |
| `silk_geometry_build_leg_colliders` | Left/right radial collider owners | Join before scene validation / publication |
| `silk_stocking_step_leg_patch` | Per-node velocity from old displacement snapshot | Join before serial integration / collision / face correction |
| `silk_stocking_step_rise_patch` | Per-node force/velocity from old displacement snapshot | Join before serial integration / collision / canonical copy fan-out |
| `silk_stocking_update_derived_data` | Two chart-local normals / bounds staging outputs | Rise-stitch joined normals, validation and commit remain ordered |
| Skirt render-map construction | Per-render-vertex four-node map | Join before use by the skirt solver |
| `silk_skirt_flush_render_mesh` | Per-render-vertex interpolation | Join before panel separation and derived mesh data |
| `silk_skirt_separate_panels` | Final per-column panel correction | Angle preparation and per-column row traversal remain ordered |
| Hem-facing update | Per-hem vertex construction | Join before normal generation / seam closure / bounds |

No multi-threading was added to stocking shared-face corrections, contact max reduction, skirt Verlet in-place integration, three-round in-place PBD, shared-vertex normal accumulation, periodic seam reduction, or edge-shadow bins. Their dependency/read-write sets are not disjoint under the current algorithms. In particular, changing the skirt PBD to Jacobi or reordering the original constraints would change the reference solver rather than merely improve scheduling.

### Settling click classification

The previous WndProc skipped `silk_renderer_pick_surface` while a release-settling patch existed, then fell through to the camera ROTATE path. Since the retained patch kind describes solver ownership rather than a physically held pointer, any left click during settling could be interpreted as background orbit, even above visible hosiery.

The 2026-12-19 WndProc revision performed nearest-hit classification during settling: BLOCKED and settling-time STOCKING hits were consumed, and NONE alone started orbit. That was the behavior at that revision, not the current routing rule. §14.20 supersedes that intermediate behavior with explicit region classification and immediate re-grab: OTHER surfaces can orbit, SKIRT remains consumed pending its own drag state, and a STOCKING hit during settling parks the released patch before constructing a replacement from the captured hit. The earlier recommendation for a future topology/state-rebase feature is historical; the current implementation uses the source park semantics and captured-hit builders described in §14.20.

### Verification status

The user reports that the pre-change Debug and Release builds both show correct stocking-to-skirt response and noticeably improved frame pacing; their remaining issue was the settling-period click classification. These are user-provided hardware observations, not a test of the new source. The new job core, range callbacks, WndProc fix, and regression tests have **not** been compiled or run in the target MSYS2 UCRT64 / Windows D3D11.1 environment here. Existing `tests/compile.log` and `tests/debug.log` predate these source changes and remain untouched; they are not evidence for this update.


## 14.20 2026-12-20 left-button hit-region classification and gesture ownership

The left-button gesture is a press-scoped transaction. `WM_LBUTTONDOWN` first assigns `SILK_LEFT_BUTTON_STATE_CONSUMED`, captures the window, validates the current viewport, and performs exactly one nearest-hit query. The input-facing region classifier validates the disposition/surface pair before the owner is changed.

| `SilkRendererPickRegion` | Meaning | Left-button owner | `WM_MOUSEMOVE` |
|---|---|---|---|
| `BACKGROUND` | `NONE` disposition paired with `NONE` surface | `CAMERA_ORBIT` | Rotate camera only |
| `OTHER` | Nearest hit is torso／abdomen／leg skin／pelvic saddle／briefs; outside hosiery/skirt regions | `CAMERA_ORBIT` | Rotate camera only |
| `STOCKING` | Nearest hit is left or right stocking | `STOCKING_DRAG` after patch and drag initialization succeed | Update selected ordinary／rise patch target only |
| `SKIRT` | Nearest hit is skirt outer／waistband／hem-facing | `CONSUMED` until release; native skirt drag is not implemented | Ignore movement |
| `INVALID` | Null pick or inconsistent/unknown disposition-surface pair | `CONSUMED` until release | Ignore movement |

When the first nearest hit is STOCKING while a previous stocking interaction is release-settling, the handler does not consume the click. It calls silk_stocking_park_released_patch() for the initialized released patch, clears the old interaction, and continues patch construction using the hit captured before parking. This deliberately does not issue a second ray query: silk.html beginGrab() obtains the hit point, triangle, barycentric coordinates and UV first, calls parkPatch(), then builds the new patch from those saved values. Native's normal builders intentionally require a static rest-chart hit, while the renderer picker reads current/deformed stocking positions. Reusing the captured dynamic `pick.position` with the normal builder would fail its 0.0001 rest-position comparison after park. The re-grab path therefore uses `silk_stocking_build_leg_patch_from_captured_hit()`／`silk_stocking_build_rise_patch_from_captured_hit()`: these variants keep the original contact for drag-plane anchoring and rise BFS, while still validating triangle indices, barycentric weights and UV against rest topology. The ordinary static builders remain strict and unchanged. A successful park restores the affected chart(s) to rest positions, rest normals, zero stretch and rest bounds before the replacement grab; this may visibly snap the remainder of the old rebound to rest, matching the source parkPatch() contract rather than blending two active patches. If park validation fails, the click remains CONSUMED and the previous solver state is left intact. Clicks on BACKGROUND／OTHER during settling keep the old patch alive and route to orbit; SKIRT／INVALID, stale viewport, picker failure and patch/drag setup failure remain CONSUMED. The default CONSUMED assignment prevents a failed or partially initialized gesture from falling through into orbit or a solver. The nearest-hit result is never bypassed: an OTHER surface may start orbit because that is the selected control mapping, not because the picker re-tests through that surface.

The skirt region is deliberately not mapped to STOCKING_DRAG. The original application has a separate skirt drape interaction, but the native branch does not yet have its skirt drag state/target lifecycle. A future implementation must introduce a dedicated skirt-drag owner and corresponding pointer-move/release/solver path. Until then a skirt press is consumed and cannot accidentally start hosiery physics or camera orbit.

The owner remains immutable until `WM_LBUTTONUP` or cancellation. `WM_MOUSEMOVE` does not call the picker or change region. `WM_LBUTTONUP` ends only the left owner and sets it to NONE; a stocking patch releases `held` but remains alive for CPU release settling. `WM_KILLFOCUS`, `WM_CAPTURECHANGED`, `WM_CANCELMODE`, application deactivation, close/destroy and main shutdown use common cleanup to end both left and right gesture owners, clear left state and camera gesture, then release shared capture once. Wheel zoom and competing mouse gestures remain gated while a left owner is active.

Regression coverage in `tests/math_test.c` checks every known region surface, both hosiery sides, empty background, null pick, inconsistent disposition/surface pairs and unknown enum values. The nearest-hit fixture checks real SKIRT, STOCKING, OTHER and BACKGROUND mappings. A further `silk_test_stocking_release_patch_replacement()` fixture rejects parking while held, uses nonzero deformed contacts, verifies strict rest-hit builders reject them while captured-hit builders accept them, then verifies ordinary and cross-chart rise parking restores positions／normals／stretch／bounds and rebuilds both patch types from the same pre-park captured hit. These additions are source-level tests until run by the target UCRT64 build.

**Manual target regression matrix:** (1) press on either stocking chart, move across skirt／other surface／background, and confirm the original stocking patch alone receives updates; (2) press on skirt outer／waistband／hem-facing and confirm CONSUMED until up, with no orbit or stocking patch; (3) press on body／skin／saddle／briefs and confirm CAMERA_ORBIT; (4) press on empty background and confirm CAMERA_ORBIT; (5) during release settling, click hosiery before and after several solver steps and confirm the old patch is parked and the same press starts a new ordinary／rise patch; verify the first click uses its captured pre-park hit and the mesh is restored to rest before the new patch advances; (6) during settling click BACKGROUND／OTHER and confirm orbit without parking the old patch; (7) verify SKIRT／INVALID remain CONSUMED; (8) release each owner outside the client area, force focus/capture loss, and confirm the common cleanup clears both gesture states; (9) verify unrelated left-up does not terminate right PAN.

The previous validation set is marked PASS on the user's explicit confirmation in this conversation; its logs were not re-read. This confirmation applies to the pre-existing baseline, not automatically to the new immediate re-grab implementation. The new park/replacement regression source and Win32/D3D upload path still require target MSYS2 UCRT64 Debug／Release build, `make test`, package／PE audit and Windows D3D11.1 runtime acceptance.

## 14.24 2026-12-20 display-frame reflex／bilateral leg-pose integration

本輪依 §4.9／silk.html §43325–43530 新增 src/body_pose.h／src/body_pose.c。Owner 由 SilkApp 持有，初始化於 scene geometry build／validation 後、renderer/window 建立前；shutdown 時先 join jobs，再 destroy pose owner，最後 destroy scene。Controller 保留 onset、excitation、lastLoad、active side、following、balance 與 critically-damped value／velocity；loaded 條件為 held 且 tension>0.065，onset threshold 0.055 s。tear pulse／damage relief 不移植。Balance state 已於後續 §14.33 由 `silk_main_update_body_transform` 消費；本節記錄的是 pose controller 初次接入時的狀態。

Pose application 在 display frame、fixed accumulator 前執行。每個 geometry row 先取 silk_geometry_sample_leg_pose_travel 的 full-load offset，再乘該側 current pose amount；同一 amount 亦套用至 collider row centers。Candidate skin／hosiery arrays 先重建 normals／bounds、rest wale 與 cross-chart rise normals，再驗證兩側 collider rows，完成後才發布。若無 active patch，current hosiery positions 直接回到 posed rest；若有 ordinary／rise patch，保留 current-minus-old-rest displacement。Commit 時亦將 active patch node 的 rest_normal、previous_position rebase 到新 posed surface，displacement／velocity 與原始 drag anchor 不清除。這對應 HTML setLegPose 的 live-patch branch，並避免 native solver 在下一 fixed step 將 pose movement 當成 velocity。

src/stocking.c strain anchor load 已從 current_anchor - drag.anchor_rest_position 改為 current_anchor - mesh->rest_positions[anchor]；drag.anchor_rest_position 仍留在 solver target offset equation。這是分離 fabric strain 與 initial drag anchor reference 所必需，否則 reflex rest translation 會誤報為絲襪拉伸負載。

Renderer leg skin slots 2／3 改用 DYNAMIC／CPU_WRITE vertex buffers，silk_renderer_update_leg_skin_meshes 在 CPU geometry transaction 後更新。Stocking slots 6／7、skirt slots 8／9 仍依原本 post-solver／post-flush 時點更新。新 test source 涵蓋 full-load sampler sign／range、pose amount scaling、bilateral skin／hosiery movement、collider center、active patch frame rebase、release restore 與 unchanged no-op。

本節是 2026-12-20 display-frame pose integration 的歷史切片；其當時未完成項目已由後續 source slices 推進：pull-swing 於 §26 接線，body-group transform／world matrix 與 transform-aware picker／renderer／yarn-shadow light mapping 於 §14.33 接線；skin maps／skin shader／PCF receiver 與 hosiery transparent ordering 於 §§14.28–14.31 接線。這些均為 source integration，目標 UCRT64／D3D11.1 build、math tests、debug-layer 與視覺驗收仍待執行。Skirt wool／pile material 已於 §7.10.6 source-integrated，目標驗收仍待完成。

## 14.28 2026-12-20 independent skin maps／WIC loader／yarn-shadow receiver

本節記錄 HOSIERY 外觀的 skin-side consumer source slice；不代表 Stage 3A 已通過目標平台驗收。

### 資產及 owner

- 既有 textures/skin_dermis.jpg（768×768）、textures/skin_grain.png（192×192）、textures/skin_photo.png（256×512）維持三個獨立 asset、三個 ID3D11Texture2D 與三個 SRV。它們是 skin appearance maps，不是 hosiery yarn tile；本 branch 固定 patterned=0，不應為 plain black 120D 另造 pattern-only texture。
- src/resources.c 以 GetModuleFileNameW 建立 executable-adjacent textures/ absolute path，透過 WIC decoder frame 0 → GUID_WICPixelFormat32bppRGBA converter → dimensions/overflow validation → CopyPixels 取得 top-down RGBA8。
- CoInitializeEx(COINIT_MULTITHREADED) 只有在 SUCCEEDED 時配對 CoUninitialize；RPC_E_CHANGED_MODE 沿用呼叫執行緒原 apartment，不執行錯誤的 uninitialize。WIC factory／decoder／frame／converter 只在 loader scope 存活；D3D texture／SRV 由 renderer owner 持有並在共同 destroy 釋放。
- WIC top-down row 0 對應 D3D texture v=0。原 HTML TextureLoader 的 flipY 是對 OpenGL upload convention 的補償；D3D11 不再做第二次 vertical flip。這項座標判斷仍須在 Windows 畫面驗證。
- Photo 使用 linear clamp sampler；dermis 使用 wrap／anisotropy 8；grain 使用 wrap／anisotropy 4。RGBA8 UNORM 不會自動將 dermis/grain packed data 當 sRGB 轉換。Mip autogen 僅在 format support 同時允許 MIP_AUTOGEN 與 render-target 時啟用，否則退化成 single-level texture。

### Skin shader／binding ABI

shaders/skin.hlsl 的 skin_vs_main／skin_ps_main 由既有 tests/shader_checker.c 編譯為 SM5.0。POSITION/NORMAL 使用既有 24-byte SilkRendererDebugVertex slot 0；TEXCOORD0 使用獨立 8-byte immutable SilkRendererSkinVertex slot 1。UV 不屬於 pose transaction 的 mutable fields；pose 只更新既有 dynamic position/normal VB。

| HLSL slot | Resource | Owner |
|---|---|---|
| t0／s0 | skin photo | skin_photo_texture／linear clamp |
| t1／s1 | packed dermis | skin_dermis_texture／wrap anisotropy 8 |
| t2／s2 | skin grain | skin_grain_texture／wrap anisotropy 4 |
| t3／s3 | 192×1 skirt edge／hem input | existing edge SRV／wrap |
| t4／s4 | this leg's depth | per-leg R32_FLOAT SRV／point clamp |
| t5／s4 | this leg's intact-yarn coverage | per-leg RGBA8 SRV／point clamp |

C SilkRendererSkinConstants 與 HLSL SilkSkinConstants 為 160 bytes：mvp[16]、已完成 D3D [0,1] UV/depth bias 的 yarn_light_matrix[16]、view_direction[4]、skin_parameters[4]。_Static_assert 固定總大小及各 register-boundary offsets。左右 skin owner 分別套用 HTML 的 side 與 skinOffset 參數；不要把這些值與 hosiery chart side 混為一談。

### Yarn contact／pass order

- Skin pixel shader 對該腿 local position 乘已 bias 的 row-vector light matrix；矩陣不再重複乘 bias。UV／depth 出界直接不接收 yarn shadow。
- Weighted 3×3 PCF 延用 §7.10.2 的 bias、depth gap、distance-dependent step、coverage (R×0.15 + G×0.40)、contact attenuation 與 16-weight normalization。Caster 的 G/fray channel 目前固定為 0；保留公式是為了完整對應 reference contract，不代表啟用 damage/fray feature。
- Opaque skin depth pass 在 hosiery transparent pass 前執行；每腿只取相同 index 的 depth／coverage SRV。Draw 後解除 t0…t5 SRV，避免下一 display frame 將同一資源重新綁成 offscreen RTV／DSV 時觸發 D3D11 resource hazard。D3D immediate context 操作仍只在 renderer owner thread。
- Makefile 將 src/resources.c 加入 application sources，link ole32／windowscodecs，並以既有 shader checker 建立 skin_vs.cso／skin_ps.cso。runtime_dirs／package 原有 texture staging 規則不變。

### 尚未驗證／不可宣稱

這是 source integration，不是 compiler 或畫面 PASS。當前執行環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3DCompiler 或 D3D11.1 runtime；WIC ABI、SM5 compile、Debug／Release link、D3D debug-layer hazards、texture orientation、material output、PCF direction／bias 與 sRGB RTV output 均未經目標平台驗證。Renderer source 已採 UNORM swap chain + UNORM_SRGB RTV，尚不可宣稱實際畫面已正確轉換。不得據此宣稱 120D 材質已校準或 Stage 3A 完成。


## 14.29 2026-12-20 pose displacement exactness／sRGB backbuffer output

### Pose transaction correction
- src/body_pose.c 的 active-patch path 現在先計算 old_current - old_rest，再把 displacement 加到 new_rest。當舊 current 與 old rest 相同，差向量精確為零，輸出 position 因而與新 rest position 逐分量相同；非零 patch displacement 仍被帶入新 pose。
- tests/math_test.c 對 x／y／z 三分量加入 exact-rest assertion，另加入非零 current displacement preservation regression。這針對測試所見的一 ULP 殘差，不修改 rest generation、patch anchor 或 pose travel。

### Output color-space path
- Swap chain 仍為 DXGI_FORMAT_R8G8B8A8_UNORM；renderer 明確建立 DXGI_FORMAT_R8G8B8A8_UNORM_SRGB render-target view，並於 device initialization 驗證該 format 支援 render-target 與 blending。
- 此 RTV 負責唯一一次 linear-to-sRGB output conversion；HLSL 不再做手動 gamma encoding。Feature Level 11_1 的 sRGB render-target blending 在 linear space 執行。
- Photo／dermis／grain 各自維持既有 UNORM sampling 語意；hem edge、depth、coverage 等資料資源仍走 linear/data path，沒有將 data texture 改成 sRGB SRV。

### Recursive impact review／verification
- Pose arithmetic 改動僅改變浮點運算結合順序；rest generation、collider rows、patch anchoring、normals、skirt solver 與 renderer upload contract 不變。
- sRGB 使用既有 renderer-owned RTV；opaque skin、透明 hosiery、white clear 與 shadow pass restore 沿用該 view，未增加 GPU resource、COM owner 或 cleanup path。Swap-chain underlying resource format 不變；destroy 仍先釋放 RTV，再釋放 swap chain。
- Microsoft API basis: https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/converting-data-color-space (documents an sRGB RTV over a UNORM swap-chain backbuffer); https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_blend_desc (Feature Levels above 9_3 blend sRGB targets in linear space).
- No target UCRT64／Windows SDK／D3DCompiler／D3D11.1 runtime is available here. Source and regression have not been compiled or executed; texture orientation, sRGB output, alpha blending and PCF still need target-runtime acceptance. This is not a PASS and Stage 3A remains incomplete.

## 14.30 2026-12-20 body pull-swing fixed-step source integration

### Source semantics and ownership
- 原始來源是 silk.html 的 physics(dt)，函式位於 [lines 43,133–43,145](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43133-L43145)。每一步先在沒有 held pull 時令 tension 依 exp(-9dt) 衰減，再取 held drag target，計算 swayX=target.x×0.065／swayY=target.y×0.05，按 spring=62／damping=6 更新 velocity，最後以新 velocity 更新 x／y offset；之後才執行 stocking solver。原頁另有 skirt pinch forcing，本專案不移植 pinch。
- Native 新增 app-owned SilkBodySwing：offset_x／offset_y／velocity_x／velocity_y／tension。State 由 SilkApp.body_swing 持有；沒有額外 allocation／cleanup owner。
- silk_body_swing_step 驗證 swing state、dt、held、body-local target 與 tension 全部有效後，在 candidate copy 上完成更新，finite checks 通過才 commit。dt 上限配合 display-clock clamp；main 僅傳入固定 1/90 s。Held 時 tension 由 drag input 更新；released／absent 時以 exp(-9dt) 衰減。Target 只在 held 時提供 forcing。
- silk_main_fixed_substep 在 transient contact clear 之後、stocking solver 之前呼叫一次；即使 patch release-settling 已結束或沒有 patch，也仍更新 oscillator。Substep 後續順序維持 stocking solve／contact deposit → skirt solver，沒有改變 solver ownership 或 D3D immediate-context ownership。

### Regression and limits
- tests/math_test.c 新增固定 dt 的 held response、no-force release settle、tension decay、release 時忽略 stale target，以及負 dt／invalid held／NaN target／NaN tension 的 failure-atomicity checks。Test 已加入 make test 既有 math_test target；本輪未執行。
- 此 source slice 只建立 pull-swing numerical state。Body rotation.z、body.position.x、world matrix、body quaternion／world-space picker conversion、renderer transforms、yarn-shadow light transform／dirty key 尚未接線；不能宣稱視覺 body swing 或完整 body transform 已完成。
- 本環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3DCompiler／D3D11.1 runtime；沒有執行 Debug／Release build、make test、shader checker 或實機驗收。Stage 3A／3B／4 仍 incomplete。


## 14.31 2026-12-20 disjoint-node skirt collision projection

### Partition boundary and execution order

`silk_skirt_simulation_step_internal` 仍保留 serial Verlet integration 與三輪 in-place PBD edge traversal。每輪的 edge constraints 完成後，才執行獨立的 node collision projection；新增 `silk_skirt_simulation_collide_range`，以既有 `silk_jobs_parallel_for` 將 node index 切成互不重疊的 half-open ranges（minimum grain 64）。

每個 callback：
- 讀取共享且在整段 collision phase 內不變的 collision hull，以及該 node 的 mobility／clearance／position；
- 只修改自己負責的 `positions[node]`，不讀寫其他 node 的 position；
- 不修改 contact hull、simulation flags 或 renderer resources。

`parallel_for` 是 synchronous：所有 range callback 完成後才返回，因此下一輪 PBD edge traversal 不會與前一輪 collision projection 重疊。沒有 worker pool 或 queue submission fallback 時，沿用 caller-thread serial execution。Callback failure 會在 barrier 後回傳失敗，呼叫端維持原本 solver failure path。

### Instrumentation and regression

- Debug profile 新增 `skirt.fixed.collision_projection`，計量每輪整個同步 `silk_jobs_parallel_for` dispatch（包含 caller／worker ranges 的執行與 join barrier），不是單一 callback 或每個 range 各自的時間；Release 的 debug macros 仍為 no-op。既有 `skirt.fixed_step` 與 `simulation.fixed_step_batch` scope 不變，巢狀指標不可相加。
- `tests/math_test.c` 新增 serial-fallback／worker-pool equivalence fixture：同一份 initialized calm state 分別在 pool shutdown 與兩個 worker 的 pool 中執行相同 fixed step，逐 node exact 比較 current／previous position，並比對 awake、dirty、gust cycle 與 wind state；完成後重設兩份 simulation，並恢復測試主流程的 worker pool。
- 這項比較檢查的是本輪 collision range 的確定性與 state equivalence，不表示測試已執行，也不單獨證明 frame-time 改善。

### Recursive impact review and acceptance gate

此切片只把原有每輪 collision node loop 換成 synchronous disjoint ranges；碰撞函式與參數、三輪次序、edge traversal、Verlet integration、calm-pose settle、contact deposit、render flush、shared-vertex normals、seam／edge-shadow reductions、CPU/GPU ownership與 D3D11 immediate-context thread 均不變。Range callback 不分配記憶體、不持有長生命週期 owner，也不增加 cleanup route。

最新人工測試 snapshot `585e5a2c22442108e96ad1c873659382199862d6` 已涵蓋此 collision-range source 與 math regression：Debug／Release math tests 各通過 3,258,546 assertions，jobs test pass；Debug log 的 `skirt.fixed.collision_projection` n=21,630、平均 0.4364 ms。這是 CPU QPC dispatch scope，不能單獨證明相對 serial 的 A/B 效能改善，也不是 GPU timing。沒有相同 trajectory 的 pre/post baseline；掉幀依使用者本次指示暫不處理。

## 14.32 2026-12-20 Windows legacy identifier collision and optimization gate

### Identifier collision correction

src/skirt.c 的 silk_skirt_separate_panels 原先使用裸識別字 near 作為欄位參考角。af185881fc04390da76cf84dacacffa6d8a23465 將 #include "debug.h" 加入同一 translation unit；src/debug.h 直接包含 <windows.h>。Windows compatibility headers 在部分 SDK／工具鏈組態中會將 near／far 定義成空 macro，因此 preprocessor 可能在編譯該區域宣告時刪除識別字。此名稱不是現代 C 標準保留字；風險來自 Windows legacy compatibility macro 的 token substitution。

此技術判斷可由以下可公開核對來源交叉確認：Microsoft Q&A〈Why this program with near pointer doesn't work?〉（提問者 Debojit Acharjee；Minxin Yu，Microsoft External Staff，2023-07-31 回覆，展示 minwindef.h 的 near macro）：https://learn.microsoft.com/en-nz/answers/questions/1338523/why-this-program-with-near-pointer-doesnt-work；GitHub issue #1486〈Windows build fails: near/far are empty macros from <windows.h> (compiler.hpp prefetch, deepseek41 prefill.cpp)〉（slavinjo，2026-12-05，記錄 Windows SDK 10.0.26100／MSVC 環境的同類編譯錯誤）：https://github.com/jesdga95/basalt/issues/1486；MinGW issue #2144〈windef.h defines for "far" and "near" should not be set by default〉（David Mathog，2013-12-04，記錄舊版 windef.h 宏污染識別字）：https://sourceforge.net/p/mingw/bugs/2144/。後兩者為其他專案／工具鏈的案例，只用於佐證 Windows header 的相容性風險，不代表 SILK 本身使用相同編譯器版本或 SDK。

本輪將變數改名為 column_reference_angle，所有運算式及執行順序保持不變。src/renderer_pick.h 註解中的自然語言 near/far 仍保留，因它不是 C 識別字。docs/NAMING_CONVENTIONS.md §2.3.1 新增跨平台 SDK／compiler macro 避用規則；不允許以 #undef 或 include 順序作為 workaround。

### 遞迴影響檢查

- 變更只涉及 silk_skirt_separate_panels 內單一區域變數宣告及其一處讀取；型別、初值、浮點運算、rounding、陣列寫入及迴圈次序完全不變。
- 無 ABI、struct layout、公開 header、shader interface、資源 ownership、job range、solver state 或 cleanup path 變動。
- 全 repository 的 C／H／HLSL 自有識別字應避免裸 near／far；註解、字串及平台 API 的固定名稱不做機械式替換。

### 性能回報與下一個切片

使用者本輪口頭回報 Debug／Release 均較前改善但仍有輕微掉幀，Release 主觀感受較佳；本輪沒有新的實機圖片。最新可讀 tests/debug.log 為 2,379 frames，CPU scope 平均值包括 simulation.fixed_step_batch 41.5968 ms、skirt.render_flush 21.5670 ms、skirt.fixed_step 7.4563 ms、stocking.fixed_step 4.0768 ms、stocking.derived_data 9.9585 ms 及 skirt.render_upload 1.4897 ms。這些 scope 有巢狀關係，不可相加；也不是 GPU timestamp、完整 frame time 或掉幀計數。此 log 沒有新加的 skirt.fixed.collision_projection scope，亦沒有 Release timing，因此不能驗證該 parallel collision slice 的效益，也不能由它判斷 Release 優於 Debug。

本節當時排定的 body transform 後續切片已由 §14.33 完成 source integration；目標 UCRT64 build／test 與 D3D11.1 視覺驗收仍待執行。新的性能基線與不擴大侵略性 solver 優化的決策更新見 docs/WORK_STATUS.md §29、docs/IMPLEMENT_PLAN.md §29。


## 14.33 2026-12-20 source-derived body-group rigid transform

### HTML semantic contract

silk.html 建立一個共同 body group（約 line 38645），skin、hosiery、briefs、skirt、hem-facing 與 waistband geometry 均為其 children；HemisphereLight 與 DirectionalLight 則位於 scene root（約 lines 42158–42161），不隨 body group 旋轉。animate(ms) 在 fixed-step simulation／drape flush 後、render 前更新 body transform（lines 43865–43869）：rotation 由 pull-swing、reflex balance 與 elapsed breathing 項組成，world-X translation 為 sin(rotation) * 0.22。本專案沒有 reduced-motion UI，因此 Native 保留預設 breathing 項。

### Native mapping

- src/silk_types.h — SilkBodyTransform 只保存 Z rotation 與 world-X translation；src/math.c／src/silk_math.h 提供 point／vector local↔world、row-vector body matrix 與 body_matrix * view_projection composition。這是 rigid transform，無 scale／shear；normal 的 inverse-transpose 等於相同 rotation。
- src/main.c — silk_main_update_body_transform 透過 silk_body_pose_get_reflex_balance 讀取 reflex balance，結合 SilkBodySwing.offset_x 與 display elapsed clock，按 HTML formula 算出 rotation／translation；在 fixed-step batch、derived-data／dynamic upload 後、silk_renderer_draw_frame 前更新。
- src/renderer.c／.h — 所有 body-owned meshes 使用同一 composed MVP；Solid／Skin constant buffers 帶入 body rotation。Solid normals 轉 world space；Skin shader 保留 local position 給 hem／seat／material functions，另以 body rotation 將 shading normals 轉 world space。HOSIERY geometry／normals 保留 local space，renderer 將 world view／key／edge light directions inverse-transform 到 local，避免重複轉 mesh vertices。
- src/renderer_pick.c／.h — pointer ray 先在 world space 建立，再 inverse-transform 成 body-local ray 與 CPU local meshes 相交；SilkRendererPick.position 仍為 body-local，供原有 patch／solver 使用。
- src/stocking.c／.h、src/win32_app.c — hit point 經 body transform 轉成 world-space drag anchor；camera-facing plane 保持 world-space；pointer delta／plane-depth correction 再 inverse-transform 為 target_body_local。這與 HTML beginGrab() 的 body.worldToLocal(point)、保留 worldAnchor／dragPlane，以及 targetFromVector() 的 inverse quaternion mapping 一致。
- Yarn shadow：caster／receiver 的 stocking positions 與 yarn_light_matrix 仍是 body-local，不將 body matrix 重複乘入 shadow projection。renderer 將固定 world light direction (-0.73, 0.52, 0.87) inverse-transform 到 body-local，並沿用 HTML yarnShadows() 的 squared-direction threshold 0.000018；shadow 只在 stocking geometry version 改變或 local light direction 差值超過門檻時刷新。Body translation 不改變 local shadow projection。新增 renderer.yarn_shadow_update Debug CPU scope。
- 不新增 D3D resource／COM owner；既有 constant-buffer layout 變更由 C sizeof／offsetof assertions 保護：Solid 144 bytes、Skin 224 bytes。shaders/solid.hlsl／shaders/skin.hlsl 使用 row-major body rotation；shaders/hosiery.hlsl 與 shaders/hosiery_shadow.hlsl 不需改變 local-space interface。

### Regression and recursive impact

tests/math_test.c 新增 silk_test_body_transform_math，覆蓋 point／vector round-trip、body matrix、MVP composition 與 failure atomicity；picker nearest-surface fixture 增加 inverse-ray regression；drag fixture 改用 SilkBodyTransform，測試 world anchor 轉換與 local target。這些是新增 regression source，尚未在目標機執行。

CPU geometry／solver／collider／patch topology、camera controls、fixed-step order、PBD／collision scheduling、GPU resource ownership、D3D11 immediate-context thread、swap chain、render target 與 cleanup order均未改動。現有 mouse orbit／pan／zoom API 不變。Body group transform 只作用於 rendering／input coordinate mapping；不將 CPU-authoritative simulation state 搬至 world space。

### Acceptance boundary

本節 body-transform source 先於最新人工測試紀錄；最新 `tests/compile.log`／`tests/debug.log` 所屬 commit 為 `585e5a2c22442108e96ad1c873659382199862d6`，其測試已涵蓋 body-transform／144-byte Solid CB／224-byte Skin CB 與 `src/renderer.c` 的 math-header fix；但不涵蓋後續 GPU profiler source commits `0242306b4cfd9dc3e2c7c12c31c564de4e9ebf02`／`54127ea6f2181c1796a18c5c07216fc60207d327`。該 log 之後的 profiler 仍須在目標 UCRT64 build、`make test`、shader checker／PE audit 與 FL 11_1 runtime 驗證；口述視覺 PASS 另見本次工作報告。



## 14.34 2026-12-20 Debug-only non-blocking GPU timestamp profiler

### Query ownership and schedule

- `src/renderer.h` 讓 `SilkRenderer` 在 `SILK_DEBUG` 下持有 8 個 query slots；每 slot 具一個 `D3D11_QUERY_TIMESTAMP_DISJOINT` 及 scene／yarn-shadow 起訖 timestamp。Query objects 由 renderer device 建立，僅 renderer-owning thread 的 immediate context 操作；CPU jobs 不接觸 context。
- 每個 render frame 最多 Begin／End 一次 disjoint query。`GetData` 最早在 3 個後續 frame 之後開始輪詢；每次 `draw_frame` 只 poll 最舊 slot 一次。`S_FALSE` 保留 slot，不 busy-loop；ring 滿時丟棄新樣本並累計 dropped。
- 以 `D3D11_ASYNC_GETDATA_DONOTFLUSH` 輪詢，不呼叫 `Flush`／不同步等待。Disjoint 或 Frequency=0 的結果不換算；有效頻率存於 slot 的 `timestamp_frequency`，避免與 frame index 混用。
- Query create／GetData failure 會記錄錯誤並停用 profiler，不使 query-support failure 成為 renderer 初始化的必要條件。Draw 中途失敗會 End disjoint 並將 slot 標為 discarded；shutdown 不等待未 ready queries。

### Measurement scope

- `renderer.scene_draw_gpu`：從主 back-buffer clear 前的 scene marker 至 opaque／skin／hosiery draws 結束後；包含 back-buffer clear 和 scene draws，不包括 yarn-shadow caster 或 swap-chain `Present`。
- `renderer.yarn_shadow_gpu`：只在 `silk_renderer_update_yarn_shadow` 判定 dirty 並實際提交兩腿 caster redraw 時記錄；cache hit 不記錄 0 ms，也不產生虛構 pass 樣本。
- GPU summary 於既有 shutdown summary 列出各 label 的 count、average、min、max、total，並列 `gpu_dropped`／`gpu_query_errors`。這些 scope 不是完整 frame time，不等同 FPS，也不能直接與 CPU QPC scopes 相加。

### Recursive impact and verification boundary

- Query COM owners 在 `silk_renderer_destroy` 的 `ClearState` 之後、context/device release 之前釋放；renderer partial initialization／query creation failure 可重入同一 cleanup，未完成 slot 只計入 dropped。
- `SILK_DEBUG` 以外不建立 profiler state／query objects；`scripts/build.sh release` 的 app 不帶 profiler，shader checker 的 build-time D3DCompiler 路徑不變。
- 本次沒有修改 HLSL、CSO、material constant buffers、shader slots、D3D resources used by scene rendering、camera、input、CPU solver、fixed-step schedule、CPU jobs 或 render ordering。白色 diagnostic background 保留。
- Source commits：`0242306b4cfd9dc3e2c7c12c31c564de4e9ebf02` 加入 profiler；`54127ea6f2181c1796a18c5c07216fc60207d327` 修正 5 個失敗分支，確保 profiler abort hook 不改變原本 `if` 的控制範圍。
- `3284cde0b156bb571c3e3c5eff51914bb77fc02c` 將六個 `Begin`／`End` 呼叫的 `ID3D11Query *` 引數明確轉型為 `ID3D11Asynchronous *`。Query slot fields、CreateQuery output、GetData results、Release calls、COM reference ownership 與 query issue／poll order 均不變。
- 六個 `Begin`／`End` pointer-type compiler diagnostics 已由 source commit `3284cde0b156bb571c3e3c5eff51914bb77fc02c` 修正。其後最新 `tests/compile.log` 已涵蓋 19 個 SM5.0 entries（Debug／Release 各一輪）、math/jobs/wool test outputs 與 package／PE audit；最新 `tests/debug.log` 記錄 FL 11_1、957 frames、`renderer.scene_draw_gpu` 953 samples／26.2997 ms average、`renderer.yarn_shadow_gpu` 469 samples／0.7791 ms average、4 dropped 與 0 query errors。完整 scope 與 acceptance boundary 見 §14.36；上述 GPU scopes 不是完整 frame time／FPS。

Microsoft API references (Microsoft Learn; these pages do not display individual authors):
- “D3D11_QUERY enumeration (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_query
- “D3D11_QUERY_DATA_TIMESTAMP_DISJOINT structure (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_query_data_timestamp_disjoint
- “ID3D11DeviceContext::GetData method (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-getdata
- “D3D11_ASYNC_GETDATA_FLAG enumeration (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_async_getdata_flag
- “ID3D11DeviceContext::Begin method (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-begin
- “ID3D11DeviceContext::End method (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-end
- “ID3D11Query interface (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nn-d3d11-id3d11query


## 14.35 2026-12-20 historical skirt wool pipeline status before target verification (superseded by §14.36)

- §7.10.6 已新增 default skirt wool／flannel／hem／waistband／pile source integration：src/wool.c／h、shaders/skirt.hlsl、renderer resource／draw passes、Makefile CSOs 與 wool_test source。這些變更晚於目前已提交的 tests/compile.log／tests/debug.log，故不得由舊 log 宣稱新 source 已編譯、測試或在 D3D11.1 實機顯示正常。
- 目前 tests/compile.log 仍記錄既有 Debug／Release build 與 3,258,546 assertions、jobs test、Solid／Hosiery／Hosiery-shadow／Skin shader compilation、package／PE audit。它沒有 skirt HLSL entries 或 wool_test result。
- 目前 tests/debug.log 記錄 384 frames、D3D11 Feature Level 11_1、GPU metrics 2 labels、gpu_dropped=3、gpu_query_errors=0；renderer.scene_draw_gpu n=381 average=18.1370 ms，renderer.yarn_shadow_gpu n=230 average=0.8074 ms。這是既有 profiler baseline，不含新 skirt draw／pile overlay；scene_draw_gpu 也不是完整 frame time／FPS。
- 沒有覆寫兩份人工測試紀錄，沒有將 source-only changes 偽裝成 target validation。目標 UCRT64 Debug／Release、make test、six skirt SM5.0 entrypoints、package／PE audit、D3D11.1 runtime 與 visual acceptance 均待實際執行。


## 14.36 2026-12-20 latest integrated Debug／Release build, runtime and profiling evidence

### Build／test／shader／package evidence

- Latest manually maintained evidence is in the current branch files [`tests/compile.log`](../tests/compile.log) and [`tests/debug.log`](../tests/debug.log). The compile log records `./scripts/build.sh debug` and `./scripts/build.sh release`; the evidence update commit is `08d084331297c0150270d39adac51f0ba1f75183`.
- Debug math/profile/geometry/skirt regression reports **3,265,455 assertions PASS** and `serial/parallel stocking-to-skirt trajectory matched: 113 fixed steps`; jobs regression passes its parallel range／serial fallback／failure-barrier checks; wool_test reports deterministic 512×512 RGBA8 output with 26,165 raised-fibre pixels and green-channel range [72,229].
- The current Debug test source registers `silk_test_camera_input_trajectory`; its pointer-delta orbit steps exercise viewport widths 320, 800, 1,024, 1,920, 2,560 and 3,440 pixels, the 340-pixel lower clamp, NaN／infinity／zero-width rejection, quaternion output and camera-basis invariants. The latest log follows the source/test commit; the intervening 13 commits changed documentation and manual logs only, not C／HLSL source. Therefore this Debug PASS covers `silk_camera_rotate_by_pointer_delta` and its API-level trajectory. It does **not** establish Win32 message／capture／focus／resize replay.
- Release follows the current policy and does not build or run standalone math／jobs／wool regression executables. Both Debug and Release compile all 19 SM5.0 runtime entrypoints (38 compilation records total): solid (2), hosiery (2), hosiery shadow (2), skin (2), torso/pelvic/abdomen skin (3), skirt/pile/hem/waistband (6), and briefs (2).
- Both package／PE audits report no MSYS2／MinGW runtime DLL imports in the application, no D3DCompiler runtime dependency in the application, and no packaged build-time `shader_checker`; the checker itself imports D3DCompiler as expected.

### D3D11.1 runtime smoke

- `tests/debug.log` records D3D11 Feature Level 11_1, three background workers plus caller, and initialization of the Debug-only 8-slot timestamp profiler.
- It records successful creation of the independent skin photo／dermis／grain pipeline; yoke／pelvic-saddle／abdomen torso skin pipelines; hosiery transparent pipeline; six skirt wool／pile pipelines; modalBriefs knit pipeline; and both 1024×1024 hosiery yarn-shadow targets. It records upload of 11 CPU meshes and ordinary／rise stocking patch, release-settling／re-grab and pointer ownership events.
- Shutdown records renderer and CPU-scene cleanup, then one summary: **508 frames**, 13 CPU metrics, 2 GPU metrics, 4 dropped queries and 0 query errors. User reports all visual functions in the latest Debug／Release builds are normal; this is user-provided visual smoke evidence, not a pixel-diff result.

### Timing interpretation and remaining limits

- CPU QPC averages (ms): `skirt.fixed.collision_projection` 0.2920; `app.message_pump` 1.0620; `simulation.fixed_step_batch` 13.8454; `skirt.render_flush` 11.3494; `skirt.render_upload` 0.7928; `renderer.yarn_shadow_update` 0.0402; `renderer.diagnostic_pass` 5.2703; `skirt.contact_clear` 0.0063; `body.swing.fixed_step` 0.0007; `skirt.fixed_step` 3.8079; `stocking.fixed_step` 1.9459; `stocking.derived_data` 4.9433; `stocking.render_upload` 1.5156.
- GPU timestamps: `renderer.scene_draw_gpu` n=504／26.2681 ms average; `renderer.yarn_shadow_gpu` n=113／0.7684 ms average. Scene draw excludes yarn-shadow and Present; yarn-shadow records only dirty caster redraws. Neither scope is complete frame time／FPS. CPU scopes are nested and must not be summed with each other or GPU scopes.
- This is one Debug trace; there are no Release runtime metrics, same-trajectory before／after A/B data, per-material GPU timings, per-material pixel comparisons, D3D11 debug-layer resource-hazard audit, complete HTML fixed-step golden states, 120D physical sample calibration or clean-machine acceptance. Do not infer speedup or full rendering equivalence from these records. Stage 5 remains in progress.

## 14.37 2026-12-20 body-group transform evaluator and display-frame regression

- HTML reference: `silk.html:43865–43869` updates body Z rotation after all fixed substeps and `drape.flush()`, before rendering. The default path clamps the combined pull-swing／reflex angle to ±0.045, adds `sin(elapsed×0.77)×0.0022`, then computes world-X translation as `sin(rotation)×0.22`. The reduced-motion browser preference is not currently represented by a Native platform setting; this helper maps the default breathing path.
- Native calculation is centralized as `silk_body_pose_evaluate_body_transform` in `src/body_pose.c`, declared in `src/body_pose.h`. `src/main.c::silk_main_update_body_transform` obtains reflex balance, supplies `SilkBodySwing.offset_x` and display elapsed time, then commits the candidate transform. The call remains after simulation／derived-data uploads and before `silk_renderer_draw_frame`.
- The C structure layout, shared body transform consumers, renderer constant buffers, picker ray conversion, drag coordinate conversion, yarn-shadow local-space mapping, fixed-step physics order and D3D resource ownership are unchanged.
- `silk_test_body_transform_animation` independently checks 450 display samples with variable display dt, rotation／translation results, both clamp limits, and invalid-input failure atomicity. This verifies the pure mapping only; it does not establish main-loop scheduling, Win32 replay, D3D runtime success or pixel identity.
- At the time this transform helper／fixture was introduced, the then-current manual logs predated it. The subsequent 3,265,333-assertion Debug log covered its 450-sample fixture; the newer 3,265,455-assertion log remains the latest aggregate. Current evidence and limits are summarized in §14.36.


## 14.38 2026-12-20 pointer-delta orbit mapping moved into camera API

- `src/camera.c` adds `silk_camera_rotate_by_pointer_delta` and `src/camera.h` declares it. It preserves the existing WndProc mapping exactly: `orbit_width=max(0.9×viewport_width,340)`, `delta_yaw=−dx×2π/orbit_width`, `delta_pitch=dy×0.0021`. Double intermediates and finite／range checks reject invalid inputs before camera mutation.
- `src/win32_app.c` now calls the shared camera helper for CAMERA_ORBIT; right-button PAN and wheel zoom paths are unchanged. No pointer-owner transition, hit classification, renderer, picker, drag, simulation, resource, HLSL／CSO or ABI behavior was changed.
- `tests/math_test.c::silk_test_camera_orbit_trajectory_step` independently computes the expected yaw／pitch, compares quaternion output, and checks camera basis／invariants. The complete camera trajectory now includes viewport widths 320, 800, 1,024, 1,920, 2,560 and 3,440 pixels, exercising the 340-pixel lower bound and different client widths; NaN／infinity／zero-width inputs must fail without changing orientation.
- Recursive impact review: Makefile already compiles `src/camera.c` in both app and Debug test source lists and already lists `src/camera.h` in `TEST_HEADERS`; no build-graph update is needed. The old inline mapping existed only in the WndProc orbit branch; `silk_camera_rotate` remains the quaternion primitive used by camera initialization and direct mathematical tests. Pan／zoom and all renderer／solver consumers remain untouched. The change follows `docs/NAMING_CONVENTIONS.md` and existing Tab／Allman formatting.
- Verification: the latest `tests/compile.log` records **3,265,455 Debug assertions PASS** and includes `silk_test_camera_input_trajectory`; the latest `tests/debug.log` records 508 runtime frames. The build-log commit follows the camera source/test commit with no intervening C／HLSL changes, so the API-level orbit regression is covered. The Debug／Release shader compilation and package／PE audits are also recorded. This still does not verify actual Win32 mouse-message／capture／focus／resize replay, per-material pixel identity or complete HTML numerical equivalence; see §14.36 for the current evidence boundary.
