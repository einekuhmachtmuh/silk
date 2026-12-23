# 本輪工作報告（2026-12-23）

## 結論

已在 `native-d3d11-stable-0.0` 完成一項由最新可用 CPU stage metrics 選出的 skirt normal hot-path source optimization，並更新 regression 與相關文件。

- Source commit：[203b66f](https://github.com/einekuhmachtmuh/silk/commit/203b66fc658bff6d5693ac1f5e47f95cac757f9d)
- Regression commit：[bffbfc7](https://github.com/einekuhmachtmuh/silk/commit/bffbfc7b88c27ffe6199ddd37261e4a4587eee31)
- 文件 commits：IMPLEMENT_DETAIL [d68de3c](https://github.com/einekuhmachtmuh/silk/commit/d68de3c864d3d3b5509ac8467e7dd5d0ab031961)、SILK_REF [2baf731](https://github.com/einekuhmachtmuh/silk/commit/2baf7311a7db0e3356ef2ff6922780e59da95178)、WORK_LOG [15bf3f7](https://github.com/einekuhmachtmuh/silk/commit/15bf3f7f54c5f5baf72d4b8e12bafd36c7dfd4bc)、WORK_STATUS [08f5c56](https://github.com/einekuhmachtmuh/silk/commit/08f5c563f38271b6112d72d8e17256d5498607e0)。

**本輪沒有執行目標 Windows/UCRT Debug／Release build、regression 或 D3D11 runtime，亦沒有本輪 timing。** 因此不能宣稱新 source 已編譯通過、normal regression PASS、畫面修改後仍正常或實測效能提升。使用者回報的最新 Debug／Release 畫面正常，是本輪修改前的基線。

## 選擇依據

本輪開始時讀取的最新人工 `tests/debug.log`：

- Blob：`aed7f9d18b97e327fd468b9b5d26c69087bc0f9b)。
- D3D11 Feature Level 11_1；749 frames；25 CPU metrics；11 GPU metrics；GPU query errors 0；dropped samples 4。
- Hem-facing child averages：row_setup 0.0019 ms、vertices 1.6219 ms、normals 2.0556 ms、seam 0.0028 ms、bounds 1.3807 ms。Parent hem_facing 5.0660 ms；parent 與 children 為巢狀計時，不可相加。
- 在該組 child scopes 中，`skirt.hem_facing.normals` 平均值最高，因此選擇優化它，而不是猜測 HLSL 或 solver 是瓶頸。

最新人工 `tests/compile.log`：

- Blob：`fae5f52cd63e2c9b2ef8a516df2ab032a72c33de)。
- Debug／Release build、19 個 SM5.0 entrypoints、math suite 3,367,606 assertions、native serial／parallel 113-step trajectory matched、Win32 input 17/17、package／PE audit 均記錄 PASS。
- 此 log 覆蓋 hem-facing row descriptor source，但早於本輪 normal arithmetic／test source，不可作為本輪修改的驗證證據。

## 修改內容

### `src/skirt.c`

`silk_skirt_build_mesh_normals` 對每個 vertex 原本用巢狀 `hypot(hypot(nx, ny), nz)` 求 area-weighted normal sum 的長度；現在改用 `sqrt(nx*nx + ny*ny + nz*nz)`，另檢查 squared magnitude 是否 finite。

其餘保持不變：indexed triangle traversal、double face cross products、依原順序將 face cross 累加至三個 vertices、`1.0e-20` normalization threshold、zero-normal fallback、每個輸出分量除以 magnitude、finite checks、allocation failure cleanup 均未改。此為不同浮點運算路徑，末位 rounding 可能不同，不宣稱 bitwise identity。

該 static helper 的全部 call sites 都由 skirt 模組建立固定 grid meshes：rest outer、hem-facing、runtime outer、runtime hem-facing。最大 mesh 為 hem-facing 的 152,064 indices（50,688 triangles）；position components 為 finite float，face sums 使用 double。此固定範圍下 squared sums 遠低於 double overflow；若未來擴用至任意 imported mesh，必須重新評估界限。

### `tests/math_test.c`

擴充既有 `silk_test_skirt_direct_drag` 八步 near-limit drag／flush fixture。現在逐一檢查 outer 與 hem-facing 的每個 normal 必須是 exact zero vector，或其長度與 1 的差不超過 1.0e-5。原有 finite position／normal／UV、hem row UV-v consistency 與 cyclic angular-order checks 保留。

此 regression 只驗證 zero-or-unit-length invariant，不是與舊版逐分量 bitwise comparison；新增 assertions 尚未執行。

### 文件

- `docs/IMPLEMENT_DETAIL.md` §5.6 記錄演算法、固定 topology 的數值界限、rounding 限制及 regression。
- `docs/SILK_REF.md` §14.17 更新 stable source／test line index；§9.5 原有 HTML area-weighted normal semantics 保留。
- `docs/WORK_LOG.md` 追加本輪 profiling、call-site、遞迴影響及驗證界線。
- `docs/WORK_STATUS.md` 更新 current-state 與最新可用 log SHAs，舊 row descriptor checkpoint 保留為歷史紀錄。
- `IMPLEMENT_PLAN.md` 不需更改：既有 CPU profiling、immutable／derived data reuse 與回歸驗收原則已涵蓋本項。

## 遞迴影響檢查

- Normal builder 只有 skirt fixed-grid mesh 建構與 flush 呼叫，未影響 stocking／skin normals。
- 沒有改動 mesh indices／winding、face accumulation order、periodic normal seam、bounds、hem row descriptor、panel separation、PBD／stocking solver、contact field、fixed-step transaction、dirty ownership、GPU vertex buffers、renderer draw state、HLSL、CSO、C/HLSL ABI、camera／pointer 或 build scripts。
- `silk_skirt_flush_render_mesh` 次序及錯誤路徑保持：mapping → panel separation → outer normals → normal seam → bounds → hem-facing update → edge profile；dirty 只在全部 derivations 成功後清除。
- 修改前的使用者實機畫面正常，是有用的既有狀態資訊，但不能證明新 source 修改後的畫面仍正常。
- GitHub branch 沒有 push-triggered workflow run 可代替目標環境驗證；本輪只完成 GitHub source read-back 與靜態 call-site／stage-order 檢查。

## 尚未完成與下一 gate

尚未完成：

1. 目標 Windows/UCRT `scripts/build.sh debug`（含完整 `make test)；
2. 目標 Windows/UCRT `scripts/build.sh release` 與 SM5／package／PE audit；
3. 新 normal regression 執行結果；
4. 修改後 Debug／Release D3D11 Feature Level 11_1 runtime／畫面驗收；
5. 相同場景與 camera 操作下新的 `skirt.hem_facing.normals` CPU timing。

下一步應先完成上述 Debug／Release 與 runtime gate，再按相同操作重收 timing。只有新 metrics 才能判斷此 arithmetic substitution 是否帶來實際效能改善；不能以 source 操作數的減少替代實測。
