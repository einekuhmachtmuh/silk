# LAST WORK REPORT

日期：2026-12-22
分支：native-d3d11-dev
工作：讀取最新 candidate_02_run01 實際診斷，調整第三輪 seat/rise course prior，更新 recovery CLI validation 與相關文件。

## 結論

candidate_02_run01 已存在，故本輪不是沿用上一份文件裡的 pre-run estimate。實際輸出顯示 ordinary-leg proxy 左右為 0.178216807／0.177597318，但沿高度的 flat-width max/min 仍為 1.575／1.554；同時 atlas 最大局部 edge residual 約 25.5%，左側有一個 inverted triangle。這代表平均 proxy 不能單獨作為輪廓相似度判斷。

新增 candidate_03，只將 seat_rise.lambda_course 從 2.00 調到 2.90，其他 zone 值沿用 candidate_02。為允許該候選，recovery-only CLI 的 course lambda 輸入上限由 2.0 擴至 3.5；wale 上限仍為 2.0。這些仍是 VISUAL_PRIOR，並非校準後的材料參數。

## candidate_02 run01 實際結果

| 指標 | left | right |
|---|---:|---:|
| Mean relaxed circumference（model units） | 1.068361345 | 1.071936438 |
| Mean relaxed axial length（model units） | 2.997364167 | 3.017884641 |
| Ordinary-leg proxy | 0.178216807 | 0.177597318 |
| Flat-width max/min | 1.575 | 1.554 |
| Metric valid／total | 34,962／34,976 | 34,961／34,976 |
| Invalid rise-bridge elements | 14 | 15 |
| Ill-conditioned positive metrics | 2 | 1 |
| Atlas inverted triangles | 1 | 0 |
| Edge residual mean／RMS／max | 1.604%／2.784%／25.510% | 1.436%／2.632%／25.346% |

Metrics CSV 顯示兩側 element 34176 的 failure 均為 body-metric-not-positive-definite，support area 約 1.1117e-19 model units²，body metric determinant 約 -4.6566e-10。這是 rise-bridge support geometry degeneracy；本輪沒有修改 topology、刪除 triangles 或放寬 determinant guard。

## candidate_03 候選參數與估算

| Zone | candidate_02 course | candidate_03 course | wale |
|---|---:|---:|---:|
| ankle | 1.05 | 1.05 | 1.045 |
| calf | 1.70 | 1.70 | 1.055 |
| knee | 1.45 | 1.45 | 1.065 |
| upper_thigh | 2.00 | 2.00 | 1.080 |
| seat_rise | 2.00 | 2.90 | 1.120 |
| waistband | 1.84 | 1.84 | 1.075 |

candidate_03 對應 seat/rise course negative-ease 約 65.5%，是偏激進且不確定的視覺先驗。依 candidate_02 的逐列 POM 回推 worn circumference，再套新 course profile，first-order estimate 為：

| 預估指標（非 CLI 輸出） | left | right |
|---|---:|---:|
| Flat-width max/min | 1.198 | 1.181 |
| Mean flat width（model units） | 0.509019 | 0.511449 |
| Ordinary-leg proxy | 0.169822 | 0.169473 |

估算以 row-mean lambda 代表每列完整 U-ring 的 course stretch；新執行的 per-segment metric、POM 和 atlas 必須取代這些數值。candidate_03_run01 尚未生成，沒有 report／CSV／SVG。

## 變更與遞迴影響

- 修改 tests/regarment.c：course lambda 的 preset loader、--set-zone override 與 final validation 上限由 2.0 改為 3.5；wale 範圍維持 0.75–2.0；更新 help/error text。3.5 是 diagnostic CLI search guard，不是物理材料上限。
- 新增 tests/regarment/target_8447658270157-1_candidate_03.csv，保留 candidate_01、candidate_02 及既有 run outputs。
- 更新 docs/GARMENT_RECOVER.md §§4.3、4.6、4.7、9；docs/HOSIERY_PHYSICS_ROADMAP.md §§8.3.3–8.3.4；docs/WORK_STATUS.md、docs/WORK_LOG.md、docs/LAST_WORK_REPORT.md。
- C source 僅屬獨立 recover CLI（Makefile 的 tests/regarment.exe target）；不在 application SOURCES、正式 regression 或 release package 依賴內。未改 production C/HLSL、support geometry、UV／indices／winding、rise graph、intrinsic asset、solver、renderer、camera/pointer、runtime、build script 或 package。
- worn_front.svg 仍顯示固定 support geometry，不會因 lambda 改變；lambda 只影響 rest metric、POM 與 2D rest atlas。完整 panty／seat／gusset／rise panel 仍未涵蓋。

## 驗證與限制

- 已讀取 candidate_02_run01 的 report、preset、逐列 POM、axial POM、metrics；抽查 metrics element 34176，確認 invalid 原因與數值。
- 已目視檢查 ref/8447658270157-1.png；未作 pixel segmentation、像素尺寸標定或 contour extraction。
- 已靜態檢查 candidate_03 schema、algorithm ID、六個 zone、anchor、lambda、range 與 provenance；source read-back 確認 preset loader、CLI override、final guard 使用相同的新上限。
- 本環境沒有 MSYS2 UCRT64／MinGW-w64／Windows runtime，未執行 scripts/build.sh recover、C compile/link、candidate_03 CLI、preset round-trip、POM／atlas 生成或 Windows D3D11 runtime。不能宣稱 build、CLI 或視覺驗收 PASS。
- tests/debug.log 為 0 bytes；tests/compile.log 是既有 238-line Debug／Release build、regression、shader 與 PE audit 記錄，並不包含 recover。兩份人工 logs 均未修改，也不作為本輪 source 修改的測試證據。

## 下一步

在 MSYS2 UCRT64 執行：

```sh
REGARMENT_ARGS='--preset tests/regarment/target_8447658270157-1_candidate_03.csv --out tests/regarment/target_8447658270157-1_candidate_03_run01' bash scripts/build.sh recover
```

執行後先核對 preset hash、metric validity、逐列 POM、axial POM、atlas residual／inversions 與左右 SVG；再決定是否保留 seat_rise=2.90。完整 panty／rise mapping 與 P3 dressing solve 未完成，故不能聲稱整件褲襪已匹配。
