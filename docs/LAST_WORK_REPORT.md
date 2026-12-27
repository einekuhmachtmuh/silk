# Last Work Report

日期：2026-12-27  
Repository：einekuhmachtmuh/silk  
目標文件 branch：main  
工作紀錄 branch：native-armv8-dev

## 1. 工作範圍

依 native-armv8-dev/docs/WORK_PROMPT.txt 執行。開始前完整讀取：
- docs/WORK_PROMPT.txt
- docs/LAST_WORK_REPORT.md
- docs/android/WORK_STATUS.md
- tests/compile.log（78 行）
- tests/debug.log（429 行）

另讀取 docs/android/HOSIERY_PHYSICS_ROADMAP.md、docs/android/HOSIERY_DENIER_AND_RENDERING.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt，以及 main/silk.html。silk.html 檢查基準 blob：a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57。

本輪目標是補強 main/docs/HOSIERY_PHY_MODEL.md 的物理／數學推導，保留原有 11 個主章節，不改寫成另一種文件架構。沒有修改 renderer、shader 或物理 solver。

## 2. 物理與數學修訂

### 2.1 Maxwell 方程與材料吸收
- 明列線性、均勻、各向同性、非磁性、無源介質假設及時間相位 convention。
- 從無源 Maxwell equations 推出電場 wave equation，再以複數折射率平面波解分離相位傳播與振幅衰減。
- 由強度正比於電場振幅平方，推導 Beer–Lambert absorption coefficient：mu_a(lambda) = 4 pi kappa(lambda) / lambda_0。
- 區分均勻纖維內部 absorption coefficient 與紗線／針織物的有效 transmission；說明材料 n(lambda)、kappa(lambda) 不能由 nylon 類別或 denier 單獨推得。

### 2.2 單纖維散射
- 補充界面切向電場／磁場連續的 Maxwell boundary conditions。
- 加入 s-polarization Fresnel amplitude coefficient，並說明吸收介質的透射角可能為複數；透射功率須由 Poynting flux 求得，不可直接把 field amplitude 平方當作 transmittance。
- 區分局部平面 Fresnel approximation 與曲率尺度接近波長時必須使用的 cylinder/full-wave scattering problem；補充若纖維有可量測 birefringence／anisotropy，須改用 tensor dielectric response。
- 釐清 size parameter 是無因次尺度指標，不是普遍適用的 solver error threshold。

### 2.3 雙側傳輸與 pixel footprint
- 明確定義法線方向、incoming/outgoing propagation direction、兩側半球及 cosine factor。
- 從微分入射功率與線性 radiance response kernel 推導兩側 spectral rendering equation；將 BTDF radiance convention 的折射率／Jacobian 因子納入定義，避免跨 convention 直接代入。
- 將開孔混合式改由 pixel footprint weighted integral 推導，明確定義有效開孔比例。
- 將紗線覆蓋區的 radiance 改稱 L_covered，納入 yarn reflection、fiber/yarn transmission 與 multiple scattering；不再把覆蓋區錯當成純 yarn-only emission/radiance。
- 說明 area-mixture approximation 的局部均勻假設及其忽略的遮蔽、重疊與方向性效應。

### 2.4 能量、互易性與變形
- 補充被動材料的能量守恆檢查，要求按所採 BSDF／BTDF convention 計算方向積分與介質折射率因子。
- 避免將跨介質 BTDF reciprocity 寫成無條件的簡單對稱式。
- 從 surface deformation gradient 定義推導 wale/course tangent 變換與局部面積倍率，指出面積倍率本身不等於 pore fraction。

### 2.5 Radiative transfer、QED 與色度
- 由微小路徑長內 no-event probability 與 scattering source term 的事件平衡，說明 radiative-transfer equation 的來由、假設及係數單位。
- 區分 coherent Maxwell field solver、非相干 radiative transfer、Monte Carlo radiance/path sampling 與 QED。
- 補充材料量子結構對宏觀介電響應的影響已可由有效光學常數表達；若有 fluorescence，需額外 wavelength-conversion/emission model。
- 明確定義 CIE XYZ 積分波段、standard-observer functions 與 normalization；說明 XYZ 不能唯一反推任意光譜反射率。

