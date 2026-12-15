# test10_1／test10_2：原始 HTML 與 native 接觸流程核驗

日期：2026-12-15  
核驗基準 branch：native-d3d11-foundation  
核驗基準 HEAD：261628815a3319bf8a304cb051cfe73216a509e4  
原始頁面 blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec（43,937 lines）  
本文件涵蓋：rest geometry、briefs 取樣、leg normal seam、stitch patch、particle collider、face-interior 接觸及 GPU 更新順序。

## 1. 結論摘要與證據範圍

本次核驗確認並修正一項會改變 test10_1 靜態內褲幾何的 source-parity 缺口：

- HTML 的每側 leg skin grid 在計算法線後會執行 closeNormalSeam()。
- 此函式不只平均 U=0 與 U=1 的接縫法線，亦會把上襠連接區兩個指定 UV columns 的法線 x 分量清零，再重新正規化 y/z。
- HTML briefs panel 在腿部高度使用 fittedTriangle() 插值 leg.skin.geometry 的 position 和 normal，並沿 normal 加上 edge ease。
- native briefs 對應函式同樣以三角形插值 body leg chart 的 position 和 normal，但原本沒有執行 closeNormalSeam() 的等價操作。
- 因此 native briefs rest vertices 在上述法線區域可能與 HTML 不同。這是已由程式碼確認的幾何差異；它是 test10_1 的合理成因之一，但尚未以實際接觸距離或目標 GPU 畫面證明它是唯一根因，也不能宣稱本次修正已消除視覺穿透。

test10_2 則仍有另一個不同缺口：

- native 已有與 HTML clearLegSurface() 對應的 own／peer radial particle collider。
- HTML 一般 legPatch 另有 clearPatchFaces()，以每個 quad 的三條邊中點及兩個三角形中心做離散接觸檢查，最多三輪；native 沒有相同 face-interior pass。
- HTML risePatch() 明確使用 contactFaces=[]，而 physics() 不會對 rise patch 呼叫 clearPatchFaces()。不能把一般腿部 patch 的 face pass 誤當成上襠穿透的原始解法。
- 先前 native serial face pass 已撤回；目前 HLSL 沒有該 kernel。這次沒有重新加入單執行緒掃描，因為它不符合 GPU 平行化與效能要求。

截圖可以確認可見現象，不能單獨判定接觸發生在 rest geometry、動態位置、stitch copy、有效三角形或深度排序中的哪一層。因此本文將「程式碼已證明的差異」與「尚待實機驗證的根因」分開記錄。

## 2. HTML 與 native 的相關流程

### 2.1 Rest geometry

HTML 的相關順序是：

1. 以 grid() 產生左右 leg skin chart，建立三角形 indices。
2. computeVertexNormals() 依三角形面積計算法線。
3. closeNormalSeam() 修改接縫及上襠接合區的法線。
4. modalBriefs.surface() 在腿部高度透過 fittedTriangle() 取樣 leg.skin.geometry。
5. briefs surface 沿插值後的法線加上 ease，產生 briefs panel vertices。

native 的對應順序是：

1. silk_geometry_build_body() 建立左右 body leg charts。
2. silk_geometry_compute_mesh_normals() 依有效 body indices 計算法線。
3. 先前缺少 HTML closeNormalSeam() 對應處理。
4. silk_geometry_sample_brief_surface() 以 silk_geometry_sample_mesh_triangle() 取樣 body chart 的位置與法線。
5. silk_geometry_build_briefs() 以該結果建立固定 briefs mesh。

本次在第 3 步補上對應操作。HTML 與 native 對應位置：

- HTML closeNormalSeam()：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39538
- HTML leg grid 與 normal 建構：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39525-L39608
- HTML tightsGeometry()：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39642
- HTML modalBriefs fittedTriangle()／surface()：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L40017-L40108
- native body point callback：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c#L1114-L1135
- native body normal pass 與 seam 修正：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c#L1555-L1712
- native triangle interpolation 與 briefs surface sampling：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c#L1740-L1908

