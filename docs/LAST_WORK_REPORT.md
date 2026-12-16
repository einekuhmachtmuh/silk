# LAST_WORK_REPORT

工作日期：2026-12-16（Asia/Taipei）
Repository／branch：einekuhmachtmuh/silk／native-d3d12-rtx4060-dev
本次 source commit：9e1718b07f088ed15b4f94b0d9bd575642ab9069

## 1. 工作前核對

先完整閱讀上一版 `docs/LAST_WORK_REPORT.md`，並核對 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`TEMP_WORK_STATUS.txt`、`NAMING_CONVENTIONS.md` 與 `GITHUB_MARKDOWN_LATEX_RULES.txt`。重新取得 canonical `silk.html` 全文（43,937 lines，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`），並依 SILK_REF 索引逐段檢視本次相關 application function chain（L39093-L39351）；檢查 D3D11 foundation 的 `src/geometry.c` 對應 helper 作數學比較，未複製 D3D11 程式碼。

## 2. 新的 RTX 4060 runtime log

新 log 記錄 RTX 4060 Laptop GPU、Feature Level 12_2、Shader Model 6.5、1440×895、process exit code 0。完成 7 個 600-sample windows 和 1 個 120-sample partial window，共 4,320 samples。

八組 window mean（ms）：6.092、6.128、6.067、6.087、6.067、6.058、5.963、6.054；按樣本數加權、依輸出四捨五入值計算約 6.066 ms。window median 範圍 6.000–6.055 ms。

這是目前 clear／Present bootstrap 的 host wall-time，不是 GPU execution time；frame_loop 與 renderer_draw scope 非常接近。log 未提供 executable 路徑與 launch shell，故不能單憑 log 證明 portable Release package 已在 MSYS2 外獨立啟動，也不能代表完整 scene performance。

## 3. HTML 與參考分支差異核對

Canonical HTML app function dataflow：

- `silk.html` L39093-L39135：profile landmarks、shape-preserving `curveSlopes()`、cubic Hermite `sampleCurve()`、`sampleProfile()`。
- L39235-L39248：12-row `thighArch`。
- L39249-L39256：`adductorWidth()` 的 front/rear rail selection、medial interpolation 與 quadratic extension。
- L39257-L39268：`legCenter()` 的 profile centre、support curve 及 left knee-bend correction。
- L39269-L39272：`halfDepth()`。
- L39220-L39223：left-only `stanceHeight()`。
- L39273-L39351：consumer `thighSurface()`，還會加上 patella／quadriceps／tibial／tendon／calf／hamstring／popliteal fields、halfPelvis blend、medial join 與 inner-thigh adjustments。

D3D11 foundation 有對應的局部 Hermite sampling、adductor width、leg center、half-depth 與 stance helper。其局部 tangent 公式與 HTML 的預先計算 slope 在嚴格遞增 landmarks 上相同；但 HTML 仍是唯一行為權威，本分支重新建立 C11 API／測試。

## 4. 本次實作

修改 `src/geometry.c`、`src/geometry.h`：

- 保存 HTML 12-row `thighArch`。
- 新增 `silk_geometry_calculate_leg_center()`、`silk_geometry_calculate_half_depth()`、`silk_geometry_calculate_stance_height()`、`silk_geometry_calculate_adductor_width()`。
- 公開 generic `silk_geometry_sample_curve()` 保留輸入完整驗證；固定 profile／arch tables 使用內部 `silk_geometry_sample_static_curve()`，以 binary lower-bound 選 interval，並在當前區間計算 local Hermite tangents。這和 HTML 的 interval selection／插值 polynomial 相同，但避免對固定靜態資料每次重掃所有 rows。
- 錯誤輸入回傳失敗；有效 output pointer 先清零。Left／right side 僅接受 -1／+1。

本次刻意沒有實作整個 `thighSurface()`、`halfPelvis()`、saddle、`legPoint()`、`tightsSupport()` 或 mesh。這些函式仍須先讀取完整依賴、定義 fixed fixtures，不能因 helper 通過就假定 surface 等價。

## 5. 測試與 UCRT64 CI

`tests/geometry_curve_test.c` 從 23 項增至 57 項：profile 插值 23 項，加上 34 項 leg centre／half-depth／stance／adductor front-rear／arch clamp／錯誤輸入測試。

**Windows UCRT64 CI Run #796：** [49738917469](https://github.com/einekuhmachtmuh/silk/actions/runs/49738917469)，Job `153222640727`，source commit `9e1718b07f088ed15b4f94b0d9bd575642ab9069`，conclusion success。原始 log：

```text
Geometry curve tests passed: 57 checks.
```

Shell syntax、test、Release build／verify／upload、Debug build／verify／upload 全部成功。GUI／CUI PE subsystem 正確，沒有 MinGW／MSYS2 runtime DLL imports。

- Release artifact `16972235265`，36,554 bytes，SHA-256 `a821d8ea48ede5cc65b8dddade30a41a94fe2113f3cab597342678a07ca1ce33`。
- Debug artifact `16971995908`，150,354 bytes，SHA-256 `afd35c37f8fd71052fac40ed9cc532ccfcba87d300362c70137c7f606eb457ae`。

MSYS2 setup 有環境 warning（terminate other MSYS2 programs、`.profile.pacnew`）；所有 job steps 仍成功。CI 不執行 GUI／Console executable，也不驗證 RTX GPU scene。

## 6. 文件同步

已更新 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`，包含第二個 Phase 1 slice、canonical HTML 行號、function mapping、最新 runtime log 及 Run #796 結果。已 append `TEMP_WORK_STATUS.txt`，保留 source 與 CI 複原資訊。本檔已完全重寫，取代上一份報告。

## 7. 目前狀態與下一步

目前有 20-row profile sampler、12-row thigh arch 及四個 leg cross-section helper；57 checks 在 Windows UCRT64 通過。尚無完整 `thighSurface()`、pelvis／saddle merge、`legPoint()`、`legSectionPoint()`、tights support、rise bridge、完整 3D scene、HLSL／DXIL、PSO、GPU simulation、Picking／camera 或 GPU timestamp profiling。

下一個工作應先解析並 fixture-test `thighSurface()` 所有 Gaussian displacement 與 halfPelvis blend 的完整依賴，再逐點比較 HTML 輸出；之後才可進入 leg mesh／tights surface。Phase 1 gate 仍未通過。Portable Release package 離開 MSYS2 的獨立啟動也仍待實機核實。
