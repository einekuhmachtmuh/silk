# Native D3D11 逐函式實作規格

狀態：**規格文件，尚非已實作程式碼。**  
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
| Left mouse | stocking drag; empty background rotates | 專案要求 |
| Tears/holes | not implemented | 專案排除 |

120D 的 base coverage 計算是來源 shader 的 visual heuristic：

$$b=0.246+0.0060(120)=0.966$$

不得把 0.966 寫成實測孔隙率或「96.6% 真實纖維覆蓋率」。參考研究指出 denier 不能單獨決定成品透光率；材料成分、filament count／DPF、knit gauge、course/wale、stitch length、伸長狀態與整理工序均影響外觀。沒有產品 COA／顯微影像／受控光學測量時，這些參數應標示為 empirical 或 uncalibrated。

## 1. 啟動與 Win32 application

### 1.1 `WinMain` — process entry

責任：建立 `SilkApp`，建立 diagnostics，設定 executable directory，初始化 scene、window、renderer，啟動 message/frame loop，最後依反向擁有權順序清理。

必要順序：
1. Debug build 初始化 console/stderr/log；release 不建立 profiler。
2. 取得 executable absolute path，將 current directory 或所有資源路徑固定至 executable directory。
3. 檢查同目錄 `shader/`、`textures/` 存在；錯誤訊息列出完整期望路徑。
4. 建立 CPU scene data；scene build 失敗立即走統一 shutdown。
5. 建立 window，建立 D3D11.1 renderer。
6. 啟動 QPC clock，執行 message pump 和 frame scheduler。
7. renderer destroy、scene destroy、debug summary／flush／close。

禁止把大量 scene／renderer 工作寫入 WindowProc；WindowProc 僅更新 app state 或執行最小必要 resize/focus/capture 操作。

### 1.2 `silk_win32_create_window`

輸入：`HINSTANCE`、初始 client size、window style。輸出：HWND 或明確錯誤。註冊 window class、建立視窗、設定 user data、顯示視窗。每一個 Win32 API 失敗應記錄 API 名稱與 `GetLastError()`；不得只回傳 NULL。

### 1.3 `silk_win32_window_proc`

處理 WM_NCCREATE、WM_SIZE、WM_MOUSEBUTTONDOWN/UP、WM_MOUSEMOVE、WM_CAPTURECHANGED、WM_KILLFOCUS、WM_SETFOCUS、WM_MOUSEWHEEL、WM_KEYDOWN、WM_CLOSE、WM_DESTROY。

- 左鍵與右鍵狀態互斥管理；不要把布料拖拉、orbit、pan 共用一個含糊 boolean。
- 左鍵開始時先做 nearest-hit pick；只有有效 hosiery hit 才建立 pull patch。沒有 hit 才開始 orbit；被 skin／briefs 擋住的 hit 不可穿透。
- 右鍵 down 設定 pan anchor 並 SetCapture；move 以 camera right/up 更新 focus；up／capture loss／focus loss 清除 pan。
- Resize 將尺寸標記 dirty；不要在 WindowProc 重複建立整套 D3D resources。renderer resize 在安全 frame boundary 執行。
- WM_CLOSE / WM_DESTROY 使 loop 結束；確保結束 summary 只輸出一次。
- WM_CONTEXTMENU／右鍵 context menu 必須抑制。

### 1.4 `silk_win32_set_executable_directory`

取得 exe path、截取所在資料夾、設定工作路徑。路徑 buffer 長度、Unicode conversion 與 truncation 都要檢查。驗證單數 `shader/` 及 `textures/`；不能把 source `shaders/` 當 runtime folder。

### 1.5 `silk_app_update`／`silk_app_shutdown`

`silk_app_update` 將已取樣 input state 轉換為 camera／stocking state，不直接發出 GPU draw。shutdown 統一結束 active drag、release pointer capture、停止 jobs、釋放 renderer 與 scene。重複呼叫 shutdown 應安全。

