# Native implementation detail

- 程式碼基準：`native-d3d11-foundation`，HEAD `b4aa55b0680a032ae6c854779bfd63121057b08d`。
- 本文件描述該 commit 中的 C、HLSL 與建置入口之實際實作；不以函式名稱推定等價，也不把參考文件中的功能當成已完成的 native 功能。
- 範圍：`src/` 中執行時程式碼、`shaders/` 中 HLSL、根目錄 `Makefile` 及必要介面 header。未讀取 `tools/`、`tests/` 或 `silk.html`。
- `SILK_REF.md` 是對照函式契約的文件依據，不代表本次重新審查了 HTML 原始碼。
- 本次只修改文件；未執行 build、test、GPU runtime、影像比對或 benchmark。因此以下是靜態程式碼分析，不是執行等價性或效能驗證。

## 1. 程式總體執行順序

### 1.1 啟動順序

執行入口是 `WinMain`（`src/main.c:5`），核心順序如下：

1. 清零全域 `SilkApp`，呼叫 `silk_win32_set_executable_directory()`。此函式以 `GetModuleFileNameW` 找出執行檔所在目錄，切換 current directory，並要求同目錄存在 `shader/` 與 `textures/`。缺少任一目錄即顯示錯誤並結束。
2. 初始化 app instance 與無效拖曳索引 `UINT32_MAX`，呼叫 `silk_scene_build()` 建立 CPU 場景資料。
3. 呼叫 `silk_win32_create_window()` 建立 1280×900 初始視窗，顯示視窗。
4. 呼叫 `silk_renderer_init()` 建立 D3D11.1 device、swap chain、shader、buffer、render state、texture、render target。
5. 以 `QueryPerformanceFrequency` 與 `QueryPerformanceCounter` 啟動高精度計時。
6. 進入 Win32 message pump 與 frame loop。離開迴圈後依序呼叫 `silk_renderer_destroy()`、`silk_scene_destroy()`。

### 1.2 場景建立順序

`silk_scene_build()`（`src/scene.c:63`）內部的實際依賴順序：

1. 清零 `SilkSceneData`。
2. `silk_geometry_prepare_arch_offsets()`：先由大腿曲面建立內側 arch correction lookup。它先於 worker jobs 執行，避免並行建立 mesh 時讀取尚未完成的 lookup。
3. `silk_jobs_init(0)` 建立 worker pool。成功時將 `silk_geometry_build_body` 與 `silk_geometry_build_stockings` 分別提交；完成 `silk_jobs_wait()` 後才建立依賴已完成腿部／身體資料的 briefs 與 skirt。若 worker pool 無法建立，body 與 stockings 改在呼叫執行緒建立。
4. `silk_geometry_build_briefs()`：以既有 body、stocking geometry 建立 briefs／saddle 與 binding。
5. `silk_geometry_build_skirt()`：先由 stockings、briefs 建 skirt collision hull，再建立 skirt render mesh 和 simulation rest positions，最後初始化 skirt solver。
6. `silk_geometry_build_leg_colliders()`：從腿部截面建立兩條腿的高度 × 方位 radial collider。
7. `silk_stitch_build()`：以絲襪 rest positions 建立 rise stitch representatives、鄰接與 face topology。
8. `silk_geometry_build_stock_attributes()`：建立絲襪 shader 使用的 rest wale 與 rise chart attributes。
9. `silk_scene_is_complete()` 檢查必要 mesh、particle、collider、stitch、skirt simulation 資料是否存在。

注意：body、stockings 的 build callback 回傳型別是 `void`；scene builder 只能由最後的結構檢查間接發現部分失敗。briefs build 失敗時先寫 log，仍繼續 skirt、collider、stitch、attributes，最後才由 completeness check 決定失敗。這不是每個中間步驟都立即停止的 fail-fast pipeline。

### 1.3 每個 frame 的實際順序

`WinMain` 的每個 frame：

1. 先清空 Win32 message queue，分派視窗事件。
2. 若視窗最小化，使用 `WaitMessage` 等待，並重新設定上一個 QPC 時間點，避免恢復後產生過大的 dt。
3. 讀取 QPC，計算 frame dt，限制在 `[0, 0.055]` 秒，累加 elapsed。
4. 若 `drag_enabled == 2`，累計 release settling time；達 0.98 秒後清除 drag state、使 index 無效並呼叫 `silk_stitch_end_patch()`。
5. **先**呼叫 `silk_skirt_update()`，更新 CPU skirt solver。參數固定傳入 wind strength 1.0，並傳入抓取點及 `drag_delta`。
6. **後**呼叫 `silk_renderer_draw()`。此函式先更新 GPU stocking particles（若 drag active），再處理 skirt 動態 vertex buffer 上傳，依序繪製 body、briefs、skirt、pile、hem、waistband、stockings，最後 Present。

