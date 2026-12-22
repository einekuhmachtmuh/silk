# 本輪工作報告（2026-12-22：Stage 2 intrinsic metric source integration）

## 結論

依 IMPLEMENT_PLAN 的下一階段，新增了 **Stage 2 intrinsic material metric intermediate** 的 C source、CPU-only bake tool、獨立 regression 與 Makefile test integration。此交付不等於 Stage 3 dressing bake：沒有 quasi-static shell/contact equilibrium、沒有 worn-equilibrium data、沒有 runtime loader，也沒有調整 hosiery shader/material appearance。

## 新增／修改

- 新增 `src/hosiery_intrinsic.h`、`src/hosiery_intrinsic.c`：從既有兩側 SilkStockingMesh indexed support triangles 與 SilkRiseStitchGraph 建立 per-triangle intrinsic metric。保存 body metric 經 lambda_course/wale 映射後的 rest metric、off-diagonal shear、rest area、course/wale tangent、zone/provenance 及 canonical rise topology。
- 新增 `tools/hosiery_intrinsic_bake.c`：重用 production profile、arch-offset、tights-course、stocking chart 與 rise graph builders，產生 `build/hosiery/intrinsic_rest_v1.bin`。
- 新增 `tests/hosiery_intrinsic_test.c`：涵蓋 metric／area／zone、rise copies、deterministic output、expected geometry hash 與 corruption checks。
- 修改 Makefile：將獨立 bake tool／intermediate／regression 接入 `make test`。一般 `all/package` 不依賴它；資產不進 `dist/`、不由 runtime 消費。
- 更新 IMPLEMENT_PLAN、IMPLEMENT_DETAIL §2.8、TIGHTS_SHADER_TO_REAL §11、HOSIERY_PHYSICS_ROADMAP、WORK_STATUS、WORK_LOG 與本報告，分開記錄 Stage 2 source partial 和 Stage 3 planned 狀態。

## 計算與資料假設

- 每個 indexed triangle 從 UV differential 求 body first fundamental form，再以 provisional diagonal relaxation `diag(1/lambda_course, 1/lambda_wale)` 產生 rest metric；off-diagonal shear metric 不被丟棄。
- U→course、V→wale 與各 zone lambda midpoint 仍是 provisional low-confidence VISUAL_PRIOR；zone anchors 是 GEOMETRY_DERIVED。沒有以 normalized UV 當 metre。
- 約 0.004 model-unit gap 只代表既有 support geometry clearance，不代表 fabric thickness。model-unit-to-metre 未知，asset header 明確寫 zero/UNKNOWN。
- Asset schema：`SILKIM1\0` v1、92-byte little-endian header、geometry/preset FNV-1a64 provenance hashes、payload length/counts、CRC32；逐欄序列化，write-temp/read-back-validate/byte-compare/atomic rename。FNV-1a64 非 cryptographic hash；CRC32 僅作損壞偵測。

## 驗證狀態

- 較早的 intermediate snapshot 曾完成隔離 synthetic/stub geometry harness 的 strict C11 compile/test：64 assertions PASS；其後新增的 allocation-overflow guards 與獨立重建 geometry 的 determinism regression 未再以該 harness 重跑。該 harness 不使用本專案實際 leg charts/rise graph，因此不是 production geometry acceptance。
- **尚未**在目標 MSYS2 UCRT64／MinGW-w64 執行本輪 production `make test`、Debug/Release build、SM5 compile、D3D11.1 runtime、GPU capture 或 screenshot A/B。實際 chart/rise data 若含退化 indexed triangles，需由目標 regression 確認；在通過前 Stage 2 不標 PASS。
- 既有 `tests/compile.log`、`tests/debug.log` 未修改，且不涵蓋本輪新 source。沒有新 runtime screenshots。
- Debug/Release 原先畫面中除褲襪外的行為未被本輪程式碼更動；release3 暗淡／過亮的線索沒有被用來改 shader、texture、材質參數或 pass。

## Recursive impact review

未修改 app main source list、runtime geometry ownership、SilkStockingMesh／SilkRiseStitchGraph ABI、body-pose initialization、stocking/skirt solver、camera/pointer/input、renderer、D3D11 resource/pass layout、HLSL、CSO、textures、HTML source 或 foundation branch source。新模組只讀現有 support charts／rise graph，不回寫其 geometry。Makefile 把此研究中介限定在 test graph，避免未經驗證的資料生成阻斷普通 app build/package。

## 尚未完成

Stage 2 production geometry regression／目標機驗收仍 pending。Stage 3 quasi-static dressing solve、worn_equilibrium asset/loader、runtime startup integration；Stage 4 incremental mechanics；其後 optics calibration 與 visual acceptance 均未完成。本輪沒有宣稱物理材料已校準或褲襪外觀已改善。