### 2.2 動態接觸與 GPU 更新

HTML physics() 的相關順序為：更新 grab patch nodes → 對節點執行 own／peer leg radial projection → 若不是 rise patch，再執行 clearPatchFaces() → 將修正後的 node displacement 寫回 cloth positions。

native 的 cloth compute 由 cloth_cs_main() 處理粒子與 stitch representative；renderer_draw 每個固定模擬步進以兩次 half-step dispatch 做 ping-pong。leg collider 以 StructuredBuffer 提供，沒有每幀 CPU readback。現行程式沒有獨立 face-interior kernel。

- HTML risePatch() 與 legPatch()：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L42395-L42535
- HTML clearLegSurface()、clearPatchFaces() 與 physics()：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L43033-L43235
- native leg collider data：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/silk_types.h#L100-L114
- native cloth compute：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl#L1-L388
- native dispatch：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c#L8-L102
- native stitch topology 與 patch selection：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c#L111-L366

## 3. test10_1：briefs 與 tights rest geometry

### 3.1 Triangle interpolation

HTML fittedTriangle() 與 native silk_geometry_sample_mesh_triangle() 採用相同 grid cell 對角線。對 cell 的局部座標 $(u,v)$，令 $d_u$、$d_v$ 為 cell 內偏移，會依 $d_u\ge d_v$ 選擇對應三角形，並以 barycentric weights 插值頂點位置及法線：

$$
p(u,v)=\sum_{i=0}^{2}\lambda_i p_i
$$

$$
n(u,v)=\operatorname{normalize}\left(\sum_{i=0}^{2}\lambda_i n_i\right)
$$

當 welded=true，兩邊皆會對法線 x 分量套用以 $|p_x|$ 為參數的 smoothstep 權重。HTML 與 native 這部分的三角形選擇及權重公式相符。

briefs panel vertex 會再沿插值法線加上 ease：

$$
b(u,v)=p(u,v)+e(u,v)n(u,v)
$$

所以 position 相同並不足以確保 briefs mesh 相同；被插值的 vertex normals 也會改變最終 rest position。

### 3.2 已確認的 normal seam 差異

HTML closeNormalSeam() 對每一個 row $j$，將 U=0 與 U=128 的法線相加並共同正規化：

$$
n_{0,j}^{\mathrm{new}}
=
n_{128,j}^{\mathrm{new}}
=
\frac{n_{0,j}^{\mathrm{old}}+n_{128,j}^{\mathrm{old}}}
{\max\left(10^{-8},\left\|n_{0,j}^{\mathrm{old}}+n_{128,j}^{\mathrm{old}}\right\|\right)}
$$

此外，對 saddleEndRow 之後的指定 columns，HTML 將 $n_x$ 設為 0，並只用 $n_y,n_z$ 的範數正規化：

$$
n_x^{\mathrm{new}}=0
$$

$
(n_y^{\mathrm{new}},n_z^{\mathrm{new}})
=
\begin{cases}
\dfrac{(n_y^{\mathrm{old}},n_z^{\mathrm{old}})}
{\sqrt{(n_y^{\mathrm{old}})^2+(n_z^{\mathrm{old}})^2}},
& \sqrt{(n_y^{\mathrm{old}})^2+(n_z^{\mathrm{old}})^2}>0,\\
(0,0), & \text{otherwise}
\end{cases}
$

原始 HTML 對 side > 0 使用 columns U/8 與 3U/8；對 side < 0 使用 5U/8 與 7U/8。起始 row 為：

$$
j_{\mathrm{saddle}}=
\left\lceil\frac{3.42}{H}V\right\rceil
$$

其中 $H$ 是 torsoHeight，$V$ 是 leg grid rows。native 原本只做一般面積加權 vertex-normal 計算，沒有上述 seam-normal post-processing。由於 briefs panel 的 ease 會沿這些 normal 偏移，這會直接改變 briefs rest geometry。