### 2.6 文獻 metadata
- 依先前出版者／研究團隊頁面核對紀錄，將 Zhu et al. 2023 第三作者更正為 Julien Aubry；避免與另一篇 Khattar et al. 2026 的 Jean-Marie Aubry 混淆。文內列出的英文論文／資料集題名均補上繁體中文譯名，並保留原始題名供核對。

## 3. 修改紀錄

### main
- docs/HOSIERY_PHY_MODEL.md
- commits：
  - c6b6ff7cb7f0b6d56beda398d923e5449a5ab03e
  - e905f3e20cea3cdf11366d6794423986987ff023
  - 8ba81e5ceed35a52f659da9cba5c9357b5a7473c
  - 4a48fec538e9803e97b95ffd1b466d36116239c
  - e6b1105961c60e009b207d83629682b299101526

### native-armv8-dev
- docs/android/WORK_STATUS.md：新增 §80，記錄本輪研究與驗證界線。
- docs/LAST_WORK_REPORT.md：本文件完整覆寫。
- WORK_STATUS commit：bf8eed1a4389174f3009bf79dcaeb48ec8482826
- 本報告更新 commit 由本次寫入回傳值為準。

沒有修改 C/header、GLSL/SPIR-V、renderer、simulation、build scripts/checker、tests source、runtime assets、ref binary files、tests/compile.log 或 tests/debug.log。

## 4. 文件靜態檢查

- main/docs/HOSIERY_PHY_MODEL.md 的所有 display-math 表達式均完整位於單一實體行。
- 未使用 repository 禁止的 operatorname。
- 開孔面積混合式已由 pixel footprint 積分推導，不再保留舊的 L_yarn 混合式。
- 已修正 Zhu et al. 2023 第三作者拼寫。
- 本輪沒有變更原有 11 個主章節。

## 5. 測試與限制

- 完整讀取 tests/compile.log（78 行）：它記錄 2026-12-26 的 Windows host、NDK r30／API 31／arm64-v8a Debug build、SPIR-V validation、NDK compile/link、APK packaging/signing/audit。這不是本輪 build。
- 完整讀取 tests/debug.log（429 行）：它記錄 Xiaomi 22041219NY、Android 12/API 31、Mali-G57 MC2、Vulkan 1.1.177，以及既有 upload diagnostic、互動事件與未完整留下 SESSION_END 的 lifecycle trace。這不是本輪實機測試。
- 未執行 build、host regression、SPIR-V validation、APK audit、install、Android 實機測試或圖像比較；不得將既有 log 說成此次驗證。
- 沒有目標 120D 實物的 fiber chemistry、n(lambda)、kappa(lambda)、顯微幾何、光譜反射／透射或角度解析 BRDF／BTDF 量測。因此本文件是可檢驗的物理模型推導與研究設計，不是已校準材料模型。
- Fresnel、radiative-transfer、pixel-mixture 及 deformation-gradient 公式均依文件列明的假設成立；若材料存在強烈非均勻、偏振耦合、螢光、近場纖維耦合或非線性效應，須擴充模型，不能直接套用簡化式。

## 6. 後續必要工作

1. 取得目標實物 yarn/fiber construction、DPF、截面、dye 與可追溯材料資料。
2. 量測波長相依 n/kappa 或可識別的光譜反射／透射資料。
3. 在受控 backing、stretch、入射／觀察角下量測 hosiery reflectance/transmittance，分離孔隙路徑與 yarn-body transmission。
4. 用 held-out samples 驗證 fiber/yarn/knit aggregation、energy conservation、reciprocity、光譜色差及近中遠景 footprint stability。
5. 再依校準結果設計離線 lookup 與即時 shader approximation；不可先把未量測參數寫成實物常數。