這個順序是理解 CPU/GPU 相依的關鍵：native 在 `silk_skirt_update` 時尚未執行本 frame 的 GPU stocking compute；skirt contact field 因此不是從本 substep 已更新的 GPU 粒子回讀，而是由抓取點至拖曳位移的線段取樣近似生成（詳 `7.4）。

### 1.4 Pointer event 與 frame loop 的分工

滑鼠／鍵盤由 `silk_win32_window_proc()`（`src/win32_app.c:13`）即時更新 app state；它不直接呼叫 GPU draw。render loop 在後續 frame 讀取該 state。

- 左鍵 down：清除前一 stitch patch 和 drag flags，CPU pick；hit stocking 就設定粒子索引、啟用 drag、嘗試建立 stitch patch；hit skirt 就呼叫 `silk_skirt_begin_drag`；完全沒有 hit 才進入 camera orbit。
- 左鍵 move：stocking drag 更新 GPU solver target；skirt drag 更新 CPU pinch delta；空白處 orbit 更新 yaw/pitch。
- 左鍵 up：stocking 由 held 狀態轉為 0.98 秒 settling；skirt 釋放 pinch。
- 右鍵 down/move/up：只控制 camera pan，不執行 orbit。pan 以 camera right/up basis 轉成 world-space translation。
- wheel：修改 orthographic span 尺度（程式欄位稱 distance），不是移動 camera radius。
- Escape：關閉視窗。

## 2. 主要資料布局與固定尺寸

定義集中於 `src/silk_types.h`：

| 資料 | 結構／數量 | 用途 |
|---|---|---|
| `SilkVertex` | position 3、normal 3、UV 2、detail 1；36 bytes | body、briefs、skirt、hem、waistband vertex |
| `SilkParticle` | position、velocity、rest 三組 float4；48 bytes | GPU stocking state；C/HLSL structured-buffer layout 相同 |
| `SilkStockAttribute` | rest_wale[3]、rise_weave[3] | stocking shader 的紗線方向與 rise chart |
| Stocking chart | U=128、V=140；每腿 129×141 vertices | 每腿獨立 UV chart |
| Stocking particles | 2×129×141 = 36,378 | 兩腿 particle state |
| Rise bridge | 8 bands | 把兩腿 UV chart 的 rise 區域連起來 |
| Leg collider | 每腿 257 rows × 129 radial samples | GPU radial own/peer collision lookup |
| Pelvic saddle | 16×50 cells 的 chart | body skin saddle surface |
| Skirt render mesh | 576×36 cells；577×37 = 21,349 vertices | 高解析度顯示網格 |
| Skirt simulation mesh | 162 circumferential columns × 19 rows = 3,078 nodes | 低解析度 CPU drape solver |
| Skirt collision hull | 144 height intervals、128 azimuth columns | polar radial support 與暫態 contact field |

`SilkSceneData` 擁有 CPU mesh、stocking particles／UV／attributes／indices、leg colliders、stitch graph 及 `SilkSkirtSim`。`SilkRenderer` 擁有 D3D COM resources、兩組 particle buffers/SRV/UAV、camera state 與 render state。兩者分別管理 CPU scene state 與 GPU resources。

## 3. 啟動、場景與多執行緒函式

### 3.1 `main.c`

- `WinMain`（L5）：負責上述完整 lifecycle；用 QPC 計時、限制 dt、處理 minimized state、settling timeout、skirt update、renderer draw 和 shutdown。它沒有獨立 physics thread。
- `silk_main_app`：static 全域 app instance，包含視窗、renderer、scene、drag hit/target、camera drag/pan 狀態等。

### 3.2 `win32_app.c`

- `silk_win32_clamp_float`（L6）：將 scalar 限制於閉區間，用於 pitch、zoom distance。
- `silk_win32_window_proc`（L13）：處理 WM_NCCREATE、WM_SIZE、滑鼠、wheel、Escape、capture loss 與 destroy。WM_MOUSEMOVE 的右鍵 pan 優先於左鍵狀態；lost capture／focus 時解除 pan，避免卡住。
- `silk_win32_create_window`（L191）：註冊 Win32 class，建立初始 1280×900 視窗。
- `silk_win32_set_executable_directory`（L225）：執行檔路徑轉為 current directory，驗證 `shader/`、`textures/`。它檢查目錄是否存在，不逐一檢查 shader、texture 檔案。

相機控制數值：left-drag orbit 的 yaw 每 pixel 增加 0.008 rad，pitch 每 pixel 增加 0.006 rad；pitch clamp 為 [-0.58, 0.58] rad。wheel 向上把 distance 乘 0.90，向下乘 1.11，限制 [1,15]。所以 yaw 可持續累積，pitch 仍不是無界自由旋轉。

### 3.3 `scene.c`

- `silk_scene_is_complete`（L10）：檢查 body、pelvic saddle、briefs、stocking data、leg colliders、stitch graph、skirt、hem、waistband、skirt_sim 的指標與主要計數。這是結構完整性檢查，不是對所有 index、浮點值、每個 buffer range 作全面驗證。
- `silk_scene_build`（L63）：依 `1.2` 建立依賴資料，並以 worker pool 併行 body/stockings。
- `silk_scene_destroy`（L111）：先停止 jobs，再銷毀 skirt/stitch，釋放所有 CPU allocations，最後清零 scene。

### 3.4 `jobs.c`

- `silk_jobs_run_worker`（L30）：worker 在 Critical Section 下等待 queue；取出 job、更新 queued/running 後離開 lock 執行 callback，完成再回 lock 更新 running，idle 時喚醒 waiter。
- `silk_jobs_init`（L69）：worker_count=0 時以 logical processor count−1 為預設，至少 1，最多 8；用 `_beginthreadex` 建 worker。
- `silk_jobs_submit`（L106）：固定 128-entry ring queue，滿載、未初始化、stopping 或 callback 為 null 時拒絕。
- `silk_jobs_wait`（L127）：等待 queued 與 running 都為零。
- `silk_jobs_shutdown`（L138）：先 wait，設定 stopping、喚醒 workers、join 全部 handles、關閉 handles 並刪除 Critical Section。

worker pool 是 CPU job queue，不等於 D3D command-list multithreading。renderer 只查詢 DriverCommandLists／DriverConcurrentCreates 並記錄能力旗標；目前未建立 deferred context 或 command lists。

## 4. Geometry：曲面、網格與 collider

主要實作在 `src/geometry.c`（2892 lines）。

### 4.1 基礎數學函式

| 函式 | 行為 |
|---|---|
| `silk_geometry_clamp_float`（L65） | scalar clamp。 |
| `silk_geometry_smoothstep`（L69） | 令 t=clamp((x−a)/(b−a),0,1)，回傳 t²(3−2t)；呼叫端需給非零區間。 |
| `silk_geometry_gaussian_weight`（L74） | 回傳 exp(−((x−c)/w)²)，w 必須非零。 |
| `silk_geometry_make_vec3`、`subtract_vec3`、`cross_vec3`（L79–88） | 建立、相減與叉積。 |
| `silk_geometry_normalize_vec3`（L92） | 正規化向量；長度退化時採固定 fallback。 |
| `silk_geometry_normalize_vec3_or_zero`（L104） | 退化向量改為零向量，不採方向 fallback。 |
| `silk_geometry_sample_curve`（L117） | 對 landmark 欄位計算端點 secant／內點 weighted harmonic tangent，再使用 cubic Hermite basis 插值；輸入超界 clamp 到端點。 |
| `silk_geometry_sample_profile`（L171） | 對 torso/leg profile 的指定欄位呼叫共同 curve sampler。 |
| `silk_geometry_calculate_half_depth`（L175） | 由 profile front/back 深度差取半深。 |
| `silk_geometry_sample_torso_section`（L179） | 取得高度處的 torso width、front、back。 |

曲線 tangent 的內點規則是：左右 secant 乘積不大於零就將 tangent 設零；否則用 weighted harmonic mean。這比普通 central difference 更能抑制 landmark 間 overshoot，但不代表對任意資料具有全域 monotonicity 保證。

### 4.2 Body、pelvis、腿部曲面

| 函式 | 行為與資料相依 |
|---|---|
| `silk_geometry_sample_pelvic_surface`（L185） | 以 torso section 建截面，再加 sacrum、gluteal／cheek、groove、belly、iliac 等 Gaussian relief，回傳 body-local 位置。 |
| `silk_geometry_sample_half_pelvis`（L212） | 將 pelvis 前／後弧與側向閉合分支接起來，供 thigh 上端過渡。 |
| `silk_geometry_calculate_stance_height`（L227） | 只對指定側腿套用低位 stance height correction。 |
| `silk_geometry_calculate_adductor_width`（L231） | 依 thigh arch profile 與 medial coordinate 求內收肌寬度。 |
| `silk_geometry_calculate_leg_center`（L238） | 求高度處左右腿中心 x/z。 |
| `silk_geometry_sample_thigh_surface`（L248） | 先取 profile 截面，再疊加 patella、quadriceps、tibial ridge、thigh plane、tendon、calf、hamstrings、popliteal、condyle 等局部 relief；高位與 half-pelvis blend。 |
| `silk_geometry_calculate_leg_azimuth`（L355） | 把 UV 周向與左右腿側別轉成共用角度慣例。 |
| `silk_geometry_calculate_cut_height`（L360） | 由 leg-opening landmark 曲線取得 saddle cut 高度。 |
| `silk_geometry_calculate_saddle_floor`（L365） | 取得 saddle floor 的參數化高度。 |
| `silk_geometry_compare_arch_samples`（L379） | qsort comparator，依 arch contour sample 的 angle key 排序，供 arch offset lookup 建表。 |
| `silk_geometry_calculate_gluteal_fold`（L397） | 依 abs(x) 計算 seat fold curve。 |
| `silk_geometry_prepare_arch_offsets`（L401） | 由 thigh surface 建 contour，排序角度並取樣 257 個橢圓差值，供內側 arch correction；在 jobs 啟動前完成。 |
| `silk_geometry_sample_leg_point`（L465） | 依序套用 thigh surface、arch correction、anterior fairing、inguinal recess、posterior seat/fold、可選 garment gap。此函式是 skin/stocking 幾何共用的核心映射。 |
| `silk_geometry_sample_leg_section_point`（L559） | 以最多 6 次 fixed-point correction 找指定 body-local y 的曲面截點；迭代停條件是高度誤差或不再移動，不保證任意曲面收斂。 |
| `silk_geometry_build_leg_colliders`（L577） | 對兩腿建立 257 個高度 row，每 row 129 個 radial samples；存中心、broad-phase radius 和角度半徑，供 GPU own/peer collision。 |

### 4.3 Tights、rise 與 saddle

| 函式 | 行為 |
|---|---|
| `silk_geometry_calculate_course_offset`（L663） | 依 leg opening 與 saddle angle 將不同腿根高度映射至共同 knit course。 |
| `silk_geometry_calculate_course_height`（L670） | 將 course height 加入靠近 saddle 的 offset，並以 smoothstep 衰減。 |
| `silk_geometry_calculate_rise_height`（L674） | 由 course height 映射至 rise/top region。 |
| `silk_geometry_calculate_brief_waist`（L679） | 求 briefs waist profile。 |
| `silk_geometry_calculate_inguinal_recess`（L686） | 求腹股溝局部凹陷 scalar field。 |
| `silk_geometry_sample_saddle_rail`（L694） | 取 saddle cut rail 的 3D 點。 |
| `silk_geometry_sample_tights_form`（L707） | 依高度選擇 leg/saddle 上下段 tights support surface。 |
| `silk_geometry_calculate_saddle_normal`（L711） | 以 saddle section 位置差分求局部 normal 分量。 |
| `silk_geometry_sample_tights_support`（L743） | 以角度 ±0.002、高度 ±0.001 的 finite differences 建 tangent/normal；於 bifurcation seam 混合 saddle normal，並加入 brief overlap offset 及 inguinal adjustment。 |
| `silk_geometry_sample_tights_point`（L787） | 把 stocking UV grid 座標映射至 course/rise 實際高度，再選腿部或 saddle support。 |
| `silk_geometry_sample_saddle_section`（L802） | 產生 saddle section 的 across、normal、bow、relief、width 等資料。 |
| `silk_geometry_build_saddle_sections`（L831） | 預先建立 saddle section lookup。 |
| `silk_geometry_sample_pelvic_saddle_point`（L873） | 以 saddle chart u/v 與 arch weight 建立 pelvic saddle vertex。 |
| `silk_geometry_set_particle`（L886） | 將 rest position 同步設為 particle position，清零 velocity。 |
| `silk_geometry_append_stocking_rise_station`（L903） | 建立 rise bridge 的 chart station。 |
| `silk_geometry_append_stocking_rise_bands`（L937） | 以 8 bands 將左右 chart edges 接起來，依側別修正 triangle winding。 |

### 4.4 Body、skirt hull 與 fitted skirt geometry

| 函式 | 行為 |
|---|---|
| `silk_geometry_calculate_abdomen_azimuth`（L1061） | 將 abdomen UV 換算成周向角。 |
| `silk_geometry_sample_abdomen_point`（L1068） | 建 abdomen／navel 區曲面與局部肌肉形狀。 |
| `silk_geometry_sample_body_point`（L1114） | body grid callback；按區域呼叫腿、pelvis/yoke 或 abdomen 曲面。 |
| `silk_geometry_calculate_waist_fit`（L1142） | 高度方向腰部貼合權重。 |
| `silk_geometry_sample_skirt_field`（L1146） | 對 polar hull field 作高度與方位 bilinear interpolation。 |
| `silk_geometry_accumulate_skirt_liner_triangle`（L1164） | 將 stocking/brief triangle 的截面支撐累積到 liner field。 |
| `silk_geometry_build_skirt_hull`（L1286） | 結合 leg rings、torso support、brief/stocking liner、bridge 與 hanging field，產生 skirt collision hull。 |
| `silk_geometry_calculate_waist_radius`（L1425） | 解 ray/ellipse intersection，取得指定方向的截面半徑。 |
| `silk_geometry_calculate_waist_support`（L1436） | 混合 hull 與 skin/liner 支撐。 |
| `silk_geometry_calculate_fitted_waist_radius`（L1443） | 以鄰近高度截面 chord average 加權修正 waist radius。 |
| `silk_geometry_sample_fold_pleat`（L1450） | 依 sector phase 取樣 fold profile。 |
| `silk_geometry_sample_skirt_point`（L1464） | 依 fold phase warp、橢圓截面、arc/sag/hem balance、hanging field、pleat lip 與 fitted waist 半徑，產生預設短裙 rest surface。 |
| `silk_geometry_append_mesh`（L1499） | 通用 UV grid/triangle mesh builder，呼叫 point callback、寫 UV/detail、建立 indices，並略過指定 saddle cells。 |
| `silk_geometry_compute_mesh_normals`（L1558） | 將每個 triangle 未正規化 cross product 累加至 vertices，再 normalize；因此是 area-weighted normals。 |
| `silk_geometry_close_leg_normal_seams`（L1589） | 合併週期 UV 首尾 copy 的 normal，並處理 saddle 指定 seam normal；不焊接 positions/indices。 |
| `silk_geometry_build_body`（L1641） | 依序 append 左右 leg、yoke、abdomen、pelvic saddle skin chart，設定 detail class，計算法線及 seam normals。 |
| `silk_geometry_sample_mesh_triangle`（L1805） | 以 triangle barycentric interpolation 取 mesh 上的位置／屬性。 |
| `silk_geometry_calculate_course_at_height`（L1854） | 以最多 5 次 fixed-point iteration 反求共同 course。 |
| `silk_geometry_sample_brief_surface`（L1866） | 依 theta/side/height 取 briefs／saddle surface。 |
| `silk_geometry_brief_position`（L1925） | 讀取 brief vertex position 為 SilkVec3。 |
| `silk_geometry_brief_distance_squared`（L1931） | brief 建構用 squared distance。 |
| `silk_geometry_brief_hash_cell`（L1950） | 將位置映射至 brief normal spatial-hash cell。 |
| `silk_geometry_brief_average_neighbour_normals`（L1956） | 搜尋附近 hash cells，按距離混合鄰接面法線，改善 seam/binding normal continuity。 |
| `silk_geometry_brief_saddle_row`（L2080） | 建立 saddle row 的左右 panel mapping。 |
| `silk_geometry_brief_sew`（L2158） | 依 row pair 建立縫合三角形，可反轉 winding。 |
| `silk_geometry_build_brief_binding`（L2166） | 建 briefs waist/leg opening 的 rolled binding geometry。 |
| `silk_geometry_build_briefs`（L2269） | 建 briefs front/back panels、saddle、under-seat panel、waist/leg opening binding，並計算 normals。 |
| `silk_geometry_build_skirt`（L2653） | 先建立 skirt hull，再建立 render mesh 與 simulation rest positions，最後呼叫 skirt solver 初始化。 |
| `silk_geometry_build_stock_attributes`（L2681） | 以 face/stitch topology 建 rest_wale，並產生 rise_weave chart attributes。若 normal 累積配置失敗則走有限差分 fallback；attributes 配置失敗時提前返回。 |
| `silk_geometry_build_stockings`（L2812） | 建立左右 129×141 charts、particles/rest、UV、indices，略過 saddle cut 區並加入 rise bridge bands。 |

**Mesh normal 與物理 seam 是兩件事。** `silk_geometry_close_leg_normal_seams` 只讓 render normal 連續；`silk_stitch_build` 才建立共享物理代表點與 adjacency。把前者當成後者會造成 rise seam 的 particle state 不連續。

### 4.5 Geometry 實作限制

- `silk_geometry_build_body` 呼叫 `silk_geometry_append_mesh` 時沒有逐次處理其失敗回傳；scene 的最終檢查只確認 body 主要 mesh 非空、saddle 範圍合法，未完整驗證每個子區塊是否全部成功。
- `silk_geometry_build_stockings` 與 `silk_geometry_build_skirt` 是 void callback；錯誤主要透過 log、空指標和最終 completeness check 回報。
- Hermite 取樣、fixed-point slice、collision radial sampling 都依賴目前固定有效的內部 profile/lookup；文件沒有把它們提升為可接受任意外部資料的通用數學函式。
- 幾何值單位是 model-space units，不是 SI meters。solver 的重力、速度、距離常數不得直接當作物理 SI 量。

## 5. Rise stitch topology

`src/stitch.c` 的職責是把兩腿 stockings 在 rise 的重合 rest positions 變成共享拓樸。

| 函式 | 行為 |
|---|---|
| `silk_stitch_compute_hash`（L31） | 對量化後 x/y/z 組合 32-bit hash。 |
| `silk_stitch_compare_edges`（L40） | 排序無向 node edge。 |
| `silk_stitch_compare_faces`（L50） | 依 node 與 triangle indices 排序 face refs。 |
| `silk_stitch_get_or_create_node`（L64） | rest xyz 乘 100000 後取整作位置 key；相同 key 共用代表 node，增加 copy_count。低於 y=2 的 particle 不建立 node。 |
| `silk_stitch_needs_face_normal`（L103） | 判斷是否要為該代表 node 保留 faces 以重建 normal。 |
| `silk_stitch_build_topology`（L111） | 建 open-address hash table；從有效 stocking triangles 收集 nodes/edges/faces；排序去重 edges，建立 CSR adjacency；排序去重 face refs，計算每 node offsets/counts。 |
| `silk_stitch_build`（L303） | 驗證 scene 後呼叫 topology builder。成功條件要求有 shared nodes。 |
| `silk_stitch_end_patch`（L310） | 清空所有 node weight/load weight，關閉 patch，設 dirty flag。 |
| `silk_stitch_begin_patch`（L325） | 只接受 y>2.72 的 contact；以 anchor representative 做 BFS，對標準化 ellipsoid distance <1 的 node 設 weight=(1−d)^2.35、loadWeight=(1−d)^1.35；僅對低於 4.003 的 node 寫入權重。 |
| `silk_stitch_destroy`（L384） | 釋放 map、nodes、adjacency、faces 並清零 state。 |

Hash key 是 1e−5 model-unit 量化容差，不是浮點座標完全相等。BFS 使用已建立的 rise adjacency；當 node 的 normalized distance ≥1 時不會再從該 node 擴展，所以範圍受 graph 路徑與橢球距離共同限制。GPU shader 透過每個 particle 的 stitch ID 讀共享 representative 狀態，並對相關 faces 累加 cross products 取得 seam normal。

## 6. Skirt：CPU fixed-step solver 與 render mesh

`src/skirt.c` 是 CPU solver；不是 compute shader。固定 step 為 1/90 s，render mesh 為 577×37，simulation mesh 為 162×19。

### 6.1 Helper 與 topology 函式

| 函式 | 行為 |
|---|---|
| `silk_skirt_clamp_value`（L106）、`silk_skirt_smoothstep`（L111） | scalar clamp/smoothstep。 |
| `silk_skirt_add_vec3`、`subtract_vec3`、`scale_vec3`、`dot_vec3`、`length_vec3`、`cross_vec3`、`normalize_vec3`（L117–151） | solver vector arithmetic；退化 normalize 使用固定 +Z fallback。 |
| `silk_skirt_calculate_fold_slope`（L164） | fold profile endpoint secant／內點 weighted harmonic slope。 |
| `silk_skirt_sample_fold_profile`（L187） | Hermite 取樣 fold landmark。 |
| `silk_skirt_calculate_fold_depth`（L206） | 將 fold profile depth 正規化成 clearance 參數。 |
| `silk_skirt_calculate_pleat_factor`（L211） | 隨高度衰減的 pleat factor。 |
| `silk_skirt_get_node_index`（L216） | 對 circumferential column 取 modulo，形成週期 topology。 |
| `silk_skirt_read_vertex_position`／`write_vertex_position`（L221–227） | `SilkVertex` 與 `SilkVec3` 轉換。 |
| `silk_skirt_sample_collision_hull`（L234） | 對 height/azimuth 取四格 bilinear 值，各格取 max(base hull, contact field)。 |
| `silk_skirt_clear_collision_contact`（L257） | 清空 transient contact field。 |
| `silk_skirt_deposit_collision_contact`（L262） | 若取樣點落在有效高度且超出 base hull 附近，向鄰近 ±2 height/azimuth bins 寫入 max radial support。 |
| `silk_skirt_resolve_collision`（L300） | 固定 y，沿 x/z radial direction 把節點投影到 hull radius+height-dependent padding；r≈0 不投影。 |
| `silk_skirt_add_constraint_link`（L316） | 儲存端點、rest length、stiffness。 |
| `silk_skirt_compute_mesh_normals`（L330） | triangle cross sum 後 normalize，並合併週期 seam normal。 |
| `silk_skirt_unwrap_angle`（L382） | 將 azimuth 加減 2π 對齊至 near angle。 |
| `silk_skirt_separate_panels`（L387） | 以六輪鄰接 pair separation 避免 hem pleats 角度交叉；保留 waist seam rest position，向下逐列轉回 waist angle 並再次 collision。 |

### 6.2 Hem、waistband 與 flush

- `silk_skirt_create_hem_mesh`（L457）：由 skirt 主 mesh 的 hem row 建立 facing/return mesh。
- `silk_skirt_update_hem_mesh`（L508）：依 skirt 當前 position 重建 hem return，並調整 crease normal、inset/drop。
- `silk_skirt_create_waistband`（L564）：建立 waistband topology。
- `silk_skirt_calculate_waistband_top`（L599）：由方向參數求 waistband top profile。
- `silk_skirt_calculate_waist_support`（L605）、`silk_skirt_calculate_fitted_waist_radius`（L612）：依 hull 與腰部支撐求 fitted radius。
- `silk_skirt_update_waistband`（L620）：由主裙 mesh 更新 waistband positions/normals。
- `silk_skirt_flush_vertex_range`（L665）：對分配的 render vertex 範圍，以四個 simulation node ids/weights 累加位移並加至 render rest。
- `silk_skirt_flush_mesh`（L685）：可將 vertex ranges 提交 jobs；等待完成後依序執行 panel separation、重算法線、hem update、waistband update，並標記 CPU/GPU dirty state。

Render mapping 公式是 $`p_{render}=p_{renderRest}+\sum_{k=0}^{3}w_k(p_{sim,k}-p_{simRest,k})`$。這不是讓每個 render vertex 直接成為獨立物理粒子，而是低解析度 solver displacement 的 bilinear reconstruction。

### 6.3 Air、integration 與 constraints

- `silk_skirt_update_airflow`（L717）：以 2 秒為 gust cycle；新 cycle 計算 heading、每 column flow delay/exposure。時間 envelope 為 $`S(0,0.20,t) × (1−S(0.51,0.94,t))`$，再乘週期 variation 與 exposure，回傳是否有足夠 wind speed。
- `silk_skirt_simulate_fixed_step`（L758）：執行單一 fixed step：
  1. 更新 airflow／awake 狀態。
  2. 對可移動 node 計算 gravity (0,−7.15,0)、rest memory spring、calm-pose recovery、wind pressure/drag/lift/radial force，以及 stocking-held 影響。
  3. 以 Verlet-like position update：$`p_{n+1}=p_n+e^{-\gamma\Delta t}(p_n-p_{n-1})+a_n\Delta t^2`$，並令 previous=current。
  4. 三輪順序式 in-place PBD constraints；奇數輪反向遍歷 links。
  5. 每輪後套用 pinch pins 與 radial hull collision。
  6. quiet tail 時把 position 與 previous 同步 blend 回 calm pose，避免 blend 單邊引入速度。
- `silk_skirt_allocate_buffers`（L903）：配置 simulation arrays、wind、mapping、hull、pin 等 buffers。
- `silk_skirt_create_constraint_links`（L934）：按 circumferential neighbor、2-hop、same-pleat memory、vertical、diagonal shear、vertical bend 的順序建立 links；stiffness 分別為 .86、.21、.042、.95、.38、.35。link cap 為 node count×7。
- `silk_skirt_create_render_map`（L958）：為每個 render vertex 建四個 sim node indices 與 bilinear weights。

PBD 每個 link 的 correction 由 # Native implementation detail

- 程式碼基準：`native-d3d11-foundation`，HEAD `b4aa55b0680a032ae6c854779bfd63121057b08d`。
- 本文件描述該 commit 中的 C、HLSL 與建置入口之實際實作；不以函式名稱推定等價，也不把參考文件中的功能當成已完成的 native 功能。
- 範圍：`src/` 中執行時程式碼、`shaders/` 中 HLSL、根目錄 `Makefile` 及必要介面 header。未讀取 `tools/`、`tests/` 或 `silk.html`。
- `SILK_REF.md` 是對照函式契約的文件依據，不代表本次重新審查了 HTML 原始碼。
- 本次只修改文件；未執行 build、test、GPU runtime、影像比對或 benchmark。因此以下是靜態程式碼分析，不是執行等價性或效能驗證。

## 1. 程式總體執行順序

### 1.1 啟動順序

執行入口是 `WinMain`（`src/main.c:5`），核心順序如下：

1. 清零全域 `SilkApp`，呼叫 `silk_win32_set_executable_directory()`。此函式以 `GetModuleFileNameW` 找出執行檔所在目錄，切換 current directory，並要求同目錄存在 `shader/` 與 `textures/`。缺少任一目錄即顯示錯誤並結束。
2. 初始化 app instance 與無效拖曳索引 `UINT32_MAX`，呼叫 `silk_scene_build()` 建立 CPU 場景資料。
3. 呼叫 `silk_win32_create_window()` 建立 1280×900 初始視窗，顯示視窗。
4. 呼叫 `silk_renderer_init()` 建立 D3D11.1 device、swap chain、shader、buffer、render state、texture、render target。
5. 以 `QueryPerformanceFrequency` 與 `QueryPerformanceCounter` 啟動高精度計時。
6. 進入 Win32 message pump 與 frame loop。離開迴圈後依序呼叫 `silk_renderer_destroy()`、`silk_scene_destroy()`。

### 1.2 場景建立順序

`silk_scene_build()`（`src/scene.c:63`）內部的實際依賴順序：

1. 清零 `SilkSceneData`。
2. `silk_geometry_prepare_arch_offsets()`：先由大腿曲面建立內側 arch correction lookup。它先於 worker jobs 執行，避免並行建立 mesh 時讀取尚未完成的 lookup。
3. `silk_jobs_init(0)` 建立 worker pool。成功時將 `silk_geometry_build_body` 與 `silk_geometry_build_stockings` 分別提交；完成 `silk_jobs_wait()` 後才建立依賴已完成腿部／身體資料的 briefs 與 skirt。若 worker pool 無法建立，body 與 stockings 改在呼叫執行緒建立。
4. `silk_geometry_build_briefs()`：以既有 body、stocking geometry 建立 briefs／saddle 與 binding。
5. `silk_geometry_build_skirt()`：先由 stockings、briefs 建 skirt collision hull，再建立 skirt render mesh 和 simulation rest positions，最後初始化 skirt solver。
6. `silk_geometry_build_leg_colliders()`：從腿部截面建立兩條腿的高度 × 方位 radial collider。
7. `silk_stitch_build()`：以絲襪 rest positions 建立 rise stitch representatives、鄰接與 face topology。
8. `silk_geometry_build_stock_attributes()`：建立絲襪 shader 使用的 rest wale 與 rise chart attributes。
9. `silk_scene_is_complete()` 檢查必要 mesh、particle、collider、stitch、skirt simulation 資料是否存在。

注意：body、stockings 的 build callback 回傳型別是 `void`；scene builder 只能由最後的結構檢查間接發現部分失敗。briefs build 失敗時先寫 log，仍繼續 skirt、collider、stitch、attributes，最後才由 completeness check 決定失敗。這不是每個中間步驟都立即停止的 fail-fast pipeline。

### 1.3 每個 frame 的實際順序

`WinMain` 的每個 frame：

1. 先清空 Win32 message queue，分派視窗事件。
2. 若視窗最小化，使用 `WaitMessage` 等待，並重新設定上一個 QPC 時間點，避免恢復後產生過大的 dt。
3. 讀取 QPC，計算 frame dt，限制在 `[0, 0.055]` 秒，累加 elapsed。
4. 若 `drag_enabled == 2`，累計 release settling time；達 0.98 秒後清除 drag state、使 index 無效並呼叫 `silk_stitch_end_patch()`。
5. **先**呼叫 `silk_skirt_update()`，更新 CPU skirt solver。參數固定傳入 wind strength 1.0，並傳入抓取點及 `drag_delta`。
6. **後**呼叫 `silk_renderer_draw()`。此函式先更新 GPU stocking particles（若 drag active），再處理 skirt 動態 vertex buffer 上傳，依序繪製 body、briefs、skirt、pile、hem、waistband、stockings，最後 Present。

這個順序是理解 CPU/GPU 相依的關鍵：native 在 `silk_skirt_update` 時尚未執行本 frame 的 GPU stocking compute；skirt contact field 因此不是從本 substep 已更新的 GPU 粒子回讀，而是由抓取點至拖曳位移的線段取樣近似生成（詳 `7.4）。

