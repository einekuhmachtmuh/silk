# Native D3D11 工作報告（2026-12-22）

## 1. 本輪結論

本輪針對 `tests/test_tightsReflex_release1.png` 所示的黑色 120D 褲襪近距紋理，完成原始 HTML → native geometry／UV → HLSL → renderer pass 的 source-level 追查，並修正一個可直接由 source 證實的 derivative-LOD 分工錯誤，以及一組多餘週期訊號。

最重要的判斷：native 舊版把同一個雙軸 `resolved` gate 套到 knit、filament、wale 全部 channels；原始 HTML 只把它用在 filament，兩個 knit harmonics 本來就各自經 `band(phase)` 過濾。舊 native 又保留一組額外 U×157 wale harmonic，與 U×242／V×660 loop basis 不共享相位。前者會連帶抹掉仍可解析的紋理，後者有形成額外 beat／moire 的風險。

這兩項是可由 source 確認的設計缺陷，但沒有執行 GPU A/B，故不能把它們宣稱為 screenshot 所有明暗帶的唯一根因。本輪已提交 shader restructuring；尚未完成 Windows SM5 compile、Debug／Release build、實機畫面或材質實物校準。

## 2. 原始褲襪的完整渲染資料流

### 2.1 Geometry、UV 與 stitch chart

- `silk.html::createLeg`（約 lines 39703–39773）以 `legColumns × legRows` 建立兩張 leg chart；`u` 沿腿部周向，`v` 沿腿長方向。UV 是 normalized chart coordinates，並不是直接以 mm 表示的 yarn arc length。
- 原始 `restWale` 以相鄰 mesh rows 的位置差正規化，代表休息狀態 wale direction。rise 區另以 `riseWeave` 提供第二 chart，再在 shader 中混合 chart UV 與方向。
- Native `silk_geometry_build_stocking_mesh` 同樣將 128×140 leg grid 的 normalized UV 寫入 mesh，依 tights course map／saddle support 產生 rest positions，再計算 rest normals 與 row-direction `rest_wale`。Rise bridge 有自己的插值 UV；本輪沒有更動這些 geometry。
- Native VS 以 rest position 建立 rise chart 權重，傳遞 UV、rest wale、rest position 與 solver stretch。PS 在呼叫 microstructure 前，先無條件將 ordinary UV 與 rise-chart UV 混成單一 `microUv`。

### 2.2 原始 HTML 的 knit／filament 公式

`silk.html::knitDetail`（lines 38985–38995）使用 `yarn = uv * (242,660)`，形成兩個 knit harmonics：

$K=0.55B(y+0.24\cos(2\pi x))+0.45B(2x+|\mathrm{fract}(y)-0.5|),$

其中 `B(q)=cos(2πq) exp(-3.2 fwidth(q)^2)`。另一個 filament lane 由 `needle=abs(fract(x+0.5)-0.5)` 和 `yarnPath=0.09+0.27 sin(π fract(y))` 組成 Gaussian profile；HTML 的 `resolved` 只乘 `(filament-0.30)`，不乘 `knit`。HTML 另有 slub、wale、189×82 rib 等 signals，且它們會進入 diffuse／highlight；這些歷史 heuristics 不能因為在 HTML 出現就全部移植到固定 black 120D native path。

原始 PS 另以 `base=0.246+0.0060×denier`、`facing=abs(dot(N,V))` 建立 view-angle density，並有 legacy `fiberRetention`／stretch-alpha 分支。原始 shader 以 UV derivatives 建立 tangent frame，再結合 rest wale 得到 wale／course directions，原先以手工 strip-shaped softbox／silk／rim reflections 著色。這些都是 legacy visual source，不是經實物量測的 constitutive／optical law。

### 2.3 Native runtime、lighting 與透明 pass

- Fixed-step main loop 更新 CPU stocking positions／normals／strain；dirty mesh 再 upload 到 dynamic vertex buffers。`stretch` 是 solver-derived scalar，native 只用它影響 relaxed upper-rest-wale direction blend，不將它轉為 alpha 或宣稱為 fabric porosity。
- Native PS 的 alpha 仍由 120D legacy base（0.966）及 view-angle term 決定。Microstructure 不改 alpha。Specular 走 provisional anisotropic GGX；`F0=0.04` 與 wale/course roughness `0.34/0.48` 尚未以實物校準。
- `hemLight`／`seatContact` 最後乘到整個 hosiery color；renderer 使用 SRC_ALPHA／INV_SRC_ALPHA、LESS_EQUAL、depth-write disabled，每腿先 back-face pass 再 front-face pass，兩腿依 camera predicate 排遠近。這些 pass／state 本輪沒有改。
- 因此近距 tone variation 不只可能來自 knit signals；GGX、normal/tangent frame、曲率造成的 UV metric 變化、rise transition、hem／seat contact、skin occlusion、yarn shadow 與 transparent ordering 都是獨立候選。本輪沒有 GPU A/B，不能把它們混為同一種紋理問題。

## 3. 根因分析與現實世界的對應

### 3.1 可確認的 shader defect

