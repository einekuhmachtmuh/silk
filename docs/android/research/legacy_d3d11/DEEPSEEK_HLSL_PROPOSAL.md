> **Android branch archival notice（2026-12-24）：**這是舊 D3D11/HLSL 研究提案原稿，現僅作歷史研究輸入保存在 `docs/android/research/legacy_d3d11/`。其中 HLSL code、D3D11 binding／blend contract 與舊 branch source paths 不可直接用於 Android。材料物理假說仍須回到 `../../HOSIERY_DENIER_AND_RENDERING.md` 的證據界線及實物量測；未經重新推導與 Vulkan／GLSL／SPIR-V ABI 驗證，不得把本提案轉成 Android implementation。

# 褲襪擬真渲染物理模型與 HLSL 實作整合建議

本文件彙整針對 `silk` 倉庫 `native-d3d11-stable-0.0（legacy Windows branch）` 分支褲襪渲染的診斷、物理模型、數學公式、HLSL 實作方向與參數來源分類，供 OpenAI 輔助編寫程式時作為規格依據。

## 1. 目標與現況診斷

### 1.1 視覺差異

前兩張自有渲染圖呈現出明顯的條帶狀高光與偏高不透明度，視覺上接近光滑塑料或塗層材質；第三張參考圖則具備以下特徵：

- 高光邊界寬而柔，隨曲面曲率緩慢變化，沒有可辨識的單一條帶方向性。
- 彎曲與堆疊區域（膝窩、腳踝）較為厚實、偏冷且絨感較強。
- 拉伸區域（大腿正面）較均勻半透明，底層暖色背景能透過針織間隙微弱顯現。
- 透光分布與局部拉伸狀態相關，而不是只由視線角度決定。

### 1.2 結構性原因

現有著色器將反射建模為單一方向性各向異性微表面反射，缺少纖維集合體的多重散射貢獻、缺少孔隙透射與纖維體透射的區分，也缺少透射隨局部應變變化的耦合。因此單純提高高光強度或增加更多反射瓣，只會強化條帶感，無法得到參考圖的柔和絨光與非均勻半透明。

### 1.3 對 sheen 模型的重要修正

Zeltner、Burley 與 Chiang 的 LTC sheen 模型主要針對法線朝向纖維的覆蓋層，亦即纖維法線傾向垂直於巨觀表面法線的情況。褲襪線圈的紗線在巨觀表面內沿平面方向排列，並不是嚴格的「法線朝向纖維」覆蓋層。因此 sheen 不能作為唯一或首要替代項，而應作為纖維間多次散射的補充，與寬瓣各向異性反射按局部拉伸狀態混合；寬瓣粗糙各向異性反射與孔隙透射仍是必要構成。

### 1.4 原始碼與文件核驗現況

已核對下列檔案：

- `https://raw.githubusercontent.com/einekuhmachtmuh/silk/native-d3d11-stable-0.0/shaders/hosiery.hlsl`
- `https://raw.githubusercontent.com/einekuhmachtmuh/silk/native-d3d11-stable-0.0/docs/../../HOSIERY_DENIER_AND_RENDERING.md`
- `https://raw.githubusercontent.com/einekuhmachtmuh/silk/native-d3d11-stable-0.0/docs/IMPLEMENT_PLAN.md`
- `https://raw.githubusercontent.com/einekuhmachtmuh/silk/native-d3d11-stable-0.0/docs/IMPLEMENT_DETAIL.md`

核驗結果如下：

1. `baseDensity = 0.966` 來自經驗式 `base = 0.246 + 0.0060 * DENIER`，文件明確標示其為 legacy visual heuristic，不得寫成實測孔隙率或 96.6% 真實纖維覆蓋率。
2. `F0 = (0.04, 0.04, 0.04)`、`roughnessW = 0.34`、`roughnessT = 0.48` 均為未校準起始值，不是由 120D 推導出的物理常數。
3. 材質輸入至少須區分總紗線、ground/core yarn、cover yarn、filament count 或 DPF、yarn construction、covering level、yarn cross-section、stitch length、course/wale density 與受控伸長狀態；不得由 120D 自動猜測上述欄位。
4. 原始碼中已存在的 `input.stretch`、`pull`、`retained`、`stretchedKnit` 屬於 legacy solver baseline 的即時幾何與經驗狀態，可作為工程接口接入，但不等同於文件 §9.1 要求的「受控伸長狀態下的材料樣本輸入」。
5. 若直接以 `pull` 驅動新的孔隙率與透射公式，必須在程式與文件中標記為未校準工程近似，不得宣稱為符合物理輸入閘門的實測模型。

