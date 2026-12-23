# DeepSeek 渲染建議審查與目標圖整合

> 文件狀態：**專案端技術審查草案；DeepSeek 原文與指定目標圖尚未取得，不能視為已完成的逐點綜合。**
>
> 本文件先根據目前 stable branch 的實際 source、專案規格、最新可讀取 logs 與可核實的紡織／圖學研究，建立渲染判斷基線。沒有取得的外部內容不以推測補寫。

## 0. 外部素材可讀取性與本文件界線

使用者指定的兩個外部素材：

- DeepSeek 對話分享：[https://chat.deepseek.com/share/h3mw73gpm3oc3qkxyx](https://chat.deepseek.com/share/h3mw73gpm3oc3qkxyx)
- 作為目標的實物照片：[https://pbs.twimg.com/media/FZKcu4DaMAg3ag6?format=png&name=4096x4096](https://pbs.twimg.com/media/FZKcu4DaMAg3ag6?format=png&name=4096x4096)

本次執行環境無法讀取 DeepSeek 分享頁及其分享內容，也無法取得指定 PNG 的圖像資料。因而：

1. 無法核實 DeepSeek 對話的完整內容、原文、作者／標題或上下文。
2. 無法確認圖片中的實際材質、光源形狀、相機投影、色彩管理、背景、腿部姿勢或局部細節。
3. 本文件不會杜撰 DeepSeek 的建議，不會把其他搜尋到的褲襪照片冒充指定照片，也不對指定照片作像素或視覺判讀。

因此，以下的「採納／修正／暫緩」只針對**目前專案中可查證的渲染設計與一般技術選項**，不是對 DeepSeek 未讀取內容的評分。要完成真正的逐點整合，仍需要 DeepSeek 對話文字／匯出檔，以及該目標圖的實際上傳檔。

## 1. 本次核對的專案狀態與驗證範圍

### 1.1 Source 與 branch

- Branch：`native-d3d11-stable-0.0`
- 本次讀取的 branch HEAD：`0476780d9b561452684e79e8fd6668b01a6ca090`
- 最近一次相關 source／test commit：[`ac398bfe7cfae4475d32bc4042436884a66c2cd5`](https://github.com/einekuhmachtmuh/silk/commit/ac398bfe7cfae4475d32bc4042436884a66c2cd5)
- 從該 source commit 到目前 HEAD 的比較顯示，後續變更集中在文件與最新 Debug log，沒有再修改 shader／renderer source。

專案工作優先序仍以 WORK_PROMPT 為準：固定 scope 與互動契約優先；材料資料、物理與光學研究其次；silk.html 是 legacy baseline，不是物理材質真值；IMPLEMENT_PLAN／IMPLEMENT_DETAIL 才是新架構與驗收方向。

### 1.2 最新人工 compile log

目前 branch 的 [tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/compile.log) 記錄：

- math／profile／geometry／skirt tests：3,388,958 assertions，PASS。
- stocking-to-skirt serial／parallel trajectory：113 fixed steps matched。
- jobs、wool tests：PASS。
- Win32 input integration：17/17 checks passed。
- Debug／Release app build，以及 19 個 SM5.0 runtime shader entrypoints 的編譯紀錄。
- PE audit：正式 app 沒有 MSYS2／MinGW runtime DLL imports，也沒有 D3DCompiler runtime dependency；build-time shader checker 沒有被打包。

**覆蓋邊界：**這份 compile.log 的 blob SHA 為 `7a8db47654a66b6e0edb28a3efa9f53471bb95ab`；它與 source commit ac398bfe 的 parent branch 上的 compile.log 完全相同。故它確實記錄了上述測試與建置通過，但不能據此宣稱 ac398bfe 新增的 staged-helper regression 已在該次 math test 中重跑，也不能把該次 Release build 說成 ac398bfe 之後的 Release 驗收。此處是 log 與 source 時序的界線，不是否定 log 所載測試結果。

### 1.3 最新人工 Debug runtime log

目前 branch 的 [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/debug.log) 已在 ac398bfe source commit 之後更新，與 source parent 的舊 debug.log blob 不同。它記錄：

- D3D11 Feature Level 11_1，UNORM back buffer 搭配 UNORM_SRGB render-target view。
- 1,083 frames、33 CPU metrics、11 GPU metrics。
- 4 個 dropped GPU query samples、0 GPU query errors，正常 shutdown。
- 多次左右腿 stocking pull、rise patch、獨立 outer-skirt drag，以及 release settling。
- 新增的 derived-data child scopes 各有 480 個 samples。

| Debug CPU scope | 樣本數 | 平均時間 |
|---|---:|---:|
| stocking.derived_data.chart_rebuild | 480 | 3.5981 ms |
| stocking.derived_data.strain | 480 | 0.9444 ms |
| stocking.derived_data.stitch_normals | 480 | 0.2397 ms |
| stocking.derived_data.validate_commit | 480 | 0.3452 ms |
| stocking.derived_data（parent） | 480 | 5.3594 ms |

chart_rebuild 約占 parent 平均時間的 67%。Child scopes 是 parent scope 內部的巢狀計時，**不可把 parent 與 children 相加**。四個 child 的目的，是拆開 derived-data 的 CPU 工作成本，而不是建立另一個 FPS 指標。

GPU log 另記錄 scene_draw 約 26.8388 ms、base_geometry 約 13.0611 ms、skirt 約 2.0438 ms、左右 hosiery 約 3.2322／2.2689 ms。這些也是不同層級的 GPU timestamp scopes；不能把它們相加當成 frame time，也不能僅憑它們推斷材質外觀的問題位置。

### 1.4 文件同步狀態

目前 WORK_STATUS／LAST_WORK_REPORT 的部分頂端摘要仍保留上一輪的待驗收文字；本文件以 branch 上最新 logs 與實際 source 為準，並保留上述 compile.log 的 source-coverage 限制。這次只新增本文件，不改寫其他狀態文件。

## 2. 現行 render pipeline：已經存在的能力

以下是目前 branch source 的實際狀態，而不是未來建議。

### 2.1 Render pass 與 color space

目前主要 pass 順序為：

1. leg skin；
2. yoke／pelvic-saddle skin；
3. briefs；
4. skirt outer；
5. hem-facing；
6. waistband；
7. outer pile overlay；
8. abdomen skin；
9. hosiery legs（依 yaw predicate 排 far-to-near）。

這個順序服務於各 mesh 的遮蔽、腰帶覆蓋與透明 hosiery compositing。不能把 torso mesh 合併成一個 pass，也不能任意把 abdomen 提前到 waistband 前。

Hosiery 使用 SRC_ALPHA／INV_SRC_ALPHA、LESS_EQUAL depth test、depth-write disabled；每條腿依序執行 Cull Front 與 Cull Back 兩次 draw，腿部再按目前 yaw predicate 遠腿先、近腿後。這不是 per-triangle sorting，也不是 OIT。沒有確認重疊透明錯誤前，不應把整個透明架構改成 OIT。

Back buffer 是 UNORM，render-target view 為 R8G8B8A8_UNORM_SRGB，由該 view 負責線性輸出到 sRGB。新增 shader 或 post-process 時不可再重複手動 gamma encode。

目前仍使用白色 diagnostic background。WORK_PROMPT 明確將其列為暫時診斷設定，移除時機由使用者決定；本次不能因為實物照片的背景不同，就自行改動 clear color。

Source：
- [renderer.c — render-frame and pass ordering](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/renderer.c#L3832-L4232)
- [renderer.c — sRGB render-target view](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/renderer.c#L2919-L2960)
- [IMPLEMENT_PLAN.md §9](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/IMPLEMENT_PLAN.md#L175-L195)

### 2.2 Hosiery surface shader

目前 shaders/hosiery.hlsl 已有：

- 固定黑色 dye 與 view-angle coverage response。
- stretch retention 與 stretched-knit response。
- knit、filament、slub、wale 四個 detail lanes。
- rest-wale tangent frame 與由 surface derivatives 推得的 wale direction。
- grazing／edge contributions。
- 以 anisotropic GGX helper 計算的 softbox 與 edge specular lobes。

這裡有一個重要的版本差異：較舊的研究／工作紀錄曾討論手工 Gaussian strip reflection；**目前 active shader 已改用 provisional anisotropic GGX**。因此，任何建議若仍以「現行 shader 完全使用 Gaussian strip reflection」為前提，都必須先修正版本認知，不能直接照此重做。

現行 GGX 起始參數仍未以 120D 實物樣本校準：F0=0.04，wale/course roughness 分別為 0.34／0.48。它們是 provisional values，不是已測得的 nylon／spandex 光學常數。兩個 specular lobes 也是 directional-light approximations，不是已測量的 area-light integral。

此外，baseDensity=0.966 是從 silk.html 120D legacy term 保留的視覺經驗值。它不是物理 opacity、孔隙率、透射率或覆蓋率測量值；不能把這個數字換個名稱就當作物理參數。

Source：
- [hosiery.hlsl — knit detail、anisotropic GGX 與 pixel shader](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/shaders/hosiery.hlsl#L130-L355)
- [IMPLEMENT_DETAIL.md §7.10.1–§7.10.4](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/IMPLEMENT_DETAIL.md#L1102-L1246)

### 2.3 Knit detail 與 minification

hosiery shader 已在 pixel shader 以 fwidth 求 pixel footprint，並對 knit、filament、slub、wale 四個 detail channels 做 footprint filtering。這是現有抗 aliasing 的重要機制，不是尚未實作的建議。它依賴 pixel-shader derivatives，不能直接搬到 vertex shader 或 compute shader。

因此，單純增加 knit frequency、提高 stripe contrast 或疊上另一組高頻 normal detail，不一定會增加真實感；也可能在遠距離形成 moiré、閃爍或不穩定的暗亮條紋。需要在實際顯示距離與固定輸出解析度下判斷。

Microsoft 文件：
- [HLSL fwidth](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-fwidth)

### 2.4 Intact-yarn shadow 與 skin

目前 skin shader 有獨立 yarn depth texture 與 yarn coverage texture，並以加權 3×3 PCF 查詢 hosiery 在皮膚上的遮蔽。Renderer 為左右腿分別維護 1024×1024 coverage/depth targets，依 stocking geometry version 與 body-local light direction 判斷是否需要重建。

這是完整 hosiery appearance 的一部分，不是 tear／hole／fray damage-only branch。移除破損功能不代表可以移除 intact-yarn shadow、coverage 或其 dirty dependencies。

Source：
- [renderer.c — yarn shadow update and resource ownership](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/renderer.c#L2571-L2731)
- [skin.hlsl — yarn depth／coverage PCF](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/shaders/skin.hlsl#L141-L181)

### 2.5 Skin 與 skirt material

Skin shader 已使用 photo、dermis、grain 三種獨立 texture input，並含 surface normal perturbation、roughness、skin lighting 與 yarn-shadow receiver。Skirt shader 已有 wool/flannel response、pile UV 與獨立 pile overlay；目前不應因尚未取得 hosiery target image，就同時重設 skin 或 skirt material。

Source：
- [skin.hlsl](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/shaders/skin.hlsl)
- [skirt.hlsl](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/shaders/skirt.hlsl)
- [IMPLEMENT_DETAIL.md §7.10.6–§7.10.8](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/IMPLEMENT_DETAIL.md#L1279-L1360)

## 3. 專案端的技術結論

### 3.1 不應把整體 hosiery appearance 壓成單一 alpha 旋鈕

至少要區分以下不同可見因素：

1. **Base/dye response：**黑色纖維與紗線本體的色彩、吸收與散射。
2. **Yarn／fiber reflection：**沿紗線或纖維方向的反射與微表面遮蔽。
3. **Knit structure：**wales、courses、loops、纖維與紗線排列形成的多尺度訊號。
4. **Coverage／pore transmission：**紗線覆蓋與針織孔隙所造成的透射；這不等同表面反射，也不等同 shader alpha。
5. **Contact／shadow：**腿部曲率、皮膚、相鄰腿部與 hosiery yarn shadow 對亮度分布的影響。
6. **Lighting／view：**入射角、觀察角、光源大小／方向、曝光、相機與背景。

如果只提高 alpha，可能同時改變視覺透射、表面覆蓋感與重疊區亮度，卻無法正確修正纖維反射或 yarn shadow。反過來，只增加 specular，也無法補出針織孔隙與皮膚透射造成的整體明暗差。

### 3.2 Denier 不能直接推導 opacity 或孔隙率

120D 是 yarn linear density 的產品標稱資訊；它本身不能唯一決定 filament count／DPF、covering level、yarn construction、stitch length、course/wale density、紗線長度面密度、孔隙率、纖維直徑或光學透射。Elastic=65 也只是目前固定的專案設定，不能未經定義就當作彈性纖維比例或 constitutive coefficient。

因此，0.966 應留在 legacy baseline 區，不應直接擬合成「120D 的物理 opacity」。若未來要建立物理 coverage/transmission，至少要先取得紗線結構、單位面積紗長、knit geometry 與實物透射／反射資料。

### 3.3 保留現有 anisotropic GGX 作為候選 baseline，而不是再疊一套高光

目前 active hosiery shader 已有 anisotropic GGX、Smith-style masking-shadowing term、Schlick Fresnel 與 wale/course roughness。較合理的下一步不是再疊一個 Gaussian strip 或額外 rim lobe，而是先取得實際目標照片與可控制的實物量測條件，再判斷：

- 高光方向是否與 wale／course orientation 相符；
- lobe 寬度與 anisotropy 是否能對應真實紗線結構；
- F0、roughness、光源強度與曝光是否互相補償而造成錯誤擬合；
- 兩個 directional approximations 是否足以描述目標光源，還是需要明確的 area-light approximation。

在沒有受控量測前，F0=0.04 與 roughness 0.34／0.48 仍只能視為可比較的起始參數。研究中的 BRDF 或 yarn model 也不能直接提供本專案 120D 樣本的參數值。

### 3.4 保留多尺度訊號，但驗收時必須跨視距

目前已有 footprint filtering，下一階段應先量化指定解析度、相機距離與腿部畫面尺寸下，knit／wale／slub 的可見頻率。近距離要避免細節被抹掉；中遠距離則要避免條紋 aliasing 或週期性閃爍。不能只在單一 zoom level 調到看似清楚便宣稱完成。

可考慮將更高層級的 yarn appearance 以解析式聚合或查表形式加入，而不是為了照片中的微細結構直接建立數百萬條實體 fiber geometry。是否需要額外層級，必須以 target image 的實際細節尺度、GPU 成本與可見收益判斷。

### 3.5 把 shadow、skin 與 transparency 分別驗收

Hosiery 覆蓋在皮膚上時，最終畫面不只由 hosiery pixel shader 決定。Skin receiver 的 yarn shadow、左右腿的透明重疊順序、腿部輪廓、皮膚底色及背景都可能改變觀察到的明度與對比。

目前已知的 renderer 是 per-leg far-to-near、每腿 backface/frontface two-pass alpha rendering；它不是 OIT。若目標圖指出有重疊排序 artifact，應先確認錯誤發生在整腿排序、每腿 two-sided pass、depth state 還是 skin shadow，而不是直接替換整套 compositing 架構。

### 3.6 先匹配拍攝／照明條件，再調材質

一張實物照片同時包含材質、姿勢、照明、背景、相機投影、曝光、白平衡與後製。若不知道這些條件，單靠照片上的亮度差不能唯一反推出 F0、roughness 或 transmission。

取得目標圖後，至少應記錄：

- 原始檔解析度、裁切範圍、色彩 profile，以及是否經過社群平台壓縮；
- 腿部姿勢、交疊關係、絲襪伸長狀態與可見區域；
- 相機方向、透視／焦距或可推定的投影；
- 主光源／補光／背景的方向、大小、色溫與強度線索；
- 曝光、白平衡、tone mapping 與輸出 color space。

在這些條件沒有對齊前，shader 參數只是在補償未知的拍攝差異，不應稱為物理校準。

## 4. 暫定採納矩陣

下表是根據現行專案 source 的建議處置，不代表已讀取 DeepSeek 的相應意見。

| 技術方向 | 暫定處置 | 原因 |
|---|---|---|
| 直接以 120D 設定物理 opacity／孔隙率 | 不採納 | Denier 不足以唯一決定紗線結構、面密度或透射。 |
| 在目前 anisotropic GGX 上再加一組未量測的 Gaussian／rim highlight | 暫緩 | 現行 shader 已有兩個 provisional specular lobes；再疊加會增加參數耦合。 |
| 以實物 yarn/fiber 研究建立分層反射 | 有條件保留 | 研究支持分層與多尺度建模，但應先確認資料需求、目標距離與即時成本。 |
| 增加 knit／wale 紋理頻率與對比 | 暫緩 | 現有 shader 已有四個 footprint-filtered detail lanes；應先檢查 aliasing 與目標像素尺度。 |
| 刪除 yarn shadow，只用一般 rim light 補輪廓 | 不採納 | 會失去已存在的 intact-yarn skin occlusion。 |
| 直接改用 OIT 或 per-triangle transparency sorting | 暫緩 | 現行 pipeline 已固定 per-leg order 與 two-sided passes；尚無指定照片或 pixel evidence 證明此架構是問題根源。 |
| 立刻改白色 diagnostic background | 不採納 | WORK_PROMPT 將清除色的移除時機保留給使用者決定。 |
| 建立固定條件的 A/B render captures | 優先採納 | 可將 lighting、camera、pose、background 與 material 變因分離。 |
| 以實物資料校準 F0／roughness／transmission | 優先採納 | 目前相關參數仍未校準；必須有可追溯的樣本與測量條件。 |

## 5. 建議的下一輪渲染驗收流程

### Phase 0：補齊目標資料

取得 DeepSeek 分享的完整建議文字或可讀取的匯出檔；取得目標 PNG 原始檔。記錄 DeepSeek 每項建議的原文、上下文與其使用的假設，再逐點映射到本文件第 2 節的現行 source，避免把已完成的功能列為待辦。

對照片先做資料盤點，不先調 shader。若圖片只有平台轉碼版本，需記錄其可能的壓縮、縮放與色彩 profile 限制。

### Phase 1：建立固定 A/B baseline

固定 viewport resolution、camera、body pose、hosiery stretch state、背景、render-target color space、燈光與曝光。保留目前白色 diagnostic background 作為既有 native baseline；如果要與目標照片的背景不同，先採用裁切／區域比較或獨立測試條件，不要直接改正式 clear path。

至少留存：
- Current full material render。
- Base/albedo-only diagnostic。
- Coverage/alpha diagnostic。
- Knit/detail diagnostic。
- Specular-only diagnostic。
- Yarn-shadow-only diagnostic。

這些是建議的診斷輸出，不表示目前程式已經有上述所有 debug modes；新增 HLSL diagnostic 前仍須先遵守 D3D_11_1_OPT_GUIDE 與 shader acceptance policy。

### Phase 2：先分離 coverage/transmission 與 surface reflection

以可追溯實物樣本測量反射與透射，或至少取得廠商 yarn construction、covering level、filament count／DPF、stitch length、course/wale density 與紗長面密度。沒有量測時，將相關參數明確標示 uncalibrated，不用照片單一 RGB 值倒推出物理常數。

### Phase 3：校準 BRDF 與 yarn orientation

保持相同 geometry、coverage 與 shadow，逐一調整 anisotropy、roughness、F0 與 light model；每次只改一類參數。使用多個 light/view angles 比較 lobe 方向、寬度與強度，避免用提高 base color 或 alpha 去掩蓋錯誤反射。

### Phase 4：檢查多尺度 knit detail

在近、中、遠三種可見尺寸檢查四個 detail lanes 的 aliasing、moire、contrast loss 與 pattern stability。只有在固定解析度下證明現有 fwidth filtering 不足時，才引入新的 filtering／aggregation path。

### Phase 5：整合 shadow／skin／transparent legs

先固定 material parameters，再驗收每腿 yarn shadow、皮膚明度、左右腿重疊與裙料遮蔽。若畫面問題只在特定 pose／camera 出現，先定位是 shadow receiver、per-leg sort 還是 depth state，而不是同時改動所有 passes。

每個階段都要保留 baseline、單變因 A/B 結果、所用參數、測試姿勢與 GPU timing。材質外觀驗收與 shader micro-optimization 必須分開；性能改善不能取代視覺驗收，視覺相似也不能證明物理參數正確。

## 6. 研究依據與引用範圍

以下引用均列出可核實的出版頁或 DOI。本文不直接摘錄英文原文，因此沒有未附翻譯的英文長引文。論文僅用來支持一般建模方向，不把論文案例中的參數直接移植成專案 120D 的材質常數。

### 6.1 Fiber scattering

**Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, and Adrian Jarabo (2017).** An Appearance Model for Textile Fibers. Computer Graphics Forum, 36(4), 35–45. DOI: [10.1111/cgf.13222](https://doi.org/10.1111/cgf.13222). 出版頁：[Wiley Online Library](https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222)。

此研究將單根纖維的形狀、光學與幾何性質納入散射模型，並以紗線量測作為依據。它支持「纖維結構會影響布料的多尺度外觀」這個方向，但不是特定黑色 120D 褲襪的 F0、roughness 或透射參數表。

### 6.2 Hierarchical yarn shading

**Junqiu Zhu, Zahra Montazeri, Julien Aubry, Ling-Qi Yan, and Andrea Weidlich (2023).** A Practical and Hierarchical Yarn-based Shading Model for Cloth. Computer Graphics Forum, 42(4), e14894. DOI: [10.1111/cgf.14894](https://doi.org/10.1111/cgf.14894). 出版頁：[Wiley Online Library](https://onlinelibrary.wiley.com/doi/full/10.1111/cgf.14894)。

此研究以纖維、ply、yarn、布料的階層結構聚合 shading，目的之一是避免實際建立大量細部纖維幾何的成本。它支持評估解析式或階層式 yarn representation，但研究對象與專案的即時 hosiery pass 不完全相同，不能直接照搬 shader 或假設其參數可用。

### 6.3 Direct pantyhose reflection measurements

**Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, and Harumi Morooka (1999).** Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System. Textile Research Journal, 69(1), 68–74. DOI: [10.1177/004051759906900111](https://doi.org/10.1177/004051759906900111). 出版頁：[SAGE Journals](https://journals.sagepub.com/doi/10.1177/004051759906900111)。

此研究以可調整入射／觀察角度的光學影像系統，分析不同紗線結構的褲襪織物反射。它直接支持「褲襪反射必須在不同入射角及觀察角下量測」，而不是只依一張未校準照片設定單一高光係數。

### 6.4 Covering level 與 sheerness

**Hiroaki Ishizawa, Lina Wakako, Hiroyuki Kanai, Kazuo Shinohara, Toyonori Nishimatsu, Hirofusa Shirai, Yo-ichi Matsumoto, and Hideo Morooka (2004).** Control of Sheerness in Pantyhose Fabric. Journal of Textile Engineering, 50(1), 12–16. DOI: [10.4188/jte.50.12](https://doi.org/10.4188/jte.50.12). 出版頁：[J-STAGE](https://www.jstage.jst.go.jp/article/jte/50/1/50_1_12/_article/-char/en)。

此研究指出單包覆紗的 covering level 會影響褲襪外觀與 sheerness，並討論穿著／未穿著腿部之間的 lightness difference。它支持將 covering level 視為需要記錄的紗線資料，但無法代替本專案 120D 樣本的實際規格與測量。

### 6.5 Microfacet masking-shadowing

**Eric Heitz (2014).** Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs. Journal of Computer Graphics Techniques, 3(2), 48–107. [JCGT article](http://jcgt.org/published/0003/02/03/)。

此文討論 microfacet BRDF 中 masking-shadowing 的幾何意義與正規化條件，可作為檢查現行 anisotropic GGX geometry term 的理論參考。它不提供褲襪紗線的光學參數。

### 6.6 Peer-review policy verification

- Computer Graphics Forum：[Wiley author information](https://onlinelibrary.wiley.com/page/journal/14678659/homepage/ForAuthors.html) 說明投稿稿件由 referees 評閱並遵循期刊 peer-review 程序。
- Textile Research Journal：[SAGE submission guidelines](https://journals.sagepub.com/author-instructions/trj) 說明合格稿件由具資格的人員審查，並列出其 double-anonymized review policy。
- Journal of Computer Graphics Techniques：[JCGT about](https://jcgt.org/about.html) 明確說明該刊採 peer review。
- Ishizawa 等人的 JTE 論文亦可由 [University of Toyama research record](https://u-toyama.elsevierpure.com/en/publications/control-of-sheerness-in-pantyhose-fabric/) 核對其 peer-reviewed article 記錄。

### 6.7 專案內部依據

- [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/WORK_PROMPT.txt)：scope、材料資料優先序、white diagnostic background、HLSL gate 與 log trust policy。
- [IMPLEMENT_PLAN.md §9、§9.1、§12](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/IMPLEMENT_PLAN.md)：render pass、hosiery 輸入閘門與材料／optics acceptance 順序。
- [IMPLEMENT_DETAIL.md §7.10](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/IMPLEMENT_DETAIL.md)：目前 HLSL、資產、renderer ABI 與 material pipeline。
- [HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/HOSIERY_DENIER_AND_RENDERING.md)：denier 限制、褲襪量測、分層紡織外觀與校準階段。
- [D3D_11_1_OPT_GUIDE](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/D3D_11_1_OPT_GUIDE)：Feature Level／Shader Model、pixel derivatives 與 HLSL optimization gate。
- [Latest compile log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/compile.log)；[latest Debug runtime log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/debug.log)。

## 7. 完成 DeepSeek／目標圖綜合所需資料

取得下列兩項後，才能把本文件從專案端草案升級為真正的逐點綜合：

1. DeepSeek 分享的完整文字、PDF 或可讀取匯出檔；保留每項建議的上下文與模型提出的前提。
2. 使用者指定目標圖的原始 PNG 上傳檔；若只有社群平台轉碼版本，需一併標示來源與可能的縮放／壓縮。

屆時應對每一項 DeepSeek 建議記錄：原始主張、其假設、與 stable branch 現況是否重複、與實物研究是否相容、對應的驗收方法、採納／修正／拒絕理由。對目標圖則先列可觀察特徵與不確定因素，再決定需要調整的 material layer。完成之前，不應把任何未讀取的 DeepSeek 建議或未取得的照片特徵寫成既定結論。