1. **Global footprint gate scope 錯誤。** 舊 native 先算 `footprint=fwidth(yarn)`，再以 `max(footprint.x,footprint.y)` 建立 `resolved`，並將它乘在 knit／filament／wale 三個 channel。若任一軸在螢幕上變得密集，三個 channel 會一起衰減，即使某個 knit harmonic 沿另一方向仍有足夠 sampling。原始 HTML 的分工則是：knit harmonics 由各自的 `B(phase)` 過濾，`resolved` 只作用於 filament。
2. **額外週期的拍頻風險。** 舊 native 又加入 `wale=B(uv.x×157+0.10 sin(2π uv.y×12))`。這是第三組獨立周期，與 242×660 knit basis 不共相位；投影到變半徑、變斜率的腿部 surface 後，可能造成低頻 beat／moire。此處是合理且有來源根據的風險機制，不等於已用 GPU A/B 證明 screenshot 中每條 band 都由它造成。
3. **Diffuse 與 specular 耦合太廣。** 舊 native 將微結構乘在整個已累加的 color，連 grazing／edge contribution 也被 modulation。這會讓本來應由較平滑 microfacet BRDF 管理的寬頻方向性高光，也帶上同一組周期色差。微結構應先作用於染料 diffuse，再與 specular／edge terms 相加。

Microsoft Learn 定義 `fwidth(x)=abs(ddx(x))+abs(ddy(x))`，並明確限定在 pixel shader。它估計的是 screen-space derivative，不是固定世界長度或實際紗線間距。此處問題不是 `fwidth` intrinsic 本身錯誤，而是不同 signals 共用同一個雙軸 gate，且未按每個 phase 的取樣頻率分工。

### 3.2 為何 UV frequency 不等於真實 knit geometry

原始公式的 242×660 是 normalized UV 上的 visual frequency，不代表實物有 242 wales 或 660 courses。Morooka、Matsumoto、Morooka 的 *A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder*（中文暫譯：圓筒上圓形平針織物線圈形態的幾何分析；1998，*Textile Research Journal* 68(12)，DOI 10.1177/004051759806801208）研究的是絲襪腿部 circular plain-knit stitch 幾何；其模型參數包含 cylinder radius、yarn diameter、courses、wales、covered height 與 course yarn length。這說明固定 UV frequency 不能保證不同腿圍／高度的實際 loop 尺寸一致，但該論文也沒有提供本專案這款 120D 商品的量測數據。

120D 只給 yarn linear density，不能單獨推出 yarn diameter、filament count、covering level、stitch length、course／wale density 或透光率。因此本輪不把 0.966 改稱 physical opacity／porosity，也不臆造實物 stitch spacing。若未來要把 procedural UV 改成真正的 physical arc-length chart，必須先取得產品紗線結構與課程／縱行密度量測；不能只憑 denier 猜值。

## 4. 本輪 source changes

Source commit：`214ee4338c5e768c046327f85976138e869d4346`。

- `silkKnitMicrostructure` 改為回傳兩個 channels：兩個相干 knit／loop harmonics，以及 filament lane。各 knit harmonic 由自身 `silkBand(phase)` 計算 phase-specific `fwidth`；雙軸 `filament_resolved` 只作用於 filament。
- Filament profile width 固定回 HTML 的 0.090 normalized-UV units，不再以 `fwidth(needle)` 改變 profile width。
- 移除 U×157 獨立 wale color harmonic。`rest_wale` 仍保留給 anisotropic GGX tangent orientation，沒有刪除 wale direction 的 geometry data。
- 5.5% knit、3.5% filament 是暫定 microcontrast，只乘 black-dye diffuse；不再調制 GGX、grazing 或 edge-light terms。這是視覺候選值，沒有實物反射量測支撐。
- alpha、0.966 legacy base、solver stretch semantics、rise chart、vertex／constant-buffer ABI、entrypoints、texture slots、sampler、renderer blend／depth／cull state、shadow／contact 與 CPU geometry 均未改。

## 5. Recursive impact review

- HLSL input/output semantics、VS／PS entrypoints、36-byte HOSIERY attribute stream、128-byte constant buffer、C static assertions 與 renderer binding 不變；本輪只更改 PS helper 回傳維度與 diffuse accumulation locals。
- `silk_geometry_build_stocking_mesh` 的 U/V UV、rise bridge UV、rest_wale、positions、normals、bounds、picking 與 solver-derived stretch 均未改；main-loop upload scheduling 不變。
- HOSIERY alpha blend、two-sided draw order、far/near leg sorting、skin yarn-shadow texture、hem／seat contact 均未改；skirt／skin／briefs／camera／pointer input paths 不在本輪 scope。
- `silk.html` 僅作原始參考，未修改；`native-d3d11-foundation` 未修改，也沒有大段複製其程式碼。

## 6. 文件同步

已更新：