## 2. 物理數據來源分類與輸入閘門

### 2.1 可直接由現有程式導出的資料

| 參數 | 原始碼現況 | 限制 |
|---|---|---|
| `input.stretch` | 頂點輸入 `TEXCOORD3` | 幾何或求解器狀態，非受控材料樣本量測 |
| `pull` | `clamp(input.stretch, 0.0f, 5.0f)` | 經驗映射 |
| `retained` | `1.0f / (1.0f + 2.65f * pull)` | 經驗式，係數可後續校準 |
| `stretchedKnit` | 由 `knit`、`rib`、`pull` 混合 | 可作為混合因子，但非物理應變張量 |

### 2.2 已知材料常數但須硬編碼或暴露參數

尼龍有效折射率可取體積平均：

$$n_{\text{eff}} \approx 1.54$$

對應的正視 Fresnel 反射率為：

$$F_0 = \left(\frac{n_{\text{eff}} - 1}{n_{\text{eff}} + 1}\right)^2 \approx 0.045$$

實務上尼龍纖維具雙折射，平行與垂直折射率存在差異；若包含氨綸包覆層，有效折射率可能略低。上述數值應作為起點，並在視覺校準時調整。

### 2.3 文獻模型但須代入織物規格

孔隙率隨應變的變化可使用平針織物單軸拉伸的幾何孔隙率模型作為骨架，例如 Benltoufa、Karaguzel 與 i-model 一類框架。這些模型需要線圈間距 `C`、`W`、紗線直徑 `d`、厚度 `t` 等織物規格；若資產中沒有儲存這些欄位，應從樣本量測或製造商規格補齊，不能由 120D 猜測。

尼龍纖維體透射的吸收係數無法直接套用未染色尼龍數據，因為黑色褲襪的炭黑著色會顯著提高吸收。

### 2.4 必須標定或受控擬合的參數

下列參數沒有針對特定褲襪的唯一文獻值，必須透過目標圖視覺匹配或實物量測決定：

- 各向異性與各向同性反射的粗糙度上調量。
- Sheen 覆蓋權重與纖維毛羽覆蓋率。
- 孔隙率峰值位置、峰值增量與鎖定應變。
- 纖維體吸收係數與有效紗線直徑。
- 透射顏色、反射顏色與曝光相關的校正參數。

## 3. 數學模型

### 3.1 各向異性 GGX 與各向同性寬瓣混合

各向異性微表面法線分布為：

$$D_{\text{aniso}}(\mathbf{h}) = \frac{1}{\pi \alpha_t \alpha_b \left( (\mathbf{t}\cdot\mathbf{h})^2 / \alpha_t^2 + (\mathbf{b}\cdot\mathbf{h})^2 / \alpha_b^2 + (\mathbf{n}\cdot\mathbf{h})^2 \right)^2}$$

各向異性 Smith 可見性項以兩分量表示：

$$\lambda_v = (\mathbf{n}\cdot\mathbf{l})\sqrt{(\alpha_t \mathbf{t}\cdot\mathbf{v})^2 + (\alpha_b \mathbf{b}\cdot\mathbf{v})^2 + (\mathbf{n}\cdot\mathbf{v})^2}$$

$$\lambda_l = (\mathbf{n}\cdot\mathbf{v})\sqrt{(\alpha_t \mathbf{t}\cdot\mathbf{l})^2 + (\alpha_b \mathbf{b}\cdot\mathbf{l})^2 + (\mathbf{n}\cdot\mathbf{l})^2}$$

$$V_{\text{SmithGGXAniso}} = \frac{0.5}{\text{max}(\lambda_v + \lambda_l, 10^{-5})}$$

各向同性寬瓣使用兩軸中較大的粗糙度：

