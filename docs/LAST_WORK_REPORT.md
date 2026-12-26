# 工作報告：HOSIERY debug5 實機紋理審查

日期：2026-12-26  
分支：native-armv8-dev  
基礎 HEAD：c1799a057efa70449b3c264d1681a87899e89027

## 結論

已讀取最新 debug5 close/middle/far 實機圖，並對照專案內的 `ref/ashy_black_tights.jpg`。近／中景的現有 knit-scale 紋理足以形成細緻、柔軟的褲襪視感；遠景細節衰減合理。受正面光源影響的局部高光不直接視為紋理缺陷。沒有足夠證據支持提高 UV 頻率、增加第二層程序式纖維、修改 roughness／F0 或調整 micro-normal amplitude，因此保留現有 shader。

## 影像證據

- `tests/test_hosiery_debug5_close.jpg`：blob `f2740e998038612cf2a611c3c2c3d94099611172`。近景可清楚辨識密集 knit relief；它仍是週期性針織紋路，不是個別 filament 幾何。
- `tests/test_hosiery_debug5_middle.jpg`：blob `1497fa3aa3d8f06f1498a617c82e9d18223e98d3`。中景仍有細節，曲面與陰影區域呈現自然的對比變化。
- `tests/test_hosiery_debug5_far.jpg`：blob `98ae6539ca7f069d7f7c7df00492764bcf4cf996`。遠景高頻紋理被抑制，保留大尺度表面明暗。
- `ref/ashy_black_tights.jpg`：blob `a67af612f561345dd45d1bf97254f09739378e63`。實物照片呈現細且低對比的表面 grain；相機、尺度、照明、曝光與伸長條件未校準，僅作定性對照。

## Source／文件審查

- 讀取現有 `shaders/vulkan/scene.frag`、vertex interface、geometry UV/wale producer、Vulkan geometry packer 及 `scripts/check_android_env.sh`。
- 現有 micro-normal controls 維持 `SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035` 與 `SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20`；UV phases、Gaussian half-pixel footprint、deformed-wale tangent、two-sided normal orientation、GGX/Smith/Schlick BRDF 和 alpha preview contract 均未修改。
- 審查 `silk.html` 舊 hosiery shader 及 legacy reference 文件；舊版 patterned-yarn／openCoverage 參數不直接轉用於目前 plain-black hosiery。
- 更新 `docs/android/HOSIERY_DENIER_AND_RENDERING.md`、`docs/android/IMPLEMENT_DETAIL.md`、`docs/android/IMPLEMENT_PLAN.md`、`docs/android/WORK_STATUS.md` 與本報告。工作狀態加入 §66；規畫／細節文件記錄本輪視覺 gate 和不調參決策。
- 未更改 GLSL、C、ABI、manifest、build script、runtime assets、simulation、input、lifecycle 或 Windows/D3D11 branch。影像未顯示足以支持 shader 參數調整的缺陷，因此不為了產生程式碼差異而修改 rendering source。

## Build／device evidence 與限制

- `tests/compile.log`：71 行，blob `1bf5b98d65b6b78e9f828b43914ede470401b5d5`；記錄 checker schema=3、NDK r30、API 31、arm64-v8a、SPIR-V 1.3 validation/reflection、NDK link、APK alignment、v3 signing、payload／ELF audit。
- `tests/debug.log`：252 行，blob `b9a60842350697a6245a63cf8f3b9bbca13cfd13`；記錄 Xiaomi 22041219NY、Android 12、Mali-G57 MC2、Vulkan 1.1.177 及現有互動／lifecycle events。兩份 log revision 欄位不同；依使用者明確說明，視為同一版 APK，不單憑 revision 字串認定版本不同。debug.log 沒有 `SESSION_END`，且結尾為 `EXIT_CLEANUP_BEGIN`；依使用者說明的 Enter／工作列強制滑除退出方式，不作 crash 判斷。
- 使用者回報 Debug build 成功且既有畫面功能正常。本輪沒有重新 build、install、執行 host regression 或手機測試；以上是使用者提供的既有 APK 證據，不是本輪文件 commit 的新測試結果。
- 兩份 log、debug5 圖片與 reference assets 均未修改。沒有 physical-optical calibration，也沒有個別 fiber geometry／multiple-scattering 的實作。
