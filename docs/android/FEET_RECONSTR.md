# 足部、趾甲與褲襪足部幾何重建研究規劃

研究文件：FEET_RECONSTR.md  
研究對象：`native-armv8-dev` Android 12／AArch64 專案的人體幾何、足部形狀先驗、趾甲幾何與完整褲襪足部表面  
研究性質：文獻研究與後續建模規劃；不是已完成的幾何實作，也不是實機驗收報告  
依據分支：native-armv8-dev（Android 12／API 31／arm64-v8a）  
研究日期：2026-12-18

---

## 0. 結論摘要

本研究建議採用「足部專屬 Statistical Shape Model（SSM）＋少量足部觀測約束＋現有小腿幾何作為弱先驗」的重建路線。足部表面、趾列、足弓、後跟和足底不能由目前的小腿 profile 唯一決定；若沒有足部輪廓、掃描或足部 anatomical landmarks，系統只能生成符合某個 population prior 的合理估計，不能聲稱已恢復個體真實足形。

主要結論如下：

1. **現有專案沒有足部幾何。**目前腿部 profile 與 hosiery chart 的最低端位於 body-local y=0；沒有前足、足底、後跟、五趾或趾甲的獨立幾何。此處只能作為待設計的 ankle-to-foot boundary，不能當成完整踝部解剖模型。
2. **跨部位重建確實存在，但證據不支持 calf-only 的精細足部重建。**全身 shape prior、partial-body completion、allometry 和 conditional regression 能推估被遮蔽區域或人口統計上的平均關係；但足部研究中，直接由少量個人特徵或足部量測預測完整足形的研究比例仍低。2024 年方法學回顧納入 73 篇研究，其中 8 篇（11%）執行此類預測，最常見方法為 multiple linear regression。[1]
3. **足部本身的觀測遠比小腿形狀更有辨識力。**足部專屬 SSM、兩個足部 silhouette、3D foot scan、homologous landmarks 與 template fitting 均有已發表方法；這些方法輸入的是足部資料，而不是只有小腿。
4. **足部表面與內部骨骼應分層。**若首要目標是靜態顯示和褲襪貼合，應先完成 external foot surface；只有需要 toe articulation、load transfer、碰撞或生物力學時，才增加完整骨骼／joint model。足部骨 SSM 可作內部結構先驗，不能替代皮膚表面模型。[3][5][6][10]
5. **趾甲須有獨立局部參數。**Hallux nail 的研究顯示 nail plate、distal phalanx、matrix／subungual structures 之間有關係，但趾甲的橫向曲率並非完全由 underlying phalanx 決定。足部 SSM 或 toe bone shape 不能自動決定每片 nail plate。[12][13]
6. **褲襪必須是包覆足部的連續表面。**應將 foot hosiery chart 接到現有 ankle boundary，保持連續 coverage、course／wale 方向、週期 seam 與 contact；不能用一個不相連的 toe cap 或鞋狀物件代替。2026 年 cloth-simulation foot remeshing 論文可作為 topology-preserving template fitting 的方法參考，但其 cloth stiffness 明確是 virtual parameters，不是實際紡織材料性質，不能拿來設定本專案 120D 褲襪。[11]
7. **不應把 120D、elastic=65 或 shader coverage heuristic 換算成未量測的布料厚度、孔隙率、透光率或力學常數。**這些參數仍受既有 hosiery research 文件的限制。

推薦順序：先建立 bare-foot surface template 與 ankle seam；再建立足部 SSM／partial-foot fitting；完成五趾與 nail-unit 幾何；最後建立與 skin surface 分離但在 ankle ring 拓樸連續的 hosiery foot shell。若沒有任何足部觀測，先產生可調整的 stylized population prior，並保留低 confidence 標記。

## 1. 研究問題與適用範圍

### 1.1 主要問題

本研究回答四個問題：

- 能否利用小腿、踝部、身高或其他 body-part geometry，推估一個未建模足部？
- 足部研究中，哪些 3D reconstruction、shape completion、SSM、partial-view fitting 與 template deformation 方法可直接借用？
- 如何建立包含足弓、後跟、前足、五趾與趾甲的足部 surface model？
- 如何將這個 foot surface 轉換成連續的 tights surface，使現有 hosiery chart、rest-wale、rise／seam 和 no-tear coverage 原則可以延伸至腳背、足底和趾端？

### 1.2 本研究的假設與不假設

研究範圍假設目標是既有角色的腳掌與褲襪足部部分，而不是鞋、鞋墊或醫療矯具。Foot geometry 是 tights 下面的基礎身體表面；hosiery 是其外層獨立表面。

本研究不假設：

- 小腿 circumference、身高或 foot length 之間存在足以決定完整足部 3D surface 的唯一函數。
- 左右腳可以在所有情況下直接 mirror；文獻已觀察到 bilateral foot-shape asymmetry。[4]
- 一般 foot-bone model 可以直接生成 nail plate、skin folds 或 hosiery surface。
- hosiery 的 shader alpha、denier 或顏色可以當作真實織物的 thickness、porosity、transmission 或 tensile modulus。
- 只憑一張 footprint 可以恢復完整足背、趾甲與足底高度；footprint 主要提供接觸輪廓與局部幾何約束，不含足背完整表面。

### 1.3 成果定義

應將成功標準分成三層：

| 層級 | 交付物 | 不代表什麼 |
|---|---|---|
| A. 外部形狀 | 與踝部接合的 foot skin mesh，含後跟、足弓、前足、五趾及足底 | 不代表內部骨骼與步態力學已正確 |
| B. 局部解剖細節 | 趾節比例、趾端、nail plate 和周圍 nail-unit 的可見幾何 | 不代表能由足部外形推回唯一的內部組織結構 |
| C. 褲襪足部 | 從小腿 ankle boundary 延伸至趾端的連續 hosiery shell，維持 coverage、UV／weave 與 contact | 不代表已校準實際 120D 纖維力學或光學透射 |

## 2. 現有專案幾何與渲染基線

本節只記錄目前 source 中可確認的幾何與資料結構；不把研究規劃誤報成既有功能。