## 2. Diagnostics、人工 debug 與 jobs

### 2.1 `silk_debug_initialize`

僅在 `SILK_DEBUG` 定義時編譯有效。嘗試 `AttachConsole(ATTACH_PARENT_PROCESS)`，失敗再嘗試 `AllocConsole()`；檢查 CRT stderr 與 Windows console handle。開啟／建立 `tests/debug.log`，失敗時輸出 stderr / OutputDebugString，不可因此中止正式 app。

### 2.2 `silk_debug_log`、`silk_debug_record_cpu`、`silk_debug_record_gpu`

- log 欄位至少包含 monotonic timestamp、thread id、module、event、狀態值及錯誤碼。
- CPU timing 用 QPC，累計 count/min/max/mean/total。
- GPU timing 用 timestamp + disjoint query ring，延遲數 frame 非阻塞讀取；不在同一 frame 立即等待結果。
- query slot 未 ready 時略過該輪，不呼叫 Flush，不做同步 GPU readback。
- compile-time macro 在 Release 需完全不執行 profiler／測試專用操作。

### 2.3 `silk_debug_write_summary`／`silk_debug_shutdown`

在 window close 或 fatal shutdown 輸出一次結算。總結各 CPU/GPU scope、query dropped／error、錯誤事件、frame／substep 數、最大 patch/node count、collision correction、upload bytes。先 flush log，再關閉 file/console handle。重複 shutdown 不可重複 free 或重複輸出 summary。

人工 log 預設固定為 `tests/debug.log`；若 executable directory 不可寫，stderr 提示實際錯誤，不可靜默改寫到不明路徑。

### 2.4 `silk_jobs_init`／`silk_jobs_submit`／`silk_jobs_wait`／`silk_jobs_shutdown`

Worker pool 僅負責沒有資料依賴的 CPU jobs。queue 操作以 SRW lock/condition variable 或 Critical Section/event 組合保護；callback 在 lock 外執行。submit 失敗必須回傳錯誤，呼叫端可選擇 caller-thread fallback。wait 必須涵蓋 queued 與 running count。shutdown 先阻止新工作、等待／取消策略明確，再 join threads 與釋放 handles。

不把 D3D11 immediate context 傳給 worker；除非未來單獨驗證 deferred contexts，所有 immediate-context submission 由 renderer-owning thread 執行。

## 3. 數學與 geometry

### 3.1 Primitive 函式

| 目標函式 | 契約 |
|---|---|
| `silk_math_clamp_float` | 驗證 lo/hi 有序；回傳閉區間 clamp。 |
| `silk_math_smoothstep` | 要求 hi>lo；t=clamp((x-lo)/(hi-lo),0,1)，回傳 t²(3−2t)。 |
| `silk_math_gaussian_weight` | 要求 width>0；回傳 exp(-((x-center)/width)²)。 |
| `silk_math_normalize_vec3` | 非零向量正規化；精確零向量保持零，其他退化策略由呼叫端明確指定。 |
| `silk_math_cross_vec3`／`dot_vec3` | 保持 xyz 分量語意，不隱含 normalize。 |
| `silk_geometry_sample_curve` | 按 SILK_REF §2.2／§14.2 使用端點 secant、內點 weighted harmonic tangent 與 cubic Hermite；x 超界 clamp 至端點。 |

對 profile 相鄰節點，令左右 secant 為 a、b、區間寬度為 h0、h1；若 a*b<=0，內點 tangent=0，否則使用 weighted harmonic mean。不可換成普通 central difference 或無 limiter spline 而未通過幾何對照。

### 3.2 `silk_geometry_prepare_arch_offsets`

在 build body/stocking mesh 前建立 inner-thigh arch lookup。輸入固定 thigh profile、saddle landmarks；沿兩側 saddle rails／floor 取樣 contour，按角度 bucket 插值舊 radius，和指定橢圓 radius 的差形成 arch offset。這是幾何修正 lookup，必須先於任何 worker 建立依賴它的 leg mesh。

