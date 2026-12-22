# LAST WORK REPORT

日期：2026-12-22
分支：native-d3d11-dev
工作：檢視目標平放褲襪照片及 candidate_01/run01 的逐列 POM，建立第二輪腿筒寬度 profile 候選，並同步更新 recovery／roadmap／狀態文件。

## 結論

新增 `tests/regarment/target_8447658270157-1_candidate_02.csv`。這輪只調整六區 `lambda_course`，保留 candidate_01 的六區 `lambda_wale`。目的是測試較平緩的 ordinary-leg relaxed-width profile，而不是再單純追逐平均寬長比。

根目錄 `tests/regarment/report.txt`（預設 preset）的 proxy 左右為 0.262403／0.260772；candidate_01/run01 已降至 0.174867／0.173994，geometry hash 相同。candidate_01 的平均 ordinary-leg proxy 左右為 0.174867／0.173994；但從逐列 POM 計算，平放寬度 max/min 約 2.017／2.017。candidate_02 以舊 POM 的 row-mean lambda 作第一階估算，max/min 約為 1.575／1.553，平均 proxy 約 0.1782／0.1776。這只是候選方向估計，不是新 CLI report；必須在 UCRT64 實際重跑後才可採納。

## 參數

| Zone | course lambda | wale lambda |
|---|---:|---:|
| ankle | 1.05 | 1.045 |
| calf | 1.70 | 1.055 |
| knee | 1.45 | 1.065 |
| upper_thigh | 2.00 | 1.080 |
| seat_rise | 2.00 | 1.120 |
| waistband | 1.84 | 1.075 |

全部標示 `VISUAL_PRIOR`。120D 仍只代表 yarn linear density；legacy elastic=65 不作 constitutive coefficient。沒有新增 stiffness、mass、friction、bending 或 hysteresis 常數。

## 變更與遞迴影響

- 新增 candidate_02 preset，保留 candidate_01 及其 run01 artifacts。
- 更新 `docs/GARMENT_RECOVER.md` §4.6、`docs/HOSIERY_PHYSICS_ROADMAP.md` §8.3.3、`docs/WORK_STATUS.md`、`docs/WORK_LOG.md`。
- 沒有修改 `tests/regarment.c` 或任何 production C/HLSL、geometry／topology、solver、renderer、camera/pointer、runtime、Makefile、build script 或 package。現有工具的 lambda 只影響 intrinsic metric、POM 和 rest atlas；`worn_front.svg` 仍繪製固定 support geometry。
- candidate_02 使用獨立輸出目錄，避免覆寫 candidate_01。沒有建立或手動偽造 run02 report。

## 驗證與限制

- 已讀取並目視檢查 repository 的 `ref/8447658270157-1.png`；沒有做 pixel segmentation、實際尺寸標定或 contour extraction。
- 已讀取 candidate_01 的 report、POM、axial POM、preset，並由其逐列資料計算 candidate_02 的 first-order estimate。靜態檢查 candidate_02 的 schema、algorithm ID、六個唯一 zone、anchor、參數範圍及 VISUAL_PRIOR provenance；檔案已經 GitHub read-back。
- 目前執行環境沒有 MSYS2 UCRT64／MinGW-w64、Windows runtime 或 D3D11 GPU。因此未執行 `scripts/build.sh recover`、candidate_02 CLI、preset round-trip 或新 SVG/CSV 生成；不能宣稱 recover build、run02 或視覺驗收 PASS。
- `tests/debug.log` 是 0 bytes；`tests/compile.log` 是既有 238-line Debug／Release build、regression、shader 與 PE audit 記錄，並不包含 recover。兩份人工 log 均未修改，也不作為 candidate_02 的測試證據。

## 下一步

在 MSYS2 UCRT64 執行：

```sh
REGARMENT_ARGS='--preset tests/regarment/target_8447658270157-1_candidate_02.csv --out tests/regarment/target_8447658270157-1_candidate_02_run01' bash scripts/build.sh recover
```

先檢查新 report 的 metric validity、POM／axial POM、atlas edge residual／inversions 與 SVG；再依實際 profile 決定下一輪參數。完整 panty／seat／rise mapping 和 P3 dressing solve 仍未完成，故目前不能宣稱整件平放褲襪已匹配。
