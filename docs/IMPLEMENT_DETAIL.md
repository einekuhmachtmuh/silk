# Native implementation detail

- 功能比較基準：C/HLSL source baseline 為 `e2466484f3ae0372ec7afe9ed00d0316bf4fc924`，Makefile／incremental-shader CI 的歷史 baseline 為 `2d0221fb2cb682b556aeb7497f60e471219122df`；前次已驗證 source snapshot 為 `5f71dc5ee2429cd340b59ebfccd23b23a471baf1`，CI 計數修正 commit 為 `be365d85583185d3d10240ee5eff4aa3aebde2ba`。本次工作開始時 branch HEAD 為 `be6ba1567feb81bd877597bbe03eef7b765f5f39`。
- 本文件的 source 實作描述以本次工作開始時的 branch HEAD 為起點，並在本次修改後同步更新相關函式與 dispatch 描述；歷史 baseline 僅供比較，不以函式名稱推定等價，也不把參考文件中的功能當成已完成的 native 功能。
- 範圍：`src/` 中執行時程式碼、`shaders/` 中 HLSL、根目錄 `Makefile` 及必要介面 header；本次另核對 `tests/geometry_test.c`、`silk.html` 的 `createLeg()`／`positionCamera()` 與 Three.js r174 `renderObject()`，以確認 §9.4 yaw ordering 和 §9.13.4 DoubleSide two-pass contract。
- `SILK_REF.md` 是對照函式契約的文件依據；本次另以原始 HTML 核實所選 §14.9 功能。
- Windows UCRT64 CI run 49575502086（workflow commit 2d0221fb2cb682b556aeb7497f60e471219122df）的 style、build/package、incremental shader regression、artifact upload 均成功；artifact ZIP 確認包含 executable、11 個 .cso 與 3 個 textures。此 workflow 未單獨執行 make verify DLL import scan；不得因此宣稱已證明 UCRT standalone import 條件。
- 本次 Windows UCRT64 CI run 49709531135（source commit `44be0bb7d10897f990166a3e87c53c6e67495584`）之 style、build/package、13 個 HLSL entrypoints、全部 WARP regression、C tests、`make verify` DLL import scan、incremental shader regression 與 artifact upload 均成功；`make verify` 回報 `No MinGW/MSYS2 runtime DLL imports detected.`。workflow 的 formatting-only commit 為 `7dd8e20dc3b4ace8c67aa3af65a442868df52a51`。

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

這個順序是理解 CPU/GPU 相依的關鍵：native 在 `silk_skirt_update` 時尚未執行本 frame 的 GPU stocking compute；skirt contact field 因此不是從本 substep 已更新的 GPU 粒子回讀，而是由抓取點至拖曳位移的線段取樣近似生成（詳第 7.4 節）。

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
| Stocking index ranges | `stock_leg_index_offset[2]`、`stock_leg_index_count[2]` | 在共用 index buffer 內記錄 side=-1 與 side=+1 各自連續、三角形對齊的索引區間；供透明腿部依 yaw 分開繪製 |
| Rise bridge | 8 bands | 把兩腿 UV chart 的 rise 區域連起來 |
| Leg collider | 每腿 257 rows × 129 radial samples | GPU radial own/peer collision lookup |
| Pelvic saddle | 16×50 cells 的 chart | body skin saddle surface |
| Skirt render mesh | 576×36 cells；577×37 = 21,349 vertices | 高解析度顯示網格 |
| Skirt simulation mesh | 162 circumferential columns × 19 rows = 3,078 nodes | 低解析度 CPU drape solver |
| Skirt collision hull | 144 height intervals、128 azimuth columns | polar radial support 與暫態 contact field |

`SilkSceneData` 擁有 CPU mesh、stocking particles／UV／attributes／indices、兩腿 index ranges、leg colliders、stitch graph 及 `SilkSkirtSim`。`SilkRenderer` 擁有 D3D COM resources、兩組 particle buffers/SRV/UAV、camera state 與 render state。兩個 range 按 geometry 建立順序排列：index 0 是 side=-1，index 1 是 side=+1；offset/count 都以 index element 為單位，不是 byte offset。兩者分別管理 CPU scene state 與 GPU resources。

## 3. 啟動、場景與多執行緒函式

### 3.1 `main.c`

- `WinMain`（L5）：負責上述完整 lifecycle；用 QPC 計時、限制 dt、處理 minimized state、settling timeout、skirt update、renderer draw 和 shutdown。它沒有獨立 physics thread。
- `silk_main_app`：static 全域 app instance，包含視窗、renderer、scene、drag hit/target、camera drag/pan 狀態等。

### 3.2 `win32_app.c`

- `silk_win32_clamp_float`（L6）：將 scalar 限制於閉區間，用於 wheel zoom distance；pitch 改由 renderer 共用 clamp 處理。
- `silk_win32_window_proc`（L13）：處理 WM_NCCREATE、WM_SIZE、滑鼠、wheel、Escape、capture loss 與 destroy。WM_MOUSEMOVE 的右鍵 pan 優先於左鍵狀態；lost capture／focus 時解除 pan，避免卡住。
- `silk_win32_create_window`（L191）：註冊 Win32 class，建立初始 1280×900 視窗。
- `silk_win32_set_executable_directory`（L225）：執行檔路徑轉為 current directory，驗證 `shader/`、`textures/`。它檢查目錄是否存在，不逐一檢查 shader、texture 檔案。

相機控制數值：left-drag orbit 的 yaw 每 pixel 增加 0.008 rad，pitch 每 pixel 增加 0.006 rad；yaw 不限制累積，pitch 由 `silk_renderer_clamp_camera_pitch()` 限制在 ±1.5690509975 rad（±89.9°）。此界限與垂直視線方向保留 0.1° 間隔，避免 `silk_renderer_build_look_at_matrix_lh()` 的 world-up × forward 叉積退化；非有限 pitch 會回到 0。camera transform、pick、pan 及 drag basis 都使用同一限制。wheel 向上把 distance 乘 0.90，向下乘 1.11，限制 [1,15]。

### 3.3 `scene.c`

- `silk_scene_is_complete`（L10）：檢查 body、pelvic saddle、briefs、stocking data、兩腿 index ranges、leg colliders、stitch graph、skirt、hem、waistband、skirt_sim 的指標與主要計數。絲襪 range 必須由 0 開始連續分割整個 index buffer、各自非空且 count 為 3 的倍數；這是針對兩腿 DrawIndexed partition 的結構驗證，不是對所有 index／浮點值作全面驗證。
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
| `silk_geometry_build_skirt_liners`（L1233） | 遍歷絲襪與 briefs 的 rest triangles，逐高度 row 求 triangle 截線，再將極座標方向上的 radial support 寫入 liner field；最後複製首尾 azimuth seam。 |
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
| `silk_geometry_build_stockings`（L2812） | 建立左右 129×141 charts、particles/rest、UV、indices，略過 saddle cut 區並加入 rise bridge bands；在每腿完成後記錄其共用 index buffer 的 offset/count，保留 side=-1、side=+1 兩段連續 ranges。 |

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

PBD 每個 link 的 correction 由 $`c=\frac{\ell-\ell_0}{\ell}\frac{k}{\mu_a+\mu_b}`$ 得出，再按兩端 mobility 分配相反位移。這是 sequential in-place projection；相鄰 links 共用節點，所以 traversal order 會影響結果，不能直接以同時讀舊位置的 Jacobi update 宣稱數值等價。

### 6.4 初始化、drag、update

- `silk_skirt_init`（L992）：配置 state，複製 hull/rest；建立 mobility、hem、clearance、area-normalized mobility、links、render map；初始化 hem/waistband；先在重力下執行 208 個 1/90 s steps，複製 position 為 calm pose；最後 flush mesh。
- `silk_skirt_destroy`（L1085）：釋放 simulation arrays、render map、hull、pins、hem/waist angle 等資料，並釋放 hem/waistband meshes。
- `silk_skirt_begin_drag`（L1126）：把 hit triangle barycentric weights 經 render-to-sim 四點 mapping 累加成 anchor；在 anchor 0.11 units 內選 mobility>0 的 nodes，pin weight=.62×exp(−d²/.0048)，沒有有效 node 則 nearest fallback=.7。
- `silk_skirt_move_drag`（L1191）：寫入 grab delta 並喚醒 solver。
- `silk_skirt_release_drag`（L1201）：解除 pinch/pins，讓 solver 進入回復。
- `silk_skirt_update`（L1211）：clamp dt，累加 fixed-step accumulator；每個 step 清空 contact、以 stocking origin 到 delta 的 5 個等距樣本（t=0,.25,.5,.75,1）沉積 contact，呼叫 solver，再扣 fixed dt；step 完成後 flush。
- `silk_skirt_take_dirty`（L1251）：取出並清除 gpu_dirty flag，供 renderer 判斷是否上傳 skirt/hem/waistband 動態 vertex buffers。

### 6.5 Native skirt contact 的重要差異

目前 main 在 GPU cloth compute 前呼叫 `silk_skirt_update`。因此 contact deposit 只依 `stocking_origin + t×drag_delta` 的五個位置樣本，並非從剛完成 integration 的 particle positions 逐節點 deposit。在 release settling 的 0.98 秒期間，main 仍以 `drag_enabled != 0` 傳入 stocking_active，因此最後一次 drag path 的 contact deposit 會持續；但 `stocking_held` 已為 false，不再施加 stocking-held force。此作法避免 GPU readback，降低 CPU/GPU 同步成本，但 contact field 是拖曳路徑的近似，不具備 reference 同 substep 的實際節點接觸資料。這是目前 native implementation 的明確替代，不應描述成一模一樣的 contact solve。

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
| `silk_renderer_clamp_camera_pitch`（`renderer_pick.c`） | 將有限 pitch 限制在 ±89.9°；非有限輸入回到 0。camera transform、pan、pick 與 drag target 共用此函式，避免不同路徑採用不一致的視角。 |
| `silk_renderer_pan_camera`（L162） | right=(-cos yaw,0,sin yaw)，up=(-sin yaw sin pitch, cos pitch,−cos yaw sin pitch)；以 height/viewport height 換算 pixel displacement，再沿 right/up 更新 camera_pan_world。 |
| `silk_renderer_update_camera`（L196） | 建 identity world、LH view、orthographic projection（near=.03、far=25），計算 MVP 並寫 camera/tint CB。 |