### 3.3 本次修正

native 新增 silk_geometry_close_leg_normal_seams()，在 body mesh 完成 silk_geometry_compute_mesh_normals() 後執行：

- 每側每一 row 都平均 U=0 與 U=U 的法線，並同時寫回兩端。
- 對應 HTML side-specific columns，從 saddleEndRow 到 grid 最後一列將 normal.x 設為 0，並正規化 y/z。
- 使用既有 grid constants 推導 stride、row 數與 columns；不增加額外配置、GPU buffer、dispatch 或每幀工作。
- 加入 silk_geometry_test_body_leg_normal_seams()：檢查所有 row 的兩端法線一致，以及指定上襠 columns 的 x 分量和 y/z 範數。

程式與測試：

- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c#L1589-L1712
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/geometry_test.c#L157-L223
- 測試呼叫：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/geometry_test.c#L555-L605

此修正恢復了 HTML 在 briefs rest-surface sampling 所使用的 normal 條件。它不會建立 briefs 動態 collider，也不會對動態 tights positions 增加新投影規則。因此，只有在新 build 的實際 test10_1 重現確認後，才能判定視覺症狀改善程度。

### 3.4 briefs collision 的證據界線

HTML 的 tightsSupport() 對 briefs waist／inguinal region 做 rest geometry offset 和 recess；這是建模方式，不是動態 triangle collider。HTML 物理流程亦沒有把 briefs mesh 當成每幀動態 collision surface。native 同樣沒有在 cloth_cs_main() 裡對 briefs triangle mesh 作 signed-distance projection。

因此以下兩個命題不能混淆：

1. 修正 briefs rest geometry 以符合原始 HTML。
2. 新增 HTML 沒有的動態 briefs collider，以額外限制 tights 不得穿過 briefs。

第一項是本次確認並修正的 source parity 缺口。第二項可能提高物理非穿透性，但會改變原始執行語意，且需先證明現有 rest geometry 修正後仍有動態穿插，並建立 BVH 或其他具可證明界限的空間索引；不能僅憑使用者觀察就把它當作既有功能移植。

## 4. test10_2：粒子碰撞與三角面內部穿透

### 4.1 已有 radial particle collider

HTML clearLegSurface() 使用每側分層 radial collider。native 已建立對應資料：每側 257 個高度 rows，每 row 129 個 radial samples；左右合計 514 rows。GPU 以高度與角度插值 collider radius，處理 own-leg／peer-leg penetration，clearance 分別是 0.005 與 0.010 個模型單位。此資料在 scene construction 建立一次，不需要每個模擬步驟做 CPU/GPU readback。

這代表不能再把「native 完全沒有腿部碰撞」描述成當前狀態。現存差異在 face-interior sample correction，而不是 radial particle collider 全面缺失。

### 4.2 Vertex clearance 不代表 triangle clearance

設三角形三頂點為 $p_0,p_1,p_2$，其內部點為：

$$
p(\lambda)=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2
$$

$$
\lambda_i\ge0,\qquad \sum_{i=0}^{2}\lambda_i=1
$$

逐頂點限制只能說明三個離散點通過了各自的測試。除非碰撞函數與面片表示滿足特定線性／凸性條件，否則不能由頂點測試推得所有 barycentric interior points 都通過。當布料三角形被拉長或彎曲時，面片內部仍可能穿過腿部表面，即使所有被測粒子都在表面外側。

因此，test10_2 不能只檢查粒子 radial clearance；還要檢查有效 triangle samples 或其他具有連續面片保證的 collision method。

### 4.3 HTML clearPatchFaces() 的實際範圍

HTML 一般 legPatch 的每個 quad 會建立兩個三角形，並測試：

- 三條 quad edges 的中點。
- 兩個三角形各自的 centroid。

對每個 sample 執行 peer-leg surface projection，若 sample 被推出，將位移施加到該 sample 對應的 2 或 3 個 quad vertices。一次 sweep 後，再對 patch nodes 執行 own／peer radial correction；最多三輪。