### 1.4 Pointer event 與 frame loop 的分工

滑鼠／鍵盤由 `silk_win32_window_proc()`（`src/win32_app.c:13`）即時更新 app state；它不直接呼叫 GPU draw。render loop 在後續 frame 讀取該 state。

- 左鍵 down：清除前一 stitch patch 和 drag flags，CPU pick；hit stocking 就設定粒子索引、啟用 drag、嘗試建立 stitch patch；hit skirt 就呼叫 `silk_skirt_begin_drag`；完全沒有 hit 才進入 camera orbit。
- 左鍵 move：stocking drag 更新 GPU solver target；skirt drag 更新 CPU pinch delta；空白處 orbit 更新 yaw/pitch。
- 左鍵 up：stocking 由 held 狀態轉為 0.98 秒 settling；skirt 釋放 pinch。
- 右鍵 down/move/up：只控制 camera pan，不執行 orbit。pan 以 camera right/up basis 轉成 world-space translation。
- wheel：修改 orthographic span 尺度（程式欄位稱 distance），不是移動 camera radius。
- Escape：關閉視窗。

## 2. 主要資料布局與固定尺寸

定義集中於 `src/silk_types.h`：

| 資料 | 結構／數量 | 用途 |
|---|---|---|
| `SilkVertex` | position 3、normal 3、UV 2、detail 1；36 bytes | body、briefs、skirt、hem、waistband vertex |
| `SilkParticle` | position、velocity、rest 三組 float4；48 bytes | GPU stocking state；C/HLSL structured-buffer layout 相同 |
| `SilkStockAttribute` | rest_wale[3]、rise_weave[3] | stocking shader 的紗線方向與 rise chart |
| Stocking chart | U=128、V=140；每腿 129×141 vertices | 每腿獨立 UV chart |
| Stocking particles | 2×129×141 = 36,378 | 兩腿 particle state |
| Rise bridge | 8 bands | 把兩腿 UV chart 的 rise 區域連起來 |
| Leg collider | 每腿 257 rows × 129 radial samples | GPU radial own/peer collision lookup |
| Pelvic saddle | 16×50 cells 的 chart | body skin saddle surface |
| Skirt render mesh | 576×36 cells；577×37 = 21,349 vertices | 高解析度顯示網格 |
| Skirt simulation mesh | 162 circumferential columns × 19 rows = 3,078 nodes | 低解析度 CPU drape solver |
| Skirt collision hull | 144 height intervals、128 azimuth columns | polar radial support 與暫態 contact field |