相機位置是以固定半徑 7 的 yaw/pitch 球面位置加 target；wheel 的 distance 主要縮放 orthographic span，不是改變 eye-target 半徑。right pan 用 camera basis，不是固定 world X/Y，符合專案明訂的平移方向要求。

### 7.2 D3D resource 建構與更新

| 函式 | 行為 |
|---|---|
| `silk_renderer_load_shader_blob`（L224） | 由 `D3DReadFileToBlob` 載入 build-time DXBC `.cso`；檢查 HRESULT、空 bytecode 與路徑，錯誤時記錄具體檔名。 |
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
| `silk_renderer_create_states`（L797） | 建透明 stocking blend、no-depth-write depth state、一般 rasterizer，以及 stocking 專用 back/front culling states。 |

C/HLSL layout 的 `SilkVertex` offsets 與 36-byte stride 以 `_Static_assert` 驗證；`SilkParticle` 三組 float4 的 48-byte stride 設計讓 C 與 HLSL structured buffer 對齊。constant buffer size 亦檢查 16-byte alignment。

### 7.3 `silk_renderer_init`、resize、destroy

- `silk_renderer_init`（L832）：只要求 hardware D3D device 並要求 feature level 11_1；建立雙 buffer、RGBA8、單 sample swap chain；讀取 threading feature flags；讀取預編譯 DXBC `shader/<entry>.cso` 建立全部 VS/PS/CS；建立 CB、static/dynamic mesh buffers、particle ping-pong buffers、stitch/collider SRVs、render states、edge shadow、wool、skin maps、targets。失敗時會記錄 failure stage、顯示 MessageBox 並 destroy 部分建立的資源。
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
| `silk_renderer_calculate_drag_target`（L349） | 將 mouse dx/dy 換成 camera right/up 的 world displacement，再加 camera-to-eye 方向 depth：.016+min(.40,.57×distance)。對固定 orientation 的 orthographic camera，right/up 位移與 ray-plane intersection 的交點差數學等價；本實作採解析投影，省去每次 pointer move 的 ray-plane 求交。 |

重要限制：
- Stocking triangle intersection 使用 `SilkParticle.rest` positions，而非 GPU current particle buffer；所以拖動後的可見皺褶不會即時成為下一次 pick 的三角形幾何。這是目前互動表面與畫面表面可能偏離的直接原因。
- Body、briefs、hem-facing、skirt 與 stocking 都以逐 triangle loop 遍歷，沒有 acceleration structure；最壞成本隨總 triangle 數線性增加。
- Body、briefs 會阻擋背後的 stocking；目前沒有單獨的 waistband triangle picking pass。
- Ray 是 orthographic ray，不是 perspective ray；每 pixel 的 horizontal/vertical displacement 由 projection height 與 viewport dimensions決定。

## 8. GPU stocking compute 與 draw pass

### 8.1 Dispatch 和 ping-pong

`src/renderer_draw.c`：

- `silk_renderer_calculate_cloth_patch_bounds`（L8）：依 `legPatch()` 的 `centerX/centerY`、`reach`、`cols/rows` 計算 local rectangle；column 保留 unwrapped signed range，供 wavefront 排程。拒絕跨越一整個 circumference 的範圍，避免同一 patch 的不同 raw columns alias 到同一 vertex。
- `silk_renderer_dispatch_cloth_pass`（L64）：目前 particle SRV 作 source、另一個 particle UAV 作 destination；綁定 stitch、adjacency、face、collider SRVs；dispatch 569 個 64-thread groups，解除資源後切換 ping-pong buffer。第一個 half-step 計算 patch weight 並暫存於原本未使用的 `velocity.w`；第二個 half-step 重用該值，避免重算本身與四鄰點的 `patch_weight()`。
- `silk_renderer_dispatch_cloth_correction`（L87）：重設 correction-state flags。每輪執行一個 64-thread face group，再以 2D dispatch 僅處理 patch rows／columns（另包含原 Native duplicate seam column `grid_u`）；最多三輪。第三輪 projection 同時完成最後 node projection 與 velocity clamp，取消額外的 full-grid clamp dispatch。此函式不切換 particle ping-pong index，因 correction 原地更新目前 particle buffer。
- `silk_renderer_dispatch_cloth`（L149）：設定 solver constant buffer。frame fixed step 拆成兩個 half-step；wind strength 設 0；held stiffness=760、release stiffness=245；held coupling=70、release coupling=110。若 node patch weights dirty，先更新 stitch node buffer。一般腿 patch 另執行上述最多三輪 face-correction sequence。
- `silk_renderer_draw_stocking_leg`（L175）：驗證 leg index、index range bounds、triangle alignment 與 rasterizer states；先以 `D3D11_CULL_FRONT` rasterizer 保留 back faces，再以 `D3D11_CULL_BACK` rasterizer 保留 front faces，各提交一次 `DrawIndexed`。
- `silk_renderer_draw_textile`（L206）：更新 camera CB、綁定 textile VB/IB/VS/PS、wool SRV/sampler 與透明 blend/depth 狀態，DrawIndexed 後解除 resources。
- `silk_renderer_draw_skirt`（L243）：先 opaque skirt pass，再 pile transparent overlay。
- `silk_renderer_draw_hem`（L250）：draw hem facing。
- `silk_renderer_draw_waistband`（L255）：draw waistband。
- `silk_renderer_draw_solid`（L262）：以 solid shader 繪 body/briefs，綁定 edge-shadow 與 skin texture SRVs。
- `silk_renderer_draw`（L294）：驗證 renderer/scene/size，clamp dt；有 drag 時以 fixed 1/90 accumulator 逐步 dispatch，release 結束後做 settling；若 cloth 狀態已休息，避免重複 dispatch。若 skirt dirty，更新 skirt/hem/waistband dynamic VBs 和 edge shadow。之後依 body→briefs→skirt→pile→hem→waistband→stocking 次序繪製；絲襪依 HTML yaw 判斷遠腿與近腿，每條腿先 back-face、再 front-face，順序為遠腿兩 pass、近腿兩 pass，總計四次 stocking `DrawIndexed`。相較前一版 per-leg 單 pass 增加兩次 draw call；不重排／upload index buffer、不做 GPU readback。最後恢復一般 `CULL_NONE` rasterizer 並 `Present(0,0)`；失敗會查 `GetDeviceRemovedReason` 並標記 `fatal_error`。

### 8.2 `cloth_cs.hlsl` 函式與數學

- `patch_weight`（L74）：由 id 解 leg/row/column；將 seam duplicate column 映射 column 0；以 CPU 傳入的 drag UV/radius 計算周向距離與垂直距離，橢圓 normalized distance 小於 1 才有 weight；權重為 (1−d)^2.35。非 anchor leg、邊界 row 不參與。
- `silk_leg_stance_height`（L113）：與幾何的單側 stance correction 一致。
- `silk_leg_collider_radius`（L118）：由 atan2 方位在 129 radial samples 間線性插值。
- `silk_resolve_leg_surface`（L127）：高度插值相鄰 collider rows，取 center/radius；若 particle 進入半徑則在 x/z radial direction 投影；own padding=.005、peer=.010；peer 遇到中心退化或方向翻轉時以 previous xz 作 fallback。
- `silk_move_patch_particle`（L181）：將 face sample 的 x/z correction 同量加到該 face 的 registers-local particle states，並同步修正速度。
- `silk_correct_patch_sample`（L187）：以同一 face 前一 sample 更新過的兩個／三個 local vertices 計算 centroid；若穿入 peer collider，將 correction 同量套用到參與頂點。
- `silk_correct_patch_face`（L218）：依 HTML 的 AB、AC、AD、ABD、ACD 順序逐一測試同一 quad 的五個 samples；sample 之間保留同一組 local states，每個 face 最後才寫回四個 vertices。
- `silk_project_patch_particle`（L274）：每輪 face correction 後，按 own radial 再 peer radial 順序投影 patch node，並同步更新 velocity。
- `silk_apply_leg_patch_face_correction`（L308）：以 `wave=2*row+rawColumn` 排程 faces。共享頂點的 faces 必在不同 wave，且 wave key 的順序與 HTML row-major face order 一致；同 wave faces 不共享頂點。所有 lanes 無條件執行 wave loop 與 `DeviceMemoryBarrierWithGroupSync()`；GPU state flag 只略過 face 工作，不控制 barrier 的進出，符合 FXC 對 non-varying sync flow 的要求。`groupshared uint[64]` 只收集各 lane 的 touched flags；資料以連續 32-bit lane index 存取，不使用 strided shared-memory layout；D3D11 不規定所有 GPU 的 bank mapping，實際 bank conflict 仍需依目標硬體量測。
- `stitch_node_normal`（L370）：用 stitch node incident rest faces cross-product sum 建 rise normal；沒有 faces 時以 rest grid tangent cross fallback。
- `cloth_faces_cs_main`（L413）：64 threads/group；每 lane 處理當前 wave 中不共享頂點的 face；wave 間使用 group/device memory barrier；lane flags 經 groupshared reduction 更新 correction-state。
- `cloth_projection_cs_main`（L421）：64 threads/group，以 2D patch bounding rectangle 並行投影 own／peer collider；第三輪 `face_correction_pass=3` 同時依 sticky contact state clamp x/z velocity，並處理 duplicated seam column `grid_u`。
- `cloth_cs_main`（L471）：64 threads/group，只處理一般 particle integration、rise stitch graph 與 ordinary leg patch spring/collision；不含 face-correction branch。第一個 normal-patch half-step 將 patch weight 放入原本未使用的 `velocity.w`，第二個 half-step 及 correction pass 重用；`velocity.xyz` 的物理更新不變。三個 entrypoint 共用 128-byte `SilkClothCB` 與 particle/collider/state resource layout。Rise stitch mode 以 representative displacement/velocity、鄰接 coupling、normal load/slide/shear/outward 生成新位置，再投影 half-space 與 own/peer radial collider，並讓相同 stitch ID 的 chart copies 寫入一致狀態。普通 leg patch mode 用四鄰接 displacement coupling、target spring、指數 damping、rest-normal half-space 與 own/peer radial collision，最後寫 destination particle。

一般腿 patch 的位移耦合與 spring force：

$`F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i)`$