### 2.1 人體與腿部幾何

目前人體模型以 body-local coordinate 建立。y 是高度軸，x 表示左右方向，z 表示前後深度。腿部形狀由 profile landmarks、Hermite curve slopes、leg center、half-depth、thigh surface 和局部 Gaussian／smoothstep fields 組成。這不是單一 cylinder；膝部、calf、tendon、hamstring、inner thigh、pelvis transition 等形狀已在 rest geometry 階段加入。

可追溯位置：

- [src/profile.c：leg profile landmarks 與 values](../../src/profile.c#L10-L43)
- [src/geometry.h：共用 torso／leg grid constants](../../src/geometry.h#L175-L195)
- [silk.html：profile、leg surface、legPoint、legSectionPoint 與 tights geometry source](../../silk.html#L39104-L39886)
- [SILK_REF.md：身體、絲襪與 rise seam 索引](legacy/SILK_REF.md#L92-L112)

目前 profile 的最低 landmark 是 y=0；其半寬參數為 0.150 model units。這是既有 leg profile 的末端截面資料，不包含踝骨、足弓、後跟、前足或趾節 landmarks。model-space unit 也不是公分或公尺，因此不能直接把 0.150 換算成真實人體尺寸。

### 2.2 現有褲襪 chart

原始 source 的兩條 leg hosiery charts 使用 U=128、V=140；每條 chart 以 U/V normalized coordinates 建立 positions、UV、indices。leg region 的幾何呼叫 legPoint，較高的 rise region 轉至 tightsSupport；兩張 leg charts 透過 8 bands 的 rise bridge 接合。riseStitches 以 rest-position coincidence 建立 canonical stitch representatives、copies、adjacency 與 incident faces；joined normals 再由 faces 重建。

對足部建模有三項重要限制：

1. **現有 U/V chart 是腿部／rise 參數化，不是足部參數化。**不要將 y=0 以下直接按同一個圓柱截面往前延伸，否則足底與腳背會錯誤地維持在 leg tube 的截面拓樸。
2. **Physical topology 和 UV chart copies 是不同概念。**rise 已展示同一個 physical stitch 可以在多個 UV chart 有 copies；足部與腿部交界也要保留這種區分。
3. **rest wale 是方向場，不只是 UV。**原始 source 由相鄰 V rows 計算 restWale，rise 再建立 riseWeave。foot chart 必須有自己的 surface-tangent mapping，並在 ankle seam 連續接上既有方向場。

來源：[silk.html tightsGeometry／createLeg／riseStitches／joinKnitNormals](../../silk.html#L39540-L39886)，[SILK_REF.md §3 身體、絲襪與 rise seam](legacy/SILK_REF.md#L92-L112)。

### 2.3 現有 renderer 和 hosiery scope

目前 renderer 的工作基線是 static rest-mesh diagnostic output；這不是正式的 hosiery transparency、far/near ordering 或完整 material pass。專案固定需求為黑色 120D、elastic 65、預設 skirt、no tears／holes，並保留完整 coverage。Hosiery dye 的 source RGB heuristic 與 shader coverage heuristic 不等於實測紗線透射率或孔隙率。

因此，足部研究不能自行指定新的透光、roughness、IOR、fiber diameter、fabric thickness、DPF 或 tensile constants。Foot geometry 先解決接合、silhouette、趾端拓樸與 surface fit；material／solver 的物理數值仍須按專案材料研究文件及實物測量另行驗證。

參照：[IMPLEMENT_DETAIL.md §0.3](IMPLEMENT_DETAIL.md#L20-L53)、[HOSIERY_DENIER_AND_RENDERING.md](HOSIERY_DENIER_AND_RENDERING.md)、[WORK_STATUS.md](WORK_STATUS.md)。

## 3. 由其他身體部位推估足部：方法與證據界線

### 3.1 Whole-body statistical prior 與 partial-body completion

圖學中確實存在以完整人體 shape space 補全被衣物遮蔽或不可見部位的方法。Hasler 等人建立 registered body scans 的 global shape space，再將穿衣者的 scan/model 以 ICP registration 和 Laplacian mesh deformation 配準至該 shape space。它的概念是以 population prior 限制缺失區域的合理形狀，而不是從某一條腿直接複製另一部位。[8]

SMPL-X 是另一種全身模型：使用大量 3D scans 建立 body、hands、face 的 unified model，再由單張影像中的 2D features 和 pose prior 擬合完整模型。其方法會偵測 body、hands、feet 的 2D features，再 fit 完整 SMPL-X；因此它是「全身先驗＋足部觀測」的案例，而不是「只看 calf 就能得到高精度足部」的證據。[7]

這兩類方法可提供本專案的工程思路：

- 若有完整角色的 lower-body／full-body scan，可利用 global shape prior 補足 foot scan 遮蔽的區域。
- 若只有小腿或踝部 profile，可用它調整 foot size／ankle transition 的 prior mean，但足弓、趾長、趾列、足底高度與 nail shape 仍須由足部資料或人工控制決定。
- 任何被 prior 補上的區域都應保留 confidence／uncertainty，不能把最可能的 population estimate 說成被觀測到的個體真實幾何。

### 3.2 Foot-specific SSM 與 partial-foot reconstruction

足部專屬研究比 calf-only inference 直接得多。

**SSM + internal bone FFD。**Xiang 等人使用 50 位男性的 external foot surface scans 建立 PCA-based SSM；前 10 個 principal components 描述 85% 的樣本形狀變異。SSM 所生成的 foot surface 再透過 free-form deformation（FFD）推動 internal bone geometries。研究用 3 個未在訓練集內的個案比較，得到 soft-tissue Dice 0.92±0.01、Hausdorff distance 2.2±0.19 mm、RMSE 2.95±0.23 mm；bone Dice 0.84±0.03、Hausdorff distance 1.83±0.1 mm、RMSE 2.36±0.12 mm。[5]

這是本專案最值得借用的 architecture：先由 external foot surface SSM 建立整體表面，再由該表面去約束骨骼，而不是從小腿直接推論 30 個局部骨骼。其限制也要保留：來源 training group 是 50 位男性，held-out validation 是 3 個模型；不能直接宣稱對任意性別、年齡或足型都有相同精度。

**Foot-bone SSM。**Grant 等人建立 first metatarsal、midfoot、calcaneus、talus 等 functional bone segments 的 SSM，並比較完整 segmentation 與 sparse anatomical data 的 reconstruction。完整 segmentation 的 mean Jaccard index 為 0.77–0.89、RMSE 為 0.88–1.17 mm；sparse anatomical data 的 mean Jaccard index 降至 0.67–0.83、RMSE 為 1.21–1.66 mm。研究顯示稀疏 landmarks 可以約束部分骨骼，但精度不及完整 segmentation。[3]

這些 bone models 適合用作 internal skeleton prior、joint placement 或碰撞參考；它們不是包含 skin、nail、足底脂肪墊與 hosiery 的 external mesh。公開資料集提供 first metatarsal、midfoot、calcaneus、talus 的 MRI-segmented STL，並未提供完整 skin surface、五片趾甲或 hosiery data。[3]

**由足部 silhouettes 預測 3D foot。**Wu 等人使用 80 人的 3D foot scans 作 training、另 20 人作 testing；將 3D shape 以 elliptical Fourier analysis（EFA）和 PCA 表示，再以 two 2D foot silhouettes 作線性 regression input。論文報告的 mean error 為 1.21–1.27 mm。[2]

這個方法的關鍵並不是「兩張照片可重建任意 3D 物體」，而是模型在 foot-specific training set 上學到 silhouette-to-foot-shape relationship。輸入已包含足部輪廓，因此不能把其精度外推到只有 calf scan 的情況。

Amstutz 等人的多視角 camera reconstruction 同樣先由 foot database 建立 PCA shape model，再以多個 viewpoint images 的 edge／color constraints 擬合 foot shape；作者報告 PCA parameters 描述超過 92% 的 foot-shape variation，實際 foot reconstruction 平均 shape error 1.06 mm。[9] 這再次支持「foot-specific prior＋foot-specific observations」，而非 calf-only prediction。

### 3.3 Foot landmarks、allometry 與身體特徵

Danckaers 等人的 2024 methodological literature review 納入 73 篇 foot-shape studies；其中 8 篇（11%）從少數個人特徵或足部量測預測 full foot shape，最常見的是 multiple linear regression；review 亦指出 foot dimensions 不一定按比例變化，研究中使用 allometry 描述尺寸變化與形狀變化的關係。[1]

Domjanic 等人以 83 位成年女性的 footprints 建立 85 個 landmarks／semilandmarks，經 Generalized Procrustes Analysis 後進行 PCA。前四個 PCs 涵蓋低弓／高弓、長窄／短寬、hallux 相對長度、forefoot 相對長度等不同變化；toe length／toe order 的變異不是單一 foot-length scale 可以完整表達。該研究也觀察到 BMI、鞋跟穿著習慣與足形之間的統計關聯，以及左右腳平均形狀差異。[4]

這代表跨部位 measurements 可以作為 weak priors，但不宜被當成硬性幾何規則：

- 身高、體重或整體 body scale 可提供粗略足長範圍。
- calf／ankle shape 可提供 leg-to-foot transition、ankle width 或角色整體比例的弱條件。
- 不能只從 calf width 推出 medial arch、forefoot width、toe splay、hallux angle、second-toe length 或 nail curvature。
- 即使有足長，仍不能唯一決定足弓、足底厚度、toe proportions 或 nail shape。

**本研究的證據判斷：**在本次查核的 peer-reviewed literature 中，沒有找到能證明「只輸入小腿 3D geometry，就能準確恢復個體完整 foot surface、五趾和 toenails」的方法。這不等於未來不可能建立 conditional model；它表示必須先有同一批個體的 paired lower-leg／foot scan data，訓練並驗證 conditional prior，且不得把其他輸入條件的研究精度套用到 calf-only 場景。

### 3.4 Template fitting 與 topology-preserving remeshing

Peng 等人以 6 位受試者、12 隻腳的 3D surface scans 建立 subject-specific foot model。研究使用 16 個 anatomical landmarks，包括 posterior calcaneus、heel、Achilles between malleoli、兩側 malleoli、navicular、metatarsal landmarks 與 toe tips，再以 affine transform、radial basis function point transform（RBFPT）和 surface-based RBF transform（RBFST）變形 template。研究的 mean surface distance 較低，但 toe plantar regions 的 maximum errors 仍可達約 +7.1±2.3 mm 和 −9.6±2.8 mm。[6]

對本專案的啟示是：landmark alignment / RBF fitting 很適合把 general foot template 貼近目標 scan，但 toe joints、toe gaps、toe plantar surface 必須獨立驗收，不能只看整體平均誤差。

Yu 等人 2026 年的 foot-mesh resampling 工作把一個 fixed-topology foot template 當成可變形 cloth mesh，將 target foot 當成逐漸放大的 rigid body，使 cloth template 貼合 target，最後保留 template 的 vertex count 和 triangular topology。研究處理 216 組 foot models，並指出 toe-to-dorsum transition 是主要高誤差區域之一。[11]

這種方法適合作為 topology transfer／homologous mesh resampling 的參考；它不是人體軟組織重建方法，也不是褲襪材料模型。該論文在方法部分明確說明其 tensile strength 與 bending stiffness 是 virtual mechanical parameters，而非由 real fabrics 測得的材料性質；因此不得把 paper 中的 cloth settings 當作 120D tights constants。[11]

## 4. 足部、五趾與趾甲的目標幾何表示

### 4.1 Foot surface 的分區

建議將 foot surface 分成下列可獨立檢查的區域，但維持連續的 skin boundary：

| 區域 | 主要形狀特徵 | 建模要求 |
|---|---|---|
| Ankle transition | 接合小腿、兩側 malleoli、Achilles transition | 與現有 y=0 leg ring 對齊；不能只用一個垂直 cylinder 延伸 |
| Hindfoot／heel | calcaneus 外形、heel pad、posterior contour | 後跟要有獨立 volume 和 plantar contact surface |
| Midfoot／arch | medial longitudinal arch、lateral arch、navicular region | 不能只用一個線性縮放的楔形；保留內外側不對稱及足弓高度參數 |
| Forefoot | metatarsal heads、ball width、transverse arch | 與 toe roots 和足底接觸區連續 |
| Toes | hallux、second toe、第三至第五趾、toe splay | 每趾有獨立方向、長度與截面控制 |
| Plantar surface | heel pad、midfoot arch、metatarsal pads、toe pads | 需要 plantar view 或足底 scan 才能約束；不可僅靠 dorsal view 補成 |
| Dorsum | instep height、tendon transition、toe extensor contours | 決定褲襪腳背 silhouette 和 wale field |

### 4.2 Skeleton 與 external surface 分開

如目標只有靜態 render，第一階段可以先建立 external foot surface 和 toe volumes，不必立即建立完整 FE bone model。若未來需要 toe flex、foot-ground collision、plantar deformation 或骨骼姿態，才加上：

- Talus／calcaneus／navicular／cuboid／cuneiforms 等 tarsal support。
- Metatarsals I–V。
- Hallux 的兩節 phalanges，以及其餘四趾的 proximal／middle／distal phalanges。
- Joint pivots、toe splay 和 toe flexion controls。

Akrami 等人的 subject-specific foot-complex FE model 使用 MRI 建立一個個體的 ankle-foot model，並結合 musculoskeletal model 和 gait measurements，說明內部骨骼、soft tissue、loading 與足底壓力需要不同層級的資料。[10] 對目前的 render-first 目標而言，完整 FE model 是後續可選擇的高成本分支，不是第一個必須交付的 mesh。

### 4.3 Five toes 的獨立參數

建議每趾至少有下列參數：

- Root position：相對 metatarsal head／forefoot surface 的接合位置。
- Length：從 toe root 到 distal tip 的長度。
- Width／height profile：不同 longitudinal stations 的橫截面。
- Splay：與鄰趾的角度和間距。
- Flexion：toe joint 的彎曲角度。
- Tip shape：圓鈍、扁平和末端曲率。
- Plantar pad：趾腹厚度與接觸區。
- Nail anchor：趾甲基部的定位、方向與傾斜角。

Footprint PCA 研究顯示 arch、foot length/width、hallux proportion、forefoot proportion 和 toe length order 會沿不同 principal components 變化；因此不宜用同一個 toe-length multiplier 同時縮放五趾。[4]

### 4.4 Toenail unit

趾甲的幾何目標應限定為可見的 nail plate 與其周圍皮膚接合，不需要在第一階段重建完整臨床組織。建議拆分：

1. Nail plate：長度、寬度、厚度、longitudinal curvature、transverse curvature、tilt、distal edge。
2. Nail bed contact region：承托 plate 的表面位置。
3. Proximal nail fold／matrix anchor：限制 nail plate 的根部位置與起始方向。
4. Lateral nail folds：控制左右邊緣與 toe skin 的接合。
5. Hyponychium：控制 nail plate distal edge 與 toe tip 皮膚的過渡。

López Ripado 等人以 76 位受試者的 152 個 hallux nails 建立 healthy toenail ultrasound references；量測內容涵蓋 distal phalanx 與 matrix／hyponychium／nail plate 的相對距離、plate thickness 和 transverse curvature。這組研究只針對 hallux，不能當成第二至第五趾的完整 nail-size database。[12]

Parrinello 等人的 23 具 cadaver study 發現 hallux nail plate proximal shape 與 distal phalanx base shape 有相關；Mahon 與 Holland 的 10 具 cadaver pilot study 則指出 transverse nail convexity 不能單由 distal phalanx convexity 解釋，matrix、subungual dermis 和周圍結構也有影響。[13][14]

因此，趾甲模型應以 distal phalanx 作為 placement／support prior，但仍需為各趾保留獨立 nail curvature 和 plate-shape parameters。把趾甲直接貼成骨骼表面的固定 offset，並不足以保證正確形狀。

### 4.5 足部細節的可見層級

本專案的目標是完整褲襪而不是裸足展示。趾甲應作為 tights 下方的 anatomical geometry／contact surface，而不是開孔露出的外層材質。Foot skin、nails 與 hosiery shell 可以分別擁有 mesh，但 final garment 必須保持 full coverage；不得因為需要表現 nail relief 而建立 tear／hole 或局部裸露。

## 5. Foot skin reconstruction pipeline

### Phase A：建立資料與 coordinate frame

1. 定義 foot root／ankle frame，並與現有 body-local x/y/z frame 對齊。保留左右 side identifier，明確記錄前後軸和 plantar plane。
2. 收集 bare-foot 3D surface scans，至少涵蓋 dorsal、medial、lateral、posterior heel、plantar 及 toe tip regions。若 scanner 不能一次完整看見 toe webs 或 plantar arch，應多視角掃描並作 registration，不可用孔洞填補後的 smooth result 當作量測真值。
3. 至少區分 non-weight-bearing／minimal-weight-bearing 與 weight-bearing pose。Peng 等人的工作在 minimal weight-bearing 條件下掃描；其他 foot-scan literature 也使用 standing／half-weight-bearing 與 seated／non-weight-bearing 方法。Foot soft tissue 和 arch 在 load state 下會改變，因此 scan pose 必須與 reference state 一起保存。[1][6]
4. 若要建立「由其他 body parts 推足形」的 conditional model，同一位受試者必須同時保存 lower-leg profile、ankle measurements、foot scan、左右腳資料。缺少 paired data 時，不應拿不同來源的腿和腳隨機配對訓練 conditional model。
5. 另收集 dorsal macro images 或高解析 surface scan，以定位 nail plate perimeter、root、distal edge 和 curvature。2024 年 ultrasound reference 可作內部位置與厚度的參考，但不能替代外部 nail surface scan。[12]

### Phase B：Homologous foot template 與 SSM

1. 建立一個完整 foot template，保留 ankle rim、heel、arch、metatarsal region、五趾與 toe tips 的 stable topology。
2. 以 anatomical landmarks 加上 non-rigid registration 將每個 training scan 對齊至 template。Common landmarks 可包含 posterior calcaneus、heel medial/lateral、Achilles between malleoli、兩側 malleoli、navicular tuberosity/dorsal、fifth metatarsal base、first metatarsal head、toe tips 等；這些 landmarks 與 Peng 等人研究中的 16 landmark protocol 有直接對應。[6]
3. 對齊後使用 Generalized Procrustes Analysis 移除 translation、rotation 和 global scale；global size 與 shape variation 應分開保存。PCA／SSM 的 mean shape 與 eigenmodes 用來表示 foot surface variations。[1][4]
4. 將左右腳分開訓練或加入 explicit side flag；若採用 bilateral shared model，仍應保留 left/right residual shape offsets，避免強迫鏡像。
5. 將 foot scan 的 loading state 當作 model input 或 अलग獨立 model state，避免以一個平均 mesh 混合不同足底 load deformation。

### Phase C：Partial-foot fitting 與 missing-region completion

當有部分 foot observations 時，以 SSM/template fitting 尋找符合觀測且仍處於 population shape distribution 內的 foot model。

建議目標函數由以下項目組成：

- Surface data term：observed scan points 到 candidate surface 的 point-to-surface distance。
- Landmark term：anatomical landmarks 對應位置的距離。
- Silhouette term：dorsal／medial／lateral silhouettes 的 contour mismatch。
- Shape prior term：PCA coefficient 不偏離 training distribution 太遠。
- Smoothness／regularity term：避免 local deformation 造成折面、尖刺或自交。
- Ankle boundary term：candidate foot rim 與 current leg terminal ring 的位置、tangent 和 normal continuity。
- Plantar contact term：若是 weight-bearing state，限制 plantar contact plane 和 heel／forefoot contact regions。

如果只有 two foot silhouettes，Wu 等人的 EFA+PCA regression 是可參考的 baseline；如果有 sparse landmarks，使用 Grant 等人的 SSM reconstruction 思路；如果有完整 surface scan，則使用 Xiang／Peng 的 SSM+FFD 或 RBF template fitting。[2][3][5][6]

### Phase D：跨部位 conditional prior

如果最後仍希望從現有腿部幾何估計足部，應把它作為明確獨立的 conditional model，而不是改寫現有 leg profile 公式。

訓練樣本每筆至少應包含：

- Leg features：ankle terminal profile、ankle circumference／width／depth、固定高度的 calf profiles、shank length。
- Foot features：foot length、forefoot width、heel width、arch height、instep height、toe proportions、foot surface SSM coefficients。
- Optional whole-body features：body scale 或其他有足夠樣本支持的 measurements。

可先嘗試 linear regression／principal component regression；若資料量足夠，再比較 nonlinear regression 或 machine learning。Prediction 必須輸出 foot-shape coefficients 的 uncertainty，而不是只輸出 single best mesh。對某一個腿部輸入，如果 conditional variance 很大，就應將該區標為 low-confidence，並交由人工 controls 或新增足部觀測決定。

驗證必須以 subject-held-out split 執行，且同一人的左右腳不得跨 train/test split，否則會高估泛化能力。Baseline 至少包括：
A. population mean foot；
B. ankle-scale-only template；
C. leg-feature conditional model；
D. foot silhouette／landmark fitting；
E. full foot scan fitting。

這個比較可以直接回答「其他 body parts 帶來了多少額外資訊」，而不是只展示一個看起來合理的 mesh。

## 6. Foot hosiery reconstruction pipeline

### 6.1 幾何 owner 分離

建議至少分成三個概念 owner：

- Foot skin geometry：人體外部足表面與 toes。
- Foot anatomical details：toe joints、nail plate 和局部 contact shape。
- Foot hosiery geometry：褲襪外表面，具有自己的 UV、rest positions、rest-wale、stretch、weave chart 和 seam／copy data。

這樣可以獨立修改 foot shape 而不破壞 hosiery chart，也不會將 nail geometry 混入 garment shader 或 hosiery rest mesh。

### 6.2 Ankle boundary 與拓樸接合

Foot skin 的 ankle rim 應與既有 leg mesh bottom ring 一一對應；hosiery foot chart 也應與既有 tights chart 的最低邊界保持一一對應。實作上要區分三件事：

1. Geometric continuity：兩側 boundary positions 相同。
2. Normal continuity：接合處 normals 依相鄰 faces／tangent frame 正確重建，不產生硬折線。
3. Physical topology continuity：兩側 boundary vertices 在 collision／solver／stitch graph 中具有明確的 shared identity 或 copy mapping。

UV seam 可以保留不同 chart coordinates；它不應因此變成物理斷裂。legacy source 中的 riseStitches／joined normal construction 可作為資料設計參考；Android target 必須在 portable core／Vulkan renderer 中重新驗證。[SILK_REF.md §3](legacy/SILK_REF.md#L92-L112)

### 6.3 Foot chart 與 course／wale mapping

不建議將 leg UV 沿 y 軸簡單延長到腳尖。足部有 ankle-to-hindfoot 的方向轉折、dorsum、medial／lateral arch、plantar surface、forefoot 和五個 toe tips；將它壓進單一 cylinder 會導致 toe tips、toe webs、plantar surface 與 dorsal surface 的 UV distortion。

較合適的方式是以 homologous foot template topology 建 foot hosiery shell，並將 leg hosiery 的 ankle ring stitch 到 foot chart：

- Foot chart 的 longitudinal／course direction 應沿著 ankle、foot、toes 的實際表面方向延續。
- Circumferential directions 必須在 medial/lateral edges、plantar/dorsal transition 和 toe caps 保持可追蹤的 tangent field。
- Rest-wale direction 應由 foot-surface parameterization 和實際 knitted sample direction共同決定；不要只把腿部向量硬轉 90 度。
- 週期 U seam 應在 foot chart 中有固定位置，並持續驗證 seam positions、normals、UV、rest-wale 和 neighbor graph。
- Toe caps 和 toe-root regions 需要較高 mesh density；2026 年 foot-template cloth remeshing study 亦觀察到 toe-to-dorsum transition 是高誤差集中區域。[11]

可先建立一個 topology-preserving template fitting prototype，將足部 scan 或 SSM-generated foot surface 作為 target，再以 foot template deformation 得到同 topology 的 foot hosiery base mesh。這個步驟只是幾何 resampling；真正 cloth physics 和 120D hosiery response 應由獨立材料量測／solver 驗證。

### 6.4 Hosiery coverage、contact 與 rendering

Foot hosiery 必須完整包覆 toes、heel、plantar 和 dorsum，且在 ankle seam 與 leg chart 連續。外層 hosiery position 可由 fitted foot surface 沿 normal offset 建立初始 rest shell，但 offset 的真實 thickness 未知時只能標為 visual/un-calibrated parameter，不得以 120D 直接換算。

第一階段以 static rest shell 驗收：
- 無 open boundary、無意外 hole、無 inverted triangle。
- Foot skin 與 hosiery shell 不互相穿插。
- Ankle seam、U seam、toe caps、plantar surface 的 normal／UV continuity 可檢查。
- Wale/weave direction 不在 ankle seam 或 toe roots 突然翻轉。
- 黑色染色與 elastic scope 保留專案既有設定；不另造 foot-specific material constants。

只有後續進入 dynamic interaction 時，才需要把 foot skin／toe shapes 加入 collision owners、toe flex state 和 hosiery fixed-step solver。Static geometry 的成功不等於 dynamic fabric response 或 yarn-level contact 已驗證。

## 7. 建議的研究與實作階段

| 階段 | 研究／開發工作 | 驗收條件 |
|---|---|---|
| F0. Geometry audit | 固定 ankle frame、body-local axes、現有 leg bottom ring、左右 side mapping、Hosiery UV／rest-wale boundary | 形成可重複的 ankle boundary fixture；確認現有 y=0 profile 不是 foot mesh |
| F1. Foot reference data | 建立 bare-foot 3D scans、landmarks、dorsal/plantar/top/side coverage、左右腳與 loading metadata | 所有資料有 subject identity grouping、scan pose、scale calibration 和可追溯原始檔 |
| F2. Foot template／SSM | 建 homologous topology；registration、GPA、PCA；評估 mean shape、modes 和 held-out fitting | 留出受試者測試；報告 per-region error 和 shape coefficient uncertainty |
| F3. Foot surface | 建 heel／arch／forefoot／five toes 的 skin mesh；與 ankle ring 接合 | silhouette、landmarks、surface distance、topology、normals 均符合容差 |
| F4. Nail geometry | 每趾建立 nail anchor 和 plate parameters；hallux 先用 ultrasound／macro references，其他趾保留獨立 prior | plate 不穿入 skin；nail roots、width、length、curvature 可調整；不把 hallux measurements 直接複製到所有 toes |
| F5. Foot hosiery chart | foot template remesh、ankle shared boundary、UV／rest-wale／weave mapping、toe cap | full coverage；無 open edges；ankle seam continuity；toe／plantar high-curvature regions 通過檢查 |
| F6. Material／contact calibration | 使用實物 hosiery sample 量測方向性 stretch、thickness、drape、optical response；建立 foot contact | calibration dataset、solver parameters 和 visual parameters 分開保存；沒有量測的值保持 uncalibrated |
| F7. Runtime integration | 加入 toe/foot collider、dynamic foot/hosiery positions、fixed-step solver 和 render upload | CPU reference、collision、seam、normals、rendered positions 逐 substep 可對照 |

### 7.1 初始資料量建議

文獻中有 50 名男性的 external foot SSM、12 隻腳的 template fitting、83 名女性的 footprint morphometrics 等不同規模研究；這些數字不是普遍的最低樣本量。[4][5][6]

專案可先建立約 50 名受試者的 pilot paired dataset，以檢驗 scanner protocol、landmark reproducibility、shape modes 和 left/right variance；這個數量只是工程起點，不是達到泛化能力的統計保證。正式樣本量應由 pilot variance、預期 reconstruction error、族群覆蓋度和 subject-held-out validation 決定。若 training set 明顯偏向某一性別／年齡／足型，模型也必須標出適用族群範圍。

## 8. 驗收與評估指標

### 8.1 Bare-foot geometry

| 指標 | 目的 |
|---|---|
| Symmetric Chamfer distance | 比較完整 scan 與 reconstructed surface 的平均雙向距離 |
| Mean／RMSE／95th percentile surface distance | 避免單一平均值掩蓋 toes、heel 或 arch 局部錯誤 |
| Hausdorff／HD95 | 檢查最差局部偏差；全 Hausdorff 需標明是否受 outlier 影響 |
| Landmark error | ankle、malleoli、heel、navicular、metatarsal heads、toe tips 的對應誤差 |
| Silhouette IoU／contour distance | 比較 dorsal、medial、lateral、plantar projections |
| Per-region error | heel、medial arch、lateral arch、forefoot、各 toes、nail region 分開報告 |
| Topology and mesh checks | manifold edges、connected components、flipped triangles、self-intersections、normal consistency |

Peng 等人的研究顯示平均 surface error 可以很小，但 toe plantar maximum error 仍然較大。因此不能只用 global RMSE 驗收 foot model；toe-tip、toe-forefoot transition 和 plantar arch 必須獨立檢查。[6]

### 8.2 Hosiery geometry

- Ankle boundary 的 position／normal／tangent continuity。
- Foot skin 到 hosiery shell 的 signed distance；記錄穿入與過大空隙。
- Foot chart U seam、ankle seam 和 toe-cap seam 的位置、normal、UV 和 tangent continuity。
- Rest-wale direction 在 leg-to-foot transition 以及 dorsal-to-plantar transition 的角度變化。
- Mesh coverage：heel、plantar、toe tips 和 toe webs 均沒有意外 open boundaries。
- Toe／plantar 高曲率區的 triangles、UV distortion、self-intersection 與 normal stability。

### 8.3 Toenail geometry

- Nail-root、nail-tip、medial/lateral edges 的 landmarks。
- Plate width／length／thickness／longitudinal curvature／transverse curvature。
- Nail plate 對 distal phalanx 的 placement，但不假設兩者曲率完全相等。
- Nail plate、nail bed 和 surrounding skin 的 intersections。
- Hosiery over nail 的 surface clearance、stretch 和 silhouette continuity；不允許 nail geometry 穿出完整 hosiery。

### 8.4 Generalization

Training／validation split 必須按 subject，而非按 individual scan 或左右腳隨機分組。至少比較 population mean、ankle-scale-only、conditional leg-feature、foot silhouettes、sparse foot landmarks 和 full scan fitting。若 conditional leg-feature model 沒有比 ankle-scale-only baseline 明顯改善，就沒有證據值得引入更複雜的 cross-body predictor。

## 9. 風險、限制與待決事項

| 風險 | 後果 | 建議 |
|---|---|---|
| 只用 calf profile 推足部 | foot arch、toe order、toe splay 和 nail shape 不可辨識 | 降級為 prior；提供 foot-specific observations 或 manual controls |
| Foot SSM population bias | 特定訓練族群的平均形狀被誤用到其他角色 | 擴充 paired dataset；保留 population scope 與 uncertainty |
| Weight-bearing state 混合 | arch、plantar pad、forefoot shape 和 toe contact 失真 | separate scan state／model state |
| Toe surface scan occlusion | toe webs、plantar toe tips 產生錯誤 smooth fill | 增加多視角／plantar scan，toe regions 單獨評估 |
| Nail 由骨骼直接推導 | nail curvature 和 matrix variation 被抹平 | nail plate 使用獨立 shape parameters |
| Foot chart 直接延伸 leg UV | plantar/dorsal distortion、toe topology 錯誤 | foot-specific homologous template 與獨立 chart |
| 使用 remeshing cloth stiffness 當真實布料參數 | hosiery 力學模型失去物理意義 | 僅借用 topology transfer；實際 fabric parameters 需測量 |
| 以 opacity heuristic 當透光率 | hosiery 外觀和物理意義混淆 | 保留 uncalibrated 標記，做受控光學量測 |

尚需由專案決定的不是更多數學公式，而是資料來源和目標 pose：是否能取得角色本人的足部 scan／photo；最終足部是 neutral pose、toe-spread 或帶有 toe flex；以及足底是否會在鏡頭中清楚可見。這些會直接改變 toe topology、scan protocol 和 foot hosiery chart 的優先度。

## 10. 最終建議

優先使用 **foot-specific SSM/template fitting + ankle boundary constraints**。小腿、踝部和其他 body measurements 作為弱 conditional prior；若完全沒有足部觀測，就輸出一個可調整的 population-based foot estimate 和 uncertainty，而不是宣稱個體足形已被重建。

Foot skin 和 hosiery surface 應分開建模；ankle ring 以 shared boundary／stitch-copy graph 接合；rest-wale／weave field 應從 leg chart 連續延伸，但要根據 foot surface tangent 和實際 knit direction 重新建立。五趾和 nail plates 應獨立控制，並全部置於完整 hosiery coverage 下。

第一個真正可驗收的里程碑應是「bare-foot reference scan → homologous foot mesh → ankle seam continuity → full foot hosiery rest shell」；在這個里程碑通過以前，不需要先建立完整 toe biomechanics 或改動現有 hosiery solver。

---

## 11. 參考文獻

以下僅列本研究實際採用且可查證之同儕審查期刊論文或正式同儕審查會議論文。本文未使用逐字引文；文中數值與方法均以原始論文頁面／摘要核對。英文論文標題保留原文，括號內中文為本文件的翻譯。

[1] Femke Danckaers, Kristina Stanković, Toon Huysmans, Brian G. Booth, and Jan Sijbers. 2024. *Foot shape assessment techniques for orthotic and footwear applications: a methodological literature review*（矯形器與鞋具應用的足形評估技術：方法學文獻回顧）. Frontiers in Bioengineering and Biotechnology, 12, 1416499. DOI: https://doi.org/10.3389/fbioe.2024.1416499  
出版頁：https://www.frontiersin.org/journals/bioengineering-and-biotechnology/articles/10.3389/fbioe.2024.1416499/full  
PubMed：https://pubmed.ncbi.nlm.nih.gov/39301175/

[2] Ge Wu, Duan Li, Pengpeng Hu, Yueqi Zhong, and Ning Pan. 2018. *Foot shape prediction using elliptical Fourier analysis*（以橢圓 Fourier 分析預測足形）. Textile Research Journal, 88(9), 1026–1037; first published online 2017. DOI: https://doi.org/10.1177/0040517517693983  
出版頁：https://journals.sagepub.com/doi/10.1177/0040517517693983

[3] Tamara M. Grant, Laura E. Diamond, Claudio Pizzolato, Bryce A. Killen, Daniel Devaprakash, Luke Kelly, Jayishni N. Maharaj, and David J. Saxby. 2020. *Development and validation of statistical shape models of the primary functional bone segments of the foot*（足部主要功能骨段統計形狀模型的建立與驗證）. PeerJ, 8, e8397. DOI: https://doi.org/10.7717/peerj.8397  
PubMed：https://pubmed.ncbi.nlm.nih.gov/32117607/  
公開 STL dataset（Zenodo）：https://doi.org/10.5281/zenodo.3464747

[4] Jacqueline Domjanic, Martin Fieder, Horst Seidler, and Philipp Mitteroecker. 2013. *Geometric morphometric footprint analysis of young women*（年輕女性足印的幾何形態計量分析）. Journal of Foot and Ankle Research, 6, 27. DOI: https://doi.org/10.1186/1757-1146-6-27  
出版頁：https://link.springer.com/article/10.1186/1757-1146-6-27

[5] Liangliang Xiang, Yaodong Gu, Vickie Shim, Ted Yeung, Alan Wang, and Justin Fernandez. 2024. *A hybrid statistical morphometry free-form deformation approach to 3D personalized foot-ankle models*（以統計形態分析結合自由形變建立個人化三維足踝模型）. Journal of Biomechanics, 168, 112120. DOI: https://doi.org/10.1016/j.jbiomech.2024.112120  
PubMed：https://pubmed.ncbi.nlm.nih.gov/38677027/  
出版頁：https://www.sciencedirect.com/science/article/pii/S0021929024001982

[6] Yinghu Peng, Yan Wang, Qida Zhang, Shane Fei Chen, Ming Zhang, and Guanglin Li. 2024. *Custom orthotic design by integrating 3D scanning and subject-specific FE modelling workflow*（整合三維掃描與個體有限元素模型的客製化矯形器設計流程）. Medical & Biological Engineering & Computing, 62, 2059–2071. DOI: https://doi.org/10.1007/s11517-024-03067-2  
出版頁：https://link.springer.com/article/10.1007/s11517-024-03067-2  
PubMed：https://pubmed.ncbi.nlm.nih.gov/38446392/

[7] Georgios Pavlakos, Vasileios Choutas, Nima Ghorbani, Timo Bolkart, Ahmed A. A. Osman, Dimitrios Tzionas, and Michael J. Black. 2019. *Expressive Body Capture: 3D Hands, Face, and Body from a Single Image*（表現性人體擷取：由單張影像重建三維手部、臉部與身體）. Proceedings of the IEEE/CVF Conference on Computer Vision and Pattern Recognition. DOI: https://doi.org/10.1109/CVPR.2019.01123  
CVF open-access paper：https://openaccess.thecvf.com/content_CVPR_2019/papers/Pavlakos_Expressive_Body_Capture_3D_Hands_Face_and_Body_From_a_CVPR_2019_paper.pdf  
SMPL-X project：https://smpl-x.is.tue.mpg.de/

[8] Nils Hasler, Carsten Stoll, Bodo Rosenhahn, Thorsten Thormählen, and Hans-Peter Seidel. 2009. *Estimating body shape of dressed humans*（估計穿衣人體的身體形狀）. Computers & Graphics, 33(3), 211–216. DOI: https://doi.org/10.1016/j.cag.2009.03.026  
出版頁：https://www.sciencedirect.com/science/article/pii/S0097849309000399

[9] Edmée Amstutz, Tomoaki Teshima, Makoto Kimura, Masaaki Mochimaru, and Hideo Saito. 2008. *PCA-based 3D shape reconstruction of human foot using multiple viewpoint cameras*（利用多視角相機與 PCA 重建人類足部三維形狀）. International Journal of Automation and Computing, 5(3), 217–225. DOI: https://doi.org/10.1007/s11633-008-0217-6  
出版頁：https://www.mi-research.net/en/article/doi/10.1007/s11633-008-0217-6

[10] Mohammad Akrami, Zhihui Qian, Zhemin Zou, David Howard, Chris J. Nester, and Lei Ren. 2018. *Subject-specific finite element modelling of the human foot complex during walking: sensitivity analysis of material properties, boundary and loading conditions*（步行時個體化人足複合結構有限元素建模：材料性質、邊界與載荷條件的敏感度分析）. Biomechanics and Modeling in Mechanobiology, 17(2), 559–576. DOI: https://doi.org/10.1007/s10237-017-0978-3  
出版頁：https://link.springer.com/article/10.1007/s10237-017-0978-3  
PubMed：https://pubmed.ncbi.nlm.nih.gov/29139051/

[11] Zhicai Yu, Wenyi Zhao, Jian Li, Yimeng Huo, and Bingfei Gu. 2026. *Resampling of 3D Triangular Foot Models Based on Cloth Simulation*（以布料模擬重新取樣三角網格足部模型）. Applied Sciences, 16(5), 2298. DOI: https://doi.org/10.3390/app16052298. 期刊同儕審查政策：https://www.mdpi.com/journal/applsci/instructions  
出版頁：https://www.mdpi.com/2076-3417/16/5/2298

[12] Olga López Ripado, Julia Villar Rodríguez, Esther Mingorance Álvarez, Ana M. Pérez Pico, Agustín García Nogales, and Raquel Mayordomo Acevedo. 2024. *Ultrasound clinical references of the healthy toenail unit*（健康趾甲單元的超音波臨床參考值）. Clinical Anatomy, 37(3), 366–374. DOI: https://doi.org/10.1002/ca.24145  
出版頁：https://onlinelibrary.wiley.com/doi/full/10.1002/ca.24145  
PubMed：https://pubmed.ncbi.nlm.nih.gov/38351855/

[13] J. F. Parrinello, C. J. Japour, and D. Dykyj. 1995. *Incurvated nail. Does the phalanx determine nail plate shape?*（彎曲趾甲：趾骨是否決定甲板形狀？）. Journal of the American Podiatric Medical Association, 85(11), 696–698. DOI: https://doi.org/10.7547/87507315-85-11-696  
PubMed：https://pubmed.ncbi.nlm.nih.gov/8537902/

[14] D. J. Mahon and D. M. Holland. 2000. *The hallucal distal phalanx and transverse convexity of the nail plate: the relationship*（拇趾遠端趾骨與甲板橫向凸度之關係）. The Foot, 10(2), 59–65. DOI: https://doi.org/10.1054/foot.2000.0606  
出版頁：https://www.sciencedirect.com/science/article/pii/S0958259200906060

---

## 12. 研究限制聲明

本文件是根據已查核的 project source 和上述研究所提出的建模規劃。它沒有建立新的足部 mesh、沒有修改 source code、沒有執行 Android NDK／Gradle build，也沒有產生新的實機 screenshot。報告中提出的 foot SSM、conditional prior、toe/nail parameters、foot hosiery chart 和驗收流程均屬於未來研究／工程方案。

文獻中的數值精度受其受試者、scanner、scan pose、landmarks、training/test split、mesh topology 和評價指標影響；不能直接視為本專案已達到的精度。尤其是 2026 年 cloth-simulation remeshing 的 virtual stiffness 不是實際 hosiery 的材料測量，足部骨 SSM 不是外部皮膚模型，hallux nail ultrasound 也不是所有 toes 的 nail database。後續若沒有 paired scan、實物 hosiery data 或獨立 held-out validation，應維持這些限制標記。
