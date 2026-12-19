# Native D3D11 專案工作狀態

更新日期：2026-12-19
工作分支：native-d3d11-dev
本輪起始 HEAD：d3299364acef1a4e30f928c4fb81d3da18177c56

## 目前已落地

- Win32 window/message loop、D3D11.1 Feature Level 11_1 renderer、診斷紀錄與 cleanup。
- Quaternion camera、orthographic MVP、左鍵 orbit、右鍵 pan、游標錨定 wheel zoom；此既有輸入行為列為不可回歸條件。
- CPU geometry owners、skirt collision hull／3,078-node CPU solver、stocking ordinary／rise patches、current-state hosiery picking、CPU stocking solver、release settling／park 與 stocking contact → skirt fixed-step transaction。
- 本輪新增 skirt render pipeline source：simulation-owned outer／hem-facing mesh；dirty-only four-node displacement mapping；panel separation、waist seam restore、render clearance collision、outer normals／periodic seam／bounds、hem-facing regeneration、192-bin CPU RGBA edge profile。
- Renderer slot 8／9 為 dynamic skirt outer／hem-facing vertex buffers，以 D3D11_MAP_WRITE_DISCARD 更新；slot 10 waistband 維持 immutable。11 組 index buffers 均 immutable。兩側 stocking VBs 仍為 dynamic。
- main 在全部 fixed substeps 後最多 flush 一次 dirty skirt，再更新 skirt VBs；CPU skirt simulation 與 renderer resource ownership 分離。
- tests/math_test.c 新增 skirt flush ownership、finite／bounds、waist seam、periodic normals、hem-facing、edge-profile 與 clean-flush no-op regressions。
- IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、LAST_WORK_REPORT 與本文件已同步。

## 尚未完成

- body pull-swing、display-frame reflex／pose 與 body world transform。
- Skirt picker 尚未消費 simulation-owned dynamic outer／hem meshes；目前裙身 hit-test blocker 仍使用 rest geometry。
- 192-bin edge profile 目前僅為 CPU-owned bytes，尚未建立 GPU shadow texture／shader consumer。
- 正式 skin／hosiery／wool materials、透明 pass／depth ordering、far／near leg ordering、intact-yarn shadow、正式 skirt material pass。
- BVH/refit、CPU/GPU solver migration、profiling／optimization acceptance。

## 驗證狀態

### 修改前的既有人工基線

- tests/compile.log：UCRT64 Debug 與 Release build 均有紀錄；math_test 各通過 2,973,559 assertions。裙身 rows 30–36 診斷共 35,719 samples，35,719 hits、0 misses；minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。Build-time shader checker 使用 D3DCompile；PE audit 記錄正式 app 沒有 D3DCompiler runtime dependency，也沒有 MSYS2／MinGW runtime DLL imports。
- tests/debug.log：D3D11 Feature Level 11_1；stocking drag／release-settling 四次循環；shutdown summary frames=4092；renderer.diagnostic_pass CPU scope mean 4.6669 ms（包含 draw submission／Present，不是 GPU time 或 FPS）；renderer 與 CPU scene 正常 cleanup。
- tests/test_stocking_debug1.png、tests/test_stocking_release1.png：兩檔均存在於本分支並已開啟檢視；Debug／Release app window 均成功啟動。這些圖不能證明本輪 skirt flush source 已被執行。

### 本輪新增 source

**未驗證。**上述 compile.log／debug.log 均早於本輪修改；本輪新增的 skirt flush、scene validation、dynamic skirt VBs 及 math regressions 尚未執行目標 UCRT64 Debug／Release build、math_test 或 Windows D3D11.1 runtime。工作環境無法連線完成本機 clone；repository 目前沒有可用 GitHub Actions workflow。不得把既有 baseline 或兩張 app-launch 截圖標示為本輪新 source 的 PASS。

tests/compile.log 與 tests/debug.log 為人工維護測試紀錄，本輪未修改。

## 下一步

1. 在目標 MSYS2 UCRT64 執行 scripts/build.sh debug、release 與 math_test；修正所有 compiler warnings/errors 及 regression failures。
2. 在 Windows D3D11.1 實機重測 launch、普通腿部／rise drag、release settling、裙身動態、waist seam、hem-facing、resize 與 clean shutdown；保存本輪新截圖及 log。
3. 修正 skirt picker 與 dynamic skirt render meshes 的 owner 不一致，再處理 pull-swing／reflex／pose／body transform。
4. 最後接入 GPU edge-shadow consumer、正式 hosiery／skirt materials、transparent draw ordering 與 intact-yarn shadow；每一階段先建立可驗證 baseline。

## 不可變更的限制

- 依 WORK_PROMPT 保留白色 diagnostic clear color，除非使用者明確要求移除。
- 不引入 hands／gloves、tears／holes／damage UI 或音樂功能；保持 intact hosiery coverage。
- build 只透過 scripts/build.sh；HLSL 變更前先完整讀取 D3D 11.1 optimization guide。
- 不修改人工 compile.log／debug.log 以製造測試紀錄；未實際執行的項目不得標 PASS。

## 恢復點

下次先閱讀 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、本文件、tests/compile.log、tests/debug.log，再依 docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md 與 docs/SILK_REF.md 繼續。先驗證本輪 source，不要直接進行 shader／GPU optimization。