release 模式另加入 spatial Rayleigh damping。令 `$`L`$` 為四鄰接 graph Laplacian，則 `$`\gamma(\lambda)=\alpha+\beta\lambda`$`，其中 `$`\alpha=2\sqrt{k}`$`、`$`\beta=(2\sqrt{k+8c}-2\sqrt{k})/8`$`。HLSL 將 `$`\alpha`$` 作指數阻尼，並加入 `$`\beta\sum_{j\in N(i)}(v_j-v_i)`$` velocity-coupling term：

$`v_i^{n+1}=\left(v_i^n+\left(F_i+\beta\sum_{j\in N(i)}(v_j^n-v_i^n)\right)\Delta t\right)e^{-\alpha\Delta t}`$

$`p_i^{n+1}=p_i^{rest}+d_i+v_i^{n+1}\Delta t`$

四鄰接 graph Laplacian 的 eigenvalues 位於 `$`0\leq\lambda\leq8`$`；上述 linear Rayleigh fit 使低頻與最高頻端點 mode 取得 critical-damping coefficient。預設 `$`k=245,c=110`$` 時 `$`\alpha\approx31.30`$`、`$`\beta\approx4.47`$`。這是數值 damping approximation，不是以本專案 120D hosiery 樣本量測擬合出的材料常數；held damping=34、rise stitch damping 不變。

普通 spring integration 仍由 GPU source particle buffer gather 鄰居、destination buffer 寫入結果；face-interior correction 則以 vertex-disjoint wavefront 平行處理可同時執行的 faces，並以 wave barrier 保留有依賴關係的 HTML in-place 更新次序。

### 8.3 GPU solver 的已知差異

1. 原始 contract 的普通 patch 以 pointer ray 與 camera-facing plane 相交取得 target；native 由 pixel delta 乘 orthographic pixels-to-world scale，再加依位移長度決定的 camera-depth offset。沒有 ray-plane intersection。
2. Native 的普通 patch 使用固定 4-neighbour stencil；rise 使用 stitch graph adjacency。普通 patch 的 compute gather 與 rise representative gather 都在 GPU ping-pong buffers 更新，不是 HTML CPU sequential update。
3. **Face correction ordering 與 FXC kernel isolation**：HTML 五種 face samples 依 AB、AC、AD、ABD、ACD 順序 serial in-place 更新共用 vertices。Native 保留每個 face 內的 sample 次序，再以 `2*row+rawColumn` 分 wave；同一 wave 內 faces 不共用 vertices，而任何共享 vertex 的兩個 faces 其 wave key 順序與 HTML row-major 順序一致。每個 wave 結束以 `DeviceMemoryBarrierWithGroupSync()` 排序 UAV writes；此排程要求 unwrapped patch column span 小於 `grid_u`，C renderer 會驗證。renderer 仍保留最多三輪、early-exit state 與每輪末 node projection；projection 只 dispatch patch rectangle，最後一輪合併 velocity clamp，並保留 duplicate seam node。face correction 與 node projection 仍以獨立 `cloth_faces_cs_main`、`cloth_projection_cs_main` 編譯，避免一般 integration、rise stitch 與 face correction 共處同一大型 FXC call graph。普通 spring integration 仍為 GPU ping-pong，整體 solver 仍非逐步數值等價。
4. `drag_enabled=2` 是 release settling 狀態：compute target 設零，但仍執行 spring/coupling 與 face correction，約 0.98 秒後才結束 patch；不是立即把粒子設回 rest。普通 patch release 改用上述 Rayleigh damping，以抑制局部高頻回彈；這是離散 solver 的數值控制，不是量測材料本構參數。完全結束後下一次 draw 以 `drag_enabled=0` 將 position 重設 rest。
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

`silk_renderer_draw` 的整體 draw order 為 body → briefs → skirt opaque → skirt pile overlay → hem → waistband → stockings。Stockings 保留 alpha blend、LESS_EQUAL depth test 與 depth write disabled；一般 `rasterizer` 仍為 `CULL_NONE`，但不再用於絲襪。每腿先以 `stock_backface_rasterizer`（`D3D11_CULL_FRONT`，只留下 back faces）繪製，再以 `stock_frontface_rasterizer`（`D3D11_CULL_BACK`，只留下 front faces）繪製；兩者 `FrontCounterClockwise=FALSE`。每腿 back/front 兩個 pass 連續執行，之後才畫下一腿。遠近順序仍以 `0.78 sin(yaw)+0.10 cos(yaw)>0` 對照 HTML 的 `legs[0]`／`legs[1]` renderOrder。`stocking.hlsl` 的 `normal_light` 已依 view direction 將 shading normal 轉向觀察者，因此兩個 pass 共用相同 VS/PS。這對應 Three.js transparent DoubleSide 且 `forceSinglePass=false` 的 back/front pass；仍不是 per-triangle sorting 或 OIT，透明重疊結果仍須逐 yaw/pitch 實測。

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

Makefile 將 C source 編成 silk_native.exe，編譯 flags 包含 C11、O3、Wall/Wextra/Werror、function/data sections；連結使用 -mwindows -static -static-libgcc 與 D3D11/DXGI/D3DCompiler/WIC/COM/Win32 system libraries。來源 shaders/ 以逐檔 target staging 至 build/shader/；Textures staging 至 build/textures/。package 將 exe、全部 .cso 與 textures 複製至 dist，不部署 HLSL source。verify 目標以 objdump 檢查 executable imports，拒絕 MinGW/MSYS runtime DLL 名稱。