`SilkSceneData` 擁有 CPU mesh、stocking particles／UV／attributes／indices、leg colliders、stitch graph 及 `SilkSkirtSim`。`SilkRenderer` 擁有 D3D COM resources、兩組 particle buffers/SRV/UAV、camera state 與 render state。兩者分別管理 CPU scene state 與 GPU resources。

## 3. 啟動、場景與多執行緒函式

### 3.1 `main.c`

- `WinMain`（L5）：負責上述完整 lifecycle；用 QPC 計時、限制 dt、處理 minimized state、settling timeout、skirt update、renderer draw 和 shutdown。它沒有獨立 physics thread。
- `silk_main_app`：static 全域 app instance，包含視窗、renderer、scene、drag hit/target、camera drag/pan 狀態等。

### 3.2 `win32_app.c`

- `silk_win32_clamp_float`（L6）：將 scalar 限制於閉區間，用於 pitch、zoom distance。
- `silk_win32_window_proc`（L13）：處理 WM_NCCREATE、WM_SIZE、滑鼠、wheel、Escape、capture loss 與 destroy。WM_MOUSEMOVE 的右鍵 pan 優先於左鍵狀態；lost capture／focus 時解除 pan，避免卡住。
- `silk_win32_create_window`（L191）：註冊 Win32 class，建立初始 1280×900 視窗。
- `silk_win32_set_executable_directory`（L225）：執行檔路徑轉為 current directory，驗證 `shader/`、`textures/`。它檢查目錄是否存在，不逐一檢查 shader、texture 檔案。

相機控制數值：left-drag orbit 的 yaw 每 pixel 增加 0.008 rad，pitch 每 pixel 增加 0.006 rad；pitch clamp 為 [-0.58, 0.58] rad。wheel 向上把 distance 乘 0.90，向下乘 1.11，限制 [1,15]。所以 yaw 可持續累積，pitch 仍不是無界自由旋轉。

### 3.3 `scene.c`

- `silk_scene_is_complete`（L10）：檢查 body、pelvic saddle、briefs、stocking data、leg colliders、stitch graph、skirt、hem、waistband、skirt_sim 的指標與主要計數。這是結構完整性檢查，不是對所有 index、浮點值、每個 buffer range 作全面驗證。
- `silk_scene_build`（L63）：依 `1.2` 建立依賴資料，並以 worker pool 併行 body/stockings。
- `silk_scene_destroy`（L111）：先停止 jobs，再銷毀 skirt/stitch，釋放所有 CPU allocations，最後清零 scene。

### 3.4 `jobs.c`

- `silk_jobs_run_worker`（L30）：worker 在 Critical Section 下等待 queue；取出 job、更新 queued/running 後離開 lock 執行 callback，完成再回 lock 更新 running，idle 時喚醒 waiter。
- `silk_jobs_init`（L69）：worker_count=0 時以 logical processor count−1 為預設，至少 1，最多 8；用 `_beginthreadex` 建 worker。
- `silk_jobs_submit`（L106）：固定 128-entry ring queue，滿載、未初始化、stopping 或 callback 為 null 時拒絕。
- `silk_jobs_wait`（L127）：等待 queued 與 running 都為零。
- `silk_jobs_shutdown`（L138）：先 wait，設定 stopping、喚醒 workers、join 全部 handles、關閉 handles 並刪除 Critical Section。

worker pool 是 CPU job queue，不等於 D3D command-list multithreading。renderer 只查詢 DriverCommandLists／DriverConcurrentCreates 並記錄能力旗標；目前未建立 deferred context 或 command lists。

## 4. Geometry：曲面、網格與 collider

主要實作在 `src/geometry.c`（2892 lines）。

### 4.1 基礎數學函式

| 函式 | 行為 |
|---|---|
| `silk_geometry_clamp_float`（L65） | scalar clamp。 |
| `silk_geometry_smoothstep`（L69） | 令 t=clamp((x−a)/(b−a),0,1)，回傳 t²(3−2t)；呼叫端需給非零區間。 |
| `silk_geometry_gaussian_weight`（L74） | 回傳 exp(−((x−c)/w)²)，w 必須非零。 |
| `silk_geometry_make_vec3`、`subtract_vec3`、`cross_vec3`（L79–88） | 建立、相減與叉積。 |
| `silk_geometry_normalize_vec3`（L92） | 正規化向量；長度退化時採固定 fallback。 |
| `silk_geometry_normalize_vec3_or_zero`（L104） | 退化向量改為零向量，不採方向 fallback。 |
| `silk_geometry_sample_curve`（L117） | 對 landmark 欄位計算端點 secant／內點 weighted harmonic tangent，再使用 cubic Hermite basis 插值；輸入超界 clamp 到端點。 |
| `silk_geometry_sample_profile`（L171） | 對 torso/leg profile 的指定欄位呼叫共同 curve sampler。 |
| `silk_geometry_calculate_half_depth`（L175） | 由 profile front/back 深度差取半深。 |
| `silk_geometry_sample_torso_section`（L179） | 取得高度處的 torso width、front、back。 |

曲線 tangent 的內點規則是：左右 secant 乘積不大於零就將 tangent 設零；否則用 weighted harmonic mean。這比普通 central difference 更能抑制 landmark 間 overshoot，但不代表對任意資料具有全域 monotonicity 保證。

### 4.2 Body、pelvis、腿部曲面

| 函式 | 行為與資料相依 |
|---|---|
| `silk_geometry_sample_pelvic_surface`（L185） | 以 torso section 建截面，再加 sacrum、gluteal／cheek、groove、belly、iliac 等 Gaussian relief，回傳 body-local 位置。 |
| `silk_geometry_sample_half_pelvis`（L212） | 將 pelvis 前／後弧與側向閉合分支接起來，供 thigh 上端過渡。 |
| `silk_geometry_calculate_stance_height`（L227） | 只對指定側腿套用低位 stance height correction。 |
| `silk_geometry_calculate_adductor_width`（L231） | 依 thigh arch profile 與 medial coordinate 求內收肌寬度。 |
| `silk_geometry_calculate_leg_center`（L238） | 求高度處左右腿中心 x/z。 |
| `silk_geometry_sample_thigh_surface`（L248） | 先取 profile 截面，再疊加 patella、quadriceps、tibial ridge、thigh plane、tendon、calf、hamstrings、popliteal、condyle 等局部 relief；高位與 half-pelvis blend。 |
| `silk_geometry_calculate_leg_azimuth`（L355） | 把 UV 周向與左右腿側別轉成共用角度慣例。 |
| `silk_geometry_calculate_cut_height`（L360） | 由 leg-opening landmark 曲線取得 saddle cut 高度。 |
| `silk_geometry_calculate_saddle_floor`（L365） | 取得 saddle floor 的參數化高度。 |
| `silk_geometry_compare_arch_samples`（L379） | qsort comparator，依 arch contour sample 的 angle key 排序，供 arch offset lookup 建表。 |
| `silk_geometry_calculate_gluteal_fold`（L397） | 依 abs(x) 計算 seat fold curve。 |
| `silk_geometry_prepare_arch_offsets`（L401） | 由 thigh surface 建 contour，排序角度並取樣 257 個橢圓差值，供內側 arch correction；在 jobs 啟動前完成。 |
| `silk_geometry_sample_leg_point`（L465） | 依序套用 thigh surface、arch correction、anterior fairing、inguinal recess、posterior seat/fold、可選 garment gap。此函式是 skin/stocking 幾何共用的核心映射。 |
| `silk_geometry_sample_leg_section_point`（L559） | 以最多 6 次 fixed-point correction 找指定 body-local y 的曲面截點；迭代停條件是高度誤差或不再移動，不保證任意曲面收斂。 |
| `silk_geometry_build_leg_colliders`（L577） | 對兩腿建立 257 個高度 row，每 row 129 個 radial samples；存中心、broad-phase radius 和角度半徑，供 GPU own/peer collision。 |

### 4.3 Tights、rise 與 saddle

| 函式 | 行為 |
|---|---|
| `silk_geometry_calculate_course_offset`（L663） | 依 leg opening 與 saddle angle 將不同腿根高度映射至共同 knit course。 |
| `silk_geometry_calculate_course_height`（L670） | 將 course height 加入靠近 saddle 的 offset，並以 smoothstep 衰減。 |
| `silk_geometry_calculate_rise_height`（L674） | 由 course height 映射至 rise/top region。 |
| `silk_geometry_calculate_brief_waist`（L679） | 求 briefs waist profile。 |
| `silk_geometry_calculate_inguinal_recess`（L686） | 求腹股溝局部凹陷 scalar field。 |
| `silk_geometry_sample_saddle_rail`（L694） | 取 saddle cut rail 的 3D 點。 |
| `silk_geometry_sample_tights_form`（L707） | 依高度選擇 leg/saddle 上下段 tights support surface。 |
| `silk_geometry_calculate_saddle_normal`（L711） | 以 saddle section 位置差分求局部 normal 分量。 |
| `silk_geometry_sample_tights_support`（L743） | 以角度 ±0.002、高度 ±0.001 的 finite differences 建 tangent/normal；於 bifurcation seam 混合 saddle normal，並加入 brief overlap offset 及 inguinal adjustment。 |
| `silk_geometry_sample_tights_point`（L787） | 把 stocking UV grid 座標映射至 course/rise 實際高度，再選腿部或 saddle support。 |
| `silk_geometry_sample_saddle_section`（L802） | 產生 saddle section 的 across、normal、bow、relief、width 等資料。 |
| `silk_geometry_build_saddle_sections`（L831） | 預先建立 saddle section lookup。 |
| `silk_geometry_sample_pelvic_saddle_point`（L873） | 以 saddle chart u/v 與 arch weight 建立 pelvic saddle vertex。 |
| `silk_geometry_set_particle`（L886） | 將 rest position 同步設為 particle position，清零 velocity。 |
| `silk_geometry_append_stocking_rise_station`（L903） | 建立 rise bridge 的 chart station。 |
| `silk_geometry_append_stocking_rise_bands`（L937） | 以 8 bands 將左右 chart edges 接起來，依側別修正 triangle winding。 |

### 4.4 Body、skirt hull 與 fitted skirt geometry

