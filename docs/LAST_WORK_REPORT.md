# 本輪工作報告（2026-12-23）

## 結論

已依 profiling-first 原則，在 `native-d3d11-stable-0.0` 接續 skirt render-flush CPU 優化。最新修改集中在 panel separation 的 radial magnitude 計算，並新增四個 Debug-only child metrics；沒有修改 HLSL、D3D11 resources 或 GPU solver。

- Source commit：[a13408e](https://github.com/einekuhmachtmuh/silk/commit/a13408ed736308166eeb990ef3f47ab91344ce1b)
- `IMPLEMENT_DETAIL.md`：[3211063](https://github.com/einekuhmachtmuh/silk/commit/321106399a7c90fd80557ded76383cc2bad02bd1)
- `SILK_REF.md`：[21fec80](https://github.com/einekuhmachtmuh/silk/commit/21fec8008f3310390f0fbcf74fb26f7e186910ee)
- `WORK_LOG.md`：[0740dfc](https://github.com/einekuhmachtmuh/silk/commit/0740dfc5a8891e3b2efcc763fda2f90c3d24dc92)
- `WORK_STATUS.md`：[4489c32](https://github.com/einekuhmachtmuh/silk/commit/4489c322af73df367876e6db40f1d6b68079a04c)

**本次 panel radial source commit 尚未取得目標 Windows/UCRT Debug／Release build、regression、D3D11 runtime 或新 timing。** 不宣稱本次程式已編譯通過、畫面修改後仍正常或有實測效能提升。

## 工作基線與狀態核對

最新 repository `tests/compile.log` blob：`0f5cb819ee7b23ceb34b316e213b5e736e51e8e2`。

- Debug math／profile／geometry／skirt suite：3,388,956 assertions PASS。
- Serial／parallel stocking-to-skirt trajectory：113 fixed steps matched；jobs tests、deterministic wool test PASS。
- Win32 input integration：17/17 checks PASS。
- Debug／Release app builds、19 個 SM5.0 shader entrypoints、package／PE audit 均記錄成功；沒有 MSYS2／MinGW runtime DLL imports，正式 app 沒有 D3DCompiler runtime dependency。
- 這份 log 已涵蓋前一輪 normal／bounds magnitude source 及 regression，但早於本報告的 panel radial source 與 child timers。

最新 repository `tests/debug.log` blob：`e7edc7bdee37d9c5efd15dc251bc29a7130cdbe2`。

- D3D11 Feature Level 11_1；733 frames；25 CPU metrics、11 GPU metrics；GPU query errors 0、dropped samples 4；正常 shutdown。
- `skirt.render_flush.panel_separation` n=732，平均 2.7199 ms、最大 8.1899 ms。這是修改前 parent measurement，當時沒有 angle setup／pairwise／PAVA／columns 分項數字。
- 同一 log 的 `mapping` 0.8032 ms、outer `normals` 1.3237 ms、`bounds` 0.8440 ms、`hem_facing` 4.2063 ms。Parent／child scopes 是巢狀量測，不可相加；GPU scene-draw scope 也不等於完整 frame time 或 FPS。

使用者提供的最新 Debug／Release 畫面正常，作為本次程式修改前的視覺基線保留；不能延伸成 a13408e 修改後的實機驗收。

## 本次 source 修改

### Panel radial magnitude

`src/skirt.c::silk_skirt_separate_panels_column_range` 將每個 render vertex 的 radial length 從 `hypot(x, relative_z)` 改為 double squared magnitude 加一次 `sqrt`。輸入位置是 finite float，hull center Z 是固定有限常數，因此此固定裙料 mesh domain 的平方值遠低於 `DBL_MAX`。

`silk_skirt_collide_render_vertex` 已先計算及驗證 `radius_squared` 作 broadphase；candidate path 現重用該值執行 `sqrt`，不再重複計算 `hypot`。Exact collision-hull sampling、padding、radial projection、`1.0e-6` degeneracy threshold、rest-position fallback 與 finite checks 均保留；退化 fallback 本身仍使用 `hypot`。

`sqrt` 與 `hypot` 的 double rounding 路徑可能在末位不同，不宣稱 bitwise identity。沒有改 waist seam restore、六輪 pairwise separation、PAVA、height-dependent twist、per-vertex collision、ceiling progression 或 rest-radial fallback。

### Debug 子階段計時

在原 `skirt.render_flush.panel_separation` parent scope 內新增：

- `skirt.panel_separation.angle_setup`：waist／hem angle setup 與 unwrap。
- `skirt.panel_separation.pairwise`：六輪 circumferential relaxation。
- `skirt.panel_separation.pava`：minimum-gap isotonic projection。
- `skirt.panel_separation.columns`：synchronous jobs dispatch／join 與 per-column transform。

上一份 runtime log 有 25 個 CPU labels；新增四個後預計為 29，低於 `SILK_DEBUG_CPU_METRIC_CAPACITY=32`。Release 仍使用 no-op macros，不建立 QPC child timers。Parent 包含 children，不能將 parent 與 child averages 相加。

## 遞迴影響檢查

- Column workers 仍只寫入互不重疊的 columns；`silk_jobs_parallel_for` 在返回前 join。沒有改 worker count、grain、partition、資料 owner、stack lifetime 或 synchronization。
- Render-flush order 仍為 mapping → panel separation → outer normals → normal seam → bounds → hem-facing → edge profile；dirty clear／fail-fast path 未變。
- 沒有修改 solver／contact／fixed-step、mesh topology／indices、renderer／GPU resources、HLSL／CSO／ABI、camera／input、build scripts 或 `silk.html`。
- `IMPLEMENT_PLAN.md` 已包含 profiling-first、immutable reuse 及 safe CPU parallelism 原則，因此不需為本次 CPU-only change 重寫整體計畫。
- `IMPLEMENT_DETAIL.md` §5.6 已記錄計算範圍、rounding 邊界、child timers 與 regression contract；`SILK_REF.md` §14.17 已更新 stable source links；`WORK_LOG.md`／`WORK_STATUS.md` 已同步。

## 驗證界線與下一 gate

本次已完成 GitHub source／documentation read-back 與靜態檢查，包括 helper call sites、squared-radius finite checks、collision path、rest fallback、PAVA／worker join、metric label capacity 與 flush stage order。沒有目標 Windows/UCRT compiler、D3DCompiler 或 D3D11 runtime 可供本環境執行，因此未執行：

1. `scripts/build.sh debug` 及完整 `make test`。
2. `scripts/build.sh release`、SM5 shader compilation 與 PE/package audit。
3. a13408e 修改後的 FL 11_1 Debug runtime、畫面檢查與 shutdown。
4. 新的 `skirt.panel_separation.*` timing。

下一 gate 是在目標 Windows/UCRT 主機執行 Debug／Release build，之後以相同 camera／scene／drag 操作跑 FL 11_1 Debug runtime。應分別讀取四個 child metrics，並與 `skirt.render_flush.panel_separation` parent 分開解讀；只有新 log 能證明本次修改的 correctness、visual acceptance 與效能方向。