$$D_{\text{iso}} = D_{\text{GGX}}(\text{max}(\alpha_t, \alpha_b), \mathbf{n}\cdot\mathbf{h})$$

以 `stretchedKnit` 作為混合因子，在鬆弛與拉伸之間過渡：

$$D_{\text{mix}} = \text{lerp}(D_{\text{iso}}, D_{\text{aniso}}, \text{stretchedKnit})$$

$$V_{\text{mix}} = \text{lerp}(V_{\text{SmithGGX}}, V_{\text{SmithGGXAniso}}, \text{stretchedKnit})$$

建議先將粗糙度由現行的 0.34 與 0.48 上調至約 0.45 與 0.55，再依參考圖微調，避免高光形成窄帶。

### 3.2 LTC Sheen 多次散射項

LTC sheen 的密度函數為：

$$D_{\text{LTC}}(\omega) = \frac{1}{\pi} z \left( \frac{a}{|\mathbf{M}^{-1}\omega|^2} \right)^2$$

其中局部座標轉換為：

$$\mathbf{M}^{-1}\omega = (a x + b z, a y, z)$$

Sheen 反射貢獻為：

$$f_{\text{sheen}}(\omega_i,\omega_o)\cos\theta_i = C_{\text{sheen}} R(\mu_o, r_f) D_{\text{LTC}}(\omega_i)$$

參數 `a`、`b` 與方向性反照率 `R` 可由 32 乘 32 預計算表取得，紋理布局採三段排列，每段 1024 個元素，索引為 `[r_f][mu_o]`。即時 HLSL 可用 2D 紋理查表，不必逐像素重建完整 LTC 積分。

為避免把 sheen 當成所有紗線的主導項，需乘上覆蓋權重：

$$w_{\text{sheen}} = (1 - \text{stretchedKnit}) \cdot \text{retained} \cdot c_{\text{cover}}$$

其中 `c_cover` 為紗線表面毛羽覆蓋率，初始建議掃描範圍為 0.15 至 0.25。`sheenRoughness` 可與 `retained` 正相關，初值取 0.5 至 0.7。

### 3.3 孔隙透射與纖維體透射

孔隙率隨單軸應變呈現非單調變化：先隨線圈擴張上升，接近鎖定應變後回落。工程近似可寫為：

$$P(\varepsilon) = P_0 + \Delta P_{\text{max}} \cdot \varepsilon \exp\left(1 - \frac{\varepsilon}{\varepsilon_c}\right) \cdot \text{step}(\varepsilon_{\text{lock}} - \varepsilon)$$

其中 `step(x)` 在 `x >= 0` 時為 1，否則為 0；計算後將 `P` 夾在 0 與 1 之間。`eps_c` 控制孔隙率峰值位置，`eps_lock` 為鎖定應變。

間隙透射的方向性應以視線法線分量的平方近似孔隙透視截面，而不是以單調的 `1 - facing` 衰減：

$$T_{\text{gap}} = P(\varepsilon) \cdot (\mathbf{n}\cdot\mathbf{v})^2 \cdot \mathbf{c}_{\text{gap}}$$

纖維體透射採 Beer-Lambert 形式。單軸拉伸下紗線截面收縮可近似為：

$$d_{\text{yarn}}(\varepsilon) = \frac{d_0}{1 + \varepsilon}$$

$$T_{\text{fiber}} = \exp(-\kappa_{\text{fiber}} d_{\text{yarn}}(\varepsilon)) \cdot \mathbf{c}_{\text{fiber}}$$

總透射為間隙項與纖維體項之和，纖維體項須乘上非孔隙覆蓋比例以避免重複計入：

$$T_{\text{total}} = T_{\text{gap}} + T_{\text{fiber}} (1 - P(\varepsilon))$$

其中間隙透射顏色 `c_gap` 應接近底層背景或皮膚的暖色；纖維體透射顏色 `c_fiber` 應偏冷，以反映尼龍纖維的吸收與散射背景。

### 3.4 Fresnel 透射修正

以有效折射率計算正視反射率：

$$F_0 = \left(\frac{n_{\text{eff}} - 1}{n_{\text{eff}} + 1}\right)^2$$

以 Schlick 形式計算視線相關反射率：

$$F_{\text{view}} = F_0 + (1 - F_0)(1 - \mu)^5$$