但此程序只屬於一般 legPatch。risePatch() 建立 contactFaces=[]，而 physics() 以 grab.rise 分支排除 clearPatchFaces()。故不能把它描述成 HTML 上襠 face collision。

### 4.4 為何沒有重加 serial face pass

已撤回的 native face-pass 曾讓單一 compute thread 掃描整批 faces 並逐輪修改共享粒子。它避免了多執行緒同時寫入同一頂點，但單一 thread 必須序列化所有 sample 與修正，與 one-thread-per-particle 的主要運算模型相反；它也沒有用完整實際 scene topology 驗證 test10_2。

直接改成 one-thread-per-face 又會讓相鄰 faces 寫入相同 particle，形成 write race。改成每粒子 gather 雖可避免多 writer，但若所有 sample 都從同一輸入 snapshot 計算，更新順序便不同於 HTML 在一次 sweep 中立即修改共享頂點的 serial order。故 parallel gather 需要明確規定採用 Jacobi 或其他更新規則，並用實際 stocking indices／patch topology 的 regression fixture 比較位移誤差及收斂性；不能宣稱它與 HTML 逐點等價。

本次沒有把未證明的 gather 或單執行緒掃描放回 production。test10_2 仍屬未完成項目。

## 5. 修正結果與驗證狀態

### 已實作

- native body leg-chart normal seam 處理已對齊 HTML closeNormalSeam()。
- 加入 normal seam regression test。
- 變更只在 scene geometry initialization；沒有改動 C/HLSL ABI、StructuredBuffer stride、shader register、particle count、GPU dispatch 次數或 draw calls。
- 未加入 briefs collider、face collision serial pass、破洞／撕裂或其他原始頁面沒有的功能。

### 尚待驗證

- 尚未在使用者的實體 D3D11 GPU 重跑 test10_1，故不能宣稱 briefs 穿出已解決。
- 尚未實測 face-interior penetration 的 test10_2 改善程度；native face pass 仍不存在。
- 尚未 benchmark 本次初始化增加的 CPU 工作。新增步驟只掃描兩個 leg chart 的 row seam 和四組指定 columns，複雜度為 $O(V)$；它不是每幀工作。
- GitHub Actions 的 Windows UCRT build、formatter、shader compile、geometry tests 與 portable packaging 結果須以此 commit 對應的 workflow conclusion 為準；workflow 尚在執行時不能提前寫成成功。

## 6. 接續診斷的最小必要資料

若 test10_1 在新 build 仍出現穿插，下一步應對同一 pose 記錄：

1. 最接近的 briefs triangle、其 closest point、幾何 normal，以及 tights particle／triangle 的 signed separation。
2. 相關 particle 的 stitch node ID、representative、copy count、rest position、current position。
3. 受影響的 briefs/tights triangle indices，確認它們真的參與 draw，而非只存在於未引用的 chart vertices。
4. 同一區域的 depth state、draw order 及透明布料深度測試。

若 test10_2 仍出現裸露，應記錄：

1. 拖曳時 active patch nodes 與各自的 radial clearance。
2. 造成可見裸露的三角形 vertex positions，以及其 edge midpoint／triangle centroid 到 peer-leg surface 的距離。
3. 對應 face 是否屬於一般 legPatch；如果是 risePatch，需按 HTML 的實際限制另行分析，不能套用 clearPatchFaces() 的結論。

上述診斷需要在實際互動 pose 取得資料；單靠 rest geometry tests 或 WARP synthetic fixture 無法代替。

## 7. 本次主要來源

所有主要結論均可直接由本專案 branch 原始碼重現；本文件沒有引用外部二手說明或未核實的學術引文。

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Geometry source：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c
- Stitch topology：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c
- GPU cloth shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl
- GPU dispatch：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c
- Geometry regression tests：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/geometry_test.c
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
