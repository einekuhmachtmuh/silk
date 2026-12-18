# Native D3D11 專案工作狀態

更新日期：2026-12-18  
目標 branch：`native-d3d11-dev`  
行為基準：本 branch 的 `silk.html`；函式／數學索引：本文件所連結的 `docs/SILK_REF.md`。本檔只保留目前工作所需狀態；逐函式規格、歷史研究及完整驗收條件分別維護於 IMPLEMENT_DETAIL、HOSIERY_DENIER_AND_RENDERING 與 IMPLEMENT_PLAN。

## 目前已落地

- **CPU geometry／scene owners：**已建立 profile／lookup、cropped torso yoke／abdomen、左右 leg skin 與 hosiery rest charts、canonical rise stitch graph、pelvic saddle、briefs、skirt collision hull／rest geometry／CPU simulation、waistband／hem-facing rest meshes、雙腿 radial colliders；由 caller-thread serial `SilkSceneGeometry` aggregate 管理、validation 及 reverse destruction。
- **Renderer baseline：**scene aggregate 已接上 11 組 immutable rest-mesh VB／IB 與 `solid.hlsl` VS／PS CSO 的 D3D11 indexed draw。現行 pass 是 opaque/no-blend、depth-write enabled 的 static geometry diagnostic path，固定 orthographic camera、diagnostic lighting 及 white diagnostic background。debug5／release5 的白底輪廓可辨，Debug／Release 畫面接近。
- **Build baseline：**人工 UCRT64 `tests/compile.log` 記錄 Debug／Release build、2,644,053 assertions PASS、D3DCompile VS／PS SM5.0 CSO、package、PE audit（正式 app 無 D3DCompiler import、無 MSYS2／MinGW runtime DLL imports，checker 不進 package）及 clean。
- **Hardware baseline：**人工 `tests/debug.log` 記錄 D3D11 Feature Level 11_1、1,074 frames、renderer／CPU scene 正常 cleanup 與 shutdown。`renderer.static_geometry` 平均 16.2459 ms 的 scope 包含 draw submission／Present，是局部 CPU metric，不是 GPU time、完整 frame time 或 FPS。
- **本輪新增的 scene contract：**`silk_scene_validate_stocking` 現檢查 rest position finite、rest normal／rest wale finite 且 unit-or-zero、UV finite 且落在 [0,1]、stretch finite 且非負。對應 UV 越界、rest wale 非單位、rest normal 非單位、負 stretch 四類 malformed-input assertions 已加入 `silk_test_scene_geometry_owner`。Code commits：`212b64479209a90e03fd68e2bfa21aab112ba1c9`、`13b74bcd3078467011e994e348729d0f6959474d`。

## 目前尚未完成

- 尚非完整 full-body skin；pose／reflex runtime state、stocking dynamic patch solver、camera／picking／pointer interaction、display/fixed-step loop、stocking contact producer、同 substep skirt coupling、dynamic skirt flush／hem-facing regeneration 均未接通。
- Renderer 仍只有 position／normal diagnostic vertex input，未上傳 UV／rest wale／stretch／dynamic positions；尚無 HTML-faithful skin／hosiery／skirt shaders、textures、正式 C/HLSL material ABI／reflection manifest、透明 hosiery blend、far／near leg ordering、per-leg back/front passes、intact-yarn shadow、hem／waistband material passes。
- 因此 debug5／release5 只能證明 opaque rest geometry 的可見性；不能用來判定透明度、hosiery material、shadow、畫面等價或 GPU 效能。
- **新增 validator／tests 尚未經 UCRT64 執行。**目前 `compile.log` 的 2,644,053 assertions 與 build/package/PE audit 是這些新增 regression 之前的人工基線；不得將其視為新 checks 已 PASS。本工作環境無 Windows D3D11 device／UCRT64 toolchain；嘗試 clone repo 作本地測試時，執行環境 DNS 無法解析 github.com。此 branch 沒有 `.github/workflows/` 檔案，GitHub Actions API 亦回報 0 runs；因此沒有可用的 remote CI 結果。

## 材料研究決策

- 固定需求仍是黑色 120D、elastic 65、HTML 預設短裙。Denier 是 yarn linear density；HTML 的 `0.246 + 0.0060 × 120 = 0.966` 是 source shader visual heuristic，不是實測 coverage／opacity／transmission。
- Laplanche et al. (2014) 研究五款黑色 class II polyamide/elastane compression stockings，提供 yarn／inlay count、needle count、伸長及 black/white backing 的 D65 反射色度比較。它是壓力襪而非 120D fashion tights；`T_v=L_b^*/L_w^*` 是相對 CIE L* 反射比值，不是 spectral transmittance、BTDF、porosity 或 shader alpha。
- Lozo et al. (2022) 研究醫療壓力褲襪的 52／232 dtex ground／inlaid yarn、stretch mechanics 與 120／700 dtex high-compression construction；論文未報告能作為黑色光學校準的數據。120 dtex = 108 denier，不能誤當 120D。本兩篇研究及期刊 peer-review policy 已列入 HOSIERY_DENIER_AND_RENDERING §§6.10–6.11／References [22]–[23]。
- 目前仍無可支持黑色 120D 褲襪精確 IOR、DPF、fibre diameter、roughness、孔隙率或 transmission 的直接量測；不得把醫療壓力襪、50D–80D nude hosiery 或一般 knitted fabric 數值直接外插。

## 後續工作順序

1. 在目標 UCRT64 主機重跑 `scripts/build.sh debug`、`scripts/build.sh release`，確認新增 validator regression、D3DCompile、package 與 PE audit；更新人工 compile/debug logs 只記錄實際結果。
2. 建立 formal renderer 的 hosiery vertex/resource ABI：保留 UV、rest-wale、stretch、source chart／rise identity 及動態位置資料；先核對 `silk.html` 與 SILK_REF，不複製 foundation shader。實作 HTML baseline 的 VS／PS、transparent blend/depth-write contract、far/near per-leg order 及 back/front passes。
3. 接入 skin／hosiery material assets 與 intact-yarn shadow，並落實 skirt／hem／waistband material 與 dynamic render flush；再接 camera／picking／drag 與 fixed-step stocking→contact→skirt transaction。
4. 在取得目標黑色 120D 實物、紗線規格與受控影像／光學量測後，才評估 layered BSDF、anisotropy、coverage/transmittance separation 及 multi-scale knit aggregation。GPU optimization 需先通過 WORK_PROMPT 的 D3D_11_1_OPT_GUIDE 閘門與逐項效能／等價性驗收。

## 不可變更的工作限制

- 黑色 120D、elastic 65、default skirt；no hand/glove、no tears/holes/repair；保留完整 hosiery coverage 與 garment/skin contact。
- 白色 diagnostic clear color 暫時保留，移除時機由使用者決定；它不能作透明材質校準背景。
- Build 唯一入口 `scripts/build.sh`；UCRT64／D3D11.1 FL 11_1；runtime 不讀 HLSL source，正式 app 不連結 D3DCompiler，不匯入 MSYS2 runtime。
- 人工 logs 的結果照原文信任，但只適用於其實際涵蓋的 source 與檢查範圍；後續 source/test 變更不可沿用舊 PASS。
- 既有程式修改需遞迴檢查 consumer、ownership、ABI、cleanup、build graph 與文件。foundation branch 僅供比較，先按本專案 scope、HTML 語意與本分支規格過濾，禁止大段照抄。
