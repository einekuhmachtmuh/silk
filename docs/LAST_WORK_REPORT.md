# 本輪工作報告（2026-12-23：第二輪 hosiery 實機比較與渲染方法修訂）

## 結論

已讀取工作提示、目前 DeepSeek 分析、渲染／物理規格、現行 HLSL、renderer contract，以及使用者最新上傳的兩張實機圖與人工 logs。已修訂 docs/DEEPPSEEK_ADV.md、docs/IMPLEMENT_DETAIL.md、docs/HOSIERY_DENIER_AND_RENDERING.md、docs/WORK_STATUS.md 與 docs/WORK_LOG.md。

**本輪沒有修改 HLSL／C source 或 renderer。** 修訂的是下一個 rendering model slice；不把尚未實作的 lane-specific filtering 寫成現況。

## 影像與證據

- 近距：tests/test_general_debug3.png，blob 85794b681b1634c27c42499e96325f4fd6b624d9。仍可見密集、規律、週期性 procedural knit pattern。
- 遠距：tests/test_general_debug4.png，blob dffc2607f07ef0bf576b47497215aae8009b0959。布面較平滑、偏中性深灰，膝部有局部亮區；不能將亮區直接判為透射。
- 目標：ref/FZKcu4DaMAg3ag6_M.png，blob 59becd12219ee701c7e3c5fbe5c44be24b554676，4,694,379 bytes。檔案與 blob 已核實，但完整 PNG payload 超出本輪影像檢視通道可接收範圍，故本輪未能重新放大檢視該 PNG 的局部像素。細節目標沿用前一輪對使用者上傳 1887×2048 sRGB WebP 副本的直接觀察；不虛稱完成 PNG crop inspection。
- 新截圖採白色 diagnostic background，沒有與目標照片統一相機、曝光、光源、姿勢與背景。它們可證明目前 shader 的實機輸出，不構成 pixel match、BRDF fit 或 transmission calibration。

## 人工測試紀錄

- tests/compile.log blob 6705e27b399c4efb413d744f7380e863f1a44d4d：3,388,966 assertions、113-step serial／parallel trajectory match、jobs／wool、Win32 input 17/17、Debug／Release builds、19 個 SM5.0 shader entries、package／PE audit。
- tests/debug.log blob 1187de5251f01b9824e042e21cc231d1b005afea：D3D11 FL 11_1、3,761 frames、33 CPU／11 GPU metrics、4 dropped GPU samples、0 query errors、正常 shutdown。GPU scene draw avg 39.7310 ms；hosiery left/right avg 2.1696／4.3085 ms。這些是不同 query scopes，不可相加成 frame time。
- 上述是使用者最新人工 logs，按工作規範接受其記錄結果；但它們不證明實物光學校準。

## 渲染方法修訂

現行 shader 對 knit、filament、slub、wale 共用 footprint resolve，再共用 coverage/color gains。近景仍可見規律細紋，表示只降低 global gain 不足以處理不同 lane 的統計特性；遠景則不能只靠 pattern 消失來證明 minification 正確。

下一個 HLSL slice 應：
1. 分離 loop/course periodic detail、wale directionality 與 slub variation。
2. 分別控制各 lane 對 coverage 與 color 的 amplitude。
3. 對 periodic signals 做 footprint-dependent mean/variance aggregation：保留未解析 pattern 的平均 coverage/color，只逐步消除高頻 variance；避免所有 lanes 共用 fade-to-zero。
4. 保留 anisotropic GGX baseline；不因目前 unmatched captures 改 F0、roughness、加 isotropic lobe 或 LTC sheen。
5. 保持 legacy baseDensity=0.966 的 empirical 標記；不新增未量測的 knee transmission、porosity 或 panel construction。
6. 先建立固定 camera／viewport／pose／exposure／light／tone mapping／background capture preset，再作 near/mid/far、upper-band、knee、overlap matched comparisons。

## 遞迴影響與驗證界線

已檢查現行 hosiery HLSL、detail lanes／footprint resolve、renderer pass order／blend／depth／two-sided leg ordering、intact-yarn shadow／skin receiver、物理路線與校準規格。本輪只修改文件，沒有修改 shader、C source、renderer state、resource lifecycle、ABI、build scripts、tests、CSO 或人工 logs；因此不需宣稱 source/build/runtime post-change PASS。

目標 PNG 的全解析度局部放大檢視未能完成，已在報告與設計文件中明確記錄。下一輪如需依實物微結構決定 lane frequency／phase，必須先解決此影像檢視限制或由使用者提供局部 crop。

## 下一個工作閘門

取得相同視角的實物近拍 crop，並建立固定條件的 native near/mid/far／knee／upper-band／overlap captures；再實作 lane-specific amplitudes 與 footprint mean/variance aggregation。新 HLSL 必須重新執行 Debug／Release build、SM5.0 shader compile、D3D11.1 runtime 與 matched visual acceptance。
