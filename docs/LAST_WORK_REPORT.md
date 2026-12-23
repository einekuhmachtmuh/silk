# 本輪工作報告（2026-12-23）

## 結論

已在 `native-d3d11-stable-0.0` 完成兩項由現有 CPU stage metrics 選出的 skirt hot-path source optimizations，擴充 near-limit drag regression，並同步工作／實作文件。

- Source commits：normal [203b66f](https://github.com/einekuhmachtmuh/silk/commit/203b66fc658bff6d5693ac1f5e47f95cac757f9d)、bounds [47d1cce](https://github.com/einekuhmachtmuh/silk/commit/47d1cce0ee1f12407bd1180512b3fbe0d4e75156)
- Regression commits：normal [bffbfc7](https://github.com/einekuhmachtmuh/silk/commit/bffbfc7b88c27ffe6199ddd37261e4a4587eee31)、bounds [8db6507](https://github.com/einekuhmachtmuh/silk/commit/8db65072713e19ead190c8addf27e159e07efe23)
- 文件 commits：IMPLEMENT_DETAIL [b1bc506](https://github.com/einekuhmachtmuh/silk/commit/b1bc50658d0663299182aaa56a60d3d1d82b504c)、SILK_REF [f74558c](https://github.com/einekuhmachtmuh/silk/commit/f74558c0a6b72db0801c1116efffa29c7e08ad10)、WORK_LOG [665a2a2](https://github.com/einekuhmachtmuh/silk/commit/665a2a2ae08d9cbec3fb3cd193ea65cebcea09e4)、WORK_STATUS [2d04425](https://github.com/einekuhmachtmuh/silk/commit/2d04425d618712e67d403742e43d9836af3f9cf2)。

**本輪沒有執行目標 Windows/UCRT Debug／Release build、regression 或 D3D11 runtime，亦沒有修改後的 timing。** 因此不能宣稱新 source 已編譯通過、regression PASS、畫面修改後仍正常或實測效能提升。使用者回報的最新 Debug／Release 畫面正常，是本輪修改前的基線。

## 選擇依據

本輪開始時讀取的最新人工 `tests/debug.log`：

- Blob：`aed7f9d18b97e327fd468b9b5d26c69087bc0f9b`。
- D3D11 Feature Level 11_1；749 frames；25 CPU metrics；11 GPU metrics；GPU query errors 0；dropped samples 4。
- Hem-facing child averages：row_setup 0.0019 ms、vertices 1.6219 ms、normals 2.0556 ms、seam 0.0028 ms、bounds 1.3807 ms。Parent hem_facing 5.0660 ms；parent 與 children 為巢狀計時，不可相加。
- 在該組 children 中，`skirt.hem_facing.normals` 平均值最高，`bounds` 次之，因此依序選擇兩個 CPU hot paths；並未從這些 CPU 數字推論 HLSL／GPU solver bottleneck。

最新人工 `tests/compile.log`：

- Blob：`fae5f52cd63e2c9b2ef8a516df2ab032a72c33de`。
- Debug／Release build、19 個 SM5.0 entrypoints、math suite 3,367,606 assertions、native serial／parallel 113-step trajectory matched、Win32 input 17/17、package／PE audit 均記錄 PASS。
- 此 log 覆蓋 hem-facing row descriptor source，但早於本輪 normal／bounds arithmetic 與 regression source，不可作為本輪修改的驗證證據。

## 修改內容

### `src/skirt.c::silk_skirt_build_mesh_normals`

每個 vertex 的 area-weighted normal sum，原以巢狀 `hypot(hypot(nx, ny), nz)` 求長度；現在改為 `sqrt(nx*nx + ny*ny + nz*nz)`，另檢查 squared magnitude 是否 finite。

保持不變：indexed triangle traversal、double face cross products、依原順序把 face cross 累加至三個 vertices、`1.0e-20` normalization threshold、zero-normal fallback、各輸出分量除以 magnitude、finite checks 與 allocation cleanup。不同浮點運算路徑可能產生末位 rounding 差異，不宣稱 bitwise identity。

### `src/skirt.c::silk_skirt_build_mesh_bounds`

保持第一遍 finite coordinate validation／AABB min-max、AABB midpoint center、finite／FLT_MAX checks 及 float radius 的 `nextafterf(..., INFINITY)` outward rounding。第二遍逐 vertex 距離改成 squared distance，追蹤最大 squared value，最後只做一次 `sqrt`。AABB center 與保守 outward rounding 語意保留；nested `hypot` 與 squared sum／sqrt 的 double rounding 可能讓 radius 最末位略有差異。

兩個 helpers 的 call sites 均由 skirt 模組建立 fixed-grid meshes，不套用至 stocking／skin 或 arbitrary imported geometry。Normal mesh 最大 topology 是 hem-facing 152,064 indices（50,688 triangles）；座標 components 為 finite float，normal sums／distance intermediates 使用 double。這個固定數值範圍下 squared values 遠低於 double overflow；若 helper 未來擴用至任意 imported meshes，需重新審查此界限。

### `tests/math_test.c::silk_test_skirt_direct_drag`

沿用既有八步 near-limit drag／flush fixture。現在逐一檢查 outer 與 hem-facing normals 為 exact zero vector，或長度距 1 不超過 1.0e-5；並檢查各頂點皆落在對應更新後的 bounding sphere 內（1.0e-6 model-unit test tolerance）。原有 finite position／normal／UV、hem row UV-v consistency 與 cyclic angular-order checks 保留。

新增 tests 尚未執行；它們檢查 zero-or-unit normal 與 sphere containment invariants，不是與舊版逐分量 bitwise oracle。

## 遞迴影響檢查

- Normal／bounds helper call sites 已逐一回讀；它們只處理 skirt-owned fixed-grid meshes，沒有擴張到 stocking／skin。
- Face cross formula、triangle／index accumulation order、zero fallback／threshold、AABB center 定義與 radius outward rounding 保留。
- Flush stage order、fail-fast path 及 dirty clear point 均未改：mapping → panel separation → outer normals → normal seam → outer bounds → hem-facing normals／seam／bounds → edge profile。
- 沒有修改 mesh topology／indices、solver／contact／fixed-step、camera／pointer、renderer／GPU uploads、HLSL／CSO／ABI、build scripts 或 `silk.html`。
- `IMPLEMENT_DETAIL.md` §5.6 已記錄兩項計算路徑與驗收條件；`SILK_REF.md` §14.17 更新 stable source／test line index；`WORK_LOG.md` 與 `WORK_STATUS.md` 已同步。總體 `IMPLEMENT_PLAN.md` 原有 profiling-first／CPU optimization 原則已涵蓋本項，無需重寫。
- 使用者回報的正常 Debug／Release 畫面及起始人工 logs 都早於本輪 source／test 修改，不能轉作本輪驗收證據。Branch 沒有可用 push-triggered GitHub Actions workflow run；本輪只完成 GitHub read-back 與靜態 call-site／stage-order 檢查。

## 尚未完成與下一 gate

尚未完成：

1. 目標 Windows/UCRT `scripts/build.sh debug`（含完整 `make test`）。
2. 目標 Windows/UCRT `scripts/build.sh release`、SM5 compilation 與 package／PE audit。
3. 新增 normal invariant／bounds containment regression 的實際執行。
4. 修改後 Debug／Release D3D11 Feature Level 11_1 runtime 與畫面驗收。
5. 同一 scene／camera／drag 操作下新的 `skirt.hem_facing.normals` 與 `bounds` CPU timing。

應先完成目標 Windows Debug／Release 與 runtime gate，再以相同操作重收 metrics。只有新的 timing 才能判斷兩項 arithmetic substitutions 是否帶來實際效能改善；不能以 source 操作數減少替代實測。