| 函式 | 行為 |
|---|---|
| `silk_geometry_calculate_abdomen_azimuth`（L1061） | 將 abdomen UV 換算成周向角。 |
| `silk_geometry_sample_abdomen_point`（L1068） | 建 abdomen／navel 區曲面與局部肌肉形狀。 |
| `silk_geometry_sample_body_point`（L1114） | body grid callback；按區域呼叫腿、pelvis/yoke 或 abdomen 曲面。 |
| `silk_geometry_calculate_waist_fit`（L1142） | 高度方向腰部貼合權重。 |
| `silk_geometry_sample_skirt_field`（L1146） | 對 polar hull field 作高度與方位 bilinear interpolation。 |
| `silk_geometry_accumulate_skirt_liner_triangle`（L1164） | 將 stocking/brief triangle 的截面支撐累積到 liner field。 |
| `silk_geometry_build_skirt_hull`（L1286） | 結合 leg rings、torso support、brief/stocking liner、bridge 與 hanging field，產生 skirt collision hull。 |
| `silk_geometry_calculate_waist_radius`（L1425） | 解 ray/ellipse intersection，取得指定方向的截面半徑。 |
| `silk_geometry_calculate_waist_support`（L1436） | 混合 hull 與 skin/liner 支撐。 |
| `silk_geometry_calculate_fitted_waist_radius`（L1443） | 以鄰近高度截面 chord average 加權修正 waist radius。 |
| `silk_geometry_sample_fold_pleat`（L1450） | 依 sector phase 取樣 fold profile。 |
| `silk_geometry_sample_skirt_point`（L1464） | 依 fold phase warp、橢圓截面、arc/sag/hem balance、hanging field、pleat lip 與 fitted waist 半徑，產生預設短裙 rest surface。 |
| `silk_geometry_append_mesh`（L1499） | 通用 UV grid/triangle mesh builder，呼叫 point callback、寫 UV/detail、建立 indices，並略過指定 saddle cells。 |
| `silk_geometry_compute_mesh_normals`（L1558） | 將每個 triangle 未正規化 cross product 累加至 vertices，再 normalize；因此是 area-weighted normals。 |
| `silk_geometry_close_leg_normal_seams`（L1589） | 合併週期 UV 首尾 copy 的 normal，並處理 saddle 指定 seam normal；不焊接 positions/indices。 |
| `silk_geometry_build_body`（L1641） | 依序 append 左右 leg、yoke、abdomen、pelvic saddle skin chart，設定 detail class，計算法線及 seam normals。 |
| `silk_geometry_sample_mesh_triangle`（L1805） | 以 triangle barycentric interpolation 取 mesh 上的位置／屬性。 |
| `silk_geometry_calculate_course_at_height`（L1854） | 以最多 5 次 fixed-point iteration 反求共同 course。 |
| `silk_geometry_sample_brief_surface`（L1866） | 依 theta/side/height 取 briefs／saddle surface。 |
| `silk_geometry_brief_position`（L1925） | 讀取 brief vertex position 為 SilkVec3。 |
| `silk_geometry_brief_distance_squared`（L1931） | brief 建構用 squared distance。 |
| `silk_geometry_brief_hash_cell`（L1950） | 將位置映射至 brief normal spatial-hash cell。 |
| `silk_geometry_brief_average_neighbour_normals`（L1956） | 搜尋附近 hash cells，按距離混合鄰接面法線，改善 seam/binding normal continuity。 |
| `silk_geometry_brief_saddle_row`（L2080） | 建立 saddle row 的左右 panel mapping。 |
| `silk_geometry_brief_sew`（L2158） | 依 row pair 建立縫合三角形，可反轉 winding。 |
| `silk_geometry_build_brief_binding`（L2166） | 建 briefs waist/leg opening 的 rolled binding geometry。 |
| `silk_geometry_build_briefs`（L2269） | 建 briefs front/back panels、saddle、under-seat panel、waist/leg opening binding，並計算 normals。 |
| `silk_geometry_build_skirt`（L2653） | 先建立 skirt hull，再建立 render mesh 與 simulation rest positions，最後呼叫 skirt solver 初始化。 |
| `silk_geometry_build_stock_attributes`（L2681） | 以 face/stitch topology 建 rest_wale，並產生 rise_weave chart attributes。若 normal 累積配置失敗則走有限差分 fallback；attributes 配置失敗時提前返回。 |
| `silk_geometry_build_stockings`（L2812） | 建立左右 129×141 charts、particles/rest、UV、indices，略過 saddle cut 區並加入 rise bridge bands。 |

**Mesh normal 與物理 seam 是兩件事。** `silk_geometry_close_leg_normal_seams` 只讓 render normal 連續；`silk_stitch_build` 才建立共享物理代表點與 adjacency。把前者當成後者會造成 rise seam 的 particle state 不連續。

### 4.5 Geometry 實作限制

- `silk_geometry_build_body` 呼叫 `silk_geometry_append_mesh` 時沒有逐次處理其失敗回傳；scene 的最終檢查只確認 body 主要 mesh 非空、saddle 範圍合法，未完整驗證每個子區塊是否全部成功。
- `silk_geometry_build_stockings` 與 `silk_geometry_build_skirt` 是 void callback；錯誤主要透過 log、空指標和最終 completeness check 回報。
- Hermite 取樣、fixed-point slice、collision radial sampling 都依賴目前固定有效的內部 profile/lookup；文件沒有把它們提升為可接受任意外部資料的通用數學函式。
- 幾何值單位是 model-space units，不是 SI meters。solver 的重力、速度、距離常數不得直接當作物理 SI 量。

## 5. Rise stitch topology

`src/stitch.c` 的職責是把兩腿 stockings 在 rise 的重合 rest positions 變成共享拓樸。

| 函式 | 行為 |
|---|---|
| `silk_stitch_compute_hash`（L31） | 對量化後 x/y/z 組合 32-bit hash。 |
| `silk_stitch_compare_edges`（L40） | 排序無向 node edge。 |
| `silk_stitch_compare_faces`（L50） | 依 node 與 triangle indices 排序 face refs。 |
| `silk_stitch_get_or_create_node`（L64） | rest xyz 乘 100000 後取整作位置 key；相同 key 共用代表 node，增加 copy_count。低於 y=2 的 particle 不建立 node。 |
| `silk_stitch_needs_face_normal`（L103） | 判斷是否要為該代表 node 保留 faces 以重建 normal。 |
| `silk_stitch_build_topology`（L111） | 建 open-address hash table；從有效 stocking triangles 收集 nodes/edges/faces；排序去重 edges，建立 CSR adjacency；排序去重 face refs，計算每 node offsets/counts。 |
| `silk_stitch_build`（L303） | 驗證 scene 後呼叫 topology builder。成功條件要求有 shared nodes。 |
| `silk_stitch_end_patch`（L310） | 清空所有 node weight/load weight，關閉 patch，設 dirty flag。 |
| `silk_stitch_begin_patch`（L325） | 只接受 y>2.72 的 contact；以 anchor representative 做 BFS，對標準化 ellipsoid distance <1 的 node 設 weight=(1−d)^2.35、loadWeight=(1−d)^1.35；僅對低於 4.003 的 node 寫入權重。 |
| `silk_stitch_destroy`（L384） | 釋放 map、nodes、adjacency、faces 並清零 state。 |

Hash key 是 1e−5 model-unit 量化容差，不是浮點座標完全相等。BFS 使用已建立的 rise adjacency；當 node 的 normalized distance ≥1 時不會再從該 node 擴展，所以範圍受 graph 路徑與橢球距離共同限制。GPU shader 透過每個 particle 的 stitch ID 讀共享 representative 狀態，並對相關 faces 累加 cross products 取得 seam normal。

## 6. Skirt：CPU fixed-step solver 與 render mesh

`src/skirt.c` 是 CPU solver；不是 compute shader。固定 step 為 1/90 s，render mesh 為 577×37，simulation mesh 為 162×19。

### 6.1 Helper 與 topology 函式

| 函式 | 行為 |
|---|---|
| `silk_skirt_clamp_value`（L106）、`silk_skirt_smoothstep`（L111） | scalar clamp/smoothstep。 |
| `silk_skirt_add_vec3`、`subtract_vec3`、`scale_vec3`、`dot_vec3`、`length_vec3`、`cross_vec3`、`normalize_vec3`（L117–151） | solver vector arithmetic；退化 normalize 使用固定 +Z fallback。 |
| `silk_skirt_calculate_fold_slope`（L164） | fold profile endpoint secant／內點 weighted harmonic slope。 |
| `silk_skirt_sample_fold_profile`（L187） | Hermite 取樣 fold landmark。 |
| `silk_skirt_calculate_fold_depth`（L206） | 將 fold profile depth 正規化成 clearance 參數。 |
| `silk_skirt_calculate_pleat_factor`（L211） | 隨高度衰減的 pleat factor。 |
| `silk_skirt_get_node_index`（L216） | 對 circumferential column 取 modulo，形成週期 topology。 |
| `silk_skirt_read_vertex_position`／`write_vertex_position`（L221–227） | `SilkVertex` 與 `SilkVec3` 轉換。 |
| `silk_skirt_sample_collision_hull`（L234） | 對 height/azimuth 取四格 bilinear 值，各格取 max(base hull, contact field)。 |
| `silk_skirt_clear_collision_contact`（L257） | 清空 transient contact field。 |
| `silk_skirt_deposit_collision_contact`（L262） | 若取樣點落在有效高度且超出 base hull 附近，向鄰近 ±2 height/azimuth bins 寫入 max radial support。 |
| `silk_skirt_resolve_collision`（L300） | 固定 y，沿 x/z radial direction 把節點投影到 hull radius+height-dependent padding；r≈0 不投影。 |
| `silk_skirt_add_constraint_link`（L316） | 儲存端點、rest length、stiffness。 |
| `silk_skirt_compute_mesh_normals`（L330） | triangle cross sum 後 normalize，並合併週期 seam normal。 |
| `silk_skirt_unwrap_angle`（L382） | 將 azimuth 加減 2π 對齊至 near angle。 |
| `silk_skirt_separate_panels`（L387） | 以六輪鄰接 pair separation 避免 hem pleats 角度交叉；保留 waist seam rest position，向下逐列轉回 waist angle 並再次 collision。 |

### 6.2 Hem、waistband 與 flush

- `silk_skirt_create_hem_mesh`（L457）：由 skirt 主 mesh 的 hem row 建立 facing/return mesh。
- `silk_skirt_update_hem_mesh`（L508）：依 skirt 當前 position 重建 hem return，並調整 crease normal、inset/drop。
- `silk_skirt_create_waistband`（L564）：建立 waistband topology。
- `silk_skirt_calculate_waistband_top`（L599）：由方向參數求 waistband top profile。
- `silk_skirt_calculate_waist_support`（L605）、`silk_skirt_calculate_fitted_waist_radius`（L612）：依 hull 與腰部支撐求 fitted radius。
- `silk_skirt_update_waistband`（L620）：由主裙 mesh 更新 waistband positions/normals。
- `silk_skirt_flush_vertex_range`（L665）：對分配的 render vertex 範圍，以四個 simulation node ids/weights 累加位移並加至 render rest。
- `silk_skirt_flush_mesh`（L685）：可將 vertex ranges 提交 jobs；等待完成後依序執行 panel separation、重算法線、hem update、waistband update，並標記 CPU/GPU dirty state。

Render mapping 公式是 $`p_{render}=p_{renderRest}+\sum_{k=0}^{3}w_k(p_{sim,k}-p_{simRest,k})`$。這不是讓每個 render vertex 直接成為獨立物理粒子，而是低解析度 solver displacement 的 bilinear reconstruction。

### 6.3 Air、integration 與 constraints

- `silk_skirt_update_airflow`（L717）：以 2 秒為 gust cycle；新 cycle 計算 heading、每 column flow delay/exposure。時間 envelope 為 $`S(0,0.20,t) × (1−S(0.51,0.94,t))`$，再乘週期 variation 與 exposure，回傳是否有足夠 wind speed。
- `silk_skirt_simulate_fixed_step`（L758）：執行單一 fixed step：
  1. 更新 airflow／awake 狀態。
  2. 對可移動 node 計算 gravity (0,−7.15,0)、rest memory spring、calm-pose recovery、wind pressure/drag/lift/radial force，以及 stocking-held 影響。
  3. 以 Verlet-like position update：$`p_{n+1}=p_n+e^{-\gamma\Delta t}(p_n-p_{n-1})+a_n\Delta t^2`$，並令 previous=current。
  4. 三輪順序式 in-place PBD constraints；奇數輪反向遍歷 links。
  5. 每輪後套用 pinch pins 與 radial hull collision。
  6. quiet tail 時把 position 與 previous 同步 blend 回 calm pose，避免 blend 單邊引入速度。
