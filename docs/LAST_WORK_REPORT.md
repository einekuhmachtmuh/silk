# 工作報告：HOSIERY 變形後各向異性方向修正

日期：2026-12-26  
分支：native-armv8-dev

## 結論

已在 Android Vulkan fragment shader 中修正 HOSIERY anisotropic BRDF 的 wale tangent 來源。原實作直接使用 rest-pose 的 in_world_wale；襪面互動變形後，該方向不會隨 current surface 更新。新實作使用既有 world-position／UV screen derivatives 重建 increasing-UV.y 的當前切向方向，並在局部 UV Jacobian 退化或數值無效時回退至原有 rest-wale varying。

## 實作與文件

- shaders/vulkan/scene.frag：以 sign(det) * (dU/dx * dP/dy - dU/dy * dP/dx) 重建 UV.y tangent；投影至幾何切平面、檢查有限性與長度後正規化，傳入既有 anisotropic GGX/Smith BRDF。
- scripts/check_android_env.sh：新增靜態檢查，要求 determinant、方向符號、正規化與 rest-wale fallback。
- docs/android/IMPLEMENT_DETAIL.md §22.25、IMPLEMENT_PLAN.md §34、VULKAN_GL_OPT_GUIDE、WORK_STATUS.md §63：記錄 chart mapping、推導、退化處理、遞迴影響與驗收要求。

推導依據是目前網格的 UV.y 等於 row progression，而 rest_wale 由相鄰 rest-position rows 建立。令 P_x=P_u u_x+P_v v_x、P_y=P_u u_y+P_v v_y，則 u_xP_y-u_yP_x=(u_xv_y-u_yv_x)P_v。因此乘上 determinant sign 並正規化後，得到 increasing-UV.y 的方向。這與 legacy silk.html／shaders/hosiery.hlsl 的 screen-derivative tangent reconstruction 相符。

## 實機圖與材料判讀

已檢視使用者提供的 debug4 close/middle/far 三張圖。近景可見細緻週期 relief 與局部亮點；中景仍有低對比細紋及較大尺度方向性高光；遠景的最細紋理收斂。因拍攝方向正對光源，亮點視為可能的反射現象，不據此判定材質不擬真。三張圖未控制 pose、光源、相機與曝光，不能用作定量 A/B。

另檢視 ref/ashy_black_tights.jpg：可作低對比細針織外觀參考，但缺乏校準尺度、照明、相機響應及伸長狀態；未由此推定 roughness、F0、紗線直徑或 transmission。

## 遞迴影響

修改僅位於既有 HOSIERY fragment-material branch，重用已計算的 position／UV derivatives。沒有新增 stage varying、vertex attribute、descriptor、pipeline、render pass、C ABI、UBO、push constant 或 shader manifest 欄位；ABI v3 與 manifest schema 7 維持不變。geometry、mesh data、simulation、contact、picking、input、skirt interaction、透明排序、alpha/blend/depth、兩面 normal face-forward 順序及 NativeActivity lifecycle 均未改動。rest-wale 原資料仍保留作退化 fallback。

這是變形後材質座標方向的 source-derived shading correction，不是 physical yarn/optical calibration。F0、roughness、light intensity、coverage、transmission 及 micro-normal 參數均未調整。

## 驗證狀態與限制

- 已讀取指定 WORK_PROMPT.txt、目前工作報告／狀態文件、完整 compile.log／debug.log、Vulkan optimization guide、相關 shader、geometry／renderer／stocking 路徑與 legacy silk.html。
- 使用者已明確說明 compile.log 與 debug.log 是同一版 APK；本次不以兩份檔案中不同的 revision 文字推定 APK 不同。差異成因未由現有檔案確定，兩份 log 均未修改。debug log 缺少 [END_SESSION] 亦依使用者所述強制滑掉方式，不視為 crash 證據。
- 現有 compile log 顯示 Debug build/package 階段成功，debug log 顯示該 APK 在 Android 12／Mali-G57 MC2 上啟動、既有互動與生命週期清理記錄；但這些紀錄早於本次 shader 變更，不能驗證新 tangent code。
- GitHub connector 環境沒有 checked-out worktree、MSYS2/NDK/SDK、PowerShell、glslc、spirv-val 或 adb 裝置。因此未執行 bash -n、完整 environment checker、host tests、SPIR-V compile/reflection、APK rebuild/install 或新實機測試。這次只能標記為 source-reviewed，不能標記 build-PASS/device-PASS。
- 下一步驗收須以本次確切 commit 做 pinned Debug build、SPIR-V validation、完整 checker／host tests，然後在目標裝置以相同 pose、camera、light、exposure 比較未拖曳與拖曳狀態，以及 near/middle/far 的 highlight orientation。

