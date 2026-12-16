# LAST_WORK_REPORT

工作日期：2026-12-16（Asia/Taipei）
Repository／branch：einekuhmachtmuh/silk／native-d3d12-rtx4060-dev
本次 source commit：a68ce78edfb16f91bdedefe3d3d8d99e90b55738

## 1. 工作目標與前置閱讀

先閱讀前一版 `docs/LAST_WORK_REPORT.md`，並依序核對 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/TEMP_WORK_STATUS.txt`、`docs/NAMING_CONVENTIONS.md` 與 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`。本次選擇 Phase 1 的第一個可獨立測試切片：profile curve interpolation；未提前加入完整 scene 或 GPU simulation。

完整讀取指定 branch 的 `silk.html`（43,937 lines；blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`），以 `SILK_REF.md` 索引定位 HTML app code。Three.js r174 bundle 只視為第三方 engine，不把它的內部實作誤當成 silk app algorithm。

## 2. HTML 與參考實作核對

Canonical HTML：

- `silk.html` L39093-L39103：20-row profile landmarks，欄位為 height、half width、front、horizontal centre、back。
- L39104-L39120：`curveSlopes()`，endpoint secant tangent；interior tangent 採 sign limiter 與 weighted harmonic mean。
- L39122-L39130：`sampleCurve()`，以 cubic Hermite basis 插值相鄰 rows，並 clamp interval parameter。
- L39132-L39135：`sampleProfile()` 欄位取樣 wrapper。

亦檢視 `native-d3d11-foundation/src/geometry.c` 的既有 sampler。它以局部資料計算 Hermite endpoint tangent，公式可與 HTML 對照；但 target branch 需要獨立 C11 API、明確輸入驗證與測試，所以沒有複製任何 D3D11 C／header／shader source 或 build artifacts。HTML 仍是行為權威。

## 3. 本次實作

新增：

- `src/geometry.h`：`SilkGeometryProfileColumn` 與通用／profile sampler API。
- `src/geometry.c`：逐筆保存 HTML 20 profile rows；實作端點 secant、interior shape-preserving tangent、cubic Hermite sampling、有限範圍 clamp，以及參數／資料驗證。
- `tests/geometry_curve_test.c`：23 checks。

通用 sampler 會拒絕 null pointer、row count／stride／column 不合法、size offset overflow、非有限 query 或取樣欄位資料，以及重複／非遞增 domain；錯誤時若 output 可寫，先設為 0。合法但超出 profile height 範圍的 query 會得到對應 endpoint 值。

因原始 JavaScript Number 是 double，而本實作採 float，測試使用明確 tolerance；這不是 bitwise equality 宣稱。亦尚未進入 leg／tights surface sampling，不能把這個單元測試視為完整幾何完成。

建置整合：

- `Makefile` 將 `src/geometry.c` 加入主程式 sources，並新增獨立 `test` target。
- `scripts/build.sh test` 呼叫 UCRT64 Makefile test target。
- `.github/workflows/windows-ucrt.yml` 將 `tests/**` 納入觸發條件，並在 Release／Debug package 前執行 profile tests。

## 4. 驗證結果

**本機 GCC：** C11／`-O3 -Wall -Wextra -Werror` 編譯通過，23/23 checks；`bash -n scripts/build.sh` 通過。

**Windows UCRT64 CI：** Run #795，ID `49737240174`，Job `153217171732`，source commit `a68ce78edfb16f91bdedefe3d3d8d99e90b55738`，結論 success。Log 明確輸出：

```
Geometry curve tests passed: 23 checks.
```

其後 Release GUI 與 instrumented Debug Console package 均成功 build／verify；PE subsystem 正確，且沒有 MinGW／MSYS2 runtime DLL imports。

- [Run #795](https://github.com/einekuhmachtmuh/silk/actions/runs/49737240174)
- Release artifact：`16970847423`，33,723 bytes，SHA-256 `0d079f311a0fe62b3a3c7ff4c48af85838fc4796511efcff7e2d35e5d95458b0`
- Debug artifact：`16970003767`，141,590 bytes，SHA-256 `bfc3c2da319e234febb0f5947200aa9b77deb2d8d58876e2eafc0bee1e6e85ce`

CI 證明 Windows UCRT64 compile／link／unit test／static packaging；workflow 沒有執行 application，也沒有 NVIDIA GPU 場景驗收。

## 5. 使用者提供的 RTX 4060 runtime log

本次收到的 instrumented log 顯示：

- Adapter：NVIDIA GeForce RTX 4060 Laptop GPU。
- Feature Level：12_2；Shader Model：6_5。
- Process exit code：0，且四組 frame windows 均完成。
- 四組 frame-loop／renderer-draw mean：6.198、6.080、6.065、5.972 ms；median：6.045、6.029、6.034、5.995 ms。

這足以確認該次實機執行成功建立目標 adapter/device 並執行目前 clear／Present renderer loop。QPC 指標仍是 host wall-time，包含 fence wait、driver 與 Present 成本，不是 GPU execution time。Log 未記錄 executable path／launch shell，故 MSYS2 外 portable Release 啟動仍未獨立核實。

## 6. 文件同步

- 更新 `IMPLEMENT_PLAN.md`：記錄 Phase 1 profile slice 與硬體 runtime log 狀態，保留未完成項目。
- 更新 `IMPLEMENT_DETAIL.md`：新增 §20.8 profile function oracle、§20.9 實機 log evidence，更新 source inventory、CI 與 next steps。
- 更新 `SILK_REF.md`：新增 §15.1 指向 target D3D12 profile sampler 及 tests。
- 完全重寫本檔，取代先前 work report。
- 最終覆核修正 `IMPLEMENT_DETAIL.md` 的 CI 步驟編號與 CI test coverage 敘述，並同步擴充 `IMPLEMENT_PLAN.md` 的 CI Gate 紀錄。
- 向 `TEMP_WORK_STATUS.txt` append 本次 UCRT64 CI 與文件完成狀態。

## 7. 未完成與下一步

本分支仍沒有完整 3D scene、HLSL／DXIL、root signature／PSO、textures、body／leg／stocking／skirt render geometry、stocking simulation、same-substep contact／skirt solver、Picking、camera／RMB pan、DRED 或 D3D12 timestamp query。

下一個 Phase 1 切片應以此 profile sampler 為基礎，建立 leg／tights parametric surface fixtures，逐點比較 canonical HTML position；再擴充 rise seam／stitch、collider 與物理。Portable Release package 離開 MSYS2 的獨立啟動亦仍需實測。不得將目前 23 個 profile checks 擴大解讀成完整 scene fidelity 或 performance pass。
