# Native D3D11 專案工作狀態

更新日期：2026-12-19
工作分支：native-d3d11-dev
本輪起始 HEAD：10ed9e1e7994c1cfcf9084f880beeb341fea735a

## 目前已落地

- Win32 window/message loop、D3D11.1 Feature Level 11_1 renderer、diagnostic logging／cleanup、quaternion camera 與既有 orbit／pan／wheel zoom。
- CPU geometry owners、stocking ordinary／rise patches、current-state hosiery picking、CPU stocking solver、release settling／park 與 stocking contact → skirt fixed-step transaction。
- 3,078-node／20,736-link CPU skirt solver；simulation-owned outer／hem meshes、dirty-only render flush、panel separation、normals／bounds、hem-facing regeneration、192-bin CPU edge profile；renderer slot 8／9 dynamic VBs、slot 10 waistband immutable。
- Main fixed-step transaction：每 substep contact clear → stocking solve／contact deposit → skirt solve；全部 substeps 後才 flush skirt、更新 derived data 與 dynamic stocking VBs。
- 2026-12-19 CPU performance candidate source：height-only stocking collider broadphase、skirt collision hull row-maximum cache、PBD edge coefficient precompute，以及 Debug-only phase timing scopes。細節見 IMPLEMENT_PLAN §8.2、IMPLEMENT_DETAIL §§3.6、4.7、5.1、5.3–5.4、SILK_REF §14.17。
- 新增 broadphase／row maximum／edge factor regression source，scene owner validation 與 cleanup 已納入新增 fields。

## 本輪使用者回報的實機觀察

- 修改前版本在 Debug／Release 均可看到絲襪拉扯後正確影響 skirt solver，視覺效果為裙身被推擠。
- 但絲襪拉起期間影格率明顯下降。
- 這是本輪優化的動機，不是本輪修改後 binary 的測試結果，也沒有可用影片或逐 frame 數據供本輪做量化比較。

## 尚未完成

- body pull-swing、display-frame reflex／pose 與 body world transform。
- Skirt picker 尚未消費 simulation-owned dynamic outer／hem meshes；目前裙身 hit-test blocker 仍使用 rest geometry。
- 192-bin edge profile 尚無 GPU shadow texture／shader consumer。
- 正式 skin／hosiery／wool materials、透明 pass／depth ordering、far／near leg ordering、intact-yarn shadow、正式 skirt material pass。
- BVH/refit、CPU/GPU solver migration；本輪 CPU candidates 尚未達成效能採納／實機驗收門檻。

## 本輪 source 變更

- `src/geometry.h`／`src/geometry.c`：新增 height-only collider broadphase；height row interpolation 與完整 angular sample 共用 helper。
- `src/stocking.c`：radial collision 先用 conservative row bound 排除明確不相交的節點，再執行原始 exact angular sample。
- `src/skirt.h`／`src/skirt.c`：新增 base/current row maxima；contact deposit 擴張 current maxima，clear 恢復 base maxima；skirt node collision 使用 two-row maximum 與 squared-radius rejection。每條 PBD link 初始化時計算 immutable stiffness/mobility factor。
- `src/scene.c`：新 fields 納入 empty-state、scene validation 與數值一致性檢查。
- `src/main.c`：加入 fixed-step batch、stocking／skirt step、contact clear、derived data、render flush／upload scopes。
- `tests/math_test.c`：新增 height-only broadphase parity／invalid-output preservation、row maxima build/deposit/clear、edge factors、destroy/failure owner checks。
- 未修改 HLSL、CSO、renderer material／alpha／texture inputs、未實作的 hosiery material CPU binding、camera/input、stocking force model、solver traversal order、white diagnostic clear、Makefile、build scripts 或人工 tests logs。

## 驗證狀態

### 修改前的既有人工 baseline

- `tests/compile.log`：UCRT64 Debug 與 Release build 均有完成紀錄；math_test 各通過 3,090,544 assertions。Skirt rows 30–36 診斷 35,719 samples，35,719 hits、0 misses；min clearance 0.00567703593、max penetration 0、max hull underestimate 0。Build-time shader checker 使用 D3DCompile；正式 app PE import audit 沒有 D3DCompiler runtime dependency，也沒有 MSYS2／MinGW runtime DLL imports。
- `tests/debug.log`：D3D11 Feature Level 11_1；四次 stocking drag／release-settling；shutdown frames=633；`app.message_pump` avg 1.9021 ms，`renderer.diagnostic_pass` avg 0.5754 ms。後者含 draw submission／Present，並非 GPU time 或 FPS；log 當時只有兩個 CPU metrics，沒有 solver scopes。

### 本輪新增 source

**未驗證。**上列 compile/debug logs 均早於本輪 source 變更。新增 C source、scene validation 與 regressions 尚未執行目標 MSYS2 UCRT64 Debug／Release build、math_test 或 Windows D3D11.1 runtime。新 Debug scopes 也尚無數據；因此目前不能宣稱編譯、測試、視覺或效能改善 PASS。不得把舊 log 數字當成本輪結果。

`tests/compile.log` 與 `tests/debug.log` 為人工維護紀錄，本輪未修改。

## 下一步

1. 目標 MSYS2 UCRT64 依 WORK_PROMPT 使用 `scripts/build.sh` 執行 Debug／Release build 與 math_test，修正所有 diagnostics／regression failures。
2. 以相同 lift trajectory 重跑 Debug；讀取新增 phase CPU scopes，分離 stocking／skirt／derived-data／flush／VB upload 成本，並與 baseline 場景、畫面尺寸、硬體及 driver 條件比較。
3. 在 Windows D3D11.1 實機比較 Debug／Release 的絲襪推擠、skirt deformation、waist seam、hem-facing、release settling 與 clean shutdown；更新人工 logs 前，先確認其確實來自本輪 binary。
4. 量測確認 CPU solver 是 end-to-end bottleneck 後，再決定是否繼續 CPU algorithm optimization；未完成影響檢查前不動 shader／material／alpha／transparency CPU plumbing。
5. 後續依 plan 修正 dynamic skirt picker，再實作 pull-swing／reflex／pose／body transform；GPU edge shadow、正式材質及透明排序留在其既定階段。

## 不可變更的限制

- 保留白色 diagnostic clear color，除非使用者明確要求移除。
- 不引入 hands／gloves、tears／holes／damage UI 或音樂功能；保持 intact hosiery coverage。
- HLSL／D3D11 shader optimization 前先完整閱讀 `docs/D3D_11_1_OPT_GUIDE`。
- 不以舊 log 或未執行測試宣稱 PASS；未經量化的候選不得宣稱效能已改善。

## 恢復點

下次先閱讀 `docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md`、本文件、`tests/compile.log`、`tests/debug.log`，再依 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md` 繼續。第一優先是驗證本輪 CPU candidates，依新 profiling 決定下一個瓶頸；不先碰 HLSL 或未實作的 hosiery material pipeline。