其中 $\mu = \mathbf{n}\cdot\mathbf{v}$。透射須乘上穿透比例：

$$T_{\text{view}} = 1 - F_{\text{view}}$$

最終透射貢獻為：

$$\mathbf{T}_{\text{out}} = T_{\text{total}} \cdot T_{\text{view}}$$

### 3.5 合成關係

覆蓋比例定義為：

$$\text{coverage} = 1 - P(\varepsilon)$$

最終輻射度合成為：

$$\mathbf{C}_{\text{final}} = (\mathbf{L}_{\text{spec}} + \mathbf{L}_{\text{sheen}}) \cdot \text{coverage} + \mathbf{T}_{\text{out}}$$

其中 `L_spec` 為混合各向異性與各向同性後的鏡面反射輻射度，`L_sheen` 為查表求得的多次散射輻射度。

## 4. HLSL legacy implementation sketch（不可直接用於 Android）

以下假設輸入包含世界空間法線 `N`、切線 `T`、副切線 `B`、光向量 `L`、視線向量 `V`、應變 `strain`、保留係數 `retained` 與混合因子 `stretchedKnit`。實際落地時須把 `strain` 與 `pull` 的關係、以及在文件中的未校準標記一併寫入註解。

```hlsl
// 未校準工程近似：pull 來自 legacy solver baseline，非受控材料樣本輸入
float H_y = 0.0f; // 佔位，完整向量見下

float3 H = normalize(L + V);
float NoV = saturate(dot(N, V));
float NoL = saturate(dot(N, L));
float NoH = saturate(dot(N, H));
float ToV = dot(T, V);
float BoV = dot(B, V);
float ToL = dot(T, L);
float BoL = dot(B, L);
float ToH = dot(T, H);
float BoH = dot(B, H);

// 拉伸混合因子：沿用現有 stretchedKnit，或由 strain 重建並標記未校準
float sKnit = saturate(stretchedKnit);

// 各向異性與各向同性寬瓣
float roughnessT = 0.55f; // 原 0.48，未校準起始值
float roughnessW = 0.45f; // 原 0.34，未校準起始值
float at = roughnessT * roughnessT;
float ab = roughnessW * roughnessW;

float D_aniso = D_GGX_Aniso(at, ab, ToH, BoH, NoH);
float D_iso = D_GGX(max(at, ab), NoH);
float D_mix = lerp(D_iso, D_aniso, sKnit);

float Vis_aniso = V_SmithGGX_Aniso(at, ab, ToV, BoV, NoV, ToL, BoL, NoL);
float Vis_iso = V_SmithGGX(max(at, ab), NoV, NoL);
float Vis_mix = lerp(Vis_iso, Vis_aniso, sKnit);

float3 F_spec = F_Schlick(float3(0.045f, 0.045f, 0.045f), dot(L, H));
float3 L_spec = D_mix * Vis_mix * F_spec * NoL;

// LTC sheen：a、b、R 由預計算表取得
float sheenRoughness = lerp(0.7f, 0.5f, saturate(retained));
float cCover = 0.20f; // 建議掃描 0.15 至 0.25
float wSheen = (1.0f - sKnit) * saturate(retained) * cCover;
float3 L_sheen = wSheen * C_sheen * R_table * D_LTC(a_table, b_table, NoV, NoL) * NoL;

// 孔隙率與透射
float eps = max(strain, 0.0f);
float P0 = 0.08f; // 未校準起始值
float dPMax = 0.18f; // 未校準起始值
float epsC = 0.25f; // 未校準起始值
float epsLock = 0.60f; // 未校準起始值
float stepLock = (eps <= epsLock) ? 1.0f : 0.0f;
float P = saturate(P0 + dPMax * eps * exp(1.0f - eps / epsC) * stepLock);

float3 gapColor = float3(0.35f, 0.30f, 0.26f); // 暖色，未校準
float3 fiberColor = float3(0.08f, 0.09f, 0.11f); // 冷色，未校準
float3 T_gap = P * (NoV * NoV) * gapColor;

float d0 = 12.0f; // 紗線直徑單位須與 kappa 一致，未校準
float kappaFiber = 0.02f; // 未校準
float dYarn = d0 / (1.0f + eps);
float3 T_fiber = exp(-kappaFiber * dYarn) * fiberColor;

float3 T_total = T_gap + T_fiber * (1.0f - P);

float F0 = 0.045f;
float F_view = F0 + (1.0f - F0) * pow(1.0f - NoV, 5.0f);
float T_view = 1.0f - F_view;

float3 T_out = T_total * T_view;

float coverage = 1.0f - P;
float3 C_final = (L_spec + L_sheen) * coverage + T_out;
```

