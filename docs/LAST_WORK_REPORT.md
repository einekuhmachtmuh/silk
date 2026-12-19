# 本輪工作報告：pose-travel domain regression 修正（2026-12-20）

## 1. 根因
- 第一個失敗是 silk_geometry_sample_leg_pose_travel 接受了 y=-0.01。generic curve sampler 的契約是將超界高度 clamp 到 endpoint，但 pose-travel internal sampler 未限制 leg chart 的 domain。
- SILK_TEST_CHECK 遇到第一個失敗即返回，因此後續 silk_test_body_pose／scene-owner 的錯誤是連鎖結果；目前沒有證據顯示另有 body-pose transaction defect。

## 2. 修改
- [src/geometry.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c)：共用 pose-travel sampler 依 leg curve 首末 landmark 限制 y 範圍。generic curve sampler 的 endpoint clamp 與合法範圍內的 pose 公式維持不變。
- [tests/math_test.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/math_test.c)：新增超過最大高度的拒絕測試；上下界 invalid query 均以非零 sentinel 檢查 x/y/z output preservation。
- 文件：[IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)、[IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)、[SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)、[WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md) 已同步。

## 3. 影響檢查
- Public query、body-pose geometry-row sampling 與 257-row radial-collider construction 共用 internal sampler；合法範圍仍為 0…3.92 model units。
- 沒有修改 generic curve endpoint clamp、pose amount／response、body-pose transaction、radial samples／bounds、stocking solver、patch／stitch graph、skirt、renderer、HLSL、camera 或 Win32 input。
- Invalid query 在寫入 caller output 前返回；新增測試檢查失敗時三個分量均保持不變。

## 4. 褲襪外觀目前狀態
分支已有第一版黑色 120D material heuristic、procedural knit／loop／slub／wale、rest-wale tangent 與 rise-chart inputs、softbox／silk／rim reflection、hem／seat contact shading，以及透明 blend、每腿雙面 pass 和 far／near sorting。

獨立貼圖資產已存在並由 Makefile stage；它們是 skin maps，不是 hosiery pattern tile：
- textures/skin_photo.png（256×512）
- textures/skin_grain.png（192×192）
- textures/skin_dermis.jpg（768×768）

仍待實作：每腿 1024×1024 intact-yarn color/depth targets 與 caster；skin-side weighted 3×3 PCF；WIC 載入及取樣上述獨立 skin maps；backbuffer sRGB／output color-space 驗證；最後才是目標平台視覺校準。既有 192×1 edge map 是 skirt hem contact map，不是 yarn-shadow map。依專案要求不加入 tear、hole、integrity 或 fray path。

材質研究文件指出，120D 是 yarn linear density，不能單獨推導 alpha、孔隙率、纖維直徑或 roughness；因此保留目前 HTML-derived appearance baseline，不填入未量測的物理常數。

## 5. 驗證限制
- GitHub source／docs 更新成功，但本環境無法執行 scripts/build.sh、MSYS2 UCRT64 Debug／Release build、make test、shader checker、PE import audit 或 Windows D3D11.1 runtime。新增 regression 尚未執行，故不宣稱 PASS。
- 容器只有 Linux GCC／Clang；沒有 MinGW UCRT64、Windows SDK headers、Wine、D3DCompiler／FXC／DXC。GitHub 該分支沒有 .github/workflows 目錄，這個 commit 也沒有 workflow run 或 status check。
- tests/compile.log 與 tests/debug.log 未修改；它們是較早版本的人工基線，不能證明本輪修改已通過。
- 本輪沒有要求或產生實機圖片。

## 6. 後續閘門
先在專案 MSYS2 UCRT64 環境執行 make test 及 Debug／Release build，確認這次 domain regression。通過後再實作 no-tear yarn-shadow target／caster 和 skin-side PCF，接著完成獨立 skin maps 的 WIC loading／sampling 與 output color-space。任何 foundation 參考仍須先經本分支 resource ownership、C/HLSL ABI、no-tear 與 renderer lifecycle 契約過濾。