- `docs/IMPLEMENT_PLAN.md`：更新 HOSIERY material scope 與 microstructure/filtering 現況。
- `docs/IMPLEMENT_DETAIL.md` §7.10.5：記錄 two-channel microstructure、phase-specific filtering、diffuse-only modulation 與不變 ABI。
- `docs/SILK_REF.md` §§4.3、14.6.1：區分 HTML historical formula 與 native current implementation。
- `docs/D3D_11_1_OPT_GUIDE`：新增 multiple periodic signals 不應盲目共用 global derivative gate 的規則。
- `docs/HOSIERY_DENIER_AND_RENDERING.md`：新增 source-based diagnosis、物理模型限制與 validation boundary。
- `docs/WORK_STATUS.md`、`docs/WORK_LOG.md`：追加本輪 checkpoint／紀錄。

文件 commits：`2a5ff8a5539c9f4ed1becbe0a123939e64217fb7`、`34ea59e4987fa99927b5e166992f318bc6bf181a`、`33941decbe00631ae719b0617dada5d096c8d45d`、`70fec4c85abf29ef680a4cc22bd46facd9bc835a`、`682aafb2970b58468e427a6f3f29ab5c798cc4da`、`93bfa93e8910c954ed771751ea9b108552612382`、`e6ae6ccb3df16d379657bde36e04285240ed63a6`、`807da4cba96fe64fc50fcd9520e0fd4457d66e5a`。 後續校正／引用補全 commits：`bd8e6d4aaa6cf3e548f415d5f5079955a96680bf`、`8fa4f1c2a9d4fdf643914a688c0762e520a4739d`、`8a1fc6822fa4ac746576059074b8245c56cf8306`、`9391e3372d27065e99a903aebdcbb83179aec862`、`208f10ebed1c02a076e28d2f6c0379daa2c334f1`、`c0f0f17f100c2cc2609caf7606d98624d3d638ab`。

## 7. Validation boundary

- GitHub read-back 已確認 `shaders/hosiery.hlsl` 新 blob `c44b8183ff529f38a9ae0ccc4c4467c88e3db076`，以及上述文件已更新。靜態檢查確認沒有殘留 `microstructure.z` 引用，兩個 channel 的 declaration／return／consumption 一致。
- 本環境沒有 Windows／UCRT64 compiler、D3DCompiler、D3D11.1 runtime 或 GPU；無法執行 SM5 compile、CSO generation、`scripts/build.sh debug`、Release build、math／jobs／wool／Win32 regression、runtime replay 或 GPU pixel comparison。對 shader commit 查詢 GitHub Actions workflow runs，沒有回傳任何 run。
- `tests/compile.log` blob `a8194da424e09fd4e489a88644a003080a760be8`、`tests/debug.log` blob `8ac9f9cc82b433ec524547b0122c473bdf350eb6` 都早於本輪 source commit，未修改且不能作為本輪驗收。舊 debug log 最後有 skirt flush E_FAIL；本輪未改 skirt code，該問題仍是獨立待查事項。
- 本輪沒有新的實機 screenshot。`tests/test_tightsReflex_release1.png` 是既有 source evidence，不是本輪修改後的 visual result。

## 8. Next acceptance gate

目標 Windows/UCRT64 主機應先執行 `scripts/build.sh debug`（依專案規則會執行完整 regression suite），再執行 Release build／package audit。Debug runtime 應固定同一 camera、pose、exposure、light、background，拍 close-up、mid-distance、minified 三組 hosiery output；檢查 knit detail 是否保留、one-axis foreshortening 是否不再清除其他 channel、周期 tone band 是否下降，以及 GGX sheen／透明度是否維持。

若大尺度 tone variation 仍存在，下一輪需以 microstructure-only、GGX-only、normal/tangent、alpha-only、hem/seat contact、skin occlusion、yarn-shadow 分別做 GPU A/B；不可再同時調整所有通道。若目標是 physical rather than provisional appearance，還需輸入同一批 120D hosiery 的 yarn construction、yarn diameter／DPF、course／wale density、stitch length、腿模曲率／伸長與反射／透射量測。

**本輪狀態：source-level root cause correction 與文件同步已提交；HLSL compilation、build、regression、runtime 與視覺驗收尚未完成。不能宣稱褲襪已達實物擬真或規律色差已完全消失。**

## 9. 外部技術與學術來源

- Microsoft Learn，*fwidth*：`https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-fwidth`。定義 `fwidth` 為 `abs(ddx)+abs(ddy)`，且僅支援 pixel shader。
- Hideo Morooka、Yoichi Matsumoto、Harumi Morooka（1998），*A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder*（中文暫譯：圓筒上圓形平針織物線圈形態的幾何分析），*Textile Research Journal* 68(12)，DOI：`https://doi.org/10.1177/004051759806801208`。*Textile Research Journal* 的 publisher peer-review policy：`https://journals.sagepub.com/author-instructions/TRJ`。

## 10. Repository source anchors

- Original shader／knit detail：`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38973-L39103`
- Original leg geometry／restWale／rise chart：`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39703-L39886`
- Original strain／pose／animation：`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43452-L43480` and `https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43820-L43888`
- Native hosiery HLSL：`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/hosiery.hlsl`
- Native stocking geometry：`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c#L6140-L6570`
- Native renderer：`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/renderer.c`
- Project constraints／plans：`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt`、`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md`、`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md`、`https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md`