輔助函式須確保 `D_GGX_Aniso`、`V_SmithGGX_Aniso`、`D_GGX`、`V_SmithGGX`、`F_Schlick` 與 `D_LTC` 的定義與上述公式一致，且所有除法都加入小量保護，例如 `max(..., 1e-7)`。

## 5. 多尺度 footprint 與渲染管線前提

### 5.1 Footprint 一致性

當螢幕 footprint 增大時，顏色、alpha、反射與法線應一致地做尺度聚合，避免閃爍與摩爾紋：

- sheen 的等效粗糙度應隨 footprint 增大而單調上升。
- 各向異性 GGX 的 `alphaW`、`alphaT` 隨 footprint 調整。
- 間隙透射可加入與 `stretchedKnit` 耦合的線圈相位調制，並以 `fwidth` 聚合，在遠距離向均值收斂。

### 5.2 透明渲染通道

文件已提示 native 分支可能仍處於靜態不透明診斷渲染階段。若 `hosiery` pass 尚未建立逐腿 back/front passes 與 far/near leg ordering，則 sheen 與透射拆分須先在正確的透明混合、深度與排序管線中落地，否則模型會在不正確的合成順序下失真。

## 6. 參數來源與校準優先級表

| 優先級 | 項目 | 數據來源 | 是否可由現有程式直接導出 | 備註 |
|---|---|---|---|---|
| 1 | `input.stretch`、`pull`、`retained`、`stretchedKnit` | legacy solver baseline | 是，但屬未校準工程狀態 | 不得寫成實測孔隙率或受控材料輸入 |
| 2 | `n_eff`、`F0` | 尼龍材料常數 | 否，但為已知常數 | 先取 1.54 與 0.045，含氨綸時下修 |
| 3 | `roughnessT`、`roughnessW` | 視覺標定 | 否 | 建議由 0.48/0.34 上調至 0.55/0.45 附近 |
| 4 | `c_cover`、`w_sheen` | 受控擬合 | 否 | `c_cover` 掃描 0.15 至 0.25 |
| 5 | `P0`、`dPMax`、`epsC`、`epsLock` | 文獻骨架加規格或標定 | 否 | 需要 filament count、DPF、stitch length、course/wale density 等 |
| 6 | `d0`、`kappaFiber` | 紗線規格加暗部透射反推 | 否 | 黑色炭黑吸收須實測或擬合 |
| 7 | `gapColor`、`fiberColor` | 目標圖與白平衡校準 | 否 | 間隙偏暖、纖維體偏冷 |

## 7. 誠實聲明與已知限制

1. 先前已透過 raw GitHub 讀取 `hosiery.hlsl`、`../../HOSIERY_DENIER_AND_RENDERING.md`、`IMPLEMENT_PLAN.md` 與 `IMPLEMENT_DETAIL.md` 的關鍵段落與部分全文，但未逐行通讀全部文件行數；若未讀章節存在與本文件公式直接衝突的函式契約或參數定義，實作前須再核對。
2. 孔隙率公式、透射拆分與 sheen 權重屬於受文獻趨勢與物理框架啟發的工程近似，不是對特定褲襪逐字復現的封閉量測模型。
3. 尼龍折射率與雙折射範圍僅作為方向性佐證，未逐篇核實所有來源的同行評審狀態與全文可存取性；精確數值須以實物樣本或供應商規格為準。
4. 第三張參考圖的曝光、白平衡、相機響應與環境光源未知，無法進行像素級顏色匹配；本文件提供的是著色模型結構與參數接口，不是最終調參結果。
5. 本文件不虛構任何不存在的下載連結或附件；內容以 Markdown 代碼塊提供，便於直接另存為 `.md` 檔案。
