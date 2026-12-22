# LAST WORK REPORT

日期：2026-12-22
分支：native-d3d11-dev
工作：使用 ref/8447658270157-1.png 建立第一輪 photo-conditioned regarment 參數候選。

## 交付

- 已從 repository 讀取並檢視目標照片。它是正面平放的完整黑色褲襪，包含較不透的 panty／seat 區與兩條長腿筒。
- 新增 `tests/regarment/target_8447658270157-1_candidate_01.csv`，保留原本 `tests/regarment/preset.csv` 作 baseline。
- Candidate lambda_course（ankle/calf/knee/upper_thigh/seat_rise/waistband）：1.28 / 1.78 / 1.72 / 1.75 / 1.88 / 1.84。
- Candidate lambda_wale：1.045 / 1.055 / 1.065 / 1.080 / 1.120 / 1.075。
- 加入 Makefile `REGARMENT_ARGS` 選項，並由 `scripts/build.sh recover` 傳遞，讓候選參數可輸出到獨立目錄，不覆寫既有基準結果。
- 修正 `--preset` round-trip：載入時同步保存六區的 course／wale min/max 搜尋範圍，避免下一輪輸出把 candidate lambda 與舊預設範圍混在一起。min/max 只作 metadata，不是計算時的 clipping bounds。

## 參數判斷

以圓筒褲襪平放時前後層疊合為近似，單腿平放寬度估為 relaxed full-ring circumference 的一半，定義 `r_flat=(C_rest/2)/L_rest`。目標照片的單腿寬度／腿長比例以視覺估計約 0.16–0.18，沒有進行 pixel segmentation 或像素尺寸標定。

依目前 baseline POM CSV 的 complete-ring rows 作一階 pre-run estimate：mean relaxed circumference 約由 1.55065 降至 1.04924 model units（約 −32.3%）。使用現有 axial summary 與 candidate 平均 wale lambda 比值推估，candidate relaxed axial length 約 3.0088 model units；因此 `r_flat` 約由 0.2616 降至 0.1744。這是利用舊 CSV 進行的近似計算，不能當成新 CLI 執行結果。

## 重要限制

- 本候選只調普通腿筒 width/length proxy；現有完整 U-ring POM 在 saddle start row 結束，無法重建照片中的完整 panty／gusset／rise 外形。
- 現有 `worn_front.svg` 仍是固定 body-support surface 投影，lambda 不會使其變形；rest atlas 是 full-circumference metric unfolding，不是完整 lay-flat product silhouette。
- P2 rise-bridge invalid metrics 未改；沒有放寬 determinant guard、刪除三角形或修改 UV／mesh。
- candidate 的高 course negative ease（約 21.9%–46.8%）是根據視覺比例提出的弱先驗，尚未證明符合實物 120D 產品。

## 驗證狀態

- GitHub read-back／文件 source review；手動核對 candidate schema、algorithm ID、六區資料與參數範圍。靜態確認 preset loader 現在會將四個 min/max 欄位及兩個 lambda 中點一併載入。
- 未執行 UCRT64 compiler、recover CLI、candidate preset round-trip、candidate CSV/SVG generation、Debug／Release regression、D3D11 runtime 或 image A/B。這個工作環境沒有 MinGW-w64 UCRT64 toolchain。
- `tests/compile.log`（238 lines）與 `tests/debug.log`（0 bytes）未修改；既有 Debug／Release 記錄不含 recover candidate run，不能視為本輪 PASS。
- 沒有修改正式 geometry／solver／shader／renderer／runtime；沒有覆寫既有 `tests/regarment/` baseline outputs。

## 下一步

在目標 MSYS2 UCRT64 執行：

```sh
REGARMENT_ARGS='--preset tests/regarment/target_8447658270157-1_candidate_01.csv --out tests/regarment/target_8447658270157-1_candidate_01_run01' bash scripts/build.sh recover
```

再以實際 per-row POM、axial POM 與 SVG feedback 調整 zone lambda；先校準 leg silhouette，rise/panty panel 必須等 topology mapping／有效 metric policy 完成後再擬合。