重要部署界線：
- Win32 runtime 要求執行檔旁是單數 shader/；repo HLSL source folder 是複數 shaders/，由 Makefile stage 轉成 runtime folder。
- 所有 13 個 shader entry points 都在建置期預編譯：`tools/shadercheck.c` 的 `D3DCompileFromFile` 已對所有 entrypoints 使用 `D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3`；因此這次沒有必要再改 `Flags1`。DXBC 輸出至 `shader/<entry>.cso`。cloth 的 `cloth_cs_main`、wavefront face correction `cloth_faces_cs_main` 與 patch-bounded projection／final velocity clamp `cloth_projection_cs_main` 分開編譯。既有 WARP regression 保留 radial lookup、release damping、Rayleigh velocity-coupling 測試；新增正式 `128×140` grid 的 serial CPU reference 對照，覆核 seam-crossing patch、wavefront face correction、patch-bounded projection、duplicate seam column 及 `velocity.w` cache preservation，並逐粒子比較 position／velocity components。新 fixture 已由 Windows UCRT64 run [49709531135](https://github.com/einekuhmachtmuh/silk/actions/runs/49709531135) 成功執行；log 確認 production-grid wavefront 與 serial CPU reference 相符。
- Runtime 的 renderer.c 只呼叫 D3DReadFileToBlob 載入十個 VS/PS 與三個 CS 的 .cso，再將 bytecode 傳給對應的 ID3D11Device_Create*Shader；不再呼叫 D3DCompileFromFile，因此不需要在執行時讀取 HLSL source。
- Makefile 以 GNU Make grouped target (&:，要求 GNU Make 4.3 或更新版本) 將 13 個 .cso 視為一組輸出。只有 staged HLSL、shadercheck.exe 的原始碼／實際使用的 headers 更新，或任一預期 .cso 缺失時，才執行一次 shader compiler，並在一次 invocation 中重新產生全部 13 個輸出；輸出後逐一檢查檔案存在且非空。未變更且輸出齊全時，check-shaders 不會執行 compiler。
- build/shader/%.hlsl 以逐檔 target staging HLSL，來源沒變更就不重複複製。shader compiler executable 僅依賴 tools/shadercheck.c、src/renderer.h、src/silk_types.h；不相關的其他 C header 變更不會觸發 shader 重編譯。
- silk_native.exe 直接依賴 13 個 .cso 輸出，不依賴 phony check-shaders。因此 shader 輸出未變更時不會僅因執行 make 而重新 link。link recipe 不再遞迴呼叫 make verify；verify 由 all 獨立執行並依賴已連結的 executable，避免 executable → verify → executable 的遞迴依賴。
- scripts/build.sh release 執行單次 make clean package；因 package 已依賴 all，不再另外指定 all 造成重複 traversal。package 明確複製 13 個已知 .cso、exe 與 textures 至 dist/，不部署 HLSL source。
- CI 的 incremental-shader regression 在 package build 後檢查三個狀態：未變更時零次 HLSL compilation；刪除一個 .cso 後恰好一次 13-entry compilation；重建完成後再次檢查為零次 compilation。
- .cso 是 D3DCompiler 產生的 DXBC shader bytecode，不是可跨 GPU 使用的最終硬體 ISA。D3D11 driver 在 Create*Shader 階段仍可能將 DXBC 編譯／轉譯成該 GPU 的 machine code；這個過程依 adapter、driver version 與硬體架構而異。D3D11 沒有標準 API 可將一份可攜的 GPU machine-code blob 由 build machine 擷取後交給不同目標 GPU 直接執行。driver 自己的 shader cache 由 driver 管理，不應將其當成應用程式可部署的 shader binary。
- Makefile 的 CC=gcc 與 static flags 本身不能證明本次環境實際選用 UCRT toolchain；必須實際 build 並檢查 import table 才能確認獨立執行條件。CI build/package 的成功不等於 make verify 所檢查的 DLL imports 已在該次 workflow 中執行，應以 workflow 實際 steps 為準。

錯誤路徑：
- Startup path、scene、window、timer、renderer init 有 MessageBox 或 OutputDebugString 訊息；Debug build 會將應用程式模組的 OutputDebugStringA/W 訊息同步鏡射至 stderr。
- Build-time HLSL compile 失敗由 shadercheck.exe 記錄 source file、entry/target、HRESULT 與 compiler diagnostics；bytecode 寫檔失敗記錄 Win32 error；若 compiler 成功卻未產生任一預期輸出或輸出為空，Makefile 會明確失敗。Runtime 載入 .cso 失敗會記錄檔名與 HRESULT，renderer init 記錄失敗階段。
- WIC loader 對步驟與 HRESULT 建立 error buffer，renderer init 可把 detail 放入失敗訊息。
- Resize/Present failure 設 fatal_error；Present 失敗另讀 GetDeviceRemovedReason。
- job pool 不可用時 scene builder fallback 到呼叫執行緒；submit 失敗也有 caller-thread fallback。

仍可見的錯誤處理限制：
- Window class/window creation 主要由回傳值報錯，缺少每一個 Win32 API 的 GetLastError 詳細資訊。
- scene completeness 是必要指標檢查，不是全面 index/value validation。
- geometry build callback 多為 void，局部 append/alloc failure 並非逐個向上回報。
- worker callback 沒有獨立 exception/error channel；C callback 若內部失敗只能靠模組 log/輸出資料檢查。
- D3D11 init 不嘗試 WARP 或低 feature-level fallback。
### 11.1 Compile-time Debug build 與效能量測

- **建置入口**：在 MSYS2 UCRT64 執行 `bash scripts/build.sh debug`。此模式執行 `make clean package DEBUG=1`，保留既有 C11、`-O3`、`-Wall -Wextra -Werror`、靜態連結、shader precompile、tests 與 `make verify)，另外加入 `-g3`。Makefile 只對正式應用程式的 `src/*.c` object compilation rule 定義 `SILK_DEBUG=1`；standalone tests 與 `tools/shadercheck.exe` 不啟用 profiler 符號，以免測試程式因沒有連結 `src/debug.c` 而改變其 link contract。`release` 不定義此 macro，維持原本 release code path。兩者仍使用 `-mwindows`，Debug console 由程式在執行時附加或建立，不更改應用程式 subsystem。
- **stderr 與錯誤訊息**：Debug 啟動時先嘗試 `AttachConsole(ATTACH_PARENT_PROCESS)`；從 Explorer 等無 parent console 的環境啟動時，退回 `AllocConsole`。標準錯誤 handle 可用時會保留／複製至 CRT `stderr`，否則再嘗試 `CONOUT# Native implementation detail

- 功能比較基準：C/HLSL source baseline 為 `e2466484f3ae0372ec7afe9ed00d0316bf4fc924`，Makefile／incremental-shader CI 的歷史 baseline 為 `2d0221fb2cb682b556aeb7497f60e471219122df`；前次已驗證 source snapshot 為 `5f71dc5ee2429cd340b59ebfccd23b23a471baf1`，CI 計數修正 commit 為 `be365d85583185d3d10240ee5eff4aa3aebde2ba`。本次工作開始時 branch HEAD 為 `be6ba1567feb81bd877597bbe03eef7b765f5f39`。
- 本文件的 source 實作描述以本次工作開始時的 branch HEAD 為起點，並在本次修改後同步更新相關函式與 dispatch 描述；歷史 baseline 僅供比較，不以函式名稱推定等價，也不把參考文件中的功能當成已完成的 native 功能。
- 範圍：`src/` 中執行時程式碼、`shaders/` 中 HLSL、根目錄 `Makefile` 及必要介面 header；本次另核對 `tests/geometry_test.c`、`silk.html` 的 `createLeg()`／`positionCamera()` 與 Three.js r174 `renderObject()`，以確認 §9.4 yaw ordering 和 §9.13.4 DoubleSide two-pass contract。
- `SILK_REF.md` 是對照函式契約的文件依據；本次另以原始 HTML 核實所選 §14.9 功能。
- Windows UCRT64 CI run 49575502086（workflow commit 2d0221fb2cb682b556aeb7497f60e471219122df）的 style、build/package、incremental shader regression、artifact upload 均成功；artifact ZIP 確認包含 executable、11 個 .cso 與 3 個 textures。此 workflow 未單獨執行 make verify DLL import scan；不得因此宣稱已證明 UCRT standalone import 條件。
- 本次 Windows UCRT64 CI run 49709531135（source commit `44be0bb7d10897f990166a3e87c53c6e67495584`）之 style、build/package、13 個 HLSL entrypoints、全部 WARP regression、C tests、`make verify` DLL import scan、incremental shader regression 與 artifact upload 均成功；`make verify` 回報 `No MinGW/MSYS2 runtime DLL imports detected.`。workflow 的 formatting-only commit 為 `7dd8e20dc3b4ace8c67aa3af65a442868df52a51`。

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

這個順序是理解 CPU/GPU 相依的關鍵：native 在 `silk_skirt_update` 時尚未執行本 frame 的 GPU stocking compute；skirt contact field 因此不是從本 substep 已更新的 GPU 粒子回讀，而是由抓取點至拖曳位移的線段取樣近似生成（詳第 7.4 節）。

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
| Stocking index ranges | `stock_leg_index_offset[2]`、`stock_leg_index_count[2]` | 在共用 index buffer 內記錄 side=-1 與 side=+1 各自連續、三角形對齊的索引區間；供透明腿部依 yaw 分開繪製 |
| Rise bridge | 8 bands | 把兩腿 UV chart 的 rise 區域連起來 |
| Leg collider | 每腿 257 rows × 129 radial samples | GPU radial own/peer collision lookup |
| Pelvic saddle | 16×50 cells 的 chart | body skin saddle surface |
| Skirt render mesh | 576×36 cells；577×37 = 21,349 vertices | 高解析度顯示網格 |
| Skirt simulation mesh | 162 circumferential columns × 19 rows = 3,078 nodes | 低解析度 CPU drape solver |
| Skirt collision hull | 144 height intervals、128 azimuth columns | polar radial support 與暫態 contact field |

`SilkSceneData` 擁有 CPU mesh、stocking particles／UV／attributes／indices、兩腿 index ranges、leg colliders、stitch graph 及 `SilkSkirtSim`。`SilkRenderer` 擁有 D3D COM resources、兩組 particle buffers/SRV/UAV、camera state 與 render state。兩個 range 按 geometry 建立順序排列：index 0 是 side=-1，index 1 是 side=+1；offset/count 都以 index element 為單位，不是 byte offset。兩者分別管理 CPU scene state 與 GPU resources。

## 3. 啟動、場景與多執行緒函式

### 3.1 `main.c`

- `WinMain`（L5）：負責上述完整 lifecycle；用 QPC 計時、限制 dt、處理 minimized state、settling timeout、skirt update、renderer draw 和 shutdown。它沒有獨立 physics thread。
- `silk_main_app`：static 全域 app instance，包含視窗、renderer、scene、drag hit/target、camera drag/pan 狀態等。

### 3.2 `win32_app.c`

- `silk_win32_clamp_float`（L6）：將 scalar 限制於閉區間，用於 wheel zoom distance；pitch 改由 renderer 共用 clamp 處理。
- `silk_win32_window_proc`（L13）：處理 WM_NCCREATE、WM_SIZE、滑鼠、wheel、Escape、capture loss 與 destroy。WM_MOUSEMOVE 的右鍵 pan 優先於左鍵狀態；lost capture／focus 時解除 pan，避免卡住。
- `silk_win32_create_window`（L191）：註冊 Win32 class，建立初始 1280×900 視窗。
- `silk_win32_set_executable_directory`（L225）：執行檔路徑轉為 current directory，驗證 `shader/`、`textures/`。它檢查目錄是否存在，不逐一檢查 shader、texture 檔案。

相機控制數值：left-drag orbit 的 yaw 每 pixel 增加 0.008 rad，pitch 每 pixel 增加 0.006 rad；yaw 不限制累積，pitch 由 `silk_renderer_clamp_camera_pitch()` 限制在 ±1.5690509975 rad（±89.9°）。此界限與垂直視線方向保留 0.1° 間隔，避免 `silk_renderer_build_look_at_matrix_lh()` 的 world-up × forward 叉積退化；非有限 pitch 會回到 0。camera transform、pick、pan 及 drag basis 都使用同一限制。wheel 向上把 distance 乘 0.90，向下乘 1.11，限制 [1,15]。

### 3.3 `scene.c`

- `silk_scene_is_complete`（L10）：檢查 body、pelvic saddle、briefs、stocking data、兩腿 index ranges、leg colliders、stitch graph、skirt、hem、waistband、skirt_sim 的指標與主要計數。絲襪 range 必須由 0 開始連續分割整個 index buffer、各自非空且 count 為 3 的倍數；這是針對兩腿 DrawIndexed partition 的結構驗證，不是對所有 index／浮點值作全面驗證。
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
| `silk_geometry_build_skirt_liners`（L1233） | 遍歷絲襪與 briefs 的 rest triangles，逐高度 row 求 triangle 截線，再將極座標方向上的 radial support 寫入 liner field；最後複製首尾 azimuth seam。 |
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
| `silk_geometry_build_stockings`（L2812） | 建立左右 129×141 charts、particles/rest、UV、indices，略過 saddle cut 區並加入 rise bridge bands；在每腿完成後記錄其共用 index buffer 的 offset/count，保留 side=-1、side=+1 兩段連續 ranges。 |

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

PBD 每個 link 的 correction 由 $`c=\frac{\ell-\ell_0}{\ell}\frac{k}{\mu_a+\mu_b}`$ 得出，再按兩端 mobility 分配相反位移。這是 sequential in-place projection；相鄰 links 共用節點，所以 traversal order 會影響結果，不能直接以同時讀舊位置的 Jacobi update 宣稱數值等價。

### 6.4 初始化、drag、update

- `silk_skirt_init`（L992）：配置 state，複製 hull/rest；建立 mobility、hem、clearance、area-normalized mobility、links、render map；初始化 hem/waistband；先在重力下執行 208 個 1/90 s steps，複製 position 為 calm pose；最後 flush mesh。
- `silk_skirt_destroy`（L1085）：釋放 simulation arrays、render map、hull、pins、hem/waist angle 等資料，並釋放 hem/waistband meshes。
- `silk_skirt_begin_drag`（L1126）：把 hit triangle barycentric weights 經 render-to-sim 四點 mapping 累加成 anchor；在 anchor 0.11 units 內選 mobility>0 的 nodes，pin weight=.62×exp(−d²/.0048)，沒有有效 node 則 nearest fallback=.7。
- `silk_skirt_move_drag`（L1191）：寫入 grab delta 並喚醒 solver。
- `silk_skirt_release_drag`（L1201）：解除 pinch/pins，讓 solver 進入回復。
- `silk_skirt_update`（L1211）：clamp dt，累加 fixed-step accumulator；每個 step 清空 contact、以 stocking origin 到 delta 的 5 個等距樣本（t=0,.25,.5,.75,1）沉積 contact，呼叫 solver，再扣 fixed dt；step 完成後 flush。
- `silk_skirt_take_dirty`（L1251）：取出並清除 gpu_dirty flag，供 renderer 判斷是否上傳 skirt/hem/waistband 動態 vertex buffers。

### 6.5 Native skirt contact 的重要差異

目前 main 在 GPU cloth compute 前呼叫 `silk_skirt_update`。因此 contact deposit 只依 `stocking_origin + t×drag_delta` 的五個位置樣本，並非從剛完成 integration 的 particle positions 逐節點 deposit。在 release settling 的 0.98 秒期間，main 仍以 `drag_enabled != 0` 傳入 stocking_active，因此最後一次 drag path 的 contact deposit 會持續；但 `stocking_held` 已為 false，不再施加 stocking-held force。此作法避免 GPU readback，降低 CPU/GPU 同步成本，但 contact field 是拖曳路徑的近似，不具備 reference 同 substep 的實際節點接觸資料。這是目前 native implementation 的明確替代，不應描述成一模一樣的 contact solve。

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
| `silk_renderer_clamp_camera_pitch`（`renderer_pick.c`） | 將有限 pitch 限制在 ±89.9°；非有限輸入回到 0。camera transform、pan、pick 與 drag target 共用此函式，避免不同路徑採用不一致的視角。 |
| `silk_renderer_pan_camera`（L162） | right=(-cos yaw,0,sin yaw)，up=(-sin yaw sin pitch, cos pitch,−cos yaw sin pitch)；以 height/viewport height 換算 pixel displacement，再沿 right/up 更新 camera_pan_world。 |
| `silk_renderer_update_camera`（L196） | 建 identity world、LH view、orthographic projection（near=.03、far=25），計算 MVP 並寫 camera/tint CB。 |

相機位置是以固定半徑 7 的 yaw/pitch 球面位置加 target；wheel 的 distance 主要縮放 orthographic span，不是改變 eye-target 半徑。right pan 用 camera basis，不是固定 world X/Y，符合專案明訂的平移方向要求。

### 7.2 D3D resource 建構與更新

| 函式 | 行為 |
|---|---|
| `silk_renderer_load_shader_blob`（L224） | 由 `D3DReadFileToBlob` 載入 build-time DXBC `.cso`；檢查 HRESULT、空 bytecode 與路徑，錯誤時記錄具體檔名。 |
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
| `silk_renderer_create_states`（L797） | 建透明 stocking blend、no-depth-write depth state、一般 rasterizer，以及 stocking 專用 back/front culling states。 |

C/HLSL layout 的 `SilkVertex` offsets 與 36-byte stride 以 `_Static_assert` 驗證；`SilkParticle` 三組 float4 的 48-byte stride 設計讓 C 與 HLSL structured buffer 對齊。constant buffer size 亦檢查 16-byte alignment。

### 7.3 `silk_renderer_init`、resize、destroy

- `silk_renderer_init`（L832）：只要求 hardware D3D device 並要求 feature level 11_1；建立雙 buffer、RGBA8、單 sample swap chain；讀取 threading feature flags；讀取預編譯 DXBC `shader/<entry>.cso` 建立全部 VS/PS/CS；建立 CB、static/dynamic mesh buffers、particle ping-pong buffers、stitch/collider SRVs、render states、edge shadow、wool、skin maps、targets。失敗時會記錄 failure stage、顯示 MessageBox 並 destroy 部分建立的資源。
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
| `silk_renderer_calculate_drag_target`（L349） | 將 mouse dx/dy 換成 camera right/up 的 world displacement，再加 camera-to-eye 方向 depth：.016+min(.40,.57×distance)。對固定 orientation 的 orthographic camera，right/up 位移與 ray-plane intersection 的交點差數學等價；本實作採解析投影，省去每次 pointer move 的 ray-plane 求交。 |

重要限制：
- Stocking triangle intersection 使用 `SilkParticle.rest` positions，而非 GPU current particle buffer；所以拖動後的可見皺褶不會即時成為下一次 pick 的三角形幾何。這是目前互動表面與畫面表面可能偏離的直接原因。
- Body、briefs、hem-facing、skirt 與 stocking 都以逐 triangle loop 遍歷，沒有 acceleration structure；最壞成本隨總 triangle 數線性增加。
- Body、briefs 會阻擋背後的 stocking；目前沒有單獨的 waistband triangle picking pass。
- Ray 是 orthographic ray，不是 perspective ray；每 pixel 的 horizontal/vertical displacement 由 projection height 與 viewport dimensions決定。

## 8. GPU stocking compute 與 draw pass

### 8.1 Dispatch 和 ping-pong

`src/renderer_draw.c`：

- `silk_renderer_calculate_cloth_patch_bounds`（L8）：依 `legPatch()` 的 `centerX/centerY`、`reach`、`cols/rows` 計算 local rectangle；column 保留 unwrapped signed range，供 wavefront 排程。拒絕跨越一整個 circumference 的範圍，避免同一 patch 的不同 raw columns alias 到同一 vertex。
- `silk_renderer_dispatch_cloth_pass`（L64）：目前 particle SRV 作 source、另一個 particle UAV 作 destination；綁定 stitch、adjacency、face、collider SRVs；dispatch 569 個 64-thread groups，解除資源後切換 ping-pong buffer。第一個 half-step 計算 patch weight 並暫存於原本未使用的 `velocity.w`；第二個 half-step 重用該值，避免重算本身與四鄰點的 `patch_weight()`。
- `silk_renderer_dispatch_cloth_correction`（L87）：重設 correction-state flags。每輪執行一個 64-thread face group，再以 2D dispatch 僅處理 patch rows／columns（另包含原 Native duplicate seam column `grid_u`）；最多三輪。第三輪 projection 同時完成最後 node projection 與 velocity clamp，取消額外的 full-grid clamp dispatch。此函式不切換 particle ping-pong index，因 correction 原地更新目前 particle buffer。
- `silk_renderer_dispatch_cloth`（L149）：設定 solver constant buffer。frame fixed step 拆成兩個 half-step；wind strength 設 0；held stiffness=760、release stiffness=245；held coupling=70、release coupling=110。若 node patch weights dirty，先更新 stitch node buffer。一般腿 patch 另執行上述最多三輪 face-correction sequence。
- `silk_renderer_draw_stocking_leg`（L175）：驗證 leg index、index range bounds、triangle alignment 與 rasterizer states；先以 `D3D11_CULL_FRONT` rasterizer 保留 back faces，再以 `D3D11_CULL_BACK` rasterizer 保留 front faces，各提交一次 `DrawIndexed`。
- `silk_renderer_draw_textile`（L206）：更新 camera CB、綁定 textile VB/IB/VS/PS、wool SRV/sampler 與透明 blend/depth 狀態，DrawIndexed 後解除 resources。
- `silk_renderer_draw_skirt`（L243）：先 opaque skirt pass，再 pile transparent overlay。
- `silk_renderer_draw_hem`（L250）：draw hem facing。
- `silk_renderer_draw_waistband`（L255）：draw waistband。
- `silk_renderer_draw_solid`（L262）：以 solid shader 繪 body/briefs，綁定 edge-shadow 與 skin texture SRVs。
- `silk_renderer_draw`（L294）：驗證 renderer/scene/size，clamp dt；有 drag 時以 fixed 1/90 accumulator 逐步 dispatch，release 結束後做 settling；若 cloth 狀態已休息，避免重複 dispatch。若 skirt dirty，更新 skirt/hem/waistband dynamic VBs 和 edge shadow。之後依 body→briefs→skirt→pile→hem→waistband→stocking 次序繪製；絲襪依 HTML yaw 判斷遠腿與近腿，每條腿先 back-face、再 front-face，順序為遠腿兩 pass、近腿兩 pass，總計四次 stocking `DrawIndexed`。相較前一版 per-leg 單 pass 增加兩次 draw call；不重排／upload index buffer、不做 GPU readback。最後恢復一般 `CULL_NONE` rasterizer 並 `Present(0,0)`；失敗會查 `GetDeviceRemovedReason` 並標記 `fatal_error`。

### 8.2 `cloth_cs.hlsl` 函式與數學

- `patch_weight`（L74）：由 id 解 leg/row/column；將 seam duplicate column 映射 column 0；以 CPU 傳入的 drag UV/radius 計算周向距離與垂直距離，橢圓 normalized distance 小於 1 才有 weight；權重為 (1−d)^2.35。非 anchor leg、邊界 row 不參與。
- `silk_leg_stance_height`（L113）：與幾何的單側 stance correction 一致。
- `silk_leg_collider_radius`（L118）：由 atan2 方位在 129 radial samples 間線性插值。
- `silk_resolve_leg_surface`（L127）：高度插值相鄰 collider rows，取 center/radius；若 particle 進入半徑則在 x/z radial direction 投影；own padding=.005、peer=.010；peer 遇到中心退化或方向翻轉時以 previous xz 作 fallback。
- `silk_move_patch_particle`（L181）：將 face sample 的 x/z correction 同量加到該 face 的 registers-local particle states，並同步修正速度。
- `silk_correct_patch_sample`（L187）：以同一 face 前一 sample 更新過的兩個／三個 local vertices 計算 centroid；若穿入 peer collider，將 correction 同量套用到參與頂點。
- `silk_correct_patch_face`（L218）：依 HTML 的 AB、AC、AD、ABD、ACD 順序逐一測試同一 quad 的五個 samples；sample 之間保留同一組 local states，每個 face 最後才寫回四個 vertices。
- `silk_project_patch_particle`（L274）：每輪 face correction 後，按 own radial 再 peer radial 順序投影 patch node，並同步更新 velocity。
- `silk_apply_leg_patch_face_correction`（L308）：以 `wave=2*row+rawColumn` 排程 faces。共享頂點的 faces 必在不同 wave，且 wave key 的順序與 HTML row-major face order 一致；同 wave faces 不共享頂點。所有 lanes 無條件執行 wave loop 與 `DeviceMemoryBarrierWithGroupSync()`；GPU state flag 只略過 face 工作，不控制 barrier 的進出，符合 FXC 對 non-varying sync flow 的要求。`groupshared uint[64]` 只收集各 lane 的 touched flags；資料以連續 32-bit lane index 存取，不使用 strided shared-memory layout；D3D11 不規定所有 GPU 的 bank mapping，實際 bank conflict 仍需依目標硬體量測。
- `stitch_node_normal`（L370）：用 stitch node incident rest faces cross-product sum 建 rise normal；沒有 faces 時以 rest grid tangent cross fallback。
- `cloth_faces_cs_main`（L413）：64 threads/group；每 lane 處理當前 wave 中不共享頂點的 face；wave 間使用 group/device memory barrier；lane flags 經 groupshared reduction 更新 correction-state。
- `cloth_projection_cs_main`（L421）：64 threads/group，以 2D patch bounding rectangle 並行投影 own／peer collider；第三輪 `face_correction_pass=3` 同時依 sticky contact state clamp x/z velocity，並處理 duplicated seam column `grid_u`。
- `cloth_cs_main`（L471）：64 threads/group，只處理一般 particle integration、rise stitch graph 與 ordinary leg patch spring/collision；不含 face-correction branch。第一個 normal-patch half-step 將 patch weight 放入原本未使用的 `velocity.w`，第二個 half-step 及 correction pass 重用；`velocity.xyz` 的物理更新不變。三個 entrypoint 共用 128-byte `SilkClothCB` 與 particle/collider/state resource layout。Rise stitch mode 以 representative displacement/velocity、鄰接 coupling、normal load/slide/shear/outward 生成新位置，再投影 half-space 與 own/peer radial collider，並讓相同 stitch ID 的 chart copies 寫入一致狀態。普通 leg patch mode 用四鄰接 displacement coupling、target spring、指數 damping、rest-normal half-space 與 own/peer radial collision，最後寫 destination particle。

一般腿 patch 的位移耦合與 spring force：

$`F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i)`$

release 模式另加入 spatial Rayleigh damping。令 `$`L`$` 為四鄰接 graph Laplacian，則 `$`\gamma(\lambda)=\alpha+\beta\lambda`$`，其中 `$`\alpha=2\sqrt{k}`$`、`$`\beta=(2\sqrt{k+8c}-2\sqrt{k})/8`$`。HLSL 將 `$`\alpha`$` 作指數阻尼，並加入 `$`\beta\sum_{j\in N(i)}(v_j-v_i)`$` velocity-coupling term：

$`v_i^{n+1}=\left(v_i^n+\left(F_i+\beta\sum_{j\in N(i)}(v_j^n-v_i^n)\right)\Delta t\right)e^{-\alpha\Delta t}`$

$`p_i^{n+1}=p_i^{rest}+d_i+v_i^{n+1}\Delta t`$

四鄰接 graph Laplacian 的 eigenvalues 位於 `$`0\leq\lambda\leq8`$`；上述 linear Rayleigh fit 使低頻與最高頻端點 mode 取得 critical-damping coefficient。預設 `$`k=245,c=110`$` 時 `$`\alpha\approx31.30`$`、`$`\beta\approx4.47`$`。這是數值 damping approximation，不是以本專案 120D hosiery 樣本量測擬合出的材料常數；held damping=34、rise stitch damping 不變。

普通 spring integration 仍由 GPU source particle buffer gather 鄰居、destination buffer 寫入結果；face-interior correction 則以 vertex-disjoint wavefront 平行處理可同時執行的 faces，並以 wave barrier 保留有依賴關係的 HTML in-place 更新次序。

### 8.3 GPU solver 的已知差異

1. 原始 contract 的普通 patch 以 pointer ray 與 camera-facing plane 相交取得 target；native 由 pixel delta 乘 orthographic pixels-to-world scale，再加依位移長度決定的 camera-depth offset。沒有 ray-plane intersection。
2. Native 的普通 patch 使用固定 4-neighbour stencil；rise 使用 stitch graph adjacency。普通 patch 的 compute gather 與 rise representative gather 都在 GPU ping-pong buffers 更新，不是 HTML CPU sequential update。
3. **Face correction ordering 與 FXC kernel isolation**：HTML 五種 face samples 依 AB、AC、AD、ABD、ACD 順序 serial in-place 更新共用 vertices。Native 保留每個 face 內的 sample 次序，再以 `2*row+rawColumn` 分 wave；同一 wave 內 faces 不共用 vertices，而任何共享 vertex 的兩個 faces 其 wave key 順序與 HTML row-major 順序一致。每個 wave 結束以 `DeviceMemoryBarrierWithGroupSync()` 排序 UAV writes；此排程要求 unwrapped patch column span 小於 `grid_u`，C renderer 會驗證。renderer 仍保留最多三輪、early-exit state 與每輪末 node projection；projection 只 dispatch patch rectangle，最後一輪合併 velocity clamp，並保留 duplicate seam node。face correction 與 node projection 仍以獨立 `cloth_faces_cs_main`、`cloth_projection_cs_main` 編譯，避免一般 integration、rise stitch 與 face correction 共處同一大型 FXC call graph。普通 spring integration 仍為 GPU ping-pong，整體 solver 仍非逐步數值等價。
4. `drag_enabled=2` 是 release settling 狀態：compute target 設零，但仍執行 spring/coupling 與 face correction，約 0.98 秒後才結束 patch；不是立即把粒子設回 rest。普通 patch release 改用上述 Rayleigh damping，以抑制局部高頻回彈；這是離散 solver 的數值控制，不是量測材料本構參數。完全結束後下一次 draw 以 `drag_enabled=0` 將 position 重設 rest。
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

`silk_renderer_draw` 的整體 draw order 為 body → briefs → skirt opaque → skirt pile overlay → hem → waistband → stockings。Stockings 保留 alpha blend、LESS_EQUAL depth test 與 depth write disabled；一般 `rasterizer` 仍為 `CULL_NONE`，但不再用於絲襪。每腿先以 `stock_backface_rasterizer`（`D3D11_CULL_FRONT`，只留下 back faces）繪製，再以 `stock_frontface_rasterizer`（`D3D11_CULL_BACK`，只留下 front faces）繪製；兩者 `FrontCounterClockwise=FALSE`。每腿 back/front 兩個 pass 連續執行，之後才畫下一腿。遠近順序仍以 `0.78 sin(yaw)+0.10 cos(yaw)>0` 對照 HTML 的 `legs[0]`／`legs[1]` renderOrder。`stocking.hlsl` 的 `normal_light` 已依 view direction 將 shading normal 轉向觀察者，因此兩個 pass 共用相同 VS/PS。這對應 Three.js transparent DoubleSide 且 `forceSinglePass=false` 的 back/front pass；仍不是 per-triangle sorting 或 OIT，透明重疊結果仍須逐 yaw/pitch 實測。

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

Makefile 將 C source 編成 silk_native.exe，編譯 flags 包含 C11、O3、Wall/Wextra/Werror、function/data sections；連結使用 -mwindows -static -static-libgcc 與 D3D11/DXGI/D3DCompiler/WIC/COM/Win32 system libraries。來源 shaders/ 以逐檔 target staging 至 build/shader/；Textures staging 至 build/textures/。package 將 exe、全部 .cso 與 textures 複製至 dist，不部署 HLSL source。verify 目標以 objdump 檢查 executable imports，拒絕 MinGW/MSYS runtime DLL 名稱。

重要部署界線：
- Win32 runtime 要求執行檔旁是單數 shader/；repo HLSL source folder 是複數 shaders/，由 Makefile stage 轉成 runtime folder。
- 所有 13 個 shader entry points 都在建置期預編譯：`tools/shadercheck.c` 的 `D3DCompileFromFile` 已對所有 entrypoints 使用 `D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3`；因此這次沒有必要再改 `Flags1`。DXBC 輸出至 `shader/<entry>.cso`。cloth 的 `cloth_cs_main`、wavefront face correction `cloth_faces_cs_main` 與 patch-bounded projection／final velocity clamp `cloth_projection_cs_main` 分開編譯。既有 WARP regression 保留 radial lookup、release damping、Rayleigh velocity-coupling 測試；新增正式 `128×140` grid 的 serial CPU reference 對照，覆核 seam-crossing patch、wavefront face correction、patch-bounded projection、duplicate seam column 及 `velocity.w` cache preservation，並逐粒子比較 position／velocity components。新 fixture 已由 Windows UCRT64 run [49709531135](https://github.com/einekuhmachtmuh/silk/actions/runs/49709531135) 成功執行；log 確認 production-grid wavefront 與 serial CPU reference 相符。
- Runtime 的 renderer.c 只呼叫 D3DReadFileToBlob 載入十個 VS/PS 與三個 CS 的 .cso，再將 bytecode 傳給對應的 ID3D11Device_Create*Shader；不再呼叫 D3DCompileFromFile，因此不需要在執行時讀取 HLSL source。
- Makefile 以 GNU Make grouped target (&:，要求 GNU Make 4.3 或更新版本) 將 13 個 .cso 視為一組輸出。只有 staged HLSL、shadercheck.exe 的原始碼／實際使用的 headers 更新，或任一預期 .cso 缺失時，才執行一次 shader compiler，並在一次 invocation 中重新產生全部 13 個輸出；輸出後逐一檢查檔案存在且非空。未變更且輸出齊全時，check-shaders 不會執行 compiler。
- build/shader/%.hlsl 以逐檔 target staging HLSL，來源沒變更就不重複複製。shader compiler executable 僅依賴 tools/shadercheck.c、src/renderer.h、src/silk_types.h；不相關的其他 C header 變更不會觸發 shader 重編譯。
- silk_native.exe 直接依賴 13 個 .cso 輸出，不依賴 phony check-shaders。因此 shader 輸出未變更時不會僅因執行 make 而重新 link。link recipe 不再遞迴呼叫 make verify；verify 由 all 獨立執行並依賴已連結的 executable，避免 executable → verify → executable 的遞迴依賴。
- scripts/build.sh release 執行單次 make clean package；因 package 已依賴 all，不再另外指定 all 造成重複 traversal。package 明確複製 13 個已知 .cso、exe 與 textures 至 dist/，不部署 HLSL source。
- CI 的 incremental-shader regression 在 package build 後檢查三個狀態：未變更時零次 HLSL compilation；刪除一個 .cso 後恰好一次 13-entry compilation；重建完成後再次檢查為零次 compilation。
- .cso 是 D3DCompiler 產生的 DXBC shader bytecode，不是可跨 GPU 使用的最終硬體 ISA。D3D11 driver 在 Create*Shader 階段仍可能將 DXBC 編譯／轉譯成該 GPU 的 machine code；這個過程依 adapter、driver version 與硬體架構而異。D3D11 沒有標準 API 可將一份可攜的 GPU machine-code blob 由 build machine 擷取後交給不同目標 GPU 直接執行。driver 自己的 shader cache 由 driver 管理，不應將其當成應用程式可部署的 shader binary。
- Makefile 的 CC=gcc 與 static flags 本身不能證明本次環境實際選用 UCRT toolchain；必須實際 build 並檢查 import table 才能確認獨立執行條件。CI build/package 的成功不等於 make verify 所檢查的 DLL imports 已在該次 workflow 中執行，應以 workflow 實際 steps 為準。

錯誤路徑：
- Startup path、scene、window、timer、renderer init 有 MessageBox 或 OutputDebugString 訊息。
- Build-time HLSL compile 失敗由 shadercheck.exe 記錄 source file、entry/target、HRESULT 與 compiler diagnostics；bytecode 寫檔失敗記錄 Win32 error；若 compiler 成功卻未產生任一預期輸出或輸出為空，Makefile 會明確失敗。Runtime 載入 .cso 失敗會記錄檔名與 HRESULT，renderer init 記錄失敗階段。
- WIC loader 對步驟與 HRESULT 建立 error buffer，renderer init 可把 detail 放入失敗訊息。
- Resize/Present failure 設 fatal_error；Present 失敗另讀 GetDeviceRemovedReason。
- job pool 不可用時 scene builder fallback 到呼叫執行緒；submit 失敗也有 caller-thread fallback。

仍可見的錯誤處理限制：
- Window class/window creation 主要由回傳值報錯，缺少每一個 Win32 API 的 GetLastError 詳細資訊。
- scene completeness 是必要指標檢查，不是全面 index/value validation。
- geometry build callback 多為 void，局部 append/alloc failure 並非逐個向上回報。
- worker callback 沒有獨立 exception/error channel；C callback 若內部失敗只能靠模組 log/輸出資料檢查。
- D3D11 init 不嘗試 WARP 或低 feature-level fallback。
。應用程式模組中的 `OutputDebugStringA/W` 診斷經 `SILK_DEBUG_LOG_A/W` 同時輸出至 `stderr` 與 debugger；Release 下這兩個 log macro 仍直接對應原本的 `OutputDebugStringA/W`。Debug console 初始化失敗不會使 renderer 或場景初始化被跳過。
- **CPU timing**：使用 `QueryPerformanceCounter`／`QueryPerformanceFrequency`，按 label 聚合 sample count、平均、最小、最大及累積毫秒。已覆蓋 startup scene／renderer 初始化、main message pump、body／stocking worker jobs、scene geometry／collider／stitch／attribute 建置、每個 skirt fixed step、skirt mesh flush、cloth compute command submission、face correction submission、各 renderer helper submission、skirt dynamic upload、整體 frame command submission，以及 `IDXGISwapChain::Present` 的 CPU 呼叫時間。worker callbacks 在實際執行它們的 thread 上計時；聚合器以 SRW lock 保護跨執行緒資料。
- **GPU timing**：使用 `D3D11_QUERY_TIMESTAMP` 配對 `D3D11_QUERY_TIMESTAMP_DISJOINT`，並依 disjoint query 回報的 timestamp frequency 將 tick 差換算成毫秒。量測點包括 cloth integration half-step、face wavefront correction、patch projection、stocking back/front draw、body／brief draw、skirt opaque／pile／hem／waistband draw、render-target clear、skirt dynamic mesh upload，以及 frame 開始到 `Present` 前的 GPU timestamp interval。GPU marker 以 label 分別聚合，不把 CPU command submission 時間冒充 GPU 執行時間。
- **不阻塞原執行流程**：GPU query 使用四個 frame slots 的 ring；每 frame 最多 64 個 timestamp scopes。只有輪到舊 slot 時才使用 `ID3D11DeviceContext::GetData(..., D3D11_ASYNC_GETDATA_DONOTFLUSH)` 輪詢；若資料尚未完成便略過該次 slot reuse，不呼叫 `Flush`，不在 dispatch 後等待 query，也不做 GPU readback。Disjoint／query error 樣本會丟棄並計數；建立 GPU profiler/query 失敗時保留 CPU timing 與一般診斷功能。GPU ring 中尚未完成的資料在 shutdown 僅做一次非阻塞輪詢。
- **輸出與判讀**：每 120 次繪製迴圈輸出一批 `[PERF][CPU]`、`[PERF][GPU]` 統計，結束時再輸出剩餘統計。各 label 的 count 是該 scope 的量測次數，不等於 frame 數；外層與內層 CPU scopes 會重疊，不能將所有 total 相加。 `frame.gpu.queue_elapsed_before_present` 是兩個 GPU timestamp 之間的 elapsed interval，包含該區間內的 queue／pipeline 間隔，不等於 GPU busy percentage 或 shader-only time；`Present` 則只另列 CPU call duration，不混入 GPU frame interval。這些資料是定位 bottleneck 的 instrumentation，不會自動產生 FPS 或硬體利用率結論。
- **測試要求**：Debug 與 Release 都須由 `scripts/build.sh` 建置，並完成所有既有 shader compilation、WARP regression、C tests、package 與 import verification。Debug 執行時至少走過場景初始化、skirt fixed-step、cloth compute、face correction、stocking 雙面 draw、裙裝各 draw pass、dynamic mesh upload、window resize／minimize／restore 及正常關閉路徑，確認 log 與 CPU/GPU labels 有輸出且 query error 不會造成 hang。效能比較須在相同場景、相機、解析度、材質、driver 與 GPU 狀態下，等待初始化與 shader/device setup 完成後，記錄多個 120-frame windows；未在目標硬體實測之前，不得從 query 數量、workgroup 數或單次 CI build 推論 FPS／GPU throughput 已改善。
- **日後新增測試程式碼**：需遵守 `SILK_DEBUG` compile-time guard，CPU scope 使用 `SILK_DEBUG_CPU_BEGIN/END`，GPU scope 使用 `SILK_DEBUG_GPU_BEGIN/END`，診斷訊息使用 `SILK_DEBUG_LOG_A/W`。新增 GPU timer 需使用描述實際 GPU command/pass 的穩定 label；不可用阻塞 readback、per-dispatch `GetData`、`Flush` 或人工等待來取得數字。新增的 timer 應切出可定位 bottleneck 的最小有意義工作區段，並確認所有 early-return／error paths 都能正確結束當前 GPU frame query。

## 12. 依 SILK_REF 函式契約定位 native 缺口

### 本次優先修正：14.7 face-interior ordering 與 release response

`tests/result/test11_3.png` 的釋放後形狀包含拉扯中心局部突起／折角，以及周圍可辨識的回彈邊界。先比較舊 `native-d3d11-stable-0.0`：該分支尚無目前的 own/peer radial collision 與 face-interior correction，故不能把舊分支外觀直接當成物理正確基準，也沒有回退整個 Chapter 12 的理由。

**已證明的幾何缺陷**：HTML `clearPatchFaces()` 依 row-major `contactFaces`，每個 face 按 AB→AC→AD→ABD→ACD 修改共享 vertices；後續 sample 讀取先前更新。Native 舊 gather 不能保留這個更新次序。本次改為 face-local registers 加 wavefront：`2*row+rawColumn` 讓互不共享頂點的 faces 同步執行，跨 wave 依賴則用 device/group barrier 保持 HTML row-major 順序。renderer 仍逐輪執行 face correction 與 node projection，最多三輪；第三輪合併 final projection 與 velocity clamp，普通 spring integration 保留 GPU ping-pong。

**回彈阻尼**：針織物研究支持 elastane knit 在 loading/unloading 循環下有 hysteresis、方向性與條件相關的 residual elongation；並不支持「真正絲襪卸載後必定零時間復位」。現有普通 patch release damping 12.55 無法針對離散 grid 的高頻局部 mode 作獨立控制。現在將 release 改為 Rayleigh damping `$`\gamma(\lambda)=\alpha+\beta\lambda`$`，令 `$`\alpha=2\sqrt{k}`$`、`$`\beta=(2\sqrt{k+8c}-2\sqrt{k})/8`$`；這使 graph Laplacian 的低頻與最高頻端點 mode 取得 critical-damping coefficient，減少局部高頻回彈，同時避免把低頻整體回復套用最高頻阻尼。它是數值 damping approximation，並非用本專案 120D 褲襪樣本實測的 material parameter。held damping 與 rise stitch damping 不變。

既有 WARP fixtures 保留 serial CPU reference、radial azimuth bins 64／96、release base damping 與 Rayleigh velocity-coupling 測試；本次新增正式 `128×140` grid 的 wavefront-vs-serial CPU reference，並檢查 seam crossing、patch bounds、contact non-vacuity、duplicate seam projection、所有 particle position／velocity components 及 cache weight。新增 fixture 已由 Windows UCRT64 run [49709531135](https://github.com/einekuhmachtmuh/silk/actions/runs/49709531135) 成功執行並通過 serial CPU reference 對照。材料研究與研究範圍見 `SILK_REF.md` §5.6；這些合成 WARP fixtures 不取代目標 GPU 相同相機角度與 pointer trajectory 的截圖比對。

以下以 `SILK_REF.md` `14` 的函式契約為索引。標記含義：
- **有對應**：找到實際 native code；不代表數值已驗證等價。
- **部分／替代**：有功能相似的 native path，但算法、狀態或時序不同。
- **未見實作**：在本次限定的執行時 C/HLSL 範圍內未找到對應實作。

| SILK_REF 契約／功能 | Native 定位 | 判定與差異 |
|---|---|---|
| `14.2` smooth/Gaussian/Hermite | `geometry.c:65–171`、`skirt.c:106–206` | 有對應；不同模組重複實作，應檢查常數與退化 fallback 一致性。 |
| `14.3` pelvis/thigh/leg/arch geometry | `geometry.c:185–559` | 有對應；使用 profile/relief/arch lookup，slice 求解為最多 6 次迭代。 |
| `14.3` collider radial rows | `geometry.c:577–662`、`cloth_cs.hlsl:111–172` | 有對應；GPU radial projection 是離散 collider，不是 mesh CCD。 |
| `14.4` tights support/rise bridge | `geometry.c:663–1059`、`stitch.c` | 有對應；實際 bridge 為 8 bands。 |
| `14.5` brief/saddle/waist support | `geometry.c:679–1059`、`1866–2652`、`solid.hlsl` | 有對應；geometry 與 shader 分開實作。 |
| `14.6` black 120D hosiery coverage | `stocking.hlsl:148–260` | 有對應；固定 denier=120，但 elongation 計算與 reference strain 定義不同。 |
| `14.6` wool procedural texture | `wool.c:21–209`、`skirt.hlsl:92–191` | 有對應；CPU 生成 tile、GPU 做 surface shading/pile pass。 |
| `14.6` yarn/edge shadow | `renderer.c:526–654`、`solid.hlsl:170–182` | 部分對應；native 建 192×1 hem profile texture；本次未做畫面精度比對。 |
| `14.7` CPU beginGrab / ray-plane target | `renderer_pick.c:66–310`、`349–379`、`win32_app.c:25–145` | 部分／替代；CPU pick 存在。Stocking target 的 right/up pixel projection 對固定姿態的 orthographic camera，與 ray-plane intersection 的 world displacement 數學等價；depth offset 亦保留相同公式。native world matrix 為 identity，因此不需要額外 body quaternion conversion。仍未完整保留 triangle barycentric surface anchor：GPU solver 使用最大 barycentric 權重頂點作 drag index。 |
| `14.7` legPatch / risePatch weights | `stitch.c:325–382`、`cloth_cs.hlsl:72–110, 359–542` | 部分對應；rise BFS + shared reps 存在；ordinary patch 在 GPU 以固定 stencil 生成 weights。 |
| `14.7` spring/damping/coupling | `renderer_draw.c:31–114`、`cloth_cs.hlsl:359–542` | 部分／替代；相似常數，但改成 GPU gather/ping-pong，狀態更新順序不同。 |
| `14.7` radial own/peer collision | `geometry.c:577–662`、`cloth_cs.hlsl:116–172, 359–542` | 有對應；離散 row/radial interpolation 與 padding .005/.010。 |
| `14.7` face-interior correction | `cloth_cs.hlsl:175–353`、`renderer_draw.c:31–89`、`shadercheck.c:467–1191` | 已按 HTML 的五個 samples 與 face traversal order 原地更新；renderer 以三輪 face pass + node projection dispatch 保留最多三輪、early exit 與每輪末 node projection。每輪 face dispatch 僅一個有效 invocation，避免 shared-vertex UAV write race。普通 spring path 仍 ping-pong。 |
| `14.7` strain attribute / load strain | `stocking.hlsl:86–128, 203–260` | 部分／替代；VS 用 neighbor directional elongation 即時算值；沒有 reference 的 area ratio + axial ratio + load weight 寫回 strain buffer。 |
| `14.7` reflex pose / body balance | 本次範圍未找到相應 runtime solver | 未見實作。 |
| `14.7` contact skin deformation | `solid.hlsl` 是靜態 skin lighting/shading | 未見 reference 的動態 contact-skin geometry/state 更新。 |
| `14.8` fitted skirt rest mesh | `geometry.c:1142–1498` | 有對應；依 hull/fold/waist fit 建 rest mesh。 |
| `14.8` low-res drape + high-res render map | `skirt.c:903–991` | 有對應；162×19 solver 對應 577×37 render mesh，每 vertex 四 node weights。 |
| `14.8` Verlet/PBD constraints | `skirt.c:758–902, 934–957` | 有對應；1/90 s、三輪、奇數輪反向，link type/stiffness 具體可定位。 |
| `14.8` wind | `skirt.c:717–757`、`758–902` | 有對應；使用確定性週期 gust 模型，主迴圈 strength=1。 |
| `14.8` dressHull contact deposit | `skirt.c:234–299, 1211–1250` | 部分／替代；不是從 GPU physics particles deposit，而是 drag segment 5 samples。 |
| `14.8` pinch/panel separation/flush | `skirt.c:387–456, 665–716, 1126–1250` | 有對應；包含六輪 panel spacing 與 dirty flush。 |
| `14.9` orthographic camera | `renderer.c:117–223`、`renderer_pick.c:20–33, 66–112`、`win32_app.c:102–106` | 有對應；yaw 不限制累積；pitch 共用 `silk_renderer_clamp_camera_pitch()`，限制 ±89.9°，距 ±90° look-at pole 保留 0.1°，非有限值回到 0。 |
| `14.9` camera right/up pan | `renderer.c:162–194`、`win32_app.c:122–172` | 有對應；右鍵 pan 沿 camera basis。 |
| `14.9` transparent leg render-order by yaw | `geometry.c:2812–2894`、`scene.c:10–72`、`renderer_draw.c:236–362`、`tests/geometry_test.c:224–396` | 已補齊 per-leg 排序；scene 建立時記錄兩段連續且三角形對齊的 index ranges，scene completeness 與 geometry test 驗證分割及頂點歸屬；renderer 依 HTML 同一 yaw 判斷式遠側先、近側後。 |
| `4.4/9.6/14.9` transparent DoubleSide back/front passes | `renderer.c:797–844, 1300–1301`、`renderer_draw.c:115–146, 236–362`、`stocking.hlsl:116–127, 203–259` | 已補齊每腿 back/front two-pass；每腿依序使用 `CULL_FRONT`、`CULL_BACK` rasterizer states，保留既有 alpha blend、LESS_EQUAL depth test 與 no-depth-write。pixel shader 依視線方向翻轉 `normal_light`，不需更改 HLSL ABI。仍未做實機多角度透明畫面比對，且不是 per-triangle sorting／OIT。 |
| `14.10` main/fixed-step order | `main.c:5–126`、`renderer_draw.c:31–114, 236–362`、`skirt.c:1211–1250` | 部分／替代；CPU skirt update 先於 GPU stocking compute；其 contact 用 drag path proxy。 |
| `14.11` CPU/GPU and multithreading | `jobs.c`、`scene.c`、`skirt.c:665–716`、`renderer.c`、`renderer_draw.c` | 有 CPU job pool、GPU compute 與 immediate context；未使用 D3D command lists/deferred contexts。 |
| `14.12` excluded settings/music/glove/tear/repair | `main.c`、`win32_app.c`、`renderer*.c`、`resources.c` | 在本次執行時範圍未見 audio/settings/glove/tear/repair pipeline；drag 功能仍存在。 |

Shader build-time compilation 的官方依據：Microsoft Learn, [Compiling Shaders](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-part1)，明確說明可在 build time 將 `.hlsl` 編譯成 `.cso`，再將 bytecode 傳入 `ID3D11Device::CreateVertexShader` 等 API 建立 shader object。此處使用 D3DCompiler `D3DCompileFromFile` 取代範例中的 FXC build integration，輸出仍是供 D3D11 runtime 建立 shader object 的 compiled bytecode。

## 13. 尚未由本文件證明的事項

1. **畫面等價**：per-leg yaw ordering 與 DoubleSide back/front pass 已依 HTML draw semantics 實作；但沒有逐相機角度截圖比對，material coverage、pile density、hem shadow、close-up texture quality 與兩個面向的實際 alpha 疊色仍未驗證。
2. **物理等價**：新增 WARP regression 比對合成多重重疊 face samples 的 serial correction position／velocity，並檢查 release damping base equation；仍未對真實 pose 每個 1/90 s state 做 reference/native position、velocity、contact field、normal、stretch、render vertex numerical diff。也未以目標 GPU 重拍 `test11_3.png` 的相同相機與拖曳軌跡。
3. **效能最大化**：演算法結構已把單 lane face traversal 改成 vertex-disjoint wavefront、把 projection dispatch 限縮至 patch rectangle、把 final velocity clamp 合併進第三次 projection，並跨兩個 half-steps 重用 patch weights。本次再新增 compile-time CPU QPC／D3D11 timestamp profiler，能將 CPU submit 與 GPU timestamp interval 分開觀察；但新增量測工具不等於已取得目標 GPU 實測結果。wave barriers、groupshared reduction、cache／bank 行為、GPU bandwidth、frame time 與 FPS 仍待目標硬體執行後確認，不能宣稱效能已達最大化。
4. **UCRT／獨立執行**：Windows UCRT64 Actions [#774](https://github.com/einekuhmachtmuh/silk/actions/runs/49701536841) 在 source commit `3b909ef82c2b21481762237c83773568b1735184` 通過 format、`scripts/build.sh release`、13 個 FXC O3 entrypoints、WARP regressions、C tests、`make verify` 及 package；但因 workflow 的 incremental-shader check 仍期待 11 個 entrypoints，該 run 最後只在此計數檢查失敗（實際收到 13）。CI 預期數已更新為 13，Windows UCRT64 Actions [#775](https://github.com/einekuhmachtmuh/silk/actions/runs/49701922195) 對 formatter commit `5f71dc5ee2429cd340b59ebfccd23b23a471baf1` 全程成功：style、release build/package、三段 incremental-shader regression、portable artifact upload 均為 success。`make verify` 輸出 `No MinGW/MSYS2 runtime DLL imports detected.`，執行檔仍正常依賴 Windows API、D3D11 與 D3DCompiler 等系統元件。
5. **完整例外／錯誤覆蓋**：已看到多數核心 D3D/WIC/scene errors 的記錄路徑，但仍有 Win32 API 詳細錯誤、geometry 局部失敗傳遞及全面 data validation 的缺口。

## 14. Source index

以下程式碼連結固定至本次通過 UCRT64 CI 的 source commit `5f71dc5ee2429cd340b59ebfccd23b23a471baf1`；尚會隨本分支更新的文件連結使用 branch 路徑。

- [app.h](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/app.h)
- [silk_types.h](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/silk_types.h)
- [renderer_pick.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/renderer_pick.c)
- [debug.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/debug.h)
- [debug.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/debug.c)
- [geometry_test.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/tests/geometry_test.c)
- [resource.h](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/resource.h)
- [scene_internal.h](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/scene_internal.h)
- [main.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/main.c)
- [win32_app.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/win32_app.c)
- [scene.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/scene.c)
- [jobs.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/jobs.c)
- [geometry.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/geometry.c)
- [stitch.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/stitch.c)
- [skirt.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/skirt.c)
- [renderer.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/renderer.c)（stocking rasterizer states 與 release handling）
- [renderer.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer.h)
- [renderer_draw.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c)（stocking back/front passes 與 frame draw）
- [renderer_pick.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/renderer_pick.c)
- [resources.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/resources.c)
- [wool.c](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/src/wool.c)
- [cloth_cs.hlsl](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl)
- [shadercheck.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tools/shadercheck.c)（radial collider 與 face-contact WARP regressions）
- [stocking.hlsl](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/shaders/stocking.hlsl)
- [solid.hlsl](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/shaders/solid.hlsl)
- [skirt.hlsl](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/shaders/skirt.hlsl)
- [Makefile](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/Makefile)
- [SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)
- [NAMING_CONVENTIONS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md)
- [GITHUB_MARKDOWN_LATEX_RULES.txt](https://github.com/einekuhmachtmuh/silk/blob/5f71dc5ee2429cd340b59ebfccd23b23a471baf1/docs/GITHUB_MARKDOWN_LATEX_RULES.txt)
