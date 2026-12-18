# 工作報告

日期：2026-12-18  
Repository：`einekuhmachtmuh/silk`  
Branch：`native-d3d11-dev`  
本輪開工 HEAD：`1c91fcafd2404f45c5bc3b6dee882db150171e96`

## 工作狀態

本 branch 已建立 CPU scene geometry aggregate 與 11 組 static opaque D3D11 diagnostic meshes，能顯示 rest geometry；但尚未完成 Stage 3A faithful material renderer。最新已存的實機畫面為 `tests/test_scene_debug4.png`、`tests/test_scene_release4.png`。兩者均顯示幾何，Debug／Release 外觀接近；黑色 hosiery 與深色背景對比不足，腿部輪廓及細節仍不清楚。

現有人工測試紀錄：
- `tests/compile.log`：2,644,053 assertions PASS；列有 Debug／Release build、D3DCompile VS／PS CSO、package、PE import audit 及 clean。
- `tests/debug.log`：D3D11 Feature Level 11_1、993 frames、正常 renderer／window shutdown；`renderer.static_geometry` mean 16.2390 ms 是局部 CPU scope（含 draw submission／Present），不是 GPU time、完整 frame time 或 FPS。

以上是本輪修改前的人工基線，不代表白底 clear-color 修改已測試。

## 本輪已完成

1. `docs/WORK_PROMPT.txt` 新增 temporary white diagnostic background rule：只供目前 opaque rest-mesh silhouette／contrast 測試；擷取圖須註明 white background；明確規定刪除時機交由使用者決定，未經使用者決定不得自行還原。
2. `src/renderer.c` 的 back-buffer clear color 改為純白 RGBA (1,1,1,1)。本輪唯一程式碼變更；沒有改動 shader、vertex layout、mesh、draw order、blend/depth state 或 resource ownership。
3. 更新 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md` 與 `docs/SILK_REF.md`，同步記錄 debug4／release4、993-frame 最新人工紀錄及白底修改尚待實機驗證的界線。
4. 更新 `docs/HOSIERY_DENIER_AND_RENDERING.md`，新增直接褲襪反射實驗、針織物 specular reflection 證據、silk.html strip-lobe 結構分析、現有 dev branch 的 renderer 限制，以及後續 anisotropic material 的分階段研究路線。

## 褲襪反射研究結論

`silk.html` L38979 的 `stripReflection` 將 half vector 投影至 wale/course tangent basis，再由 Gaussian-like term 形成方向性反射；L39034–39081 疊加 soft、silk、rim 三個固定方向 lobe，並用 knit／loops／slub 訊號調制 glints。這是手工設計的 stylized anisotropic strip model，不是由真實褲襪角度量測校準的完整 dielectric BRDF。多個方向 lobe 與週期性 knit signals 互相調制，有形成強烈條帶／環狀高光的結構性風險；但在沒有讀取真實參考 PNG 及受控量測前，不能把這項分析宣稱為已驗證的單一根因。

新增研究以出版者資料核對：
- Morooka, H., Wakashima, K., Matsumoto, Y., & Morooka, H. (1999), “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System,” *Textile Research Journal*, 69(1), 68–74. DOI: https://doi.org/10.1177/004051759906900111
- Sirikasemlert, A., & Tao, X. (1999), “Effects of Fabric Parameters on Specular Reflection of Single-Jersey Knitted Fabrics,” *Textile Research Journal*, 69(9), 663–675. DOI: https://doi.org/10.1177/004051759906900907

出版者公開摘要支持的結論是：褲襪腿部細針織布的反射點分布／強度受入射角、觀測角及 yarn structure 影響；單面針織布研究亦將 fiber refractive index、yarn cross-section、incident angle、fiber ellipticity 列為反射曲線的因素。兩篇全文均受限，本報告沒有引用或假造未公開數值。SAGE 的 Textile Research Journal 審查政策及 IOP 141 卷會議論文審查聲明亦已核對並寫入材質文件。

`tests/foundation_branch_test2.png` 已直接檢視，可見沿腿部延伸的亮帶；它只能證明既有 shader 產生該類效果，不能證明與實物褲襪一致。真實參考 `tests/ashy_black_tights.png` 已確認存在，blob SHA `e5269eadeb160aec7ebd3847e2eeebf46eebc573`，大小 13,521,752 bytes；GitHub file transport 本輪無法回傳其 bytes，因此未直接檢視、未完成像素比較。該限制已明確記錄於材質研究文件。

本輪不將反射直接塞進 `solid.hlsl`：當前 diagnostic vertex 只有 position／normal，沒有 UV、rest-wale、stretch、coverage 等材質輸入；pass 亦是 opaque/no-blend，沒有正式透明 hosiery path。先把它做成泛用 highlight，會混淆 geometry visibility test 與 hosiery material。正式實作應先建立正式 attributes／resource ABI、coverage/transmission separation、far/near ordering、back/front passes 與 intact-yarn shadow，再以實物方向量測校準 lobe 或 anisotropic microfacet candidate。

## 修改與影響範圍

- 程式：僅 `src/renderer.c` clear-color constant。
- 工作規則：`docs/WORK_PROMPT.txt`。
- 計畫／規格／索引：`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`。
- 材質研究：`docs/HOSIERY_DENIER_AND_RENDERING.md`。
- 狀態／報告：`docs/WORK_STATUS.md`、本文件。
- 未修改 `silk.html`、geometry／skirt solver、HLSL、Makefile、build script、manual logs、既有 screenshots 或 `native-d3d11-foundation` branch。

## 驗證限制與下一步

本輪執行環境沒有 MSYS2 UCRT64、Windows D3DCompiler runtime 或 D3D11 hardware device。因此沒有執行 `scripts/build.sh debug`／`release`、CPU tests、package、PE import audit、D3D11 runtime 或新 screenshots。沒有更新 `tests/compile.log`、`tests/debug.log`，亦沒有宣稱本輪修改已 build／實機通過。

下一步在目標 UCRT64 主機重跑 Debug／Release build，確認 app build／package，擷取白底 `tests/test_scene_debug5.png` 與 `tests/test_scene_release5.png`，檢查 silhouette、winding、camera framing、resize／DSV 與 shutdown。其後才依 Stage 3A 建立 HTML-faithful hosiery material，並在固定相機、姿勢、曝光、背景及 light shape 下比較實物反射。暫時白底的移除時機仍交由使用者決定。