- `silk_skirt_allocate_buffers`（L903）：配置 simulation arrays、wind、mapping、hull、pin 等 buffers。
- `silk_skirt_create_constraint_links`（L934）：按 circumferential neighbor、2-hop、same-pleat memory、vertical、diagonal shear、vertical bend 的順序建立 links；stiffness 分別為 .86、.21、.042、.95、.38、.35。link cap 為 node count×7。
- `silk_skirt_create_render_map`（L958）：為每個 render vertex 建四個 sim node indices 與 bilinear weights。

PBD 每個 link 的 correction 由 c=\frac{\ell-\ell_0}{\ell}\frac{k}{\mu_a+\mu_b}`$ 得出，再按兩端 mobility 分配相反位移。這是 sequential in-place projection；相鄰 links 共用節點，所以 traversal order 會影響結果，不能直接以同時讀舊位置的 Jacobi update 宣稱數值等價。

### 6.4 初始化、drag、update

- `silk_skirt_init`（L992）：配置 state，複製 hull/rest；建立 mobility、hem、clearance、area-normalized mobility、links、render map；初始化 hem/waistband；先在重力下執行 208 個 1/90 s steps，複製 position 為 calm pose；最後 flush mesh。
- `silk_skirt_destroy`（L1085）：釋放 simulation arrays、render map、hull、pins、hem/waist angle 等資料，並釋放 hem/waistband meshes。
- `silk_skirt_begin_drag`（L1126）：把 hit triangle barycentric weights 經 render-to-sim 四點 mapping 累加成 anchor；在 anchor 0.11 units 內選 mobility>0 的 nodes，pin weight=.62×exp(−d²/.0048)，沒有有效 node 則 nearest fallback=.7。
- `silk_skirt_move_drag`（L1191）：寫入 grab delta 並喚醒 solver。
- `silk_skirt_release_drag`（L1201）：解除 pinch/pins，讓 solver 進入回復。
- `silk_skirt_update`（L1211）：clamp dt，累加 fixed-step accumulator；每個 step 清空 contact、以 stocking origin 到 delta 的 5 個等距樣本（t=0,.25,.5,.75,1）沉積 contact，呼叫 solver，再扣 fixed dt；step 完成後 flush。
- `silk_skirt_take_dirty`（L1251）：取出並清除 gpu_dirty flag，供 renderer 判斷是否上傳 skirt/hem/waistband 動態 vertex buffers。

### 6.5 Native skirt contact 的重要差異

目前 main 在 GPU cloth compute 前呼叫 `silk_skirt_update`。因此 contact deposit 只依 `stocking_origin + t×drag_delta` 的五個位置樣本，並非從剛完成 integration 的 particle positions 逐節點 deposit。在 release settling 的 0.98 秒期間，main 仍以 §drag_enabled != 0§ 傳入 stocking_active，因此最後一次 drag path 的 contact deposit 會持續；但 §stocking_held§ 已為 false，不再施加 stocking-held force。此作法避免 GPU readback，降低 CPU/GPU 同步成本，但 contact field 是拖曳路徑的近似，不具備 reference 同 substep 的實際節點接觸資料。這是目前 native implementation 的明確替代，不應描述成一模一樣的 contact solve。

## 7. Renderer、D3D11 資源與 camera

### 7.1 Renderer helper 與 camera

`src/renderer.c`：

| 函式 | 行為 |
|---|---|
| `silk_renderer_get_blob_pointer`／`get_blob_size`／`release_blob`（L30–40） | ID3DBlob access/release。 |
| `silk_renderer_is_hresult_ok`（L46） | HRESULT failure log，回傳成功與否。 |
| `silk_renderer_log_invalid_parameters`（L58） | 記錄非法參數。 |
| `silk_renderer_set_identity_matrix`（L65） | 4×4 identity matrix。 |
| `silk_renderer_multiply_matrices`（L71） | 4×4 matrix multiply，先寫 temporary 避免 out alias input。 |
| `silk_renderer_dot_vec3`、`subtract_vec3`、`cross_vec3`、`normalize_vec3`（L88–105） | camera basis 用 vector primitives。 |
| `silk_renderer_build_look_at_matrix_lh`（L117） | D3D left-handed look-at view transform，up=(0,1,0)。 |
| `silk_renderer_get_camera_overview_height`（L145） | 由 aspect 求 overview height，clamp [3.96,4.197]。 |
| `silk_renderer_get_camera_height`（L152） | overview height × distance/7，作 orthographic height。 |
| `silk_renderer_get_camera_target_y`（L157） | 由 overview height 定位 camera target。 |
| `silk_renderer_pan_camera`（L162） | right=(-cos yaw,0,sin yaw)，up=(-sin yaw sin pitch, cos pitch,−cos yaw sin pitch)；以 height/viewport height 換算 pixel displacement，再沿 right/up 更新 camera_pan_world。 |
| `silk_renderer_update_camera`（L196） | 建 identity world、LH view、orthographic projection（near=.03、far=25），計算 MVP 並寫 camera/tint CB。 |

相機位置是以固定半徑 7 的 yaw/pitch 球面位置加 target；wheel 的 distance 主要縮放 orthographic span，不是改變 eye-target 半徑。right pan 用 camera basis，不是固定 world X/Y，符合專案明訂的平移方向要求。

### 7.2 D3D resource 建構與更新

| 函式 | 行為 |
|---|---|
| `silk_renderer_create_shader_blob`（L224） | 由檔案呼叫 D3DCompileFromFile，strictness + optimization level 3，記錄 compiler diagnostics。 |
| `silk_renderer_create_buffer`（L259） | 建立一般 D3D11 buffer，按 caller 指定 usage/bind/stride/initial data。 |
| `silk_renderer_create_mesh_buffers`（L290） | 建立 immutable mesh VB/IB。 |
| `silk_renderer_create_dynamic_mesh_buffers`（L324） | 建立 skirt/hem/waistband dynamic vertex buffers 與 index buffers。 |
| `silk_renderer_upload_dynamic_mesh`（L358） | Map WRITE_DISCARD 後更新 dynamic vertex data。 |
| `silk_renderer_create_particle_buffers`（L372） | 建立兩份 particle structured buffer，附 SRV/UAV，初始資料同 scene particles。 |
| `silk_renderer_create_structured_srv`（L436） | 建 structured buffer/SRV，用於 particle IDs、attributes、stitch graph、collider。 |
| `silk_renderer_create_stitch_buffers`（L478） | 將 CPU stitch nodes/particle ids/adjacency/faces 與 leg colliders 上傳為 structured SRVs。 |
| `silk_renderer_build_edge_shadow_pixels`（L526） | 從 skirt hem 逐 azimuth bin 取 minimum hem height / radius，編碼成 192×1 RGBA8 edge-shadow texture。 |
| `silk_renderer_update_edge_shadow`（L585） | 更新 edge-shadow texture pixels。 |
| `silk_renderer_create_edge_shadow_resources`（L606） | 建 edge-shadow texture、SRV、sampler。 |
| `silk_renderer_create_wool_texture`（L655） | 由 `silk_wool_generate` 取得 512×512 RGBA data，建立 texture/SRV 與 sampler；支援時產生 mipmaps。 |
| `silk_renderer_create_targets`（L742） | 建 swap-chain render target、depth texture/DSV、viewport。 |
| `silk_renderer_create_states`（L797） | 建透明 stocking blend、no-depth-write depth state、rasterizer 等。 |

C/HLSL layout 的 `SilkVertex` offsets 與 36-byte stride 以 `_Static_assert` 驗證；`SilkParticle` 三組 float4 的 48-byte stride 設計讓 C 與 HLSL structured buffer 對齊。constant buffer size 亦檢查 16-byte alignment。

### 7.3 `silk_renderer_init`、resize、destroy

- `silk_renderer_init`（L832）：只要求 hardware D3D device 並要求 feature level 11_1；建立雙 buffer、RGBA8、單 sample swap chain；讀取 threading feature flags；編譯 solid/stocking/skirt VS/PS；讀取預編譯 `shader/cloth_cs.cso` 建 ComputeShader；建立 CB、static/dynamic mesh buffers、particle ping-pong buffers、stitch/collider SRVs、render states、edge shadow、wool、skin maps、targets。失敗時會記錄 failure stage、顯示 MessageBox 並 destroy 部分建立的資源。
- `silk_renderer_resize`（L1234）：unbind targets、釋放 RTV/DSV/depth，呼叫 ResizeBuffers，再重建 targets；失敗設 fatal_error。
- `silk_renderer_destroy`（L1260）：先 ClearState，再釋放全部 SRV/UAV/buffer/shader/state/texture/swapchain/context/device，最後清零 renderer。

目前沒有 WARP 或 Feature Level 11_0 fallback；無法建立 FL 11_1 時直接失敗。threading flags 只被記錄，未用來建 deferred contexts/command lists。

### 7.4 CPU picking 與兩種 drag target

實作在 `src/renderer_pick.c`。這個模組不使用 GPU ID buffer，也沒有 BVH；每次 pick 都在 CPU 端逐 triangle 線性掃描。

| 函式 | 行為 |
|---|---|
| `silk_renderer_dot_vec3`（L6）、`silk_renderer_subtract_vec3`（L10）、`silk_renderer_cross_vec3`（L15） | ray/triangle intersection 的基本向量運算。 |
| `silk_renderer_get_camera_overview_height`（L20）、`silk_renderer_get_camera_height`（L26）、`silk_renderer_get_camera_target_y`（L30） | 與 renderer.c 重複計算 camera projection/target；兩處維持相同常數，但未抽成共用函式。 |
| `silk_renderer_intersect_ray_triangle`（L34） | Möller–Trumbore。以 edge1、edge2、direction 的 scalar triple product 求 determinant；小於 1e−8 視為平行／退化；再檢查 barycentric u、v、u+v 範圍及 t>0。使用 determinant absolute value，不作 back-face culling。 |
| `silk_renderer_pick_surface`（L66） | 先以 orthographic NDC 建立 ray：origin 是 camera eye 加 screen-right/up 的 pixel offset，direction 固定為 camera forward。再依序掃 body、briefs、hem-facing、outer skirt、stocking triangles，保留最近 hit。Body/brief hit 設為 BLOCKED 以阻擋後方絲襪；hem-facing hit 先以 hit triangle barycentric interpolate UV，再轉成外層 skirt grid 的 cell/diagonal 與 barycentric，讓 hem drag 映射回主裙 mesh。 |
| `silk_renderer_pick_particle`（L311） | 包裝 pick_surface，只在 hit surface 為 STOCKING 時回傳 barycentric 權重最大頂點的 particle index。 |
| `silk_renderer_calculate_skirt_drag_delta`（L322） | 將 mouse dx/dy 乘以 orthographic height/viewport height，投影至 camera right/up；平面位移長度最多 .78，再沿 camera-away direction 加入 min(.30,.48×distance) depth。 |
| `silk_renderer_calculate_drag_target`（L349） | 將 mouse dx/dy 換成 camera right/up 的 world displacement，再加 camera-to-eye 方向 depth：.016+min(.40,.57×distance)。沒有 ray-plane intersection。 |

重要限制：
- Stocking triangle intersection 使用 `SilkParticle.rest` positions，而非 GPU current particle buffer；所以拖動後的可見皺褶不會即時成為下一次 pick 的三角形幾何。這是目前互動表面與畫面表面可能偏離的直接原因。
- Body、briefs、hem-facing、skirt 與 stocking 都以逐 triangle loop 遍歷，沒有 acceleration structure；最壞成本隨總 triangle 數線性增加。
- Body、briefs 會阻擋背後的 stocking；目前沒有單獨的 waistband triangle picking pass。
- Ray 是 orthographic ray，不是 perspective ray；每 pixel 的 horizontal/vertical displacement 由 projection height 與 viewport dimensions決定。

## 8. GPU stocking compute 與 draw pass

### 8.1 Dispatch 和 ping-pong

`src/renderer_draw.c`：

- `silk_renderer_dispatch_cloth_pass`（L8）：以目前 particle SRV 作 source，另一個 particle UAV 作 destination；綁定 stitch node、particle-node IDs、adjacency、faces、leg collider SRVs；更新 constant buffer；dispatch (particle_count+63)/64 groups；解除 SRV/UAV 後切換 current buffer。36,378 particles 即 569 個 64-thread groups。
- `silk_renderer_dispatch_cloth`（L31）：設定 solver constant buffer。frame fixed step 拆成兩個 half-step；wind strength 設 0；held stiffness=760、release stiffness=245；held coupling=70、release coupling=110。若 node patch weights dirty，先更新 stitch node buffer。一般腿 patch 另執行 3 次 face-correction pass。
- `silk_renderer_draw_textile`（L115）：更新 camera CB、綁定 textile VB/IB/VS/PS、wool SRV/sampler 與透明 blend/depth 狀態，DrawIndexed 後解除 resources。
- `silk_renderer_draw_skirt`（L152）：先 opaque skirt pass，再 pile transparent overlay。
- `silk_renderer_draw_hem`（L159）：draw hem facing。
- `silk_renderer_draw_waistband`（L164）：draw waistband。
- `silk_renderer_draw_solid`（L170）：以 solid shader 繪 body/briefs，綁定 edge-shadow 與 skin texture SRVs。
- `silk_renderer_draw`（L203）：驗證 renderer/scene/size，clamp dt；有 drag 時以 fixed 1/90 accumulator 逐步 dispatch，release 結束後做 settling；若 cloth 狀態已休息，避免重複 dispatch。若 skirt dirty，更新 skirt/hem/waistband dynamic VBs 和 edge shadow。之後依 body→briefs→skirt→pile→hem→waistband→stocking 次序 DrawIndexed，最後 Present(0,0)。Present 失敗會查 GetDeviceRemovedReason 並標 fatal_error。

### 8.2 `cloth_cs.hlsl` 函式與數學

- `patch_weight`（L72）：由 id 解 leg/row/column；將 seam duplicate column 映射 column 0；以 CPU 傳入的 drag UV/radius 計算周向距離與垂直距離，橢圓 normalized distance 小於 1 才有 weight；權重為 (1−d)^2.35。非 anchor leg、邊界 row 不參與。
- `silk_leg_stance_height`（L111）：與幾何的單側 stance correction 一致。
- `silk_leg_collider_radius`（L116）：由 atan2 方位在 129 radial samples 間線性插值。
- `silk_resolve_leg_surface`（L125）：高度插值相鄰 collider rows，取 center/radius；若 particle 進入半徑則在 x/z radial direction 投影；own padding=.005、peer=.010；peer 遇到中心退化或方向翻轉時以 previous xz 作 fallback。
- `silk_accumulate_contact_sample`（L173）：只讓屬於該 sample 的 target particle 收集 peer collider correction。
- `silk_accumulate_patch_face`（L195）：找出 patch 內完整 quad，取三個 edge midpoints 與兩個 triangle centroids，測試 peer leg penetration。
- `silk_apply_leg_patch_face_correction`（L254）：每個 invocation gather 對應粒子周圍最多四個 quads 的 correction，平均後乘 patch influence，再依序做 own/peer radial projection，修正 position/velocity。
- `stitch_node_normal`（L322）：用 stitch node incident rest faces cross-product sum 建 rise normal；沒有 faces 時以 rest grid tangent cross fallback。
- `cloth_cs_main`（L359）：64 threads/group。face-correction mode 走獨立 correction；drag_enabled=0 將粒子重設為 rest。Rise stitch mode 以 representative displacement/velocity、鄰接 coupling、normal load/slide/shear/outward 生成新位置，再投影 half-space 與 own/peer radial collider，並讓相同 stitch ID 的 chart copies 寫入一致狀態。普通 leg patch mode 用四鄰接 displacement coupling、target spring、指數 damping、rest-normal half-space 與 own/peer radial collision，最後寫 destination particle。

一般腿 patch 每個 compute pass 的核心更新可寫為：

$`F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i)`$

$`v_i^{n+1}=(v_i^n+F_i\Delta t)e^{-\gamma\Delta t}`$

$`p_i^{n+1}=p_i^{rest}+d_i+v_i^{n+1}\Delta t`$

這是 GPU 上以舊 source buffer 讀取鄰居、以 destination buffer 寫結果的 gather/ping-pong 更新，不是 reference CPU code 的 sequential in-place loop。兩者即使使用相同 spring/coupling 常數，也不能因此推定逐步結果相同。

### 8.3 GPU solver 的已知差異

1. 原始 contract 的普通 patch 以 pointer ray 與 camera-facing plane 相交取得 target；native 由 pixel delta 乘 orthographic pixels-to-world scale，再加依位移長度決定的 camera-depth offset。沒有 ray-plane intersection。
2. Native 的普通 patch 使用固定 4-neighbour stencil；rise 使用 stitch graph adjacency。普通 patch 的 compute gather 與 rise representative gather 都在 GPU ping-pong buffers 更新，不是 HTML CPU sequential update。
3. Face correction 保留 5 個 sample 與最多三次 pass 的概念，但 native 每 particle gather 自己 incident quads 的平均 correction；reference 是依 sample 來源頂點做 serial in-place mutation。寫入 ownership/平均方式不同。
4. `drag_enabled=2` 是 release settling 狀態：compute target 設零，但仍執行 spring/coupling 與 face correction，約 0.98 秒後才結束 patch；不是立即把粒子設回 rest。完全結束後下一次 draw 以 `drag_enabled=0` 將 position 重設 rest。
5. Native shader 未實作 reference 的完整 strain scalar 更新、stretch state buffer、reflex pose、skin contact deformation／damage branches。stocking shader 的 elongation 是即時由 across/up neighbor length ratio 取最大值計算，並非 reference 的 area/axial/load 組合。
6. wind_strength 傳入 stocking compute CB 為 0；目前 stocking compute 不施加 wind force。

## 9. HLSL 材質與顯示實作

### 9.1 `stocking.hlsl`

| 函式 | 行為 |
|---|---|
| `resolve_stitch_normal`（L42） | 以 stitch faces 的 current particle positions 累加 cross products，重建共享 rise normal。 |
| `stocking_vs_main`（L86） | 以 SV_VertexID 對應 particle；讀左右/上下 neighbor position/rest，計算 across/up stretch ratio；取得 stitch normal、rest wale、rise chart；輸出 world position、normal、UV、elongation。 |
| `hash_21`（L130）、`noise_2`（L136） | hash value noise。 |
| `band`（L143） | cosine weave signal 乘 fwidth footprint attenuation，降低高頻 aliasing。 |
| `knit_detail`（L148） | 組合 knit、filament loop、slub、wale 四種 procedural signals，並以 screen-space footprint 衰減。 |
| `strip_reflection`（L162） | 以 half vector 在 wale/course tangent basis 上的 slope ellipsoid，生成 anisotropic strip highlight。 |
| `key_light`（L175）、`edge_light`（L179）、`sight_line`（L183） | 固定光源方向與 view vector。 |
| `seat_cavity`（L187）、`seat_contact`（L192） | 依後側 cavity/fold 與 normal 做 garment contact darkening。 |
| `stocking_ps_main`（L203） | 固定 denier=120；VS 以 across/up neighbor length ratio 減 1 算 directional stretch，取兩者最大值並 clamp 到 [0,5]（壓縮不形成負 pull）；PS 依 viewing angle、knit/loops/slub 與 elongation 計算 density/alpha；重建 wale tangent，計算 strip reflection、grazing/rim light 與 seat contact。輸出 alpha saturate。 |

120D base coverage：$`b=0.246+0.0060(120)=0.966`$。伸長保留率：$`r=1/(1+2.65e)`$。之後先作 thin-sheet coverage，再加入 stretched-knit contribution。這是 shader 的視覺 coverage 模型，不是紗線微觀光學模擬。

### 9.2 `solid.hlsl`

- `solid_vs_main`（L42）：將 position 轉 world/clip，normal 轉 world，傳遞 UV/detail。
- `key_light`（L54）、`edge_light`（L59）、`sight_line`（L64）：方向光與視線方向。
- `skin_bell`（L69）、`safe_normalize`（L75）：Gaussian bell 與退化向量安全正規化。
- `skin_at_uv`（L81）：採樣 dermis/grain，計算 albedo、follicle、tangent-space normal perturbation、roughness。
- `skin_reflection`（L118）：以 roughness、half vector、N·L/N·V/N·H 建 microfacet-like reflection term。
- `illuminate_skin`（L132）：組合 key/fill/back light、scatter、specular 及 cavity/contact。
- `light_torso`（L162）：額外 torso diffuse/edge illumination。
- `hem_light`（L170）：從 edge-shadow texture 取 hem height/radius，計算 hem 下方的亮度/遮蔽。
- `brief_band`（L185）、`brief_hash`（L191）、`brief_noise`（L198）：brief knit bands 與雜訊。
- `brief_seat_cavity`（L207）：brief seat cavity darkening。
- `solid_ps_main`（L213）：依 vertex detail class 分支處理 leg skin、pelvis/yoke、abdomen/navel、briefs。不是 hosiery material shader。

### 9.3 `skirt.hlsl`

- `skirt_vs_main`（L27）：輸出 world position/normal/UV。
- `skirt_pile_vs_main`（L38）：沿 normal 外移 0.0048 後共用 skirt VS。
- `skirt_band`（L48）：fwidth attenuated cosine weave。
- `skirt_hash`（L54）、`skirt_noise`（L61）、`skirt_bell`（L71）：procedural noise 與 Gaussian profile。
- `key_light`（L77）、`sight_line`（L82）：lighting vectors。
- `tailored_dye`（L87）：目前只是回傳 original，沒有額外 dye transform。
- `pile_uv`（L92）：將 cloth UV 轉 wool tile UV 並加入週期扭曲。
- `skirt_flannel`（L98）：採 wool texture 與其鄰近差分擾動 tangent normal，加入 marl、tufts、pile grazing、occlusion。
- `skirt_ps_main`（L125）：處理 double-sided normal、裙身 ribbon/selvage/groove 與 flannel shading。
- `skirt_hem_ps_main`（L149）：hem facing 材質與邊緣線。
- `skirt_waistband_ps_main`（L161）：waistband dye、stitch band、edge shading。
- `skirt_pile_ps_main`（L175）：依 wool fibre blue channel 與 grazing angle 算 pile alpha，低 alpha discard。

### 9.4 Draw order 與 transparency

`silk_renderer_draw` 目前 draw order 固定為 body → briefs → skirt opaque → skirt pile overlay → hem → waistband → stockings。stockings 使用 alpha blend state、LESS_EQUAL depth test、depth write disabled；rasterizer cull none。沒有依 yaw 對左右腿排序的程式路徑，所以不能宣稱已實現 reference 的近側／遠側腿動態透明排序。視角大幅改變時的透明重疊仍需畫面驗證。

## 10. Texture/resource pipeline

### 10.1 `resources.c`

- `silk_resources_is_hresult_ok`（L19）：記錄 WIC HRESULT。
- `silk_resources_log_invalid_parameters`（L31）：輸出非法 loader args。
- `silk_resources_base64_decode`（L41）：整段位於 C block comment 中，**不是編譯中的函式**。
- `silk_resources_create_wic_texture`（L114）：從檔案建立 WIC decoder/frame/converter；轉 RGBA8；檢查 dimensions/size overflow；配置 pixel memory；垂直翻轉；確認 D3D11 format support；支援時建立完整 mip chain 並 GenerateMips；建立 SRV；失敗會 release partially-created resources。
- `silk_resources_load_skin_textures`（L295）：初始化 COM MTA、建立 WIC factory，依序載入 `textures/skin_dermis.jpg`、`textures/skin_grain.png`、`textures/skin_photo.png`。
- `silk_resources_release_skin_textures`（L360）：釋放三組 SRV/texture。

`src/resource.h` 只有從 HTML 封存的 Base64 payload；檔案註解明示 runtime 使用外部 image loader。Makefile 將它從通用 headers 排除；`resources.c` 沒有 include 它，且 Base64 decoder 被註解。故目前它不是 active runtime texture source。

### 10.2 `wool.c`

- `silk_wool_generate_random`（L21）：32-bit LCG，state update $`s_{n+1}=1664525s_n+1013904223`$。
- `silk_wool_clamp_channel`（L27）：把 double channel clamp 到 0…255，使用 lrint。
- `silk_wool_blend_pixel`（L36）：按 coverage 混合 RGB，alpha 設 255。
- `silk_wool_copy_stroke`（L51）：找 Bézier polyline bounds，對 bounds 內 pixel center 計算至各 line segment 的最短距離，作 coverage blend。
- `silk_wool_draw_fibre`（L120）：以 16 segment quadratic Bézier 描繪 fibre，必要時在四邊貼圖邊緣作 periodic offset copies。
- `silk_wool_generate`（L155）：產生 512×512 RGBA tile；seed=13259；先畫 warped weave/crown/mottle base，再畫 17,500 fibres，其中最後 1,250 為較長、較亮的 raised fibres。

目前 skin maps 是外部檔案載入；skirt wool 是執行時 CPU procedural generation 後上傳。沒有音樂或音訊資源 loader。

## 11. Makefile、執行檔部署與錯誤處理

Makefile 將 C source 編成 `silk_native.exe`，編譯 flags 包含 C11、O3、Wall/Wextra/Werror、function/data sections；連結使用 `-mwindows -static -static-libgcc` 與 D3D11/DXGI/D3DCompiler/WIC/COM/Win32 system libraries。它將來源 `shaders/` staging 至執行期使用的 `shader/`，將 textures 複製至 `textures/`；package 會將 exe、HLSL、CSO 與 textures 複製至 dist。verify 目標以 objdump 檢查 executable imports，拒絕 MinGW/MSYS runtime DLL 名稱。

重要部署界線：
- Win32 runtime 要求執行檔旁是單數 `shader/`；repo HLSL source folder 是複數 `shaders/`，由 Makefile stage 轉成 runtime folder。
- Compute shader runtime 載入的是 `shader/cloth_cs.cso`；不是直接從 `cloth_cs.hlsl` runtime compile。其他 VS/PS 則由 renderer 透過 `D3DCompileFromFile` 讀 HLSL。
- Makefile 的 `CC=gcc` 與 static flags 本身不能證明本次環境實際選用 UCRT toolchain；必須實際 build 並檢查 import table 才能確認獨立執行條件。此次未執行。
- shadercheck/test targets 存在於 Makefile，但本次未讀取工具或測試程式碼，也未執行它們。

錯誤路徑：
- Startup path、scene、window、timer、renderer init 有 MessageBox 或 OutputDebugString 訊息。
- HLSL compile 失敗會記錄 compiler output、entry/target 與 HRESULT；renderer init 記錄失敗階段。
- WIC loader 對步驟與 HRESULT 建立 error buffer，renderer init 可把 detail 放入失敗訊息。
- Resize/Present failure 設 fatal_error；Present 失敗另讀 GetDeviceRemovedReason。
- job pool 不可用時 scene builder fallback 到呼叫執行緒；submit 失敗也有 caller-thread fallback。

仍可見的錯誤處理限制：
- Window class/window creation 主要由回傳值報錯，缺少每一個 Win32 API 的 GetLastError 詳細資訊。
- scene completeness 是必要指標檢查，不是全面 index/value validation。
- geometry build callback 多為 void，局部 append/alloc failure 並非逐個向上回報。
- worker callback 沒有獨立 exception/error channel；C callback 若內部失敗只能靠模組 log/輸出資料檢查。
- D3D11 init 不嘗試 WARP 或低 feature-level fallback。

## 12. 依 SILK_REF 函式契約定位 native 缺口

以下以 `SILK_REF.md` `14` 的函式契約為索引。標記含義：
- **有對應**：找到實際 native code；不代表數值已驗證等價。
- **部分／替代**：有功能相似的 native path，但算法、狀態或時序不同。
- **未見實作**：在本次限定的執行時 C/HLSL 範圍內未找到對應實作。

| SILK_REF 契約／功能 | Native 定位 | 判定與差異 |
|---|---|---|
| `14.2 smooth/Gaussian/Hermite | `geometry.c:65–171`、`skirt.c:106–206` | 有對應；不同模組重複實作，應檢查常數與退化 fallback 一致性。 |
| `14.3 pelvis/thigh/leg/arch geometry | `geometry.c:185–559` | 有對應；使用 profile/relief/arch lookup，slice 求解為最多 6 次迭代。 |
| `14.3 collider radial rows | `geometry.c:577–662`、`cloth_cs.hlsl:111–172` | 有對應；GPU radial projection 是離散 collider，不是 mesh CCD。 |
| `14.4 tights support/rise bridge | `geometry.c:663–1059`、`stitch.c` | 有對應；實際 bridge 為 8 bands。 |
| `14.5 brief/saddle/waist support | `geometry.c:679–1059`、`1866–2652`、`solid.hlsl` | 有對應；geometry 與 shader 分開實作。 |
| `14.6 black 120D hosiery coverage | `stocking.hlsl:148–260` | 有對應；固定 denier=120，但 elongation 計算與 reference strain 定義不同。 |
| `14.6 wool procedural texture | `wool.c:21–209`、`skirt.hlsl:92–191` | 有對應；CPU 生成 tile、GPU 做 surface shading/pile pass。 |
| `14.6 yarn/edge shadow | `renderer.c:526–654`、`solid.hlsl:170–182` | 部分對應；native 建 192×1 hem profile texture；本次未做畫面精度比對。 |
| `14.7 CPU beginGrab / ray-plane target | `renderer_pick.c:66–310`、`349–379`、`win32_app.c:25–145` | 部分／替代；CPU pick 存在，但 stocking target 用 pixel delta/depth heuristic，不是 pointer ray-plane intersection，也沒有 body local/world quaternion conversion（native world matrix identity）。 |
| `14.7 legPatch / risePatch weights | `stitch.c:325–382`、`cloth_cs.hlsl:72–110, 359–542` | 部分對應；rise BFS + shared reps 存在；ordinary patch 在 GPU 以固定 stencil 生成 weights。 |
| `14.7 spring/damping/coupling | `renderer_draw.c:31–114`、`cloth_cs.hlsl:359–542` | 部分／替代；相似常數，但改成 GPU gather/ping-pong，狀態更新順序不同。 |
| `14.7 radial own/peer collision | `geometry.c:577–662`、`cloth_cs.hlsl:116–172, 359–542` | 有對應；離散 row/radial interpolation 與 padding .005/.010。 |
| `14.7 face-interior correction | `cloth_cs.hlsl:173–321` | 部分／替代；保留 samples 與三次 pass，但以 particle gather/平均 correction 取代 serial source-vertex mutation。 |
| `14.7 strain attribute / load strain | `stocking.hlsl:86–128, 203–260` | 部分／替代；VS 用 neighbor directional elongation 即時算值；沒有 reference 的 area ratio + axial ratio + load weight 寫回 strain buffer。 |
| `14.7 reflex pose / body balance | 本次範圍未找到相應 runtime solver | 未見實作。 |
| `14.7 contact skin deformation | `solid.hlsl` 是靜態 skin lighting/shading | 未見 reference 的動態 contact-skin geometry/state 更新。 |
| `14.8 fitted skirt rest mesh | `geometry.c:1142–1498` | 有對應；依 hull/fold/waist fit 建 rest mesh。 |
| `14.8 low-res drape + high-res render map | `skirt.c:903–991` | 有對應；162×19 solver 對應 577×37 render mesh，每 vertex 四 node weights。 |
| `14.8 Verlet/PBD constraints | `skirt.c:758–902, 934–957` | 有對應；1/90 s、三輪、奇數輪反向，link type/stiffness 具體可定位。 |
| `14.8 wind | `skirt.c:717–757`、`758–902` | 有對應；使用確定性週期 gust 模型，主迴圈 strength=1。 |
| `14.8 dressHull contact deposit | `skirt.c:234–299, 1211–1250` | 部分／替代；不是從 GPU physics particles deposit，而是 drag segment 5 samples。 |
| `14.8 pinch/panel separation/flush | `skirt.c:387–456, 665–716, 1126–1250` | 有對應；包含六輪 panel spacing 與 dirty flush。 |
| `14.9 orthographic camera | `renderer.c:117–223`、`renderer_pick.c:20–33, 66–112` | 有對應；pitch 仍 clamp ±.58 rad。 |
| `14.9 camera right/up pan | `renderer.c:162–194`、`win32_app.c:122–172` | 有對應；右鍵 pan 沿 camera basis。 |
| `14.9 transparent leg render-order by yaw | `renderer_draw.c:203–316` | 未見實作；左右 legs 以同一 draw，不依 yaw 動態排序。 |
| `14.10 main/fixed-step order | `main.c:5–126`、`renderer_draw.c:31–114, 203–316`、`skirt.c:1211–1250` | 部分／替代；CPU skirt update 先於 GPU stocking compute；其 contact 用 drag path proxy。 |
| `14.11 CPU/GPU and multithreading | `jobs.c`、`scene.c`、`skirt.c:665–716`、`renderer.c`、`renderer_draw.c` | 有 CPU job pool、GPU compute 與 immediate context；未使用 D3D command lists/deferred contexts。 |
| `14.12 excluded settings/music/glove/tear/repair | `main.c`、`win32_app.c`、`renderer*.c`、`resources.c` | 在本次執行時範圍未見 audio/settings/glove/tear/repair pipeline；drag 功能仍存在。 |

## 13. 尚未由本文件證明的事項

1. **畫面等價**：沒有逐相機角度截圖比對；透明腿部排序、材質 coverage、pile density、hem shadow、close-up texture quality 都未驗證。
2. **物理等價**：沒有對每個 1/90 s state 做 reference/native position、velocity、contact field、normal、stretch、render vertex numerical diff。
3. **效能最大化**：沒有 GPU timestamp、CPU profiler、draw/dispatch cost、bandwidth 或 frame-time benchmark。D3D threading feature flags 被查詢不等於已利用 command-list concurrency。
4. **UCRT／獨立執行**：Makefile 有 static link 與 import verification 目標，但沒有在本次環境 build，故不能確認本 branch 目前產出的 exe 是否只依賴 Windows 系統 DLL。
5. **完整例外／錯誤覆蓋**：已看到多數核心 D3D/WIC/scene errors 的記錄路徑，但仍有 Win32 API 詳細錯誤、geometry 局部失敗傳遞及全面 data validation 的缺口。

## 14. Source index

以下連結固定至本次分析的 commit，避免 branch 往後移動造成行號內容變更。

- [app.h](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/app.h)
- [silk_types.h](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/silk_types.h)
- [renderer_pick.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/renderer_pick.c#L6)
- [resource.h](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/resource.h)
- [scene_internal.h](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/scene_internal.h)
- [main.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/main.c#L5)
- [win32_app.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/win32_app.c#L13)
- [scene.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/scene.c#L10)
- [jobs.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/jobs.c#L30)
- [geometry.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/geometry.c#L65)
- [stitch.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/stitch.c#L31)
- [skirt.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/skirt.c#L106)
- [renderer.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/renderer.c#L30)
- [renderer_draw.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/renderer_draw.c#L8)
- [renderer_pick.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/renderer_pick.c#L6)
- [resources.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/resources.c#L19)
- [wool.c](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/src/wool.c#L21)
- [cloth_cs.hlsl](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/shaders/cloth_cs.hlsl#L1)
- [stocking.hlsl](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/shaders/stocking.hlsl#L1)
- [solid.hlsl](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/shaders/solid.hlsl#L1)
- [skirt.hlsl](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/shaders/skirt.hlsl#L1)
- [Makefile](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/Makefile)
- [SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/docs/SILK_REF.md)
- [NAMING_CONVENTIONS.md](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/docs/NAMING_CONVENTIONS.md)
- [GITHUB_MARKDOWN_LATEX_RULES.txt](https://github.com/einekuhmachtmuh/silk/blob/b4aa55b0680a032ae6c854779bfd63121057b08d/docs/GITHUB_MARKDOWN_LATEX_RULES.txt)
