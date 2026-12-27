# Native D3D11 專案工作狀態

更新日期：2026-12-23
工作分支：native-d3d11-stable-0.0
目前 source commit：[43c765b1138460577237acfbc4c61386462268b7](https://github.com/einekuhmachtmuh/silk/commit/43c765b1138460577237acfbc4c61386462268b7)（hosiery dye／detail response visual-fit candidate）；最新 branch HEAD 為使用者上傳 logs／截圖的 [6d473c7f9765131efb4290b8716d655d69362f01](https://github.com/einekuhmachtmuh/silk/commit/6d473c7f9765131efb4290b8716d655d69362f01)。

最新人工 compile log：[tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/compile.log)，blob 6705e27b399c4efb413d744f7380e863f1a44d4d：3,388,966 assertions；113-step serial／parallel stocking-to-skirt trajectory matched；jobs／wool tests；Win32 input 17/17；Debug／Release builds；19 個 SM5.0 shader entries；package／PE audit 顯示 app 無 D3DCompiler dependency、無 MSYS2／MinGW runtime imports，shader checker 未打包。這是使用者最新人工紀錄。

最新人工 Debug runtime log：[tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/debug.log)，blob 1187de5251f01b9824e042e21cc231d1b005afea：D3D11 FL 11_1、3,761 frames、33 CPU metrics、11 GPU metrics、4 dropped GPU samples、0 query errors、正常 shutdown。GPU scene_draw scope avg 39.7310 ms；hosiery left／right scopes avg 2.1696／4.3085 ms。這些是各自 GPU query scopes，不可相加成 frame time，也不是視覺品質指標。

最新實機圖：[debug3 近距](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/test_general_debug3.png)，blob 85794b681b1634c27c42499e96325f4fd6b624d9；[debug4 遠距](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/test_general_debug4.png)，blob dffc2607f07ef0bf576b47497215aae8009b0959。兩圖是上一輪 HLSL global gains 修改後的 runtime output。近景仍可見規律細紋；遠景較平滑、偏中性深灰，膝部有局部亮區。白色 diagnostic background 與未固定拍攝條件限制其與實物照片的比較。

本輪工作只更新 rendering-model 設計文件與驗收狀態，沒有修改 HLSL／C source 或 renderer。下一個 shader 切片是 lane-specific amplitude 與 footprint mean/variance aggregation；目前不宣稱已實作或通過驗收。目標 PNG 本輪能核實 Git blob／檔案大小，但未能將完整 4.69 MB PNG payload 傳入影像檢視工具；詳細說明見 LAST_WORK_REPORT.md。之前對使用者上傳 WebP 副本的觀察仍可參考，但不冒稱本輪完成 PNG 局部放大檢視。

文件職責：本文件為 current-state 摘要；日期化影響檢查見 WORK_LOG.md；本輪完整變更與驗證界線見 LAST_WORK_REPORT.md。

## 本輪實作 checkpoint（2026-12-23：parallel skirt bounds reductions）

### 選擇依據與起始 baseline

- 本輪開始 branch HEAD：409f1704920bdacec1f5cf70e74f6e4b5e751ee4；最後 source baseline：8536ac5734963a361207e1ed493da3962e0379c2。其間六個 commits 只更新 docs 與人工 logs，無 source 變更。
- 修改前 compile log blob ddb76ea56c1a19ccac80d3cbd214b8e81d6e9c8d：3,388,956 assertions、113-step trajectory match、jobs／wool PASS、Win32 17/17、Debug／Release build、19 個 SM5.0 entries 與 package／PE audit PASS。
- 修改前 Debug log blob 2bef558a654b66cb478117b1bc2a50f4f6cd0b48：D3D11 FL 11_1、665 frames、29 CPU metrics、11 GPU metrics、4 dropped、0 errors、正常 shutdown。
- Bounds scopes：outer skirt.render_flush.bounds n=664、avg 0.7582 ms；hem-facing skirt.hem_facing.bounds n=665、avg 0.9178 ms。這是選擇 reduction hot path 的依據，並非本輪修改後量測。

### Source／test 修改

- src/skirt.c commit cf4f0c256a4810290c6d4e1c1eb91c2646fb5705：silk_skirt_build_mesh_bounds 改為兩階段 silk_jobs_parallel_for。第一階段各 range 累積 AABB min/max，join 後合併並計算原 double midpoint／float center；第二階段以 stored float center 計算 per-range maximum squared distance，join 後合併並沿用 sqrt、float conversion、nextafterf outward rounding。
- Grain size 1,024；stack partial array 以最大 hem-facing mesh 25,965 vertices 為界。每個 range 只寫自己的 partial slot；同步 join 完成後才合併或進入下一階段。無 worker pool／enqueue fallback 仍由 caller thread 執行。
- tests/math_test.c commit 19e017f05af012edc8db0b50270a0cdcd1d0f4aa：在八步 near-limit skirt drag／flush regression 內，分別以 serial reference 重新計算並逐值核對 outer／hem-facing mesh 的 bounds center 與 radius；原有 geometry、normal、UV、sphere containment、hem order checks 保留。

### 遞迴影響與驗證界線

- 已盤點 bounds helper 的所有呼叫點：hem-facing initial build、hem-facing update、outer render-mesh flush；固定 mesh 頂點數均不超過 partial array 上限。
- Partial array 是 stack-owned；job callback 的 range writes 不重疊，parallel_for synchronous join 保證 callback 不會在 stack context 釋放後繼續執行。AABB reduction 與 radius reduction 間有明確資料相依屏障。沒有新增 atomic、shared concurrent write、persistent allocation 或 nested jobs dispatch。
- 保留 finite validation、AABB midpoint 定義、radius 使用 stored float center、sqrt 與 outward rounding；只更新 derived bounds fields。未改 positions／normals／indices／UV、collision／solver／fixed-step、contact、dirty lifecycle、flush order、GPU ownership、HLSL／CSO／ABI、camera／input 或 authoritative silk.html。
- 未新增 Debug timer labels。沒有修改 IMPLEMENT_PLAN.md，其 §8.2／§8.5 已涵蓋 profile-first 與 disjoint synchronous CPU parallelism。
- 已同步 IMPLEMENT_DETAIL.md §5.6、SILK_REF.md §14.17、WORK_LOG.md §40 與本份報告；人工 compile/debug logs 未覆寫。
- 新 source／test 尚未在目標 Windows/UCRT64 執行；不能把前述 baseline PASS 或使用者提供的修改前畫面當成 post-change acceptance。沒有 post-change timing，不宣稱加速。

### 下一個驗收 gate

1. 目標 Windows/UCRT64 執行 scripts/build.sh debug；確認完整 math／jobs／wool／Win32 regressions、新增兩個 serial bounds comparisons 與八步 near-limit fixture。
2. 執行 scripts/build.sh release；確認 app／CSO build、19 個 SM5.0 entries、package／PE audit。
3. D3D11 FL 11_1 Debug／Release 實機確認 outer／hem-facing geometry、bounds、正常畫面與 shutdown。
4. 以同一 scene／camera／drag／release-settling workload 比較 skirt.render_flush.bounds 與 skirt.hem_facing.bounds 的新 distribution 和修改前 baseline。CPU scopes 不作完整 frame／FPS 或 GPU time 結論。


## 本輪實作 checkpoint（2026-12-23：collision hull vertical-coordinate reuse）

### 選擇依據與起始 baseline

- 起始 source commit：`11ffd6e46176cf155b2cf5b050afcafdefa13ecf`；起始 branch HEAD：`cbb7e46b73b2baff8a78b7d769c081a7ccfd3ecc`。後續七個 commits 只更新 docs 與人工 logs，沒有 source 變更；最新 logs 因而涵蓋 conditional-sqrt source，但不涵蓋本輪 source。
- `skirt.panel_separation.columns` n=1,305、avg 2.6815 ms；parent `skirt.render_flush.panel_separation` avg 2.7710 ms。Parent 包含 children，不可相加。現有 profile 沒有 collision-sampler 細分 metric。
- 起始 compile log blob `2433e0be57df9f5ef76a6bf7450ba4a797b097f2`；Debug runtime log blob `f689b8aca356a3bc5c51cb27719a5dba542a790b`。其驗證細節見本文件上方及 `LAST_WORK_REPORT.md`。
- 使用者回報 Debug／Release 最新畫面正常；只作為本輪修改前的視覺 baseline。

### Source change

- Source commit：`8536ac5734963a361207e1ed493da3962e0379c2`，修改 `src/skirt.c`。
- `silk_skirt_collision_hull_broadphase_radius` 回傳 radius bound 時，亦回傳已 clamp 的 `sample_row` 與 `vertical_fraction`；render vertex 與 simulation node collision candidate 直接重用這組值。
- 新增 private `silk_skirt_sample_collision_hull_at_vertical`；public `silk_skirt_sample_collision_hull` signature 不變並保留 wrapper 計算。Exact `atan2`、angular mapping、四角 support、bilinear interpolation、contact／padding 與 projection predicate 不變。
- 此 slice 只避免 exact candidate path 重做相同的 y normalization／clamp／floor；沒有宣稱量測到收益。

### 遞迴影響與驗證界線

- Public header／struct／ABI、collision hull storage、contact updates、solver／fixed-step、worker partition／join、dirty ownership、render flush stage order、GPU upload／renderer ownership、HLSL／CSO、build scripts 與 authoritative `silk.html` 均未變更。
- Public sampler tests、serial／parallel trajectory regression 與八步 near-limit `silk_test_skirt_direct_drag` fixture 未修改；應在新 source revision 後重跑。
- Source、`IMPLEMENT_DETAIL.md` §5.5、`SILK_REF.md` §14.17、`WORK_LOG.md` §39 與本報告已 read-back。沒有覆寫 `tests/compile.log`／`tests/debug.log`，因尚無本 source 後的目標機器結果。
- 沒有執行本輪 source 後 `scripts/build.sh debug`、完整 regression、`scripts/build.sh release`、19 個 SM5.0 shader rebuild、package／PE audit、D3D11 FL 11_1 runtime、視覺驗收或新 timing；不能標示 compile／regression／visual PASS。

### 下一個驗收 gate

目標 Windows/UCRT64 執行 `scripts/build.sh debug` 與 `scripts/build.sh release`。Debug 必須確認 math／jobs／wool／Win32 tests、113-step serial／parallel trajectory 與八步 near-limit skirt drag fixture；Release 必須重新確認 19 個 SM5.0 entries、package 與 PE imports。之後用相同 scene／camera／drag／release-settling workload 比較 `skirt.panel_separation.columns` QPC distribution，並檢查 Debug／Release 實機 geometry、normals、bounds、hem order 與 shutdown。沒有 post-change 數據前不宣稱 measurable speedup。

## 本輪實作 checkpoint（2026-12-23：render-column collision sqrt gating）

### 選擇依據與起始 baseline

- 起始 source：`204361c73c6f9f9d3861c166791e98734eea678c`；最新 tests log 之前後續 commits 只更新文件及人工 logs，沒有 source 改動。
- Debug profile 的 `skirt.panel_separation.columns` n=507、平均 2.4964 ms；parent `skirt.render_flush.panel_separation` 平均 2.5843 ms。該 columns scope 包含 synchronous jobs dispatch／join 及 per-column transform；parent 包含 child，不能相加。
- Compile log 記錄 3,388,956 assertions、113 fixed-step serial／parallel trajectory matched、jobs／wool tests、Win32 input 17/17；Debug／Release builds、19 個 SM5.0 entries 與 package／PE audit 均有成功紀錄。這些是本切片修改前基線，不覆蓋新 source。
- 使用者回報最新 Debug／Release 畫面正常；屬本切片修改前視覺 smoke baseline。

### Source change

- `src/skirt.c` commit `11ffd6e46176cf155b2cf5b050afcafdefa13ecf`：`silk_skirt_collide_render_vertex` 在 broadphase 候選通過後，保留 exact collision-hull sampler；先以 squared target radius 加 32·DBL_EPSILON 相對邊界帶判斷是否可能 projection，只有 inside／near-boundary 時才計算 sqrt。
- 最終 projection 仍使用原本 `radial < target_radius && radial > 1.0e-6` 條件及相同 scale／coordinate update。沒有跳過 exact `atan2`／bilinear sample；實際 sqrt skip 數量與時間收益未測。

### 遞迴影響與驗證界線

- broadphase、row-max／contact cache、exact hull interpolation、padding、degeneracy threshold、finite-output guard、column job partition／disjoint write／synchronous join、render flush ordering 與 dirty lifecycle 均保留。
- 沒有更改 public API／struct、heap ownership、solver／contact／fixed-step、stocking、camera／input、renderer／GPU ownership、HLSL／CSO／ABI、build scripts、test source 或 `silk.html`。既有 `silk_test_skirt_direct_drag` 八步 fixture 提供幾何 invariants coverage，但新 source revision 尚未執行。
- 已同步 `IMPLEMENT_DETAIL.md` §5.5、`SILK_REF.md` §14.17、`WORK_LOG.md` 與 `LAST_WORK_REPORT.md`；不修改 `IMPLEMENT_PLAN.md`，因 §§8.2–8.5 已涵蓋這類 profile-driven CPU arithmetic optimization。
- 本環境未執行本切片後 Debug regression／Win32 replay、Release build／PE audit、D3D11 FL 11_1 runtime、實機畫面或新的 timing；compile／regression／visual／performance 均 pending。未修改 tests logs 以免混淆驗收 revision。

## 下一個驗收 gate

在目標 Windows/UCRT64 執行 `scripts/build.sh debug` 及 `scripts/build.sh release`；Debug 需確認完整 regression targets 和現有 direct-skirt drag fixture。之後以相同 drag／release-settling sequence 檢查 FL 11_1 畫面與 shutdown，並對比 `skirt.panel_separation.columns` 同條件的 before／after measurements。沒有新量測前不宣稱收益。

## 本輪實作 checkpoint（2026-12-23：hem-facing per-vertex vector magnitude）

### 選擇依據與起始基線

- 起始 branch HEAD：`242032a276bb3ba4acb9531fee04641e3509aa6a`。相對上一個 source commit `a13408ed736308166eeb990ef3f47ab91344ce1b` 的六個後續 commits 僅更新文件及人工測試 logs，沒有改動 `src/skirt.c`；故本輪 profile 可用來選擇這次 source hot path。
- `tests/debug.log` blob `381dc3f930a6244fd4ec49266fd813a25a2ac95c`：D3D11 Feature Level 11_1、1,377 frames、29 CPU metrics、11 GPU metrics、4 dropped queries、0 GPU query errors，正常 shutdown。Hem-facing parent n=1,373、平均 3.8476 ms；children：row setup 0.0018 ms、vertices 1.4559 ms、normals 1.5487 ms、seam 0.0025 ms、bounds 0.8365 ms。Parent／children 巢狀，不可相加。
- `tests/compile.log` blob `3d99409c4ccdd75585a6ca62bee51493801bdb20`：Debug math／profile／geometry／skirt suite 3,388,956 assertions PASS；native serial／parallel stocking-to-skirt trajectory 113 steps matched；jobs／wool PASS；Win32 input 17/17；Debug／Release app build、19 個 SM5.0 entrypoints 與 package／PE audit PASS。這些 logs 驗證上一個 source revision `a13408e`，不覆蓋本輪新的 arithmetic change。

### Source change

- `src/skirt.c` commit `204361c73c6f9f9d3861c166791e98734eea678c`：`silk_skirt_update_hem_facing_range` 將每個 hem-facing vertex 的 radial、normal、tangent length 從總計五次 `hypot` 改為三組 double squared magnitude 加各一次 `sqrt`。固定 mesh 有 25,965 vertices；完整 dirty flush 最多省去 129,825 次 `hypot` 呼叫（這是 source operation count，不是量測到的時間收益）。
- Position／normal attributes 是經 finite validation 的 float；hem row interpolation fraction 在 [0,1]，`center_z` 由 hull validation 限定為有限固定常數。此固定 mesh domain 的平方值遠低於 `DBL_MAX`；新路徑保留 squared magnitude 與結果 finite checks。
- 零長度 fallback、turn／inset／drop／point／UV 公式與 worker output ownership 不變。nested `hypot` 與 squared-sum／`sqrt` 的 double rounding 可能在末位不同，不宣稱 bitwise identity。

### 遞迴影響與驗證界線

- 修改只位於 hem-facing derived geometry per-vertex range；不改 row descriptors、mesh topology／indices、normal accumulation／seam／bounds、edge-shadow、dirty state、flush stage order、synchronous jobs join、solver／contact／fixed-step、camera／input、renderer／GPU ownership、HLSL／CSO／ABI、build scripts 或 authoritative `silk.html`。沒有改 tests/math_test.c；既有八步 near-limit drag regression 已覆蓋 finite outer／hem-facing geometry、zero-or-unit normals、bounds containment、UV row consistency 與 positive cyclic hem ordering。
- 已 read-back source／文件並靜態核對原五次 `hypot` 的對應三組 squared-sum／`sqrt`、finite checks、零長度 fallback、結果寫入及 flush ordering。未執行目標 Windows/UCRT build、完整 Debug regression、Release build、SM5 compilation 或 Feature Level 11_1 runtime；因此 compile／regression／visual／new timing 均 pending，不宣稱效能改善。
- 使用者回報的 Debug／Release 畫面正常屬本輪 source 修改前基線。下一 gate：目標 Windows/UCRT 執行 `scripts/build.sh debug`（含完整 `make test`）及 `scripts/build.sh release`；再用相同 skirt drag／release-settling 操作確認畫面與 shutdown，並比較 `skirt.hem_facing.vertices` child metric。

## 本輪實作 checkpoint（2026-12-23：skirt panel-separation radial hot path）

### 選擇依據與當前基線

- 最新修改前人工 `tests/debug.log` blob：`e7edc7bdee37d9c5efd15dc251bc29a7130cdbe2`；D3D11 Feature Level 11_1、733 frames、25 CPU metrics、11 GPU metrics、GPU query errors 0、dropped samples 4。
- `skirt.render_flush.panel_separation` n=732、平均 2.7199 ms、最大 8.1899 ms；此為尚未拆分 child 的 parent measurement。其他 stage：mapping 0.8032 ms、normals 1.3237 ms、bounds 0.8440 ms、hem-facing 4.2063 ms。Parent／children scopes 不得相加。
- 最新修改前人工 `tests/compile.log` blob：`0f5cb819ee7b23ceb34b316e213b5e736e51e8e2`；Debug math suite 3,388,956 assertions、serial／parallel trajectory 113 steps matched、jobs／wool tests PASS、Win32 input 17/17；Debug／Release build、19 個 SM5.0 entrypoints 與 PE/package audit 均記錄成功。這份 log 已涵蓋前一輪 normal／bounds source 與 regression，但早於本 checkpoint 的 panel radial changes。

### Source changes

- `src/skirt.c` commit `a13408ed736308166eeb990ef3f47ab91344ce1b`：panel column transform 將 per-vertex `hypot` 改為 double squared radial magnitude 加 `sqrt`；collision candidate 重用 broadphase 已驗證的 `radius_squared`。Exact sample／projection、`1.0e-6` degeneracy threshold、fallback 與 finite guards 保留。
- 新增 Debug-only `skirt.panel_separation.angle_setup`、`pairwise`、`pava`、`columns` 四個 child metrics。原 `skirt.render_flush.panel_separation` parent 保留；目前 log 有 25 個 CPU labels，加四個後預計 29，低於 32-slot capacity。Release timers 仍由 no-op macros compile out。
- 已更新 `IMPLEMENT_DETAIL.md` §5.6、`SILK_REF.md` §14.17 與 `WORK_LOG.md`；總體 `IMPLEMENT_PLAN.md` 的 profiling-first／safe CPU parallelism 原則已涵蓋本切片，無需更動。

### 遞迴影響與驗證界線

- Column workers 仍寫入互不重疊的 columns，`silk_jobs_parallel_for` synchronous join、partition、grain 與 owner lifetime 未改；六輪 pairwise relaxation、PAVA、seam restore、twist、collision 與 flush stage order 未改。
- 固定 skirt domain 的 inputs 為 finite float，centre Z 為有限常數，squared values 遠低於 double overflow；`sqrt` 與 `hypot` 可能有末位 rounding 差異，不宣稱 bitwise identity。
- 最新 logs 驗證上一輪 normal／bounds source，但不覆蓋本次 panel radial／timer source。此環境未執行 Windows/UCRT build、完整 regression、SM5 compilation 或 FL 11_1 runtime。使用者回報的 Debug／Release 正常畫面屬於本次 source commit 前基線。
- 因此本切片目前為 source／static-review complete，compile／regression／visual／new timing 均 pending；不宣稱有實測效能提升。

### 下一 gate

在目標 Windows/UCRT 執行 `scripts/build.sh debug`（完整 `make test`）與 `scripts/build.sh release`；再以相同操作執行 FL 11_1 Debug runtime，核對畫面及新四組 `skirt.panel_separation.*` metrics。若 CPU metric total 超過 32，先停止新增 label 並回查 metric capacity；parent／children 不可相加。
## 前一輪 checkpoint（2026-12-23：skirt normal／bounds magnitude）

### 選擇依據與既有基線

- 最新可用人工 Debug log 記錄 FL 11_1、749 frames、25 CPU metrics、11 GPU metrics、GPU query errors 0、dropped samples 4。
- Hem-facing 子階段平均值：row_setup 0.0019 ms、vertices 1.6219 ms、normals 2.0556 ms、seam 0.0028 ms、bounds 1.3807 ms；parent hem_facing 5.0660 ms。children 平均值中 normals 最大、bounds 次之，因此依序選作兩個 CPU hot-path candidates。Parent 與 children 巢狀，不可相加。
- 最新可用人工 compile log 記錄 Debug／Release build、19 個 SM5.0 entrypoints、math 3,367,606 assertions、native serial／parallel trajectory 113 steps matched、Win32 input 17/17、package／PE audit PASS。該 log 是本輪 source／test 修改前的結果，不能代表本輪 build 或 regression 已通過。

### Source 與 regression 變更

- `src/skirt.c::silk_skirt_build_mesh_normals`：保留 indexed triangle traversal、double-precision face cross products、原 index 順序的 area-weighted accumulation、原 `1.0e-20` normalize threshold、zero-normal fallback、輸出與 finite checks；只把 per-vertex nested `hypot` 改為 squared magnitude 加一次 `sqrt`。
- `src/skirt.c::silk_skirt_build_mesh_bounds`：保留 AABB min/max、center midpoint、finite／FLT_MAX checks 與 float radius outward rounding；第二遍改成最大 squared distance reduction，最後只做一次 `sqrt`。
- Normal／bounds helpers 的呼叫者都是 skirt 自有 fixed-grid meshes。Normal builder 最大 topology 為 hem-facing 152,064 indices／50,688 triangles；座標為 finite float，accumulation 使用 double，此固定範圍下平方值遠低於 double overflow。
- `tests/math_test.c::silk_test_skirt_direct_drag`：在八步 near-limit drag／flush 後，逐一確認 outer／hem-facing normals 為 exact zero vector 或 unit length（tolerance 1.0e-5），並確認所有 vertices 均落於對應 bounding sphere（test tolerance 1.0e-6）。原有 finite geometry／UV、row UV-v 及 cyclic hem-order checks 保留。
- Source commits：normal `203b66fc658bff6d5693ac1f5e47f95cac757f9d`、bounds `47d1cce0ee1f12407bd1180512b3fbe0d4e75156`。Test commits：normal `bffbfc7b88c27ffe6199ddd37261e4a4587eee31`、bounds `8db65072713e19ead190c8addf27e159e07efe23`。

### 遞迴影響與驗證界線

- 已回讀 normal／bounds helpers 的全部 call sites；未套用至 stocking／skin 或 arbitrary imported meshes。
- Normal face-cross formula、triangle/index accumulation order、zero fallback／threshold、AABB center 定義與 nextafterf outward rounding 保留。Nested hypot 與 squared sum／sqrt 的 double rounding 可能不同，因此不宣稱 bitwise identity。
- Flush 次序仍是 mapping → panel separation → outer normals → normal seam → outer bounds → hem-facing normals／seam／bounds → edge profile；dirty clear 與 fail-fast error path 未改。
- 沒有改動 mesh topology／index、solver／contact／fixed-step、renderer／GPU uploads、HLSL／CSO／ABI、camera／input、build scripts 或 silk.html。沒有重新量測 Debug／GPU timing。
- GitHub read-back 已確認 source／test／docs commits；未取得本輪修改後的 Windows/UCRT build、完整 Debug regression、Release shader build 或 D3D11 runtime。Branch 沒有可用 GitHub Actions workflow run。
- 使用者回報的正常 Debug／Release 畫面與人工 logs 都早於本輪 source／test 修改；不得轉作本輪驗收證據。沒有本輪新 timing，不能宣稱有毫秒數或 FPS 改善。

### 下一 gate

在目標 Windows／UCRT 主機執行 `scripts/build.sh debug`（完整 `make test`）及 `scripts/build.sh release`；確認 normal invariants、bounds containment 與全部既有 regression，再作 FL 11_1 runtime／畫面驗收。以相同 camera／scene／drag 操作重收 `skirt.hem_facing.normals` 與 `bounds` metrics，才可判斷實際效能收益並選擇下一個 hot path。

## 前一輪 source checkpoint（2026-12-23：hem-facing row descriptor reuse）

### 修改內容

- `src/skirt.c`：每次 hem-facing rebuild 先依原有 `silk_skirt_get_hem_turn` 建立 45 組 row descriptors，保存 `v`、`inset`、`drop`、lower-row index 與 interpolation fraction；row position 先驗證 finite／non-negative 才轉成 row index。25,965 個 hem-facing vertices 改為唯讀共用所屬 row descriptor，不再各自重算相同 row helper／floor／fraction。
- 每 vertex 的位置／法線插值、radial correction、turn 與 inset/drop offset 公式、UV、輸出 index、parallel range partition 均保持原順序。Row descriptors 由 stack owner 持有；`silk_jobs_parallel_for` 完成 caller／worker ranges 並 join 後才返回，沒有新增 heap state 或跨 frame lifetime。
- `src/skirt.c`：保留原 `skirt.render_flush.hem_facing` parent timer，新增 Debug-only `skirt.hem_facing.row_setup`、`vertices`、`normals`、`seam`、`bounds` 五個子階段 metrics。CPU metric capacity 為 32；修改前 log 有 20 個 labels，增加後仍在容量內。Release timers 仍由 no-op macros compile out。
- `tests/math_test.c`：擴充既有 8-step near-limit direct-skirt drag regression，檢查 hem-facing 全部 positions／normals／UV 有限，且每 row 所有 column 的 UV-v 完全相同。
- `docs/IMPLEMENT_DETAIL.md` 記錄資料重用、synchronous join lifetime、計時 labels 與測試契約；`docs/SILK_REF.md` 更新 stable source line index。

### 修改前量測基線

- 最新 Debug log 記錄 779 frames、11 GPU scopes、20 CPU metrics，GPU query errors 0、dropped samples 4。
- `skirt.render_flush` 平均 10.8179 ms；其中 `hem_facing` 4.7957 ms、`panel_separation` 2.5328 ms、`normals` 1.6189 ms、`bounds` 1.0058 ms。這些是本次 source 修改前的量測；新的 hem-facing 子階段 metrics 尚待實機採樣。
- GPU `scene_draw_gpu` 平均 34.6140 ms，不包含 Present；其 parent 與 base geometry／skin／briefs／skirt／hosiery child intervals 巢狀，不可相加。單項 GPU averages 不能當完整 frame time。
- 最新 `tests/compile.log` 記錄 Debug／Release builds、19 個 SM5.0 entrypoints、math suite 3,315,630 assertions、jobs／wool regression、Win32 input 17/17 及 package／PE audit PASS。這份 log 是修改前結果，不覆蓋本輪新增 C／test source。

### 遞迴影響與驗證界線

- 回讀 source 核對 row descriptors 使用原 helper 與原 double interpolation 計算；所有 output vertices 只讀 descriptor，worker write ranges 仍互不重疊。回讀 `jobs.c` 確認 parallel_for 在返回前等待 batch.pending 歸零，因此 stack rows 不會早於 worker completion 失效。
- 沒有改動 authoritative skirt PBD／stocking solver、contact field、fixed-step transaction、mesh topology／index、rest geometry owner、GPU upload、renderer state、HLSL／CSO／ABI、`silk.html` 或 build scripts。沒有更改人工 `tests/compile.log`／`tests/debug.log`。
- 已將 hem-facing regression 擴充至 dynamic hem mesh，但本輪未執行 Debug regression。工作環境是 Linux x86_64；只有 native Linux GCC，沒有 MinGW-w64 UCRT compiler、Wine、D3DCompiler 或 D3D11 runtime，故無法在此執行專案 Debug／Release build、SM5 compilation 或 FL 11_1 實機測試。
- 尚未證實任何實際毫秒數改善；row reuse 是減少 25,965 次 per-vertex row preparation 至 45 次 per-row preparation 的 source-level 優化，效益須以新 Debug child metrics 驗證。

### 下一 gate

在目標 Windows／UCRT 主機執行 `scripts/build.sh debug` 與 `scripts/build.sh release`；確認新增 hem-facing mesh regression 通過、Release 無 CPU timing calls，並以同一場景操作產生新 `tests/debug.log`。依 `skirt.hem_facing.vertices`、`normals`、`seam`、`bounds` 的新分布決定下一個優化對象。

## 本輪實作 checkpoint（2026-12-23：Debug-only detailed GPU timestamp profiler）

### 已提交 source changes

- `src/renderer.h` commit `ecf5a079a6e1a149938de00eda5a6f515d6ab209`：在 `SILK_DEBUG` 下加入 11 個 GPU scope enum、每個 scope 的 timestamp query pair 與 8-slot query ring state。
- `src/renderer.c` commit `e107649b66110e17205b255273bba8b0c7eebf86`：重構 profiler query slots、初始化／非阻塞回收／統計及 scope markers；commit `63faacc5781e6451ec6c60b1b0a6f34a2a765cac` 移除不再使用的 shadow wrappers，避免 unused-static-function 警告。
- `src/debug.c` commit `14534c55cb13046f477f7e889db995f08dc7d2e7`：GPU metric capacity 由 8 增為 24，容納新 scopes 並保留餘裕。
- `docs/IMPLEMENT_DETAIL.md` commit `cb63bfad716c8574f64ae4c92c5fdbb478ba2b06`：更新 GPU profiler 的 scope、timestamp／disjoint、Release macro 與 COM lifecycle 契約。
- `src/skirt.c` commit `5540fa7848cbce31e22bacd6884b81dedf9383fd`：在既有 render flush stage 邊界加入 7 個 Debug-only QPC timers；不改變 algorithm、stage order、worker partition 或 dirty semantics。
- `src/renderer.c` commit `d029a761fdd7b72e6e4beeee454e7c3a6297f69e`：明確加入 `<stdio.h>`，提供 GPU query 初始化診斷使用的 `snprintf` 宣告，不依賴 transitive include。
- `docs/IMPLEMENT_DETAIL.md` commit `9c7e5625b7e9f8c9163a3ac4ad11cf2459873e6b`：記錄 skirt flush CPU metrics labels 與 Release compile-out 契約。

### GPU scope 與設計

- 保留 parent metrics：`renderer.scene_draw_gpu`、`renderer.yarn_shadow_gpu`。
- 新增 scene sub-scopes：`renderer.base_geometry_gpu`、`renderer.pelvic_skin_gpu`、`renderer.briefs_gpu`、`renderer.skirt_gpu`、`renderer.abdomen_skin_gpu`、`renderer.hosiery_left_gpu`、`renderer.hosiery_right_gpu`。
- 新增 per-leg shadow scopes：`renderer.yarn_shadow_left_gpu`、`renderer.yarn_shadow_right_gpu`。
- 每個有效 frame 仍只有一個 `TIMESTAMP_DISJOINT` interval；8 slots × (1 disjoint + 11 begin/end pairs) = 184 個 query objects。延後至少 3 frames，僅在 renderer immediate-context thread 以 `DONOTFLUSH` 非阻塞輪詢；不 busy-wait、不呼叫 Flush。Parent/child scopes 重疊，不可相加成總時間。Scene timing 不包含 Present；cache hit 不產生假零毫秒 shadow sample。
- 所有 query data、helpers 及 scope calls 僅存在於 `SILK_DEBUG`；Release 的 `SILK_RENDERER_GPU_SCOPE_BEGIN/END` 是 `((void)0)` C macros，struct 與 query owner 均不進入 Release。僅用 D3D11 core query interfaces；不啟用 Debug Layer、不依賴 SDKLayers／`ID3D11InfoQueue`，不新增 D3DCompiler runtime dependency。

### 遞迴影響檢查

- 已回讀 renderer header/source/debug source，核對 11 labels、balanced scope markers、query slot reset／poll／retire、部分初始化失敗釋放、shutdown 先 `ClearState` 再 release query COM objects。
- Draw order、shader、constant-buffer／vertex ABI、blend／depth／rasterizer state、Present placement、shadow dirty/cache gating、CPU solver、camera／pointer 與 build scripts 均未修改。
- Skirt flush 子計時只包住既有函式呼叫；每個階段仍只執行一次並維持原錯誤回傳路徑。CPU timers 由 `SILK_DEBUG_CPU_BEGIN/END` macros 限定於 Debug，Release 展開為 no-op。
- 避免留下已不使用的 static shadow wrappers；保留仍由 scene parent markers 使用的 functions。
- Manual logs 未修改；其 SHA 為 compile `41d9ef23d30bb22a485f77345482559416e5beaf`、debug `526cc06eb783d44ecd0ffdca8c39deb4ee452440`。它們是修改前基線，不得視為本輪 source 驗證。

### 基線效能與驗證界線

- 修改前 Debug log 記錄 542 frames、GPU metrics 2；`renderer.scene_draw_gpu` 平均 24.5476 ms、`renderer.yarn_shadow_gpu` 平均 0.7579 ms、GPU query errors 0、dropped samples 4。這些是舊 profiler／舊 source 的量測，非本輪結果；scene timing 不含 Present。
- 修改前 compile log 記錄 Debug／Release builds、19 個 SM5.0 entrypoints、Debug regressions（math 3,315,630 assertions、jobs、wool、Win32 input 17/17）及 package／PE audits 成功；不包含本輪 source。
- 本工作環境無法執行目標 Windows/UCRT toolchain 與 D3D11 hardware runtime。因此本輪尚未執行 Debug／Release build、make test、SM5 compilation、實機 Debug profiler 收集或 Release image check；不可將上述舊 log 標示為新程式 PASS。

### 下一 gate

在目標 Windows/UCRT 主機依序執行 `scripts/build.sh debug` 與 `scripts/build.sh release`；Debug 自動跑完整 regression，Release 確認 profiler symbols／query calls 完全消失，再以實際 FL 11_1 GPU 操作收集 11 scopes 的新 `tests/debug.log` 並確認畫面仍正常。

## 本輪回退 checkpoint（2026-12-23：hosiery alpha correction rollback）

### 回退內容

- 將 `shaders/hosiery.hlsl` 恢復為基準 blob `8c513db800dc80a35d8c2bc22ebd09f62e2f9d23`；原本的 `thinSheet` stretch-retention alpha conversion 與 stretched-knit alpha contribution 均已恢復。
- 本次前一輪修改涉及的 `docs/D3D_11_1_OPT_GUIDE`、`docs/HOSIERY_DENIER_AND_RENDERING.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/IMPLEMENT_PLAN.md`、`docs/SILK_REF.md` 已精確恢復至基準 commit `09871f51eb54af3201119d18cb168ff9eaa103b7`。
- 前一輪對 `LAST_WORK_REPORT.md`、`WORK_LOG.md`、`WORK_STATUS.md` 所寫的候選根因、修正主張及驗收指示已移除；這三份文件現在只保留本次回退的 current-state／歷史紀錄。
- Rollback commit：`1d256484d595676de9c0adb52db9fdd0380b8114`。回退前的 18 個連續 commits（自 `f868e416963e984ff4cd23c488f6ac0413808552` 起至 `a88ddff86bc15c442d6df76c354f8ce20cc3f44f`）只影響上述 9 個檔案；未 reset 分支，也未撤銷其前的 skirt 工作。

### 驗證界線

- GitHub read-back 確認 shader 內原始 stretch-dependent alpha 公式已恢復；其餘五份設計／參考文件的 blob 與基準 commit 完全相同。
- `tests/compile.log` 與 `tests/debug.log` blob SHA 與回退前一致，沒有修改或重寫人工測試紀錄。
- 本輪未執行 Windows/UCRT Debug／Release build、SM5 shader compilation、regression、D3D11 runtime 或 GPU screenshot。故只確認 source/document rollback，不宣稱實機畫面已恢復。
- 前一輪裙面修改（`b486d5d3a5591615a50432dbea6c4a75eec9ac42`、`d342d8ff2b191419dad234b8e141efdbbaedd97f`）在本次回退基準之前，沒有被撤銷。

### 下一步

先以回退後版本確認褲襪外觀是否回到原先狀態；未取得同場景、同相機與同光照的實機比較前，不再把 stretch-alpha 解耦當成有效修正，也不以此推定矩形縫隙的根因。

## 本輪實作 checkpoint（2026-12-23：stable branch skirt render-flush recovery）

### 已提交 source changes

- `src/skirt.c`：保留六輪 hem overlap relaxation，將會因局部倒置而產生互相矛盾 bounds 的逐點 clamp 改為 bounded Pool-Adjacent-Violators (PAVA) isotonic projection；hem control-angle minimum gap 為 0.0007 rad。
- `src/skirt.c`：render column radial magnitude 退化時，使用對應 immutable rest render vertex 的 radial magnitude；rest geometry 仍無效時保留 fail-fast。
- `src/skirt.c`：render flush 的 precondition、mapping、panel separation、normals、normal seam、bounds、hem-facing 與 edge-shadow profile 各階段分別輸出 Debug diagnostics。
- `tests/math_test.c`：擴充 `silk_test_skirt_direct_drag`，以強力 target 連續執行 8 個 fixed steps 後強制 flush，檢查所有 render positions／normals finite，以及 hem cyclic angular steps／seam gap 為正。
- Source commits：`b486d5d3a5591615a50432dbea6c4a75eec9ac42`、`d342d8ff2b191419dad234b8e141efdbbaedd97f`。

### 判斷與驗證界線

- Stable 原始碼確實包含舊的六輪分離加逐點 clamp；這是與使用者提供的 failure candidate 相符的 source-level 脆弱點。尚無原始 flush stage evidence，故不能宣稱它已被證明是舊崩潰的唯一根因。
- PAVA 的 0.0007 rad gap 約束 hem control-angle sequence；後續 render rows 會與 waist angles 做高度插值。Regression 檢查最終 mesh cyclic ordering，不宣稱每一列都有相同 minimum gap。
- 已回讀 source／test 並核對變更範圍；沒有執行 build、math test、Win32 replay 或 D3D11 runtime。新增 regression 不能標示 PASS。
- 依使用者要求，完全沒有讀取 `tests/compile.log` 或 `tests/debug.log`；本輪不引用、不判斷其內容或時效。兩份檔案均未修改。

### 下一個 gate

在目標 Windows/UCRT 環境執行 `scripts/build.sh debug`（依專案規格自動執行完整 regression），確認新 stress fixture 通過；再實機重複強力裙面拖拉與 release settling，依新 stage diagnostics 判斷是否仍有其他 flush failure。

## 本輪實作 checkpoint（2026-12-22）

### 已提交 source changes

- 86f63a77889e0f95651869a4539ae6b33d13e6a8：新增 direct outer-skirt drag owner。新增 SilkSkirtDrag／pin API，從 nearest visible BLOCKED＋SKIRT triangle 透過 barycentric 與四節點 mapping 建立 pin set；固定步進在 edge sweep 後、body collision 前投影；Win32 release/cancel/resize/close/main-shutdown 會清除 pin allocation。絲襪 drag owner 與相機控制未共用 state；waistband／hem-facing 保持 blocked。
- ce61164e4d26e4ac433b045644116b3c48159599：將 hosiery specular candidate 從 hand-authored Gaussian strips 改為 provisional anisotropic GGX dielectric reflection；knit／filament／slub／wale 均使用 pixel-footprint resolve。
- 7d2f9bc798ac25d696dbc828b0536c1f2ab825dd：修正 GGX NDF normalization；既有 silkTau=2π，因此分母使用 0.5*silkTau=π。

### 驗證狀態與限制

- 已從 branch head 回讀 source，核對新增 API、fixed-step call graph、pointer dispatch call sites、pin validation／release、main shutdown cleanup 與 shader normalization。tests/math_test.c 已新增 direct-skirt synthetic-hit／pin／release regression；pointer owner regression 亦涵蓋 SKIRT_DRAG。
- tests/win32_input_test.c 本身只是呼叫 silk_win32_run_input_integration_tests() 的 runner；本輪沒有增加 Win32 message replay。Win32 owner lifecycle 的實機驗收仍未完成。
- 本工作環境是 Linux x86_64，沒有 MinGW UCRT cross compiler、Windows SDK／D3DCompiler、D3D11 runtime、dxc 或 glslangValidator。因此沒有執行專案 Debug／Release build、make test、SM5 HLSL compile、CSO regeneration、FL 11_1 runtime 或 GPU image comparison。新增 C regression 目前只是 source 已加入，不能標示 PASS。
- tests/compile.log 與 tests/debug.log 未修改；其既有 PASS 仍只代表歷史 revision 與既有測試範圍，不覆蓋本輪改動。
- F0=0.04、wale/course roughness=0.34/0.48 是 provisional 未校準值；0.966 alpha coverage 仍為 legacy heuristic。尚無真實 120D hosiery 的 BRDF／透射量測，不能宣稱已完成物理光學真實度。

### 下一個 gate

先在目標 Windows／UCRT 主機執行完整 Debug regression 與 Release shader checker；確認 SM5 compilation、Win32 capture loss／resize／close cleanup，再用固定 lighting／exposure／background 做 skirt drag 與 hosiery reference captures。物理校準仍須等待可追溯樣本及量測資料。

## 方向修訂紀錄（2026-12-22：物理真實度優先於 HTML solver parity）

### 決策

- 專案主要目標改為建立更接近真實世界 hosiery 的 interactive simulation：mechanical response、wale／course anisotropy、shear／bending、hysteresis／recovery、body contact／friction／slip、garment geometry 與 optical appearance。
- `silk.html` 保留為 scene／geometry／interaction 起點、legacy behavior audit 與 A/B baseline；其 spring constants、solver update order、scalar stretch、collision approximation、denier-derived alpha 與 hand-authored reflection 不再是物理模型規範。
- 固定 scope 不變：黑色 120D、elastic setting 65、HTML 預設短裙、不移植手／手套／tearing／holes／額外 wardrobe；既有 camera yaw／pitch、右鍵 camera-basis pan、wheel zoom anchor、nearest visible surface picking 與 pointer lifecycle 均為不可回歸互動契約。
- `elastic=65` 只保留為專案設定；未取得該 slider 與材料參數的對應前，不解讀成 elastane percentage、Young's modulus 或 constitutive coefficient。120D 只直接給出 yarn linear density；shell areal density 仍需 yarn length per fabric area。
- 現有 `silk_stocking_step_cpu_reference` 與 `shaders/hosiery.hlsl` 是 legacy baselines，不是已校準的 physical reference。未來 target constitutive model 必須另立 state、materials schema、CPU reference 與 tests；是否採 anisotropic shell／FEM、discrete cloth 或 hybrid，先比較候選與量測，不先假設最終答案。

### 文件修訂

- 新增 `docs/HOSIERY_PHYSICS_ROADMAP.md`：定義機械模型目標、SI／材料欄位、候選模型、drag/contact 分離、optical 分層、實作階段與 acceptance。
- `WORK_PROMPT.txt`：重排權威來源與效能／驗證原則，明定 HTML trajectory parity 不再是預設要求，也不要求上傳大型 capture pairs 才能開始物理模型工作。
- `IMPLEMENT_PLAN.md`：重寫目的、來源優先序、CPU reference 定義、material shader 原則、implementation phases 與驗收矩陣；Stage 5 full HTML oracle 不再阻擋物理／材質模型設計。
- `IMPLEMENT_DETAIL.md`：明定現有 stocking CPU reference 是 legacy solver，更新階段索引並將 HTML V1/V2/V3 captures 定位為 legacy repeatability／compatibility utilities。
- `SILK_REF.md`：明定其為描述性 HTML source audit，不再作為 constitutive model 規範。
- `LAST_WORK_REPORT.md`：以本輪方向修訂、影響檢查及驗證界線完整覆寫。

### 現況與下一個 gate

- 現有 stocking solver 仍為 HTML-derived patch spring model；目前並沒有實物測量支撐的 constitutive coefficients。現有 hosiery HLSL 仍使用 0.966 legacy coverage term 與手工反射項；目前不能宣稱已完成物理材質校準。
- 下一階段先建立 sample metadata／measurement protocol，整理可取得的 yarn construction、course／wale density、stitch length、areal mass、directional tensile／biaxial／shear／bending／cyclic recovery、friction 與受控 optical data；缺少實物數據時先以明確標記的 provisional parameters 做 prototype／sensitivity tests。
- 接著比較 discrete cloth、anisotropic shell／continuum FEM 與必要的 yarn／loop offline/hybrid model；選定後建立 target-model CPU reference，再整合 body contact、friction、drag handle、rise／seam 與 skirt contact。
- HTML ordinary／rise V3 initial + 150-frame summaries仍只代表各自 legacy scenario repeatability；不代表 native equivalence 或 physical validation。原始 JSONL pairs 未提交 repository 的事實仍成立，但不再是新模型研發 blocker。若需 legacy comparator，優先本機 streaming comparison 與 compact diagnostics。
- 既有 camera／pointer regression、D3D11.1／UCRT build／package 限制、CPU/GPU ownership、安全同步與 HLSL performance optimization 文件閘門均保留。

### 驗證界線

- 本輪僅透過 GitHub connector 修改／讀回規格文件；沒有修改或執行 native source、HLSL、HTML app、test harness、build scripts 或 test binaries。
- 沒有執行 Windows/UCRT64 Debug／Release build、math/jobs/wool regression、Win32 runtime replay、D3D11 runtime、real-GPU pixel test 或物理材料測量。
- `tests/compile.log` blob `719fb9f278359bffe9006a879761d7eaa61cffe0` 與 `tests/debug.log` blob `293005da7893718b6d3e8a5f89fb5bc36c4f1bcd` 未修改；其 PASS 只沿用各自記錄的既有測試範圍，不覆蓋本輪文件，也不證明物理真實度。

## 歷史測試紀錄（2026-12-22：V3 ordinary／rise 150-step repeatability）

### 比較結果

- [ordinary_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/ordinary_diff.txt)：Initial state + 150 frames；7,777 numeric fields、91,986,453 numeric values；91,986,453 個數值完全相同；typed-array bitwise-equal 91,929,092 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- [rise_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/rise_diff.txt)：Initial state + 150 frames；7,776 numeric fields、102,961,815 numeric values；102,961,815 個數值完全相同；typed-array bitwise-equal 102,852,741 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- Comparator 的數值相等判斷使用 `Object.is`（並把成對 NaN 視為相同）；typed-array 原始 bytes equality 是另外統計的欄位。兩個統計不可混用，也不能由 bitwise-equal 未達 100% 推論數值有差異。Comparator 未套用 tolerance；兩份摘要均記錄所有數值 exact match。

### 判斷與邊界

- ordinary 與 rise 各自的兩份 V3 captures 已通過 comparator 的 header／scenario／clock／input／topology／per-frame layout 驗證及 150-frame streaming comparison；兩個 scenario 各自達成 HTML capture repeatability gate。
- 這只表示同一 scenario 在 comparator 檢查的 Initial state + 150 frames 內可重複；ordinary 與 rise 不互相比較，也沒有任何 native state 參與比較。它不是 native equivalence、per-field tolerance acceptance 或 Stage 5 freeze。
- `silk_M.html` 仍輸出 `comparisonReady=false`、`tolerances=null`；這是正確狀態，因 comparator 只檢查 HTML capture repeatability，並未建立 accepted golden 或 native tolerance。不得把它們改成 ready／非 null 來代表這次 repeatability PASS。
- GitHub `tests/html_test/` 目前只有兩份 diff 摘要、HTML test page、comparator 與 Chrome launcher，沒有原始 `.jsonl`／`.jsonl.gz` capture pairs。摘要不能重建每一欄的數值，因此本 branch checkout 目前沒有可供 native decoder／comparator 讀取的 HTML golden files，也無法在此重新執行完整 compare。

### 下一個實作閘門

1. 先讓 ordinary 與 rise 的原始 V3 JSONL（或 JSONL.GZ）capture pair 可由 native test environment 讀取；不要以 diff 摘要代替原始資料。
2. 依 V3 header／frame schema 將 HTML initial、stocking／contact／drape／skirt 與 per-step derived-render fields 映射到 native owners，建立 streaming decoder／comparator；明確定義每欄數值語意、單位、精度及容許誤差。
3. 將有實際 HTML golden input 的比較接入 Debug regression，再以同一固定 150-step input 驗證 native 結果。完成前不宣稱 Stage 5 freeze，也不開始 authoritative solver／HLSL optimization。

本次只更新狀態與規格文件，沒有修改 `silk_M.html`、comparator、authoritative `silk.html`、native C／HLSL／CSO／ABI、build scripts 或人工 `tests/compile.log`／`tests/debug.log`。本次沒有重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。

## 最新追加狀態（2026-12-22：V3 static skirt／hem index buffers header correction）

### 直接根因

- 使用者回報 ordinary／rise 都在 V3 header validation 被拒。Comparator 的 validateCapture() 要求 initial.skirtRenderIndex 與 initial.hemFacingIndex，而 silk_M.html::runCapture() 的 initial object 原先未提供這兩欄；它們錯誤地位於每一個 derivedCheckpoint。
- DERIVED_CHECKPOINT_INDICES 是 0–149，因此兩個 static index arrays 被每一步重複序列化 150 次。這不只是 header schema mismatch，也是不必要的輸出資料量。
- Capture UI 的 rawBytes 是 UTF-8 未壓縮 JSONL 大小，storedBytes 是 gzip output 經 FileSystemWritableFileStream 寫出的 byte 數。700–800 MiB 與 400–500 MiB 的差異可由壓縮解釋，不能單憑此差異判定 stream 被截斷；此句記錄的是該次 schema correction 當時的驗證邊界；後續 ordinary／rise V3 repeatability 結果見本文件最前面的最新狀態，原始 capture pairs 仍未提交到 repository。

### Source／comparator 修正

- tests/html_test/silk_M.html source commit 2430c2c23a18c46933608c0ddc7a3470be8e732b，blob 31db9445387dd697cc5efb058cd6bb610987cd73：將 skirtRenderIndex、hemFacingIndex 從每步 derivedCheckpoint 移至 V3 initial header；新增 meta.staticIndexBufferLayout='initial-header-only'。所有每步位置、法線、絲襪／skin render arrays 與 edge-shadow pixels 都保留。Capture UI 明確標示未壓縮 JSONL 與實際 gzip／plain file size，並說明兩者差異是壓縮結果。
- tests/html_test/reference_repeatability.html commit 7f939a4ec53c7e1e39cc300706acc1bac11ef2b1，blob dc08de9f7358ad144d29779ce7b4f4302eef35a9：新增 staticIndexBufferLayout compatibility check；V3 header 驗證 index typed-array 類型、triangle-list 長度及每個 index 小於對應 render position 的 vertex count；若 frame 重複包含 static index buffers，立即回報格式錯誤。
- docs/IMPLEMENT_DETAIL.md §10.3 commit 7fd509fa7e64b5d54127d650e90f461362c2516c，blob b4f65ac719b501d763ed79c6c3b893a7bf2e707b：同步 static index ownership、comparator validation 與 raw/stored byte 定義。

### 影響界線

- 修改僅涉及 test-only reference capture／repeatability comparator 與相應文件。authoritative silk.html、原始 update order、fixed dt、wind clock、150-step input／release trajectory、physics／drape solver、rendering、camera／picking、native C／HLSL／ABI、build/package scripts 與 native runtime 均未更動。
- skirt／hem geometry index buffers 是 immutable topology；從 per-step payload 移至 initial header，不會改變任何每步 vertex positions／normals，也不會減少 150 個 solver steps 或 render-derived samples。
- tests/compile.log 與 tests/debug.log 保留原樣；其人工 native PASS 不涵蓋本輪 HTML 修改。未使用 native-d3d11-foundation 原始碼，因這次缺陷完全位於 V3 JSONL schema ownership，native branch 沒有可直接適用的修正依據。
- IMPLEMENT_PLAN.md 與 SILK_REF.md 未修改：§8.1 every-step render-output acceptance 與 authoritative silk.html semantics 均未變。Stage 5 correctness baseline 仍未 freeze。

### 本輪驗證與待實機項目

- V8 syntax parse：silk_M.html 主 app script、profiler script 與 reference_repeatability.html comparator 均 PASS。
- Source assertions：skirt／hem index buffers 位於 initial header，frame capture 不再包含它們；metadata staticIndexBufferLayout 與 raw／stored size labels 存在。
- Synthetic V3 header／frame validation：合法 header／frame 皆 0 errors；缺 hem index、越界 index、錯誤 static layout 被拒；frame 重複 static index 被拒。index helper 也拒絕 missing、非 triangle length、錯誤 typed-array type。這些不是 Chrome integration test。
- 上述 syntax／source／synthetic checks 是 static-index correction 當時的驗證，不是該次修改的 Chrome integration。其後提交的 ordinary／rise diff 已記錄兩組 V3 capture pairs 完成 150-frame streaming comparison；最新數值見本文件最前面的 repeatability section。
- 原始 JSONL／JSONL.GZ capture pairs 沒有提交在 GitHub tests/html_test；因此即使 HTML repeatability gate 已通過，native decoder／comparator 仍缺可讀取的逐欄原始資料。Stage 5 尚未 freeze，仍須原始資料、per-field tolerances 與 native regression。

## 最新追加狀態（2026-12-22：V3 reference capture frame index 修正）

### 根因與修正

- 使用者回報 `Capture 失敗：nextFrameIndex is not defined`。檢查 `runCapture()` 的 closure scope 後確認：`afterFrame` 讀取、傳遞及遞增 `nextFrameIndex`，但原始碼沒有在該函式或外層宣告它；因此第一個 reference frame callback 便拋出 `ReferenceError`，既有 catch path abort 未完成檔案。
- 在每次 `runCapture()` invocation 啟動時宣告 `let nextFrameIndex=0`。Callback 仍先驗證 clock，接著以當前 0-based index 建立 snapshot，再遞增；150-step loop 原有的 `i+1` counter 與 `stepIndex===i` 雙重檢查保留。每次 ordinary／rise 重跑都從 0 開始。
- Source commit：[`ee898cd3e15cf80da8d830afccec792b64a0980a`](https://github.com/einekuhmachtmuh/silk/commit/ee898cd3e15cf80da8d830afccec792b64a0980a)；更新後 `silk_M.html` blob：`96801a5a608f62ee1410e771b68ebb7c7b476431`。

### 影響檢查與驗證

- 只改 test-only `runCapture()` lexical state；不改 authoritative `silk.html`、`animate()`、1/90 s fixed dt、wind clock、input trajectory、solver／collision／contact／drape update order、render pass、JSONL payload、File System Access writer 或 V1／V2／V3 comparator。
- Capture IIFE 通過 V8 syntax parse；`nextFrameIndex` 宣告位於 callback 使用前且在 `runCapture()` scope，修改後共 1 個 declaration + 6 個 references。Comparator inline script syntax parse PASS。
- Synthetic callback-loop check 以原 clock contract 跑完 150 步，驗證 frame indices 0–149、每步 counter 由 `i` 增至 `i+1`，PASS。這不是目標 Chrome runtime／filesystem integration test。
- `tests/compile.log` 與 `tests/debug.log` 保留原樣；其記錄的 native build／regression／D3D11 runtime 結果仍按 log 所列範圍引用，但不包含這次 browser capture 執行。尚未在目標 Chrome 實際輸出 ordinary／rise V3 JSONL 或驗證 gzip／File System Access。

Stage 5 correctness baseline 仍未 freeze。下一個 gate 是在固定 browser／GPU／driver／viewport／DPR／camera／lighting 下，ordinary 與 rise 各取得至少兩份成功 V3 capture，透過 `reference_repeatability.html` 比較後才能決定 per-field tolerances、native decoder／comparator 與 native regression；此前不開始 authoritative solver／HLSL optimization。

## 最新追加狀態（2026-12-22：V3 per-step derived-render JSONL reference capture）

### 使用者提供的 ordinary／rise 比較結果

- [ordinary_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/ordinary_diff.txt)：5,879 numeric fields、11,657,016 numeric values 全部數值相同；typed-array bitwise-equal 為 11,599,955 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- [rise_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/rise_diff.txt)：5,878 numeric fields、14,951,040 numeric values 全部數值相同；typed-array bitwise-equal 為 14,842,266 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- 數值 exact equality 與 typed-array byte equality 是兩個不同統計；不能把後者未達 100% 解讀成數值欄位有差異。這兩份結果支持各 scenario 內 initial state + 150 frames 的 repeatability，不代表 ordinary／rise 彼此相等，也不是 native equivalence、per-field tolerance acceptance 或 Stage 5 freeze。

### V2 缺口與 V3 實作

- 重新核對 IMPLEMENT_PLAN §8.1、IMPLEMENT_DETAIL §10.3、SILK_REF §14.8 與 authoritative silk.html geometry／drape flush：V2 每步已有完整 solver／contact／drape dynamic state，但 hosiery patch／skirt／hem／edge-shadow derived outputs 僅在九個 checkpoints 保存，未滿足 every-step render vertex oracle 的資料覆蓋要求。
- tests/html_test/silk_M.html 改為 schemaVersion=3 JSON Lines：一行 header 加 150 行 frames。每步除了原有 V2 dynamic state，還保存兩腿 hosiery cloth position／normal／stretch、skin position／normal、patch node／canonical-copy derived outputs、skirt render position／normal、hem-facing position／normal、edge-shadow pixels；initial 保存兩腿 cloth／skin static topology、indices、rest／pose／collider 與 render baseline arrays，另保存 skirt／hem render index buffers。metadata 明確記錄 captureFormat、captureLayout、derivedFrameCount=150 及 indices 0–149。
- V3 透過 File System Access API 開啟使用者選定的 tests/html_test 目錄；支援 CompressionStream 時逐行寫 .jsonl.gz，否則寫 .jsonl。每一步的 JSON serialization／encoding／I/O 都在該次 animate() callback 返回後、下一 fixed step 開始前執行；不在 physics()、drape.step()、drape.flush() 或 render pass 內，不改 fixed dt、wind clock、input trajectory 或 solver ordering。只保留單一 header／frame 的序列化暫存，不建立整份 150-frame report。寫入錯誤會 abort 不完整檔案並將 capture 標示失敗。
- tests/html_test/reference_repeatability.html 新增 JSONL／gzip streaming reader 與 V3 frame validator，先檢查 header／initial state，再逐對比較 150 frames、檢查 EOF；保留 V1／V2 single-JSON reader，格式必須同版本配對。Comparator 不載入整份 V3 capture；不選 tolerances、不比較 native、不接入 native regression。

### Commits 與遞迴影響檢查

- V3 capture 初始提交：b988a86ca47bdc6e90afa45cd711274ef737f4c7；writer setup hardening：44beaabd9d2117c743da3f6ccc0f54c0bf7e2205；static skirt／hem index buffers：b954f66174c75e4a248a44d416ac0af0e2f9d5d5；最終縮排修正：49509c23c04af66304655b3e011e27446d75b995（最終 silk_M.html blob 4df806c5fdf1e7bdae74519f7c0c418915a53eb6）。
- V3 comparator validation hardening：7a5e1611cf390bb682c46328561e2ada380daa68；static skirt／hem topology validation：c3297656f30d4fb7fc5558b43b940a443c054713（最終 blob b41ea99d473a0985e381e3514daec8b35c59bc88）。
- IMPLEMENT_DETAIL §10.3 已更新 V3 payload、stream writer、streaming comparator 及 I/O boundary；本文件與 LAST_WORK_REPORT 同步。IMPLEMENT_PLAN.md 與 SILK_REF.md 不修改：acceptance wording／authoritative HTML semantic 沒變，只是依既有每步 render state 要求增加 test-only serialization。
- 遞迴檢查範圍：V3 新增資料均讀取既有 geometry／solver arrays；fixed-step animate()、physics、collision、contact、drape step／flush、normal／seam／hem／edge update order、camera／picking、正常 RAF 與 visual renderer 均未修改。未修改 authoritative silk.html、native C／HLSL／CSO／ABI、build／package scripts、native tests 及人工 tests/compile.log／tests/debug.log；未使用 native-d3d11-foundation source。

### 驗證與尚未完成

- V8 syntax parse：修改後 silk_M.html 的 file-output IIFE 與 reference-capture IIFE 通過；reference_repeatability.html comparator script 通過。
- Synthetic validation：V3 header 正向 fixture 0 errors，derivedFrameCount=149／缺少 skirt index 的負向 fixture 均被拒；V3 frame valid fixture 0 errors，錯誤 nodeState length 被拒；V1／V2 舊格式 compatibility fixtures 均為 0 errors；JSONL reader 用分段 mock stream 驗證跨 chunk newline。另以兩份 151-line mock JSONL 執行完整 compareJsonLinesFiles 控制流程，完成 header／150 frames validation、配對讀取與 EOF；該項將 compareNode 替換為計數 stub，只驗證 stream control flow，不驗證實際數值／typed-array comparison。
- 以上均為 source／synthetic checks。執行環境沒有 DOM／File System Access／ReadableStream browser runtime，沒有在目標 Chrome 執行 V3 capture、實際 gzip／filesystem write 或 streaming comparator；也沒有執行 Windows/UCRT64 build、native regression、D3D11 runtime 或 GPU profiling。人工 logs 維持原樣，其既有 PASS 不覆蓋本輪 HTML 變更。
- Stage 5 尚未 freeze。下一步須在目標 Chrome 固定 browser／GPU／viewport／DPR／camera／lighting，ordinary／rise 各至少重複兩份新的 V3 150-step capture，使用 V3 comparator 核對 repeatability；之後才可建立 per-field tolerances、native decoder／comparator 並接入 regression。V3 capture candidate 的存在及 synthetic tests 不構成 Stage 5 PASS；在此 gate 前不修改 authoritative solver 或 HLSL。






## 前一輪狀態（2026-12-21：ordinary／rise initial wind-state normalization）

### compare 結果與判斷

- ordinary：5,879 numeric fields／11,657,016 values；11,656,629 exact、11,599,571 typed-array bitwise-equal；6 個 differing fields。
- rise：5,878 numeric fields／14,951,040 values；14,950,551 exact、14,841,780 typed-array bitwise-equal；6 個 differing fields。
- 兩種 scenario 的六個差異全部在 `initial.drape.lastGust`、`windX`、`windZ`、`airSpeed`、`flowDelay`、`exposure`；結構／非數值差異為 0，其餘 initial fields 與所有 150 frame fields 相同。diff 尚未套 tolerance。
- 根因是 `drape.reset()` 不重設 wind state，而 capture 在第一個固定 wind time 傳入前即序列化 initial drape。一般 RAF 先前推進的 wind cycle 污染 initial snapshot；solver fixed-step trajectory 並未在 diff 中出現差異。

### 本輪修正

- `silk_M.html` 在 test-only drape API 暴露 `prepareReferenceWind()`，僅包裝既有 `updateAir()`；在 initial snapshot 前用 `STEP_SECONDS`、strength 1 做 wind-only pre-evaluation，再保存初始 drape state。沒有呼叫 `step()` 或改變 solver／render state。
- V2 metadata 新增 `windInitialization` 與 `initialWindTimeSeconds`。`reference_repeatability.html` 將兩欄列入 compatibility keys，且 V2 validation 嚴格要求該值；舊 V2 captures 缺少 contract 時會被拒絕。V1 reader 未改。
- Commits：`silk_M.html` `4a7fc2fc03705e0d58265a380078bd2f1aa6700e`（blob `0906c79a7b2f683b8c5ce8a08b33009eb4260fe4`）；`reference_repeatability.html` `7a76ba2d293c2812898e4dab2f8a631a6049b644`（blob `061d3c4e5cd37def8e9b8939634405210a63702d`）；`IMPLEMENT_DETAIL.md` `b3a72210f764e7e8294e1d9b924b008c1251719d`（blob `b5dc505ca97d443908a80eb017f4a71657c7d52e`）；`WORK_LOG.md` `f18f1c108638bf492640abb505d24c619fa83852`（blob `ee2388acb5d4eea82566c97f48c03acd529a7a00`）。

### 驗證與尚未完成

- 修改後 test page 七個 inline scripts 及 comparator script 的 V8 syntax parse PASS。
- 以實際 `updateAir()` 函式建立 synthetic repeatability fixture；cold／stale-cycle／repeated first-step initialization 在 `time=1/90`、`strength=1` 下，wind direction、gust cycle 與三個 wind arrays 逐值相同。
- 此為 source-level synthetic validation，未在目標 Chrome 執行。尚需 ordinary／rise 各至少兩份新 V2 capture，再執行 comparator；確認 repeatability 後才可決定 per-field tolerances、native decoder／comparator，並審查九個 derived checkpoints 是否足以滿足 IMPLEMENT_PLAN §8.1 每步 render-output 要求。
- Stage 5 correctness baseline freeze 尚未完成；Stage 6 profiling 數字仍不能授權修改 authoritative solver 或 HLSL。沒有執行 Windows/UCRT64 build、native regression 或 D3D11 runtime；人工 compile/debug logs 未修改，其既有 PASS 範圍不延伸到本輪 test page。

## 最新追加狀態（2026-12-21：interaction-conditioned profiler 與 ordinary／rise capture 分析）

### 最新 30 秒 profiler JSON

- [ordinary：silk_M_perf_1797858383783.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797858383783.json)：268 rendered frames、8.89 Hz、callback CPU mean 87.488 ms、1,319 fixed steps；skirtStep 24.876 ms、skirtFlush 28.186 ms、skirtFlushHemFacing 13.596 ms、scene GPU 29.983 ms、yarn-shadow GPU 3.788 ms。
- [rise：silk_M_perf_1797858484049.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797858484049.json)：223 rendered frames、7.39 Hz、callback CPU mean 101.330 ms、1,099 fixed steps；skirtStep 28.510 ms、skirtFlush 34.835 ms、skirtFlushHemFacing 16.936 ms、scene GPU 30.835 ms、yarn-shadow GPU 4.031 ms。
- 兩份 capture 的互動分布不同（ordinary／rise：stocking held 54／21 frames、settling 114／55、skirt pinched 25／45、camera orbit 15／8）。skirtConstraints 巢狀於 skirtStep；flush 的 mapping／separation／normals-bounds／hem-facing／edge-shadow 巢狀於 skirtFlush；reflexNormalRebuild 巢狀於 reflexPose。不可相加 parent／child。約 30 ms 的 sceneRender 是 GPU pass elapsed，rendererSubmit 是 CPU submission。pointerdown Raycaster 為事件驅動，不是 per-frame。
- 即使只看 skirtPinched=false（ordinary n=243、rise n=178），step mean 為 24.663／28.547 ms，flush mean 28.166／35.401 ms，hem-facing mean 13.611／17.237 ms；因仍不是相同 scripted trajectory，這只是後續 profiling 線索，不能當作 rise patch 的因果歸因或 optimization acceptance。
- 兩份均為 profilerVersion 2026-12-21-substage-v1 的 unscripted performance capture，不是 150-step HTML golden/reference JSON，也不能完成 Stage 5。

### 本輪 test-page 修改

- tests/html_test/silk_M.html 新增 summary.stageByInteraction，由既有 callback-entry frame.interaction 分組八個 boolean flags 的 true／false rendered frames；每組輸出 frame count、callback CPU、fixed-step 數及完整 stage distributions，記錄 unclassified frame count。這些是 capture 完成後的衍生摘要，不增加 RAF 內 timer 或更動 solver／render 路徑。
- 新版 profilerVersion 為 2026-12-21-substage-interaction-v1；既有兩份 JSON 保留原樣，不會偽裝為新版結果。更新後 test-page blob：26bbfff098b8cbd2e8dd393f5ee7757150e94af9。
- docs/IMPLEMENT_DETAIL.md §10.3、docs/WORK_LOG.md §64 與本文件已同步。V8 syntax parse 和 synthetic interaction-group assertions PASS；這不是目標 Chrome／WebGL runtime 驗證。

### 目前 gate 與限制

- Stage 0–4 已有大量實作及既有測試證據；tests/compile.log 記錄 Debug／Release build、math/profile/geometry/skirt regression 3,272,315 assertions、113-step native serial／parallel trajectory、jobs／wool／Win32 input 17/17 與 shader／PE audit PASS。tests/debug.log 另有既有 D3D11 runtime smoke。這些 logs 沒有因本輪文件／test-page 更新而重新產生，不應視為本輪 source 的重新驗收。
- Stage 5 correctness freeze 仍未完成。需在目標 Chrome 固定 browser／GPU／viewport／DPR／camera／lighting，ordinary／rise 各至少重複兩份 150-step capture；用 reference_repeatability.html 驗證同 scenario 的初始 pick、clock／trajectory、完整 state repeatability；再決定 per-field tolerances、完成 native decoder／comparator 並接入 regression。新收到的 30 秒 perf JSON 不含這個 correctness contract。
- Stage 5 前不修改 authoritative stocking／skirt solver 或 HLSL。Stage 6 performance attribution 亦須以已凍結的正確性基線作依據。沒有在本輪執行 Windows/UCRT64 build、native regression、目標 Chrome capture 或 D3D11 runtime。

## 最新追加狀態（2026-12-21：fixed-step reference clock 修正與最新 profiler 數據）

### 指定的兩份 30 秒 profiler JSON

- [silk_M_perf_1797857324302.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797857324302.json)：Chrome 159／Windows 10、1920×911、DPR 1；276 rendered frames、effective RAF 9.16 Hz、callback CPU mean 90.084 ms；1,361 fixed steps。主要 CPU stage mean：`physics` 12.187 ms、`skirtStep` 26.233 ms、`skirtConstraints` 23.707 ms、`skirtFlush` 30.557 ms、`skirtFlushHemFacing` 14.634 ms、`rendererSubmit` 2.686 ms。
- 第一份 GPU query：`sceneRender` n=273、mean 30.398／p50 31.028／p95 32.052 ms；`yarnShadow` n=274、mean 3.756／p50 4.902／p95 5.058 ms；disjoint／errors／dropped／skipped 均為 0，pendingAtEnd=5。
- [silk_M_perf_1797857407858.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797857407858.json)：相同 browser／viewport／DPR；252 rendered frames、effective RAF 8.35 Hz、callback CPU mean 98.536 ms；1,247 fixed steps。主要 CPU stage mean：`physics` 15.356 ms、`skirtStep` 26.900 ms、`skirtConstraints` 24.190 ms、`skirtFlush` 30.440 ms、`skirtFlushHemFacing` 14.679 ms、`rendererSubmit` 2.731 ms。
- 第二份 GPU query：`sceneRender` n=249、mean 31.436／p50 31.645／p95 32.188 ms；`yarnShadow` n=249、mean 4.412／p50 4.906／p95 5.095 ms；disjoint／errors／dropped／skipped 均為 0，pendingAtEnd=6。
- 兩份 profiler report 的 rendered callbacks 均執行 4–5 個 fixed substeps，沒有 zero-fixed frame。它們是 30 秒 unscripted performance capture，不是 150-step ordinary／rise correctness capture。Scene GPU scope 是該 pass 的 GPU elapsed，不是完整 frame/presentation；`rendererSubmit` 是 CPU submission。Parent／child stage 巢狀，不可相加。資料可顯示 GPU scene rendering 與 skirt step／flush 都有負載，但尚不能單獨歸因某個 shader／mesh；Stage 5 完成前不據此修改 solver 或 HLSL。

### Reference capture 時鐘錯誤與修正

- 使用者回報：`固定步長時鐘偏離預期：fixedSteps=0, dt=0.011111111111110858`。此錯誤來自 test harness：它將 `lastClock` 設為 `windEpoch`，再傳入 `windEpoch+n×STEP_SECONDS×1000`；`animate(ms)` 透過絕對 timestamp 相減重建 `dt`。回報 dt 比 IEEE-754 的 `1/90`（`0.011111111111111112`）少 `2.5326962749261384e-16`。Accumulator 當時為 0，因此嚴格的 `accumulator >= step` 不成立，該 frame 執行 0 個 substeps。這是 test-only clock quantization，不是原始 `silk.html` solver bug。
- `tests/html_test/silk_M.html` 現由 harness 對每個人工 callback 直接提供 `fixedDtSeconds=1/90` 及 `fixedWindTimeSeconds=(stepIndex+1)/90`；capture 時直接將當步 wind time 傳給 `drape.step()`，並 bypass idle-RAF gate。每個 frame 嚴格檢查恰好 1 step、dt 精確等於 `STEP_SECONDS`、accumulator 為 0、wind time 正確；每步及整次 capture 都清除 override。新增 `meta.clockMode=explicit-fixed-dt-and-step-wind-time`。
- 一般 RAF path 不變：仍由 display timestamp 計算 dt/wind，idle gate 與原 solver 的嚴格 `>=` 均保留；沒有 epsilon、solver、物理公式或 update order 變更。Authoritative `silk.html` 未修改。
- Test-page commit：[a630807](https://github.com/einekuhmachtmuh/silk/commit/a630807459514a5f4d0fec839986a24cf2581822)，blob `e3c34e4167438371ab6cd37f704bcca15d0df9be`。Repeatability utility commit：[0237e2d](https://github.com/einekuhmachtmuh/silk/commit/0237e2d67f678c244fad37f16510aba81168dacc)，blob `b3f690fc18bc13a9372e027e89df8a020c927b47`；`clockMode` 已納入 compatibility keys，缺少或不同值的 capture 會被拒絕混比。

### 驗證與限制

- V8 Function parser 已通過修改後的 `animate()`、reference capture harness 與 repeatability utility inline script。Synthetic arithmetic test 重現舊 dt 會執行 0 steps；新直接傳入 `STEP_SECONDS` 後 150 frames 恰好執行 150 steps，每 frame 一步且 accumulator 全為 0。Source checks 也確認 clockMode metadata／validation 及 override cleanup。
- 這些是 syntax／synthetic clock tests，不是目標 Chrome／WebGL integration。尚未執行 ordinary 或 rise 真實 capture，尚未產生 reference JSON，亦未確認目標 Chrome File System Access 寫檔。
- `tests/compile.log` 與 `tests/debug.log` 未更改；其中現有 Debug／Release、native regression 與 D3D11 runtime PASS 仍只適用原記錄的 source revision，不能當作本輪 HTML test-page 的實機驗證。本輪沒有執行 Windows/UCRT64 build、native regression 或 D3D11 runtime，也沒有使用 foundation branch source。
- Stage 5 correctness freeze 仍未完成。下一步須在目標 Chrome 固定 browser／GPU／viewport／DPR／camera／lighting，ordinary 與 rise 各自至少重複兩次；使用更新後的 `reference_repeatability.html` 比較初始 pick 與 150-step state。之後才可建立 per-field tolerances、native decoder／comparator 並接入 regression。在此 gate 完成前不修改 authoritative solver 或 shader。

## 前一輪狀態（2026-12-21：rise reference capture 搜尋修正）

### 問題與根因

- 使用者指出目前 fixed-step JSON 均為 ordinary；選擇 rise 時 exporter 顯示找不到可見 hosiery hit。
- 檢查 findPick('rise')、hitCloth()、beginGrab()、risePatch() 及原始 silk.html 語意後，確認失敗發生於 patch 建立之前的 picker：舊 findPick() 對 ordinary／rise 共用四個 cardinal yaw 與固定 10×11 NDC grid。rise 只接受 body-local contact y>2.72，且是兩個 hosiery UV charts 的窄 shared-stitch region；稀疏螢幕格點不是完整搜尋，會產生 false negative。錯誤訊息因此把「固定取樣沒命中」誤報成「找不到可見 hosiery hit」。
- beginGrab() 的 rise 分支仍依實際 hit barycentric anchor，透過 leg.riseIds 進入 risePatch() 的 shared riseStitches adjacency；並沒有證據顯示 rise solver／patch 演算法本身是此次啟動失敗原因。

### 修正

- ordinary 搜尋維持原本 10×11 NDC grid，不改其選點路徑。
- rise 專用搜尋從兩側 hosiery mesh 的非退化三角形建立 barycentric interior candidates；只有候選高度 y>2.72 且其 anchor 有有效 riseIds 才納入。
- 在八個 yaw views 投影候選點至 NDC，按 320×320 screen cells 去重，先測試畫面中心附近候選。每個候選仍呼叫原始 hitCloth() nearest-hit，因此前景 skin／briefs／其他 blocker 仍阻止穿透。
- 取得實際 hit 後，以實際 face／barycentric anchor 呼叫 risePatch() 作 read-only preflight；只有有效 anchor 且 nodes 非空才接受，避免 beginGrab() 後才因空 patch 進入失敗。
- reference JSON 的 meta.pick 增加 searchMethod、searchDiagnostics，記錄 candidate samples、projected cells、ray tests、visible hosiery hits、high hits 與 valid rise patches。搜尋失敗訊息也帶這些計數，便於區分幾何無候選、畫面無投影、被遮擋及 patch topology 無效。
- 同步強化 tests/html_test/reference_repeatability.html：ordinary 必須帶 coarse-ndc-grid 且 rise diagnostics 為 null；rise 必須帶 projected-rise-mesh-candidates，且 candidate／projected／ray／visible／high／valid-rise-patch 計數皆為正。舊格式或未完成 rise preflight 的 JSON 不會被當成同一個 capture contract 比較。Comparator blob：edd25ac3c45819f4167c27e93efc6cbc78eeff72。
- Rise picker source commit：cdc34a139bb3f48af5359bec0fca081761f34651；follow-up ordinary-height preservation commit：ae858dd79dd43f1da7bd26f6b144bc41e05eafe8；final test-page blob：82573dbb080fab54e87bcb9005c3ec00e7de4d3f。Authoritative silk.html 未修改。
- 遞迴檢查另確認 ordinary 必須保留舊條件 0.02≤body-local y≤2.72；已補回原高度排除條件，避免普通測試誤選 rise surface。

### 驗證與界線

- Rise search function 通過 V8 syntax parsing；synthetic fixture 證明原 10×11 coarse grid 不含測試投影點，但 mesh-projected candidate 可以找到對應 hit。
- Synthetic negative cases 驗證 nearest-hit blocker 不會被穿透，且 risePatch 回傳空 nodes 時候選不會被接受。
- 尚未在目標 Chrome／WebGL 實際執行 rise capture；目前不能宣稱 rise JSON 已成功產生。仍須以此版本在使用者環境執行一次 rise capture，確認真實可見表面及 150-step exporter 完成。
- 本輪未執行 Windows/UCRT64 build、native regression 或 D3D11 runtime；tests/compile.log／tests/debug.log 保持原樣，其人工 PASS 不受本輪 test-page 修改影響。Stage 5 仍未 freeze，ordinary／rise 各至少兩次重複性驗證與 native comparator／tolerances 仍待完成。


## 前一輪狀態（2026-12-21：新 profiler capture 與 HTML reference repeatability checker）

### 指定的兩份 30 秒 profiler JSON

- [silk_M_perf_1797855051198.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797855051198.json)（blob fe6d9f3a83232802c3930e5c96954cf4aca45189）：Chrome 159／Windows 10、1920×911、DPR 1；301 rendered frames、9.97 Hz；callback CPU mean 82.590 ms（p50 75.5／p95 128.2 ms）；1,473 fixed steps，mean 4.894／rendered frame。CPU stages：skirtStep 24.597 ms、skirtConstraints 22.175 ms、skirtFlush 30.432 ms、skirtFlushHemFacing 13.472 ms、skirtFlushSeparation 9.237 ms、skirtFlushNormalsBounds 6.671 ms、reflexPose 11.563 ms、reflexNormalRebuild 20.237 ms（147 samples）。
- [silk_M_perf_1797855095333.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797855095333.json)（blob 84540f9ca64dc0d33287be7403123c839b4fc90f）：相同 browser／viewport／DPR；259 rendered frames、8.59 Hz；callback CPU mean 93.074 ms（p50 90.6／p95 149.5 ms）；1,274 fixed steps，mean 4.919／rendered frame。CPU stages：skirtStep 25.470 ms、skirtConstraints 23.047 ms、skirtFlush 32.412 ms、skirtFlushHemFacing 14.909 ms、skirtFlushSeparation 9.315 ms、skirtFlushNormalsBounds 7.120 ms、reflexPose 16.252 ms、reflexNormalRebuild 22.375 ms（163 samples）。
- 第一份 GPU query：sceneRender n=297、mean 29.959／p50 30.959／p95 31.682 ms；yarnShadow n=298、mean 3.039／p50 4.827／p95 6.834 ms。第二份：sceneRender n=256、mean 27.362／p50 27.318／p95 31.589 ms；yarnShadow n=256、mean 3.762／p50 4.896／p95 6.813 ms。兩份 dropped／disjoint／errors／skipped 均為 0，pendingAtEnd 分別 7／6；樣本數與各自 301／259 rendered frames 相稱，沒有前一 capture 累加的跡象，與本輪前置修正的 per-capture reset 相符。
- 兩份均為 unscripted user interaction，不是固定輸入的 A/B 或 correctness capture。主場景 GPU scope 約 27–31 ms p50，是值得後續 attribution 的成本；尚無足夠 per-object GPU evidence 指定 shader／mesh 根因。rendererSubmit 是 CPU-side WebGL submission，不等於 GPU time，也不包括 display presentation。
- Parent／child stage 嵌套，不得相加：skirtConstraints 在 skirtStep 內；skirtFlushHemFacing／Separation／NormalsBounds 在 skirtFlush 內；reflexNormalRebuild 在 reflexPose 內。兩份共同顯示 in-place skirt constraints 是 step 的主要已量測子階段，hem-facing 與 panel separation 是 flush 的主要子階段；這只作 bottleneck attribution，不授權在 Stage 5 前改變 solver／derived-data order。
- renderBufferDirect raw timeline 各保存 4,096／實際 dropped 2,250、1,749 筆；GL API raw timeline 各保存 8,192／dropped 800、229 筆。完整 per-pass／per-method summary 仍由獨立 accumulator 計算。Raycast 分別為 56／75 次，全部來自 pointerdown，不是逐 frame picking。

### 新增 HTML reference repeatability checker

- 新增 [tests/html_test/reference_repeatability.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/reference_repeatability.html)，目前 blob baad4eb8b048ef3a0fc33ff6939b2b402b42e5d2。它是獨立 test page；使用者選取同一 scenario 的兩份 .json／.json.gz 後，驗證 schema／source hashes／browser／viewport／project overrides／wind／pick／150-step clock／release boundary，再逐欄位比較 initial state 與 150 frames。
- 比較器解碼 little-endian base64 typed arrays，列出 exact values、typed-array byte-equal count、最大 absolute／relative difference、first differing index，以及 structural／categorical mismatches；對不同 scenario、source、pick 或測試條件會拒絕當作同一組 repeatability sample。
- 它不自動產生 tolerances、不標記 comparisonReady、不比較 native、不接入 native regression；只解決 HTML capture 的前置重複性量測。獨立 HTML 不載入 silk_M.html／silk.html，故不增加 performance profiler 的量測開銷或改變 app runtime。
- 驗證：GitHub read-back blob baad4eb8b048ef3a0fc33ff6939b2b402b42e5d2；inline script 通過 V8 Function parser。Synthetic fixtures 通過 schema／150-step validation、array／object type mismatch、typed-array byte/value diff、full compare UI flow；這不是實際 Chrome file picker、gzip 或大型 JSON capture 驗證。

### 本輪影響與下一個 correctness gate

- 僅新增獨立的 test-only comparison page，並更新 IMPLEMENT_DETAIL §10.3、WORK_STATUS、WORK_LOG、LAST_WORK_REPORT。未改 silk_M.html profiler／capture code、authoritative silk.html、native C／HLSL／CSO／ABI、build scripts、native regression source、tests/compile.log 或 tests/debug.log；未使用 native-d3d11-foundation source。
- Stage 5 correctness freeze 仍未完成：目前沒有使用者提供的 ordinary／rise fixed-step reference JSON；新比較器只能檢查兩份 HTML references 是否可重現，並非 native comparator。仍須 ordinary 與 rise 各重複至少兩次，檢視所有 150-step state 差異、建立有依據的 per-field tolerances，再實作 native decoder／comparator 並接入 regression。
- 在上述 gate 完成前，不修改 stocking／skirt authoritative CPU solver、不做 HLSL／D3D11 shader optimization。現存 tests/compile.log 與 tests/debug.log 的既有 PASS 僅適用其原先已測 source revision；本輪沒有重新執行 Windows/UCRT64 build、native regression 或 D3D11 runtime。


## 前輪狀態（2026-12-21：HTML profiler substage 與 GPU query reset）

### 最新兩份 30 秒 capture

- `silk_M_perf_1797853407860.json`（blob `f0f723edeb65fee24acac240c88373e053700ff5`；[source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797853407860.json)）：Chrome 159／Windows 10、1920×911、DPR 1；322 rendered frames、effective RAF 10.89 Hz、rendered callback CPU mean 80.445 ms；1,544 fixed steps，mean 4.795／rendered frame。CPU stage mean：`reflexPose` 13.119 ms、`physics` 8.761 ms、`skirtStep` 23.570 ms、`fixedStepTransaction` 32.417 ms、`skirtFlush` 27.529 ms、`rendererSubmit` 2.577 ms。
- 該 capture 的 GPU query 回報：`sceneRender` n=320、mean 28.728 ms、p50 31.011 ms、p95 32.535 ms；`yarnShadow` n=321、mean 3.101 ms、p50 4.897 ms、p95 6.389 ms；dropped／disjoint／errors／skipped 均為 0，結束時 pending 3。這份數據與單次 capture 的 frame count 大致相符，但因舊版 profiler 沒有 per-capture reset，若錄製前同頁面已有其他 capture，仍可能累積；故只能暫作參考，不能當成已證實的獨立 GPU baseline。
- `silk_M_perf_1797853462015.json`（blob `86a0e7a3584909153527810269c09b8afd70fb10`；[source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797853462015.json)）：相同 browser／viewport／DPR；311 rendered frames、effective RAF 10.32 Hz、rendered callback CPU mean 79.684 ms；1,487 fixed steps，mean 4.781／rendered frame。CPU stage mean：`reflexPose` 11.313 ms、`physics` 10.283 ms、`skirtStep` 23.188 ms、`fixedStepTransaction` 33.560 ms、`skirtFlush` 27.507 ms、`rendererSubmit` 1.869 ms。
- 第二份 JSON 的 GPU query count 為 `sceneRender` 628、`yarnShadow` 630，約為該次 rendered frames 的兩倍。source audit 確認當時 `createGpuTimer().start()` 沒有清空上一輪 samples／counters，而 File System Access handle 允許同一頁面連續錄製。因此，在同一頁面連續錄製的使用情況下，第二份 GPU 統計包含先前 capture 樣本，**不能視為第二次獨立 GPU 測量**。舊 JSON 不保存 page-session boundary，無法只靠檔案確認錄製間是否重載頁面；故對第二份 GPU 數據採保守作廢處理。其 CPU frames／stages 在每次 capture 重新建立 report，仍可獨立解讀。
- 兩份 capture 都是未固定互動軌跡的 performance run，不是 A/B 測試或 HTML fixed-step oracle。兩份 CPU 數據一致指出裙料 `drape.step` 約 23.2–23.6 ms／rendered frame、`drape.flush` 約 27.5 ms、reflex/pose 約 11.3–13.1 ms；這些是 parent scopes，彼此及內層 scope 不可重複相加。GPU 第一份主場景約 31 ms p50 是待重新驗證的高成本候選，不足以作 mesh／shader root-cause attribution。Renderer CPU submission 約 1.9–2.6 ms；pointerdown raycast 是事件驅動而非每幀 picking，不能據此解釋持續掉幀。
- renderBufferDirect 的最慢 CPU calls 多次落在 yarn-shadow caster mesh（18,189 positions／104,928 indices），個別約 11–17 ms；這是 CPU-side per-call submission timing，不是該 mesh 的 GPU 執行時間。buffer upload 約 2.1 MB／rendered frame。不能把這些觀察直接等同某一 shader 或 GPU bottleneck。

### 本輪 test-page 修正

- `tests/html_test/silk_M.html` 新增 `profilerVersion=2026-12-21-substage-v1` 的 CPU substage timing：`drape.step` 拆為 `skirtAir`、`skirtIntegration`、`skirtConstraints`、`skirtQuietTail`；`drape.flush` 拆為 mapping、panel separation、normals/bounds、hem-facing、edge-shadow；`tickReflex`／`setLegPose` 拆為 state update、pose application、normal/seam rebuild、bounds rebuild、joined normals。子階段均巢狀於舊 parent scope，報表不可把 parent 與 children 相加。
- HTML instrumentation commit：[a3ef0ba](https://github.com/einekuhmachtmuh/silk/commit/a3ef0ba37646a5c0ff0dc2be915a971259d03940)；同檔後續修正 GPU query lifecycle 的 commit：[97e53aa](https://github.com/einekuhmachtmuh/silk/commit/97e53aa0cf76fd342fdef2b70dc9ac831f8c4f53)；目前 HTML blob `cccb52f8ef40c29e6a3a328328cff61eb3bd449e`。
- 修正 `gpuTimer.start()`：每次 capture 開始時清空 `yarnShadow`／`sceneRender` 樣本陣列並重設 dropped／disjoint／errors／skipped counters，確保同一頁面連續錄製的 JSON 不再累加前一次 GPU 樣本。
- `docs/IMPLEMENT_DETAIL.md` §10.3 已同步 CPU stage 邊界、巢狀規則及 GPU query reset；commit：[67f2e0e](https://github.com/einekuhmachtmuh/silk/commit/67f2e0e34e7f0835d2892b1d192680066ba85533)。

### 影響檢查與驗證邊界

- 僅修改 test-only `tests/html_test/silk_M.html` profiler timing／GPU query bookkeeping，以及 `docs/IMPLEMENT_DETAIL.md`。沒有更改 authoritative `silk.html`、HTML fixed-step reference capture、physics／drape／collision／render update order、native C／HLSL／CSO／ABI、build scripts、pointer input 或人工 `tests/compile.log`／`tests/debug.log`；沒有使用 `native-d3d11-foundation` source。
- 修改後的 main HTML script 與 profiler script 均通過 V8 Function syntax parsing。另以 mock WebGL query context 抽取並執行同一 `createGpuTimer()` 實作，驗證第一輪樣本／disjoint counters 與第二輪新樣本彼此獨立；這是 synthetic lifecycle test，不是 Chrome／GPU 驗證。
- 本輪沒有在目標 Windows Chrome／GPU 重跑 profiler；沒有執行 MSYS2 UCRT64 Debug／Release build、native regressions 或 D3D11 runtime。既有人工 logs 沒有修改，不能視為本輪驗證。
- **Stage 5 correctness freeze 仍未完成**：ordinary／rise HTML fixed-step reference 仍待各至少重複兩次、逐欄位檢查 repeatability、建立 tolerances 並接入 native comparator。故本輪不改 native solver／renderer／shader，也不宣稱已找到可直接實作的性能根因。
- 下一步：在目標 Chrome 以修正版頁面重新載入，固定 viewport／DPR／camera／lighting／GPU，連續至少兩次錄製 30 秒 profiler，確認每份 GPU sample count 約與各自 rendered frames 同量級且 counters 不累加；之後使用新增 substage 數據定位 skirt PBD/collision、flush derived work、reflex geometry rebuild 的相對成本。Stage 5 golden baseline 仍是任何 authoritative solver 變更的前置 gate。


## 最新驗證證據

### tests/compile.log

- Debug：math／profile／geometry／skirt regression **3,272,315 assertions PASS**；stocking-to-skirt native serial／parallel fixed-step trajectory **113 steps matched**；jobs regression PASS；wool deterministic test PASS（512×512 RGBA8、26,165 raised-fibre pixels、green channel [72,229]）；Win32 input integration **17/17 PASS**。
- Debug 與 Release 各編譯 **19 個 SM5.0 shader entrypoints**；兩者的 package／PE import audit PASS。
- Release 按政策不建置或執行 standalone math／jobs／wool／Win32 regression executables。
- App 的 PE imports 沒有 D3DCompiler、MSYS2 或 MinGW runtime DLL dependency；build-time shader checker 的 D3DCOMPILER_47.dll 不屬於 app package。

### tests/debug.log

- Win32 integration session 17/17 checks PASS；隨後 app 成功建立 **D3D11 Feature Level 11_1** device，不再出現舊版 SDKLayers 缺失造成的 DXGI_ERROR_SDK_COMPONENT_MISSING。
- Skin、torso、briefs、hosiery、skirt／wool／hem、per-leg yarn-shadow 等 renderer resources／material pipelines 初始化成功。
- Debug app 執行 **176 frames**，含 ordinary leg patch、rise patch、release settling 與 settling 期間 re-grab 路徑，最後正常 shutdown。
- Log 結算 13 CPU metrics、2 GPU metrics、4 dropped GPU queries、0 GPU query errors。`renderer.scene_draw_gpu` 平均 **27.8526 ms（n=172）**，`renderer.yarn_shadow_gpu` 平均 **0.7736 ms（n=77）**；兩者是局部 GPU scopes，均不是完整 frame time 或 FPS。

使用者本輪另回報最新 Debug／Release 畫面顯示正常。這是使用者提供的實機視覺觀察；Debug log 記錄的是 Debug runtime，Release 證據則是 compile/package log 加上使用者回報，不能混寫成 Release runtime log。

## 目前實作狀態

- **Core scene／geometry／interaction**：native geometry owners、camera、ray picking、pointer lifecycle、ordinary／rise patch、stocking CPU solver、release settling、body reflex／pose、body transform 與 skirt CPU simulation 已整合。
- **Renderer／materials**：11-slot renderer、skin／torso／briefs／skirt 專用 passes、hosiery far-to-near ordering 與兩側透明 passes、intact-yarn shadow caster／receiver，以及 skirt hem-edge map 的 GPU consumer 已 source-integrated；最新 Debug runtime log 記錄相應 resources／pipelines 初始化。逐材質 pixel/reference comparison 與實物 120D calibration 仍未完成；額外 D3D11 Debug Layer validation 屬 optional diagnostic，不是一般 Debug／Release 啟動 gate。
- **Stage 3B input**：Win32 integration replay 17/17 PASS；它使用 production WndProc，但 `WM_ACTIVATEAPP(FALSE)` 是注入訊息，不等同跨 process Alt+Tab，也不等同實體滑鼠硬體測試。
- **Stage 4 solver**：stocking→contact deposit→skirt fixed-step transaction 已整合；113-step native serial／parallel trajectory 已匹配。這只能證明該 native trajectory 的兩個執行路徑相同，不代表與 HTML 完整等價。
- **Stage 5 correctness freeze**：仍未完成。完整、獨立的 HTML fixed-step reference dataset 與 per-field/per-step tolerances 尚不存在。現有 no-pinch pull-swing checkpoints、mixed display/fixed-step clock regression 及 native serial／parallel comparison，皆是局部測試，不可替代完整 HTML oracle。
- **Build／package**：最新 compile log 的 Debug／Release build、19 個 SM5.0 entrypoints、package／PE audit 均 PASS；clean-machine deployment／首次啟動驗收尚未完成。
- **Performance**：目前有 native Debug CPU QPC／局部 GPU timestamp，以及 HTML test page 的 30 秒 CPU stage／WebGL／非同步 GPU profiler。最新 unscripted capture 約 10.3–10.9 rendered Hz，HTML skirt step 約 23 ms、flush 約 27.5 ms／rendered frame；第一份主場景 GPU p50 約 31 ms 仍待修正後重測，第二份舊 GPU 統計受跨 capture 累加缺陷影響，不採用。這些不是穩態 FPS baseline，也未證明單一 shader／mesh root cause。Stage 5 correctness freeze 之前不改 authoritative CPU solver。Picker 仍是 triangle scan；BVH/refit 是待 profiling 證實收益後才考慮的 optimization，不列為 correctness blocker。


## 前輪 HTML profiler 更新

- HTML test profiler attribution commit：[15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf](https://github.com/einekuhmachtmuh/silk/commit/15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf)；frame interaction follow-up commit：[b15647a8e82dbc03fd16fec317714ccd2ace2a48](https://github.com/einekuhmachtmuh/silk/commit/b15647a8e82dbc03fd16fec317714ccd2ace2a48)。兩者只修改 `tests/html_test/silk_M.html`，final blob `c512e62d90f3be420afabeed61ad392d87f23815`。原始 `silk.html`、native C／HLSL／CSO、build scripts 與人工測試 log 未修改。
- 保留原有 15 秒 capture、callback／frame interval、clamped display dt、accumulator remainder、實際 fixed-step count、CPU scopes、GPU timer capability check、input timing、Raycaster 與 WebGL draw／buffer counters。
- 新增 renderer `renderBufferDirect()` per-call CPU timing：記錄 `yarnShadow`／`sceneRender` pass、object／material name/type、material side／transparency／depthWrite、geometry position/index count、group range 和 per-call duration；raw sample 上限 4096，summary 提供 by-pass 與最慢呼叫。
- WebGL draw／buffer methods 現在保存 per-call method/category/frame/duration，raw sample 上限 8192；summary 按 API method 分組並列出最慢呼叫。這些時間均巢狀於 renderer CPU submission，不可與外層 scope 相加，也不代表 GPU execution time。
- 每個 RAF frame 增加 read-only interaction snapshot：stocking held／settling、skirt active／pinched／pinned、camera orbit、pointer capture、keyboard；draw／GL API samples 用 frame index 對回狀態，讓慢呼叫能與實際操作階段關聯。
- 修正 Raycaster input attribution：測試頁的 `capturePointer(e)` 以 `hitCloth(e.type)` 傳入 pointer event type，nearest-hit tag 將事件型別附加至對應 Raycaster sample；其他 raycast 仍可標記 `other`。
- `yarnShadows()` 與主場景 `renderer.render()` 外的 profiler-only pass marker，令 GPU timer extension 不支援時仍可分類各自 CPU draw submissions。GPU query 如有支援仍只非阻塞 poll；不呼叫 `gl.finish`、Flush 或同步 readback。
- 遞迴影響檢查：`hitCloth` 只新增診斷參數，不改變 nearest-hit、blocker／hem／mask、return value、pointer capture、patch／drag 或 solver；renderer／GL wrappers 只在 recording 時呼叫原方法，保留 receiver／arguments／return／exception；pass marker 不改動 render order。探針有額外 CPU timing／sample allocation overhead。
- 驗證：前輪 GitHub read-back 確認兩個 profiler commits 均只改一個 test HTML file，profiler script 及修改後 `hitCloth()`／`animate()` function bodies 通過 V8 syntax parsing，各次 source replacement anchors 均唯一命中。其後指定的 15 秒 JSON 已包含 per-draw／per-API samples、frame interaction snapshots 與 pointerdown Raycaster attribution；但本輪剛調整的 30 秒版本尚未在 Chrome／WebGL 實機執行。

## 最新 HTML 性能資料（2026-12-21 17:19 capture）

- 來源：[tests/html_test/silk_M_perf_1797844796969.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797844796969.json)，blob `4324b1f45dc2607392ad690854ac0ea7b2a9431e`。Capture `2026-12-21T09:19:40.546Z` UTC（台北 17:19:40）、Chrome 159／Windows 10、1920×911、DPR 1、15 秒。
- 14 rendered callbacks；frame interval mean **1,192.269 ms**、p95／max **1,550 ms**，effective RAF **0.84 Hz**。Callback CPU mean **308.586 ms**、p95／max **624.5 ms**；14 個 display dt 全部 clamp 至 55 ms；實際 fixed steps **69**（mean 4.929／callback，max 5）。
- CPU stage mean：`rendererSubmit` **179.007 ms**；`skirtStep` 33.021 ms；`skirtFlush` 35.693 ms；`physics` 21.000 ms；`reflexPose` 19.464 ms；`yarnShadowUpdate` 12.200 ms。Fixed-step transaction 54.079 ms 包含內部 solver stages，不可與子 stages 相加。
- `renderBufferDirect` 有 **317** samples（295 sceneRender／22 yarnShadow）；mean **6.850 ms**、p95 **13.9 ms**、max **241.2 ms**。最慢呼叫屬 sceneRender、21,349 positions／124,416 indices、transparent=true、depthWrite=false；objectName／materialName 均為 null，尚不能精確辨識 mesh。單次慢呼叫不能直接代表每 frame 穩態成本。
- `drawElements` 317 calls：mean **0.991 ms**、max **161.9 ms**；`bufferSubData` 161 calls：mean **2.021 ms**、max **160.3 ms**；`bufferData` 44 calls：max **0.3 ms**。這些是巢狀於 renderer submission 的 JavaScript／WebGL API CPU 呼叫時間，不是 GPU execution time，也不可與外層 scope 相加。
- Input events **218**；Raycaster **40** 筆且全部正確標記為 `pointerdown`，mean **25.075 ms**、p95 **53.6 ms**、max **101.4 ms**。Pointer event 到下一個 rendered RAF callback 返回的平均值約 **396–426 ms**（依事件類型），max **809.9 ms**；event timestamp age 不是 OS hardware latency 或實際 display presentation latency。
- `EXT_disjoint_timer_query_webgl2` supported，但 yarnShadow／sceneRender 都沒有已完成 samples；capture end 尚有 **28 pending**，disjoint／errors／skipped 均為 0。GPU 執行時間與 driver/backpressure 因果仍未確定；不得由 CPU GL call duration 推論 shader 是唯一瓶頸。
- 結論：嚴重 frame starvation 已再次重現；15 秒仍只有 14 個 callbacks，故延長至 30 秒以取得更多歸因樣本。這不是穩態 FPS 測量，也不會自行改善掉幀。測試頁 profiler 已改成 30 秒、64 query slots；尚未經 Chrome／WebGL 實機確認。

## Stage 5 correctness baseline

- **仍未完成**。現有 profiler 只輸出 timing／WebGL counters，沒有逐 fixed substep 的 stocking node／velocity、collision／stitch-copy、contact field、skirt pos／prev 或 tolerances；native serial／parallel matching 不能充當 HTML golden oracle。
- 下一個正確性閘門仍是獨立、可重複的 HTML reference capture：凍結 deterministic initial state、display/fixed clock、input／wind trajectory，逐 substep 保存必要 state，再接入 native regression。不能用 unscripted performance run 產生的 state 或 native 自產資料冒充 oracle。


## 本輪 profiler 30 秒延長（2026-12-21）

- Source commit：`19c83a5b69ab73d559b88e6aee2fd9517855d8f9`；`tests/html_test/silk_M.html` 的 `DURATION_MS`／按鈕標籤改為 30 秒，WebGL asynchronous query pool 由 32 增至 64。Profiler 其餘 timing scopes、input attribution、interaction snapshots 與應用程式更新順序未改。
- Detail commit：`c06a5c9bee7d40eb061973c76f76181300ade556`；同步 `docs/IMPLEMENT_DETAIL.md` §10.3。
- WORK_LOG commit：`40f52f1737f12f6a2b21ccce4d0a00f4381e9463`；記錄 JSON 判讀、改動與影響界線。
- 這只是測試採樣容量調整，沒有證明 GPU queries 會在 30 秒內完成。仍使用 availability polling，禁止同步 query wait／`gl.finish`／Flush；Chrome／WebGL 新 capture 待實機測試。
- 本輪沒有修改 authoritative `silk.html`、native solver／renderer／HLSL、build、ABI 或人工測試 logs；沒有重跑 Windows build／native regression／D3D11 runtime。

## 已核實、不得再列為「尚未實作」

1. `src/renderer_pick.c::silk_renderer_pick_surface` 讀取 pose 後的 live leg-skin／stocking mesh arrays；skirt simulation initialized 時讀取 simulation-owned current outer／hem meshes。`src/main.c`、renderer、picker 與 drag 共用同一 `SilkBodyTransform`。
2. Yoke／abdomen／pelvic saddle／briefs／waistband 是 body-local 靜態 geometry，並非缺少每幀獨立 deformation update；它們隨共同 body transform 映射。不可把「靜態 rest mesh」誤判成 picker 未同步。
3. Skirt simulation owner 在 dirty flush 時產生 192-bin RGBA hem-edge profile；renderer 建立／更新 192×1 texture，HOSIERY／skin／briefs shader consumers 取用。它不是每腿 1024×1024 intact-yarn depth／coverage target。
4. Hosiery far-to-near transparent draw ordering、Cull Front／Cull Back passes、alpha blending、depth-write disabled，以及 per-leg intact-yarn shadow passes均已 source-integrated；尚待的是逐材質 reference／pixel acceptance，不是缺少這些 source paths。
5. 一般 Debug 使用 Direct3D core runtime，不強制要求 SDKLayers／D3D11 Debug Layer；Feature Level 11_1 仍是硬性要求。

## 下一個工作閘門

1. **先完成 performance attribution retest**：以更新後的 `tests/html_test/silk_M.html` 固定 viewport／DPR／camera／lighting／browser／GPU，重做 30 秒裙料／絲襪拖動及左右鍵 orbit；檢查 `summary.renderBufferDirect`、`renderCalls[]`、`summary.glApiCpuMs`、`glApiCalls[]` 與已修正 pointerdown association 的 `raycasts[]`。在得到這份新 JSON 前，不宣稱本輪找到單一 draw／API root cause，也不據此提交 renderer optimization。
2. **Stage 5 correctness freeze 仍是 solver 修改前的硬閘門**：獨立建立 deterministic HTML reference capture，凍結 initial state、display/fixed clock、input／wind trajectory，逐 substep 保存 stocking node／velocity、collision／stitch-copy、contact field、skirt simulation state 及 tolerances，再接入 native regression。不能用 unscripted performance capture 或 native 自產資料冒充 HTML golden oracle。

其餘未完成 acceptance：逐材質 pixel/reference comparison、120D 實物校準、真正 OS Alt+Tab/deactivation 與實體滑鼠 smoke、clean-machine deployment、完整 Release frame pacing／性能基線。只有 Stage 5 correctness freeze 完成，且 profiler 證實 picker 是瓶頸時，才評估 BVH/refit。

## 測試與驗證政策

1. `scripts/build.sh debug` 必須持續執行完整 `make test`；目前所有 math／geometry／camera／picking／physics／jobs／wool／Win32 tests 仍保護 active contracts，不因單次 PASS 而退役。
2. `scripts/build.sh release` 不執行 standalone regression executables；仍須完成 app／CSO build、package 與 PE audit。
3. 不修改或覆寫人工 `tests/compile.log`／`tests/debug.log` 以製造本輪測試結果。這次讀取的是 repository 現存 blob；本輪沒有在此環境重跑 Windows/UCRT64 build 或 D3D11 runtime。
4. 白色 diagnostic background 依 WORK_PROMPT 保留，除非使用者明確要求移除。
5. 本輪沒有修改 C／HLSL／CSO／Makefile／build script，也沒有複製 `native-d3d11-foundation` 程式碼。

## 本輪進度（2026-12-21）：最新性能 JSON 與 HTML fixed-step capture

### 最新性能 JSON

- 檢查 tests/html_test/silk_M_perf_1797848605577.json，blob 10d5c2e2c5ba94fe43b79aa4df3580a526843edc。30 秒 capture 僅 31 rendered callbacks，effective RAF 0.97 Hz；callback CPU mean 229.574 ms／max 709.6 ms。
- rendererSubmit CPU mean 133.49 ms／p95 334.3／max 518.9；skirtStep mean 28.126 ms、skirtFlush 29.429 ms、physics 20.165 ms。renderBufferDirect 688 samples mean 5.602 ms／max 448.7 ms；drawElements max 152.8 ms，bufferSubData max 164 ms。Renderer／GL timings are nested CPU submission scopes and are not GPU elapsed time。
- Raycaster 36 次、mean 20.047 ms／max 46.9 ms，尚不足以把 BVH 列為優先瓶頸。GPU timer 僅完成 1 筆 sceneRender sample（697.641 ms），結束時 60 pending；不能據此推論 GPU 穩態或指定 shader／mesh／driver 為根因。
- 此 JSON 是 30 秒、非固定互動軌跡的 performance capture，不包含逐 substep solver state；不得作為 Stage 5 correctness oracle。故本輪不改 renderer、HLSL 或 authoritative solver。

### HTML reference capture 工具

- Test-page commits c90009d5de47df806372e0c1f40e13b1ac246e26（初版）及 aac1a6a9a328411ca16211e35b2895d11dadf508（狀態欄位補全）；最終 tests/html_test/silk_M.html blob 為 c5841798da668b2269615aa1742bec2ab5395bf3。新增 ordinary leg patch 與 rise stitch patch 兩種 capture；透過既有 hitCloth()／beginGrab()／targetFromVector()／release() 建立場景和輸入，不重寫 solver。
- 每個 synthetic display frame 固定 1/90 s 且驗證恰好一個 fixed substep；總共 150 frames：前 45 個 frame 執行 world-space drag，step index 45 release，之後 104 個 frame settle。風固定為 enabled／strength 1，capture 暫時覆寫 reduced-motion simulation 差異，並將偏好與來源版本寫入 metadata。
- 保存 initial patch topology／neighbors／copies、legs rest／calmRest／pose／colliders、dress-hull fields、drape constraints／exposure／mapping，以及每步 stocking node／velocity／position／normal／stretch／copies、grab anchorIndex／anchorRest／contactNode／releaseLift、tension、planeNormal、leg pose／collider centers、contact field、drape position／previous／airSpeed／flowDelay／exposure、skirt／hem render state、edge-shadow pixels、reflex／swing／body matrix。Typed arrays 使用 little-endian base64，優先 gzip JSON。Capture 結束後在恢復正常 RAF 前重設 synthetic clock／accumulator，避免時間戳交接造成額外 fixed-step burst。
- docs/IMPLEMENT_DETAIL.md §10.3 已同步上述 input、clock、state coverage、輸出格式及限制；最終 detail commit 612b4d1394cfa1b78e948a64fbaef0ff76dc1ce4，blob 8baafb44eb1b53104dc13efdc2ae33760a93b86e。
- Harness output 故意標示 comparisonReady=false、tolerances=null。它不 dispatch DOM PointerEvent，也不取代 Win32 input replay；尚需 ordinary／rise 各重複擷取、檢查 bitwise／numeric repeatability、制定逐欄 tolerances，並接入 native regression，Stage 5 才能完成。

### 影響與驗證界線

- 本輪變更檔案包括 tests/html_test/silk_M.html、docs/IMPLEMENT_DETAIL.md、docs/WORK_STATUS.md、docs/WORK_LOG.md 與 docs/LAST_WORK_REPORT.md；authoritative silk.html 保持 blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec。沒有修改 native C／HLSL／CSO／ABI、build scripts、manual tests/compile.log／tests/debug.log，也沒有使用 native-d3d11-foundation source。
- GitHub read-back 後，最終 test-page blob c5841798da668b2269615aa1742bec2ab5395bf3 的 7 個 script blocks 均通過 V8 syntax parsing；source structure 確認只存在一個 after-frame hook，並確認 exposure／calmRest／anchorRest／contactNode／planeNormal 等欄位存在。此為 syntax／structure check，不等於 Chrome／WebGL runtime test。
- 本環境沒有執行 Chrome／WebGL capture、Windows/UCRT64 build 或 D3D11 runtime；尚未產生 ordinary／rise reference JSON。既有 Debug／Release PASS 記錄只適用於先前已測試的 native source revision，不覆蓋本輪 test-page change。

### 下一個工作閘門

1. 在目標 Chrome／GPU 環境分別執行 ordinary 與 rise capture；各至少重複兩次，下載輸出的 JSON／JSON.GZ，核對 metadata、150 frames、固定 dt／substep count 和重複性。
2. 取得資料後建立 native decoder／comparator，對照每步 stocking、contact、drape／skirt 與 derived states，再以數據決定逐欄 tolerances；完成 Stage 5 freeze 前不改 authoritative solver。
3. 另外的性能根因仍需同條件下可完成的 GPU samples 與 mesh／draw identity 證據；目前 30 秒 JSON 不足以支持 renderer／shader 優化決策。


## 本輪進度（2026-12-21）：HTML test JSON 直接寫入資料夾

- tests/html_test/silk_M.html source commit：6266e06717d6206c44a29951c28b3afb45cf5370；blob：50714c4d80bf895b2d02de2c7a409566fc1f4060。共用 window.__silkTestOutputDirectory 以 File System Access API 取得 readwrite directory handle。第一次按下 profiler 或 ordinary／rise capture 時選取 tests/html_test；同一頁面工作階段共用，重新載入後重新選取。
- 30 秒 performance JSON 與 150-step ordinary／rise reference JSON／JSON.GZ 皆直接寫入授權目錄；檔名帶 timestamp。capture 完成後才執行 write／close，不在 render／fixed-step 迴圈做 file I/O。寫入失敗保留報表並允許重新選取資料夾重試；reference report 待存期間會鎖住下一次 capture，避免覆寫。
- silk_M_chrome.bat、GPU flags、authoritative silk.html、native C／HLSL／CSO／ABI／build、tests/compile.log、tests/debug.log 均未修改。
- 驗證：GitHub read-back 的 6 個 inline JS blocks 通過 V8 syntax parser；確認舊 createObjectURL()／anchor download 匯出路徑為 0，共用 writer 與兩個輸出流程均存在。Mock File System Access 測試通過 picker／handle reuse／file handle／writable／write／close 路徑。
- **未完成實機驗證**：本環境無法啟動使用者的 Windows Chrome --app／HD 4400，也未實際呼叫 folder picker 或寫入目標磁碟；不能宣稱已確認目標 Chrome policy／driver 可成功儲存。首次使用須在 picker 選取 tests/html_test。未重跑 native build／regression／D3D11 runtime。


## 本輪進度（2026-12-21）：HTML profiler raw sample overflow 完整統計

### 指定 30 秒性能資料

- `tests/html_test/silk_M_perf_1797852364549.json`（blob `0c48c1d395d06b87021e2f9362565dbc062dbe5c`）：Chrome 159／Windows 10、929×973、DPR 1；capture 30 秒。257 callbacks／246 rendered frames，effective RAF 8.51 Hz；callback CPU mean 99.857 ms，rendered callback mean 104.319 ms。1,195 fixed steps，mean 4.858／rendered frame。
- 該次 CPU stages mean：`reflexPose` 16.837 ms、`physics` 19.111 ms、`skirtStep` 26.437 ms、`fixedStepTransaction` 45.684 ms、`skirtFlush` 31.765 ms、`rendererSubmit` 2.084 ms；transaction 與其內部 fixed-step stages 不可重複相加。`renderBufferDirect` raw samples 4,096，overflow 1,409；GPU timer extension 不支援。
- `tests/html_test/silk_M_perf_1797852527077.json`（blob `02b83bba2608a399b4eb3947da0dff0e8d8c3dde`）：相同 browser／viewport／DPR；297 rendered frames，effective RAF 9.84 Hz；callback CPU mean 87.963 ms。1,457 fixed steps，mean 4.906／rendered frame。
- 該次 CPU stages mean：`reflexPose` 15.256 ms、`physics` 10.450 ms、`skirtStep` 26.386 ms、`fixedStepTransaction` 36.938 ms、`skirtFlush` 29.212 ms、`rendererSubmit` 1.911 ms。`renderBufferDirect` raw samples 4,096，overflow 2,595；`glApiCalls` raw samples 8,192，overflow 1,417；GPU timer extension同樣不支援。
- 兩份 capture 都是 unscripted performance run，不是 fixed-step correctness oracle。兩次均未取得 GPU elapsed samples，故不能作 GPU bottleneck 判斷。CPU stages 是 profiler scopes，transaction 包含內部工作；不能把所有 stage 相加，也不能僅憑這兩份報表決定改動 solver／renderer。RendererSubmit 是 CPU WebGL submission，不是 GPU 執行時間。

### 本輪修正

- `tests/html_test/silk_M.html` 最終 source commit：`835366fa774e329f1929cba575ed99e0756e87ab`；blob：`dc413ec177d649912af4ed478eba0ca31b82c74b`。
- Raw per-call timeline 上限仍為 `renderCalls=4096`、`glApiCalls=8192`。每次攔截到的 render call duration 另寫入 per-pass numeric accumulator；draw／buffer API duration 另寫入 per-method accumulator。Summary 的 render count／distribution／pass distribution，以及 GL method count／distribution／total，現在以完整 capture 的 accumulator 計算，不再只看 raw prefix。
- 新增線上 bounded top-K retention：全程最慢 16 個 render calls、12 個 GL API calls；不需為此保存所有 per-call object。新增 `rawSamplesStored`／`rawSamplesDropped` 與 `glApiRawSamplesStored`／`glApiRawSamplesDropped`，並在 metadata 說明 raw timeline 是 bounded detail、summary 涵蓋全程。Top-K 以未四捨五入 duration 排序，輸出時才按既有精度格式化。
- 此修改不會回填已產生的兩份舊 JSON；被 raw sample cap 丟棄的逐呼叫紀錄無法從既有檔案還原。完整 per-call distribution 必須由新版測試頁重新 capture。
- `docs/IMPLEMENT_DETAIL.md` §10.3 已同步；detail commit：`b5311359de73497a991721bb65afd5ad16fc66cb`，blob：`26b6e90b093e09b331b3bad628ce64e15a90d518`。

### 遞迴影響與驗證界線

- 修改只在 test-only profiler wrapper／summary accumulator；沒有改變 HTML `animate()`、`physics()`、`drape.step()`、`drape.flush()`、pointer handling、reference capture clock／input path、File System Access writer 或 authoritative `silk.html`。沒有修改 native C／HLSL／CSO／ABI、build scripts、native tests、`silk_M_chrome.bat` 或人工 `tests/compile.log`／`tests/debug.log`；沒有使用 `native-d3d11-foundation` source。
- 驗證：GitHub read-back 確認修改後 profiler script 通過 V8 Function syntax parsing；synthetic accumulator test 以 6,000 render samples 與 10,000 GL samples 驗證完整統計 count／mean／percentile／max、raw cap／overflow 及全程 top-K retention。此為 source／synthetic test，不是 Chrome／WebGL runtime test。
- 尚未在目標 Chrome／GPU 重跑 profiler，故本輪不能宣稱實際報表已證明新的 overflow summary 行為；尚未重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。人工 build/debug logs 保持原樣，原有 PASS 仍只對應其測試版本。
- Stage 5 correctness freeze 仍未完成；ordinary／rise HTML reference capture 的至少兩次重複性驗證、native decoder／per-field comparator、tolerance 建立與接入 regression 仍是下一道 correctness gate。

## 最新追加狀態（2026-12-21：150-step reference capture schema V2 與指定 profiler JSON）

### 使用者指定的最新 30 秒 profiler captures

- [ordinary：silk_M_perf_1797859895166.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797859895166.json)，blob 3c8acceb6a97214ad94bdd2df6152a8f18c4dd75：30 s、274 rendered frames、9.10 Hz、1,352 fixed steps；callback CPU mean 87.918 ms。主要 CPU means：physics 7.258 ms、skirtStep 26.779 ms、skirtConstraints 24.273 ms（巢狀於 skirtStep）、skirtFlush 30.364 ms、skirtFlushHemFacing 14.545 ms（巢狀於 skirtFlush）、rendererSubmit 2.008 ms。GPU query：sceneRender n=272、mean 29.778 ms；yarnShadow n=273、mean 4.266 ms；dropped／disjoint／errors／skipped 均為 0。
- [rise：silk_M_perf_1797859963705.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797859963705.json)，blob 9c8881edfeaf31947d89ef7ad0c01cbda1492c54：30 s、321 rendered frames、10.64 Hz、1,574 fixed steps；callback CPU mean 82.913 ms。主要 CPU means：physics 4.678 ms、skirtStep 26.995 ms、skirtConstraints 24.488 ms（巢狀）、skirtFlush 31.386 ms、skirtFlushHemFacing 15.010 ms（巢狀）、rendererSubmit 2.040 ms。GPU query：sceneRender n=319、mean 28.597 ms；yarnShadow n=319、mean 3.204 ms；dropped／disjoint／errors／skipped 均為 0。
- 兩份都是 30 秒 unscripted profiler captures，不是 150-step correctness oracle，也不是 matched ordinary/rise A/B。互動狀態與 frame／substep 數不同，不能把 callback／stage 均值差異歸因於 patch scenario。CPU parent／child stages 不可相加；rendererSubmit 是 CPU submission，sceneRender／yarnShadow 才是非同步 GPU query scope。兩檔的 bufferUploadBytes 約 695.9／715.6 MB 是 30 秒累計上傳流量，不是 JSON 檔案大小或常駐記憶體。

### V2 reference exporter

- 原 V1 每一 frame 都重複保存完整 skirt position／normal、hem-facing position／normal、edge-shadow pixels，並將每個 patch node 的 rest／position／normal／stretch 與 stitch copies 一起重存；這些大部分屬於固定資料或由每步 solver state 推導出的 derived outputs。
- tests/html_test/silk_M.html 現改用 schemaVersion=2：仍嚴格執行 150 次、每次 1/90 s 的 fixed steps，保留每步 stocking displacement／velocity／previous、leg pose／collider centers、reflex／swing／body transform、sparse contact field、完整 drape dynamic arrays 與 clocks／inputs；topology、rest、links、mapping 等固定資料只在 initial 存一次。
- Hosiery patch position／normal／stretch／stitch-copy outputs 與 skirt／hem／edge-shadow derived arrays 改為在 step indices [0,44,45,46,74,119,132,133,149] 保存完整 checkpoints；其餘 141 frames 不再重複寫入這些 derived render arrays。150 個 physics steps 未減少。
- tests/html_test/reference_repeatability.html 支援 V1 與 V2；V2 會驗證每步 8-float/node dynamic layout、9 個 checkpoint 的位置及 geometry descriptors，並逐欄比較所有 per-step dynamic state 與 checkpoint outputs；缺 checkpoint 或陣列長度錯誤會拒絕比較。不同 schemaVersion 不可混比。
- 這是對大檔案的結構性減量，尚未取得目標 Chrome 的實際 gzip 大小；不可宣稱已實測減少多少 MB。此格式將 full render-derived output 降為 checkpoints，與 IMPLEMENT_PLAN §8.1 原「每步 render vertex」資料要求存在明確差異；Stage 5 仍須確認這 9 個 checkpoints 是否足以作 acceptance，否則應進一步採用 streaming／binary trajectory 以保留每步 render vertices，不得宣稱已 freeze。

### 遞迴影響檢查、驗證與限制

- 僅修改 test-only tests/html_test/silk_M.html 的 reference serialization、tests/html_test/reference_repeatability.html 的 V1/V2 validation，以及 IMPLEMENT_DETAIL／WORK_LOG／WORK_STATUS／LAST_WORK_REPORT。沒有修改 silk.html、source solver／geometry／camera／input／render behavior、native C／HLSL／CSO／ABI、build scripts、native tests 或人工 tests/compile.log／tests/debug.log；沒有照搬 foundation branch 原始碼。
- V8 Function syntax parsing：capture harness 與 comparator inline script PASS。Synthetic tests：ordinary／rise V2、V1 backward compatibility、150-frame／9-checkpoint layout、dynamic patch 8 floats/node、derived output 7 floats/node／copy、empty patch、missing checkpoint／corrupt initial／missing metadata rejection、compatibility check 均 PASS。期間發現並修正 comparator geometryKeys scope bug，修正後全套重跑通過。以上不代表目標 Chrome／WebGL／File System Access integration。
- 本輪未執行 ordinary／rise 150-step capture，未產生新 oracle JSON，未量得新 gzip 檔案大小；未執行 Windows/UCRT64 Debug／Release build、native regression、D3D11 runtime 或 real-GPU tests。人工 logs 未更動，其既有 PASS 只適用原記錄的 source revision。
- Stage 5 未完成。除至少兩次 ordinary／rise V2 repeatability capture、合理 per-field tolerances、native decoder／comparator 與 regression 外，尚須決定 §8.1 每步 render-vertex oracle 的覆蓋方式。Stage 5 前仍不改 authoritative stocking／skirt solver 或 HLSL。


## 本輪實作 checkpoint（2026-12-23：stocking derived-data staged normal scratch reuse）

### 選擇依據與起始 baseline

- 開始時 branch HEAD：c6eb91bb481fcac975bf0ded421acbeeeb07aa82。使用最新人工 tests/debug.log 的 profile 作為選擇依據：stocking.derived_data parent scope n=577、avg 5.4824 ms；這是操作整體成本，不應當作任何單一子步驟的時間。
- 程式碼追蹤 silk_stocking_update_derived_data → silk_stocking_rebuild_chart_range → silk_geometry_rebuild_stocking_derived_data，發現呼叫端已配置每個 chart 的 normal_buffers，但 geometry helper 又 calloc 一份完整 normal array，再 memcpy 回呼叫端 scratch。這是重複的 temporary allocation 與完整 array copy。
- 修改前 compile log blob 7a8db47654a66b6e0edb28a3efa9f53471bb95ab：3,388,958 assertions、113 fixed-step trajectory matched、jobs／wool PASS、Win32 input 17/17、Debug／Release build、19 SM5.0 entrypoints、package／PE audit PASS。
- 修改前 Debug log blob c934512aec4a3b1f29d78ff0452343b28d7f4af1：FL 11_1、1,291 frames、29 CPU metrics、11 GPU metrics、4 dropped GPU samples、0 query errors、normal shutdown。

### Source／regression 修改

- Source 與 test commit：[ac398bfe7cfae4475d32bc4042436884a66c2cd5](https://github.com/einekuhmachtmuh/silk/commit/ac398bfe7cfae4475d32bc4042436884a66c2cd5)。
- src/geometry.c 將原 geometry builder 抽出 shared internal implementation，新增 silk_geometry_rebuild_stocking_derived_data_staged。Public helper 保留原本 private temporary + success copy 行為；staged helper 直接把 triangle normals 累積到 caller-owned normal scratch，不再為同一 chart 另外 calloc 一份完整 normals，也不再做完整 normals memcpy。
- Staged helper 仍清零 caller scratch；沒有省略必要的 normal zero initialization。其失敗時 scratch 可被部分覆寫，但 bounds outputs 不變；正式呼叫端是上層 transaction 的 scratch，失敗時整組 scratch 被丟棄。
- src/stocking.c 僅將 transaction chart callback 改成 staged helper；現有兩 chart scratch allocation、strain／rise-stitch 計算、finite check 與 final atomic commit 不變。沒有修改 solver／fixed-step／materials／mesh geometry／GPU owner。
- 加入四個 Debug CPU child scopes：stocking.derived_data.chart_rebuild、stocking.derived_data.strain、stocking.derived_data.stitch_normals、stocking.derived_data.validate_commit；parent stocking.derived_data scope 保留。Debug CPU metric capacity 32 → 40。
- tests/math_test.c 在既有 silk_test_stocking_derived_data_failure_is_atomic 中，對兩 chart 比較 public 與 staged normals 的完整 byte array，並 exact compare bounds center／radius；原有 NaN injection 與兩 chart outputs unchanged checks 保留。

### 遞迴影響與驗證界線

- 已盤點新增 helper 的所有呼叫位置：production 僅 chart rebuild callback 呼叫 staged entrypoint；tests 額外直接呼叫，對照 public helper。既有 public helper signature 與 failure contract 保持不變；新增一個 helper symbol，未更動既有 struct layout。
- Triangle/index iteration、double edge/cross-product 計算、每頂點加總次序、U seam／saddle-boundary normal policy、bounds center/radius 算法均未改；只改 normal accumulation destination。兩 chart 仍各自寫獨立 scratch ranges；synchronous silk_jobs_parallel_for join 後才執行 strain／rise normals／finite validation／commit。
- Failure path：staged helper 的 scratch 內容可能部分改變，但 top-level transaction 不發布 normals、stretch、bounds，並於 cleanup 釋放 scratch。Public helper仍使用 temporary array，因此自身 output failure atomicity 未變。Regression 保留並延伸原 atomic test。
- silk.html、IMPLEMENT_PLAN.md、HLSL／CSO、shader entrypoints、renderer／GPU ownership、input／camera、solver order、collision／contact、fixed-step 與人工 logs 均未修改。IMPLEMENT_PLAN.md §8.2 已涵蓋 profile-first 與 derived-data reuse，因此不另改計畫。
- 四個 child timer 均巢狀於 parent scope；child averages 不可與 parent 相加。CPU metric table slots 增至 40，修改前共有 29 CPU metric labels，為新增四個 labels 保留容量。
- GitHub source／test commit 已 read-back；但本環境沒有目標 MSYS2 UCRT64／D3D11 runtime。Post-change Debug regression、Release build／PE audit、D3D11 FL 11_1 runtime、視覺驗收與 post-change timing 全部 pending。使用者先前回報的正常畫面不涵蓋此 commit，修改前 compile／debug logs 也不驗證此 commit。

### 下一個驗收 gate

1. 目標 Windows/UCRT64 執行 scripts/build.sh debug，重跑完整 math/profile/geometry/skirt、jobs、wool、Win32 input tests，確認新增兩 chart staged/public exact-output comparisons 與既有 atomicity fixtures。
2. 執行 scripts/build.sh release，確認 app build、19 個 SM5.0 entrypoints、package／PE audit。
3. Debug／Release 啟動 D3D11 FL 11_1，重做 stocking pull／release-settling，確認 skirt interaction、normal seams、bounds、畫面與正常 shutdown。
4. 以相同場景與操作 workload 取新 stocking.derived_data.chart_rebuild、.strain、.stitch_normals、.validate_commit distribution，與修改前 parent baseline 對照；不得將巢狀 scopes 相加，也不在取得資料前宣稱 speedup。


## 本輪文件工作 checkpoint（2026-12-23：DeepSeek hosiery rendering advice integration）

- 完全覆寫 `docs/DEEPPSEEK_ADV.md`，新 blob `922d09fbd9db63dd96738685d54d44129ac7112e`，343 lines。原始 DeepSeek 建議 `docs/deepseek_markdown_20261223_28c703.md` 已完整讀取；並核對 WORK_PROMPT、IMPLEMENT_PLAN §§8–9.1、IMPLEMENT_DETAIL §7.10、HOSIERY_PHYSICS_ROADMAP、HOSIERY_DENIER_AND_RENDERING、D3D_11_1_OPT_GUIDE、active hosiery／skin HLSL、renderer 與人工 logs。
- 綜合結論：採納 reflection／pore transmission／fiber transmission 分層；保留現有 anisotropic GGX 作 baseline；LTC sheen、isotropic lobe、roughness 0.55／0.45 與 DeepSeek 所列 porosity／transmission constants 僅列候選或暫緩，不直接落地。DeepSeek 的 alpha/transmission 合成、strain proxy、fiber diameter shrink 與 hard step lock 需重定義；現有透明 legs pass 與 intact-yarn shadow 已存在，不可按過時條件式假設重做。
- 指定 pbs.twimg.com PNG 本輪直接讀取／下載失敗。文件明確把 DeepSeek 對目標圖的文字描述標示為待驗證假說，沒有宣稱已獨立目視圖片或做 pixel matching。取得圖片檔後才補獨立影像觀察。
- 已讀 D3D_11_1_OPT_GUIDE；本輪未修改 HLSL、renderer、material constants、shader ABI、render pass、IMPLEMENT_PLAN 或 IMPLEMENT_DETAIL。這是文件分析／設計整合，不是 shader implementation 或性能優化。
- Debug log 當前記錄 FL 11_1、1,083 frames、33 CPU／11 GPU metrics、正常 shutdown；stocking derived-data 四個 child scopes 各 480 samples。CPU child scopes 巢狀於 parent，GPU scopes 不能相加成 frame time。compile.log 記錄 3,388,958 assertions、jobs／wool、Win32 input 17/17、Debug／Release builds、19 SM5.0 entrypoints 與 package／PE audit；不擴張其覆蓋範圍。
- GitHub read-back 已確認 DEEPPSEEK_ADV.md 新 blob、主要章節、相對連結與目標圖片不可讀取聲明；本輪只變更文件，不宣稱有實機視覺驗收。

### 下一個 gate

取得指定 PNG 原始檔後，補做獨立的視覺特徵與拍攝條件不確定性記錄；之後固定相機／光源／曝光／背景／姿勢建立 A/B baseline。只有材料輸入與 compositing contract 明確後，才進入 HLSL 修改；任何 shader optimization 仍須遵守 IMPLEMENT_PLAN §8.4。


## 本輪文件工作 checkpoint（2026-12-23：uploaded hosiery target image analysis）

- 使用者直接上傳目標照片後，已檢視目前可讀附件副本（1887×2048、RGB、WebP、sRGB ICC；無可用相機／曝光 EXIF）。照片原始來源 URL 為 https://pbs.twimg.com/media/FZKcu4DaMAg3ag6?format=png&name=4096x4096；本輪觀察基於對話附件中的可讀副本，不宣稱取得原 URL 的原始 4096 尺寸 PNG 位元資料。
- 直接觀察：褲襪呈深藍黑／冷炭灰；表面低光澤、寬幅柔和亮度變化，沒有明確窄長高強度高光；可見細密、低對比 knit texture，沒有清楚毛羽或可解析的大型開孔；臀部／大腿上部存在較透區域及邊界清楚的弧形深色寬帶；凸起膝部有局部偏膚色／紫灰的透出感；小腿與足部大部分仍深色、高覆蓋；交疊腿有接觸陰影與多層覆蓋。
- 機制界線：上部 band 可能來自 panel／reinforcement／雙層／摺疊或陰影，不能從單張照片判定；膝部 patch 可能同時受 strain、curvature、coverage 與 illumination 影響；交疊變暗不能全解釋為單層 albedo。照片不提供 porosity、BTDF、IOR、F0、roughness、DPF、yarn diameter 或染料吸收的定量值。
- 完全覆寫更新 docs/DEEPPSEEK_ADV.md，blob 556712f402d11202df4f1e539acdd519ba48e870，387 lines。新增照片證據邊界、直接視覺觀察表、觀察／假說分層，修正 DeepSeek 對膝部不透與絨感的描述；將 garment construction／zone identity、strain、knit geometry、layer count 分開，拒絕以單一 strain scalar 解釋所有帶狀差異。更新材質 layer table、metadata gate、A/B baseline 與交疊姿勢驗收。
- 本輪沒有修改 HLSL、renderer、material constants、shader ABI、render pass、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、D3D_11_1_OPT_GUIDE、source 或人工 logs；沒有執行 shader build、D3D11 runtime、GPU profile 或實物量測。照片只作 qualitative visual target，不作物理參數反推。
- 此 addendum **取代前一份 DeepSeek integration checkpoint 中「目標圖片尚不可讀」的 current-state 判斷**；舊紀錄保留作當時歷史，不再代表本輪狀態。
- GitHub read-back 確認新文件 blob、主體段落、layer table、acceptance matrix 與相對內部文件連結。

### 下一個 gate

固定相機／光源／曝光／背景／姿勢，建立近、中、遠距 baseline，另保存上部 band、膝部透出與交疊區局部對照。取得產品結構或實物量測前，不把 band 斷言成特定 panel，也不把局部透視反推出 porosity／BTDF。任何 HLSL 修改或優化仍須遵守 WORK_PROMPT 與 IMPLEMENT_PLAN §8.4。


## 本輪工作（2026-12-23：hosiery shader 視覺響應第一階段）

- 直接讀取 `ref/FZKcu4DaMAg3ag6_M.png`（2143×2325 RGBA8／sRGB；blob `59becd12219ee701c7e3c5fbe5c44be24b554676`），並檢視近景 `tests/test_general_debug1.png`（blob `cd4a30142c4fc15362d5f50a1e6eddd4849c472c`）與遠景 `tests/test_general_debug2.png`（blob `d48aeea400dfb99bbf5db56d06d86b8695236489`）。目標是深藍黑、低光澤、低對比細紋；近景實機紋理過於規律／突出，遠景布面相對偏灰。
- 在 `shaders/hosiery.hlsl` 將未校準 dye 由 (0.092,0.091,0.098) 調整為 (0.028,0.033,0.050)；新增 coverage gain 0.60、color gain 0.48，縮放現有 detail lanes 及 stretched-knit 的 alpha／color 貢獻。四個 lane 的公式、頻率、`fwidth` footprint filtering、GGX、F0／roughness、0.966 legacy density、透明 pass、yarn shadow 及 C/HLSL ABI 均保持不變。
- 這是 qualitative visual-fit candidate，不從照片推定 panel construction、porosity、transmission、IOR、F0、roughness 或 dye spectrum；`docs/DEEPPSEEK_ADV.md` 僅作既有設計內容參考，本輪未將它當作逐條 DeepSeek 建議的比較目標，也未修改該文件。
- 遞迴檢查範圍：pixel-shader entrypoint／detail lanes／coverage-alpha 輸出、C/HLSL constant-buffer 與 vertex ABI、renderer blend/depth/cull、far/near leg order、yarn-shadow／skin receiver、runtime resource ownership；本次 source diff 僅在 hosiery PS 常數與 lane response 項。未修改 C source、silk.html、textures、CSO、tests、shader entrypoints 或 runtime resource lifecycle。
- 本輪僅完成 source-level replacement／差異檢查與 GitHub read-back；未在本環境執行 UCRT64 Debug／Release build、SM5.0 D3DCompile、Windows D3D11.1 runtime、GPU timing 或新的實機截圖。現有 `tests/compile.log`（3,388,966 assertions、19 shader entries）與 `tests/debug.log`（FL 11_1 runtime）為本次修改前的最新人工紀錄，不代表新 shader 已通過驗收；兩份 log 均未修改。
- 下一個 gate：目標 Windows/UCRT64 重新執行 `scripts/build.sh debug` 與 `scripts/build.sh release`，再以與 debug1／debug2 相同相機、姿勢、viewport 取得近／遠距新圖，判斷色調與紋理是否改善。

## 2026-12-27 Markdown／LaTeX 全 branches 文件規則查核

- 依本 branch WORK_PROMPT 與 native-armv8-dev 的 GITHUB_MARKDOWN_LATEX_RULES，完成 repository 全 8 branches、40 份非核心文字文件掃描；本 branch 2 份文件命中。
- docs/HOSIERY_DENIER_AND_RENDERING.md：7 個一般美元符號 inline math 改成 repository 反引號形式；1 個細空格簡寫改為 thinspace。Commit 30644e7627cceddbe8f84959dc934ee365bb7e5c；blob ac358a41abdb862ca1bdeb507cb788290a8d4477。
- docs/deepseek_markdown_20261223_28c703.md：1 個一般美元符號 inline math 改為 repository 反引號形式。Commit 0fa7326fdb0cc534c4dac23230aacb2960c91002；blob 58a0eb7a721b745fcc434090109edf0f88d11354。
- 最終 read-back：兩文件分別含 15、25 個 math spans，違規均為 0。沒有更動其物理／shader 內容、程式碼範例、章節或連結。
- tests/compile.log、tests/debug.log 已完整讀取且未修改；本輪未執行 build、regression、D3DCompile、D3D11 runtime 或實機驗收。只完成 source-level 靜態掃描與 read-back。