### 3.3 `silk_geometry_build_body`／`silk_geometry_build_leg`

- 按 `SILK_REF.md` §14.3 建 profile、torso sections、pelvis、thigh surface、leg center、half depth、adductor、inguinal、gluteal／fold fields。
- `legPoint` 的修正順序固定：thigh surface → inner arch correction → anterior/inguinal blend → posterior seat／fold → garment gap。
- `legSectionPoint` 以最多 6 次 fixed-point correction 求指定 body-local y slice；不能將其宣稱為任意曲面收斂解。
- Skin grid 與 stocking grid topology 分開；每腿 stocking chart U=128、V=140。頂點數為 (U+1)(V+1)；triangle winding、medial saddle exclusion、UV seam 與 normal seam 必須保留。
- 建立完成後計算 area-weighted vertex normals、bounds 及 required attributes。未被任何 triangle 引用的 vertex normal 保持零。
- 任何 append/allocation failure 都向 scene builder 回傳狀態；不可只寫 log 後繼續使用不完整 arrays。

### 3.4 `silk_geometry_build_stocking`／`silk_geometry_build_rise_bridge`

- 下段呼叫 `legPoint(..., gap=0.004))；rise 上段使用 `tightsSupport` 的 finite-difference tangents、seam normal blend、anterior normal adjustment、brief overlap offset 及 recess。
- 以 8 bridge bands 連接左右 UV charts。左右 chart positions 可在 rest space 重合但 vertex indices 不相同。
- 建立 rise stitch identities：量化 coincident rest positions、保存每個代表點的 chart copies、adjacency、incident faces；position identity 與 UV/render vertex identity 分離。
- joined normal 依 incident face cross products 累加；更新代表點必須同步寫入所有 copies。
- 建立 rest wale、rise weave 等每 vertex attributes；C/HLSL 格式與 stride 由靜態 assert 驗證。

### 3.5 `silk_geometry_build_briefs`／`silk_geometry_build_skirt`

briefs/saddle 以 body/leg surface 為輸入，使用來源的 fitted sampling 與 ease。skirt 使用 `fittedPleat` 建 default rest mesh；保留 sector/fold phase、hip curve、panel sag、support hull、waist fit、hem balance 及 layer separation 的來源順序。不可為了簡化而把短裙替換成圓柱裙或平面裙。

短裙 render mesh 與較低解析 simulation mesh 分離；每個 render vertex 保存四個 simulation node ids 和 bilinear weights。skirt pile layer沿 normal 偏移約 0.0048 model units。hem facing、waistband 及 edge shadow 是獨立 render dependencies。

### 3.6 `silk_geometry_build_leg_colliders`

預計算每腿 height row × azimuth radial samples、center、bound、radius、padding data。保留來源使用的 row interpolation、angle bin convention、own／peer clearance 及 near-center fallback。角度 sample coordinate 的範圍為 0…128，不可錯誤 saturate 成 0…1。所有查詢都驗證 row/buffer bounds。

### 3.7 `silk_scene_build`／`silk_scene_destroy`

Scene 建置依賴：math/profile lookup → body/legs → stocking/rise/stitches → briefs/saddle → skirt hull/rest/skirt simulation → colliders/attributes → completeness validation。獨立 body 與 stocking build 可以 job-parallel；briefs 與 skirt 必須等待相依 geometry。失敗即清理由 scene 擁有的資源。destroy 順序先停止 jobs，再釋放 solver/stitch/mesh arrays，最後清零資料結構。

## 4. Stocking picking 與拖拉

### 4.1 `silk_renderer_pick_surface`

輸入 NDC、camera view/projection、SceneData；輸出最近 hit 的 surface enum、triangle indices、barycentric、UV、world position／normal、distance。採 orthographic ray，Möller–Trumbore 或經測試的等價 triangle intersection。先對所有可遮擋表面求最近 hit，再決定是否可抓；skin／briefs 命中不能忽略以便抓後方絲襪。禁止只掃絲襪而忽略遮擋。

加速結構（BVH、uniform bins、SIMD）可後續加入；必須和逐 triangle reference 比較 hit distance、surface id、triangle id 與 barycentric。不得先用低精度 bounds 讓可抓區域改變。

### 4.2 `silk_stocking_build_leg_patch`

普通 leg patch 由 UV hit 建立橢圓支撐區域；其 reach、rows、columns、U seam wrap、saddle cut exclusion、node weights、load weights、normal、neighbor list 及 contact faces 均按 SILK_REF §14.7.2。節點位置和 velocity 以 patch-local state 管理；index 必須區分 vertex index、particle index、float offset。

### 4.3 `silk_stocking_build_rise_patch`

以 hit triangle 最大 barycentric vertex 對應 stitch representative，沿 rise adjacency 做 BFS；距離支撐、height limit、seen queue、跨 legs owner、copies、neighbor references 依 SILK_REF §14.7.3。Rise patch 不是單一 leg UV rectangle。每次 particle update 後將同一 stitch 代表點的 position 寫入全部 copies。

### 4.4 `silk_stocking_begin_drag`

保存 body-local contact、triangle、barycentric weights、UV、world anchor、origin、target、held、age、anchor rest、contact node。以 pointer down 當刻 camera direction 建立固定 world-space drag plane；drag 期間 camera orientation 更新不得偷偷重建此 plane。不得建立 glove／hand mesh。

### 4.5 `silk_stocking_update_drag_target`

pointer ray 與 drag plane 相交後得 world delta；套 inverse body rotation 轉 body-local。來源 limit：

`limit = 0.29 + 0.56*(elastic/100) + denier*0.0022`

本專案 elastic=65、denier=120，limit=0.918 model units。來源 depth offset 為 `0.016 + min(0.40, length*0.57)`。專案禁止 tear；tension 達 1 之後不可呼叫 tear／release。定義明確的 no-tear policy：target magnitude 在 limit 以 smooth saturation 或 clamp 保持有限，仍允許受控持續拖拉；此飽和是專案新增策略，需獨立驗證手感與 solver 穩定性，不宣稱 HTML 原本如此。

### 4.6 `silk_stocking_step_cpu_reference`

每個 fixed step 以舊狀態讀取 neighbor displacement，再計算 spring/coupling force；held spring=760、release spring=180+100*elastic，coupling held=70／release=110，damping held=34／普通 release=11.5+3*(1-elastic)，rise release damping=2*sqrt(spring)。其後更新 velocity/displacement、one-sided rest-normal constraint、own/peer radial projection、ordinary patch face correction、rise copies，並更新 dirty state。完整順序及公式以 SILK_REF §14.7.4–14.7.6 為準。

不得以 simultaneous in-place multithread writes 取代先讀舊狀態的流程。若改成 ping-pong，記錄 source/destination state version 並逐步比對 reference。

### 4.7 `silk_stocking_project_radial_collision`／`silk_stocking_correct_patch_faces`

Radial projection 使用預建 collider height rows 與 angular interpolation；保留 own/peer margin、peer previous radial direction fallback 及退化距離 fallback。Face correction 每個 quad 內順序檢查兩個 edge midpoints、diagonal midpoint、兩個 triangle centroids（AB、AC、AD、ABD、ACD）；若穿入 peer collider，將 sample xz correction 分配回參與頂點。來源最多 3 rounds，未觸碰可 early exit，每輪後再做 node radial projection。它不是 continuous collision detection。

GPU wavefront 只有在 face dependency graph 驗證後才可啟用：同一 wave faces 不共享 vertices；所有共享 vertex face 的 wave order 必須保留 HTML row-major dependency；wave barrier 必須由所有 threads 一致通過。不得只因 workgroup 內不衝突就省略跨 group ordering。

### 4.8 `silk_stocking_update_strain`／`silk_stocking_end_drag`

Strain 依目前／rest tangent frame area ratio、axial ratio、anchor load 及 patch weight 計算；rise 另依 stitch adjacency edge extension 計算。將結果寫進 shader 使用的 per-vertex stretch，並正確標記 GPU upload。Release 不立刻 reset geometry；維持來源約 0.98 s settling window，最後才恢復 rest position、清理 patch／capture。tear/reflex pulse 不存在；非破損的 load pose response 如納入，需與可視需求及來源逐步核實。

## 5. Skirt simulation

### 5.1 `silk_skirt_initialize`

- default skirt rest mesh 由 `fittedPleat` 取樣；保持 panel/fold/waist/hem shape。
- 低解析 simulation grid：N=162 circumferential columns、M=18 intervals，node count=162×19=3078（依來源 phases 數量核實）。
- 每 node 保存 rest/pos/prev、mobility、hem weight、clearance、area response、left/right/up/down references。
- 建立 circumference 1-hop／2-hop、pleat-memory、vertical、diagonal-shear、vertical 2-hop constraints；link order 和 rest length 必須與來源一致。
- 依 gravity 預模擬 208 個 1/90 s steps 保存 calm pose。
- 建 render-to-sim 4-node IDs/weights、hem／waist support、collision hull baseline。
- 初始化過程不得依賴任何 tear／repair 狀態。

### 5.2 `silk_skirt_update_air`

保留來源兩秒 gust cycle、heading、per-column delay/exposure、envelope、variation 與 airResponse。預設仍使用來源 active wind 狀態（HTML 的 still-air checkbox 預設未勾）；但不得增加風力 UI。所有分母、rest radius、finite value 均需做有效性檢查。

### 5.3 `silk_skirt_step_cpu_reference`

單一 substep：判斷 forced/awake → gravity/wind/stocking-held force → Verlet-like velocity/position → 三輪 in-place PBD constraints（偶數正向、奇數反向）→ pinch pin（本專案不提供 skirt dragging，無 pin input）→ radial hull collision → quiet tail 對 pos/prev 同步 blend 至 calmPose。由於使用者只要求拉絲襪，skirt pinch／手動拉裙支線不建立；但 stocking pull 的 hull contact 仍傳入 skirt solver。

每個 node 可在 force/integration phase 按獨立狀態平行，但 PBD link projection 若共享 endpoints，必須採來源順序或經驗證的 graph coloring/wavefront；未證明前保留 serial CPU reference。

### 5.4 `silk_skirt_deposit_stocking_contact`

stocking solver 每 substep 對有效拉伸接觸更新 hull field。deposit 的 max accumulation 若平行化，需 thread-local buffers + deterministic max reduction，且 skirt step 等待 reduction 完成；不能讓裙 solver讀取半更新 contact。

### 5.5 `silk_skirt_collide`／`silk_skirt_separate_panels`

collide 是固定 y slice radial projection，不是球體 collision。其 radius = dressHull sample + height-dependent padding；若 radial distance 退化，按來源政策不任意選新的方向，或設明確且穩定的 fallback。separate panels 的 angular unwrap、六輪鄰接 separation、hem angle bounds、waist seam restoration、由 seam 向下逐列 twist、每頂點 collide 的順序不得重排。

### 5.6 `silk_skirt_flush_render_mesh`

只在 dirty 時執行；先由四個 simulation nodes/weights 加總 displacement 到 renderRest，再 separate panels；其後更新 position dirty、vertex normals、periodic normal seam、bounding sphere、hem facing、edge shadow。不能每 node 重複 flush，也不能讓 shader 使用新 position 配舊 normal／bounds。

## 6. Camera 與 input

### 6.1 `silk_camera_set_orientation`／`silk_camera_build_basis`

儲存 orientation 為 double precision yaw/pitch 或 unit quaternion。功能規格不允許 pitch clamp；跨過垂直方向時 camera up/right 必須連續，不因 world-up cross forward 近零而產生 NaN。可將 yaw 在三角函數輸入前做週期 reduction，但不得改變可觀察 orientation。建立 view basis 後同時供 renderer、pick、pan、drag plane 使用。

### 6.2 `silk_camera_pan`

輸入 pointer pixel delta、viewport height、orthographic world height、camera basis。每 pixel world scale = view_height / viewport_pixel_height。沿 camera right/up 更新 focus；滑鼠 y down sign 要由測試確認。pan 不更動 yaw/pitch 或 camera radius。zoom 改變時 pan scale 依 view height 同步變化。

### 6.3 `silk_renderer_pick_surface`

Orthographic ray origin 由 camera eye 加 screen-right/up pixel offset；direction 為 camera forward。依可遮擋物件及 hosiery triangle 求最近 hit。後續可加入 BVH／SIMD，但 CPU reference 仍需能檢查精確 hit identity。每次 resize、zoom、orientation change 後更新 projection/basis，避免 stale pick transform。

### 6.4 `silk_input_process_pointer`

Left button: hit hosiery → begin drag; hit occluder → blocked; no hit → orbit. Right button: pan only. On move, respect active pointer/capture owner. On up/lost capture/focus lost, terminate corresponding state. Escape closes window. 不移植 HTML touch gesture、keyboard clothing controls 或 setting panels，除非後續專案要求另行變更。

## 7. Resources、HLSL 與 renderer

### 7.1 `silk_resources_load_texture`

用 WIC 或可控的 Windows API 載入固定 textures；檢查 decoder/frame/converter、format、尺寸乘法 overflow、GPU format support、mip generation、SRV 建立。任何失敗都記錄 texture path、stage、HRESULT；partial texture／SRV 必須釋放。執行時只由 executable-relative `textures/` 讀取。

### 7.2 `silk_wool_generate`

CPU 一次性生成 default skirt wool RGBA tile：512×512、LCG seed 13259、17,500 fibre strokes（raised fibre subset 約末 1,250）。保持 periodic edge handling、stroke coverage blending、channel semantics。可將 tile generation rows/tiles 平行化，但固定 random stream 次序／每 pixel 輸出需可重現；不可因改 RNG order 造成不同外觀而不記錄。

### 7.3 `silk_shadercheck_compile`

建置階段對每個 HLSL entry compile，啟用 strictness 與最高適當 compiler optimization；收集 compiler diagnostics、source file、entry、target profile、HRESULT。輸出非空 CSO 到 runtime staging `shader/`。每一個 expected CSO 缺失或 0 byte 都令 build 失敗。Runtime 不呼叫 D3DCompileFromFile。

Entry point naming 遵照 convention，例如 `stocking_vs_main`、`stocking_ps_main`、`solid_vs_main`、`solid_ps_main`、`skirt_vs_main`、`skirt_ps_main`。Compute entrypoints 只有在相應 kernel 實作後才加進正式清單；不可以未使用的 placeholder entry 假裝完整。

### 7.4 `silk_renderer_create_device`

呼叫 D3D11CreateDevice，要求 Feature Level 11_1；處理 E_INVALIDARG 等結果並明確報告實際取得 feature level。是否使用 hardware-only 是政策決策；不得靜默降級到 11_0。讀取 D3D11.1 threading／format capabilities，記錄但不把 capability flag 當作 deferred context 已啟用。

### 7.5 `silk_renderer_create_resources`／`silk_renderer_load_shader_blobs`

建立 swap chain、RTV/DSV、viewport、constant buffers、immutable/static mesh buffers、dynamic mesh buffers、structured particle buffers、SRV/UAV、sampler、blend/depth/rasterizer states。檢查 byte size overflow、stride、alignment、feature support 及所有 HRESULT。載入 exe 同目錄 `shader/*.cso`，建立 VS/PS/CS；缺檔／空檔／shader create failure 必須顯示具體階段。

### 7.6 `silk_renderer_draw_stocking_leg`

先按 yaw 條件決定 far leg / near leg，遠腿先畫。每腿連續執行 backface pass（rasterizer cull front）及 frontface pass（rasterizer cull back）；使用 alpha blending、LESS_EQUAL depth test、depth write disabled。兩 pass winding convention 需以 runtime screenshot／GPU capture 確認。這是 per-leg object ordering + two-sided passes，不是 per-triangle sorting 或 OIT。

### 7.7 `silk_renderer_draw`／`silk_renderer_present`

依固定 pass order 綁定 shader、CB、SRV、sampler、VB/IB、states；只上傳 dirty dynamic mesh；記錄每個 HRESULT。Present failure 設 fatal state 並查 `GetDeviceRemovedReason`。Resize unbind/release targets，ResizeBuffers 後重建 target；失敗由 main loop 統一 shutdown。不要在 shader／resource failure 後繼續用 null COM pointer。

### 7.8 `silk_renderer_destroy`

先終止 GPU query profiler、ClearState/unbind resources，再釋放 SRV/UAV、buffers、shaders、states、textures、RTV/DSV、swap chain、context、device。每個 COM release 設 pointer null 或透過統一 safe-release helper；可重入而不 double release。

## 8. Fixed-step main loop 與資料同步

`silk_app_run_frame` 必須將 display clock 與 simulation clock 分開。

1. 分派 Win32 messages；若 minimized，WaitMessage 並重設 last QPC，避免恢復後產生巨大 dt。
2. 以 QPC 取得 display dt，限制上限 0.055 s。
3. 累加 accumulator，按 1/90 s 執行零個或多個 substeps。
4. 每 substep：clear contact → stocking update/collision/deposit → skirt step → accumulator decrement。
5. 所有 fixed steps 結束後 skirt flush 一次；更新 strain／normal／bounds／camera constants。
6. renderer draw → Present；結束時回收已完成的非同步 GPU queries。

同一份 solver state 必須有單一 owner。若 stocking state 在 GPU，裙 solver需避免逐粒子 readback；可用 GPU contact reduction／structured buffer 或經驗證的低頻批次 CPU transfer。任何跨 CPU/GPU 資料流都要標出同步點與版本，不可在沒有 fence/query 的前提下讀寫同一資源。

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

- `debug`：clean build、SILK_DEBUG instrumentation、stderr／tests/debug.log、CPU/GPU metrics、package 及 PE import audit。
- `release`：最佳化、無 debug test path、CSO precompile、package 及 PE import audit。
- `clean`：刪除 build/dist/generated objects/CSO staging；不得刪除 source assets 或 tests/debug.log（除非清楚分離為獨立 clean-log 操作）。

Build script 應檢查 UCRT64 compiler／make／shader compiler 工具可用；缺少工具時報具體訊息而非執行半套流程。所有 compiler flags、link libraries 及 output path 集中管理。

## 11. 本文件未宣稱的事項

本文件沒有宣稱以下任何項目已完成：C/HLSL source、build script、CSO、texture assets、D3D11 runtime、GPU solver、WARP test、UCRT DLL audit、GPU timing、debug.log、visual screenshot 或效能 benchmark。這些只有在對應檔案實際存在且測試結果可查時，才可於 `LAST_WORK_REPORT.md` 標為完成。

## 12. 來源與定位

- [silk.html — textile generation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L38342-L38600)
- [silk.html — material/shader](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L38601-L39103)
- [silk.html — profile and geometry](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39104-L39886)
- [silk.html — briefs and skirt geometry](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39887-L40920)
- [silk.html — skirt drape](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L40922-L41348)
- [silk.html — camera/picking/input](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L41749-L42783)
- [silk.html — collision/physics](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L43033-L43324)
- [silk.html — strain/animation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L43325-L43895)
- [SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)
- [Reference IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)
- [HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)

