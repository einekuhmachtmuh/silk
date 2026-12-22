# 本輪工作報告（2026-12-22）

## 工作範圍

只編寫／修訂深入討論參考文件，不作程式實作。依要求再次閱讀 WORK_PROMPT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、HOSIERY_PHYSICS_ROADMAP、HOSIERY_DENIER_AND_RENDERING、SILK_REF、GitHub Markdown math rules 及 D3D11.1 optimization guide；讀取既有 compile/debug logs。

## 文件更新

- [docs/TIGHTS_SHADER_TO_REAL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/TIGHTS_SHADER_TO_REAL.md) 已改為 target-first 文件：描述我們要實作的 120D black microfiber tights，而非以舊版或目前 shader 作為物理規範。舊 source analysis 移至 Appendix A，僅供 legacy audit。
- 選定 runtime 主模型為 homogenized anisotropic shell，constitutive response 由 yarn/loop RUC 或實測 biaxial data 校準；顯式 yarn/loop geometry 主要負責 rendering／近距 reference。補足 garment rest shape、negative ease、worn equilibrium、POM、course/wale strain、body contact/friction、zone construction 與 shader data contract。
- 對提示詞作物理修正：zone-average fit ratio 不是 local strain；UV Jacobian 只有在 material metric 已知時才是物理 strain；Fresnel 是反射項，不是 opacity；stretch 必須先改變 loop geometry／pore fraction／projected coverage，再推導 effective transmittance。
- 加入 Tomovska et al. (2023) 的實際 nylon pantyhose 樣本資料，包括 PA microfiber、PA-covered elastane、yarn notation、stitch density、mass/area、thickness、density、air permeability、theoretical porosity，以及 biaxial extension 下 cover factor。44M／66M／88CE 的 cover factor 在 0、100、121、144% area states 均列入文件。
- 該研究把 44M／66M 標為 microfiber PA；依 22/20×2 與 33/34×2 yarn notation 計算，單絲約 1.10／0.97 dtex。因此不再把 microfiber 硬性定義為 DPF<1 dtex，而要求取得目標商品 DPF distribution。論文的 cover factor 是 2D image-based surface coverage，不是 visible-light transmittance，也不等於 theoretical volumetric porosity。
- 加入 120D 公開商品資料：Bellissima、Fiore、Knittex 的成分不同；另有 Abel & Lula 的 maillot body-height size guidance。這些都不是目標商品 tech pack。
- 找到 Perky Peche sports tights 公開 S/M/L laid-flat／unstretched POM，列出 waist、rise、thigh、leg opening、inseam。明確標示為 sports leggings 的 POM 方法示例，不把尺寸移植到 hosiery。沒有找到目標 120D microfiber pantyhose 的 relaxed garment POM 與 body target POM 成對資料，故不虛構 S/M/L stretch ratio。
- 研究引用列出作者、原題名、中文暫譯、期刊、卷頁、DOI、publisher URL 與 peer-review 資訊；包括 Poincloux、Dinh、Aliaga、Tomovska、Morooka 1998／1999。另列 ISO 20932-1／2、ISO 13938-2、ISO 1144 與公開品牌商品資料。

## 主要物理結論

褲襪必須具有獨立 relaxed garment geometry 與負鬆量，穿著後由 anisotropic membrane/bending mechanics、body contact、friction、gravity 形成 worn equilibrium；不能直接把 garment surface 焊接到 skin surface。主模型選 homogenized anisotropic shell，RUC／實測數據校準；full yarn solver 留作局部／離線 reference。這是即時成本與物理可校準性的折衷，並非已由目標商品驗證。

Zone-average fit ratio 只能作為初始版型／fit condition；local strain 應由 rest material coordinates 到 current surface 的 deformation gradient 計算。Fresnel reflection、pore coverage、transmittance、fabric reflectance 與 skin shadow 必須分開。

## 變更與驗證界線

- 本輪 repository files 只修改 `docs/TIGHTS_SHADER_TO_REAL.md`、`docs/WORK_STATUS.md`、`docs/LAST_WORK_REPORT.md`。
- 沒有修改 C/HLSL、textures、renderer、build scripts、tests、test logs、runtime settings 或 material constants。
- 本輪沒有執行 build、shader compile、unit tests、runtime、GPU capture 或 image A/B；既有 compile/debug logs 不代表本輪 PASS。
- 目標商品的 yarn component mapping、PA/elastane composition、filament DPF/count/cross-section、machine gauge、course/wale density、relaxed POM、biaxial/shear/bending curves、contact/friction、spectral reflectance/transmittance 仍未知。文件是可供後續實作的物理規格，尚非已校準商品模型。