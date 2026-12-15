# test10 接觸、幾何與模擬流程：HTML／native 深入核驗

日期：2026-12-15  
核驗 branch：native-d3d11-foundation  
核驗程式碼基準 HEAD：8c55a3afae83237c6f449690a6e0fcb86b4e1859  
原始頁面：silk.html（blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec）  
範圍：body／leg rest geometry、briefs fitting、stitch topology、drag patch、own／peer collision、face-interior correction、GPU particle update、CPU skirt simulation。

## 1. 結論與證據界線

本文件把三類命題分開：

1. **程式碼事實**：可由 HTML、C、HLSL 的函式、資料結構及呼叫順序直接確認。
2. **數學推論**：由已列出的定義與運算推出，例如「頂點通過碰撞測試不蘊含整個三角形通過」。
3. **視覺根因假說**：必須由相同互動姿態下的實際 GPU 畫面或幾何診斷資料驗證，不能只靠靜態程式碼或 CI 宣稱成立。

目前可確認的重點：

- test10_1 的 briefs rest geometry 曾因 native 缺少 HTML 的 leg normal seam post-processing 而產生 source-parity 差異；native 已補上該處理及 regression test。這只證明幾何建構規則已對齊，不證明實際穿出已消失。
- test10_2 的 native 已有 own／peer per-height radial particle collider，不能再描述為完全沒有腿部碰撞。
- native 已補上一般 legPatch 的 per-particle GPU face-interior gather；它採 Jacobi snapshot／平均合併，並非 HTML serial mutation 的逐步等價。HTML face pass 只用於一般 legPatch，不適用於 risePatch。
- HTML 的裙子模擬在每個固定步進中，先執行 tights physics，再把已修正及同步的 patch-node positions deposit 到 dressHull，然後執行 skirt step。native 則由 CPU skirt solver 沿 drag displacement 取五個路徑樣本寫入動態 hull_contact；main loop 先呼叫 silk_skirt_update()，之後才在 silk_renderer_draw() 中 dispatch GPU cloth。native 沒有逐粒子 readback GPU tights position，因此兩者不是相同的 contact data-flow。
- native 使用 D3D11 compute shader、64-thread groups、particle ping-pong buffers；每個固定 cloth step 執行兩次 half-step dispatch。這避免 CPU 每步讀回 GPU 粒子，但不能因此推定它與 HTML 的每一個 serial mutation 順序完全相同。

以上結論不把未驗證的視覺效果寫成已修復結果。使用者已明確回報 test10_3 已解決；本文件因此不再把 test10_3 列為目前未解決項目，但本次工作沒有取得其修正 commit、實機 pose 或驗收資料，故不推定其根因與修正方式，也不把該回報描述成由本次獨立驗證。test10_1、test10_2 仍不宣稱已通過實機視覺驗收。

## 2. 數學記號與基本運算

所有三維位置、位移及方向均以三分量有序組表示；二維截面位置或位移以分量有序對表示：

$$
p=(p_x,p_y,p_z)
$$

令 $p,q$ 為三維向量，$\alpha$ 為純量。向量加法、純量乘法及內積定義為：

$$
p+q=(p_x+q_x,p_y+q_y,p_z+q_z)
$$

$$
\alpha p=(\alpha p_x,\alpha p_y,\alpha p_z)
$$

$$
\langle p,q\rangle=p_xq_x+p_yq_y+p_zq_z
$$

Euclidean norm 與單位化向量記號為：

$$
\|p\|=\sqrt{\langle p,p\rangle}
$$

對二維有序對 $(a,b)$，其 Euclidean norm 定義為 $\|(a,b)\|=\sqrt{a^2+b^2}$。

$$
\hat p=\begin{cases}p/\|p\|,&\|p\|>0\\(0,0,0),&\|p\|=0\end{cases}
$$

外積直接寫成分量：

$$
p\times q=(p_yq_z-p_zq_y,p_zq_x-p_xq_z,p_xq_y-p_yq_x)
$$

對三角形頂點 $p_0,p_1,p_2$，未正規化面法線為：

$$
n_f=(p_1-p_0)\times(p_2-p_0)
$$

此向量長度等於三角形面積的兩倍；把相鄰面法線直接相加再正規化，等價於以面積作權重的 vertex normal 累積，不是單純平均各面單位法線。

本文以有限求和符號 $\sum$ 表示累積，以 $\lambda_i$ 表示第 $i$ 個 barycentric weight。

## 3. HTML 的 rest geometry 與 briefs 建構

### 3.1 Leg chart 的建立順序

HTML 的 grid(U,V,point,side)：

1. 逐列、逐欄呼叫 point(i/U,j/V)，建立 $(U+1)(V+1)$ 個頂點。
2. 依每個 grid cell 建立兩個三角形；在 saddle 區域依 side／angle 條件跳過部分 cell。
3. 依有效 triangle indices 呼叫 computeVertexNormals()。
4. 呼叫 closeNormalSeam()，修正週向接縫及 saddle columns 的法線。
5. 最後計算 bounding sphere。

因此，頂點陣列中存在某個頂點，不等於它必然被有效 triangle index 引用。分析穿透或可見性時，必須追查實際 indices，不能只看 vertex count。

HTML closeNormalSeam(geometry,columns,rows) 對每一 row，把 U=0 與 U=U 的法線相加、正規化，再寫回兩端：

$$
s_j=n_{0,j}+n_{U,j}
$$

$$
n_{0,j}^{new}=n_{U,j}^{new}=\frac{s_j}{\max(10^{-8},\|s_j\|)}
$$

對具有 legSide 的 chart，另依 side 選擇兩個 columns：

- side > 0：$U/8$、$3U/8$。
- side < 0：$5U/8$、$7U/8$。

從 saddleEndRow 起，把指定頂點的 x 分量清零，再正規化 y/z：

$$
r=\sqrt{n_y^2+n_z^2}
$$

$$
n^{new}=\begin{cases}(0,n_y/r,n_z/r),&r>0\\(0,0,0),&r=0\end{cases}
$$

這是 rest geometry normal 的後處理，不是每幀碰撞，也不是對 particle position 的動態投影。

### 3.2 Briefs 的 fitted triangle

HTML modalBriefs.surface() 在腿部高度使用 fittedTriangle() 取樣 leg skin geometry。它與 native silk_geometry_sample_mesh_triangle() 使用相同的 grid cell 對角線：

- 若 $d_u\ge d_v$，取頂點 $k,k+1,k+U+2$。
- 否則取頂點 $k,k+U+1,k+U+2$。

其中 $d_u,d_v$ 是 cell 內的局部座標。兩種情況使用的權重可統一寫成：

$$
(\lambda_0,\lambda_1,\lambda_2)=(1-\max(d_u,d_v),|d_u-d_v|,\min(d_u,d_v))
$$

$$
\lambda_i\ge0,\qquad\sum_{i=0}^{2}\lambda_i=1
$$

位置依 barycentric weights 插值；法線先以相同權重求和，再依第 2 章定義的帽號記號單位化：

$$
p(u,v)=\sum_{i=0}^{2}\lambda_i p_i
$$

$$
n(u,v)=\widehat{\sum_{i=0}^{2}\lambda_i n_i}
$$

為使 welded centre 的兩片 garment 共用 sagittal plane，程式把插值法線的 x 分量乘上依 $|p_x(u,v)|$ 計算的 smoothstep 權重，再重新單位化。令 $s(u,v)$ 表示這個 x 分量權重；此處 `fittedTriangle(..., welded=true)`，故程式使用 `smooth(.0001,.026,abs(p.x))`；未採 welded 調整時則取 1。調整後法線為：

$$
\tilde n(u,v)=\widehat{(s(u,v)n_x(u,v),n_y(u,v),n_z(u,v))}
$$

其中 $e(u,v)$ 是 HTML `surface()` 為該點計算的法線位移量，由 edgeEase、stress、ribs、backSeam 等項構成。最終 briefs rest position 為：

$$
b(u,v)=p(u,v)+e(u,v)\tilde n(u,v)
$$

因此，法線差異會改變 briefs 的 rest vertex position，不只是改變光照。這就是 normal seam parity 對 test10_1 有幾何意義的原因。

### 3.3 Native 對應與已修正差異

native 的順序：

1. silk_geometry_build_body() 建立左右 body leg charts。
2. silk_geometry_compute_mesh_normals() 依有效 indices 累積面積加權 normals。
3. silk_geometry_close_leg_normal_seams() 對兩個 leg charts 執行 seam／saddle normal 後處理。
4. silk_geometry_sample_mesh_triangle() 以相同 cell diagonal 及 weights 插值 body chart。
5. silk_geometry_sample_brief_surface() 將插值 normal 與 ease 用於 briefs rest vertices。

本分支已在 body normal pass 後呼叫 seam helper。其 saddle 起始 row 由 torso height 與 grid V 推導，兩側 columns 與 HTML side-specific 選擇相符。此處是 scene construction 工作，不增加每幀 GPU dispatch、readback 或 draw call。

**證據界線：**這項修正恢復的是 briefs rest-surface 的 normal 條件。HTML 沒有把 briefs mesh 建成每幀動態 triangle collider；native 也沒有。因此不能把這項修正描述成「新增 briefs 防穿透碰撞」，也不能單憑它推斷 test10_1 的可見穿出已消失。

## 4. HTML 的拖曳 patch 與 stitch topology

### 4.1 Patch 分流

HTML beginGrab() 依接觸點高度分流：

- 接觸點 $y>2.72$：建立 risePatch()。
- 否則：建立一般 legPatch()。

這兩種 patch 的 node selection、鄰接關係及 face correction 並不相同，不能把其中一種的碰撞規則套用到另一種。

### 4.2 一般 legPatch

legPatch() 依抓取 UV、當地腿部半徑及垂直距離選取局部 nodes。每個 node 記錄 particle index、權重、load weight、rest normal 分量、row 及 patch 內鄰接 nodes。

權重依 normalized distance $d$ 計算：

$$
w(d)=\begin{cases}(1-d)^{2.35},&0\le d<1\\0,&d\ge1\end{cases}
$$

load weight 使用 $(1-d)^{1.35}$。鄰接包含週向左右與高度上下的局部 grid neighbors；週向 seam 以週期索引相接。

一般 patch 另建立 contactFaces。每筆 face record 保存一個 quad 的四個 corner particle indices。它們不是任意全場 triangle list，而是從當前局部 patch nodes 及其 grid neighbors 組成的接觸面集合。

### 4.3 RisePatch

risePatch() 從被抓取三角形的 anchor 對應 riseStitches node 開始，以 breadth-first traversal 沿 stitch adjacency 擴張。對代表粒子 rest position $p$ 與 contact $c$，距離使用橢圓尺度：

$$
d=\sqrt{(\frac{p_x-c_x}{0.68})^2+(\frac{p_y-c_y}{0.73})^2+(\frac{p_z-c_z}{0.68})^2}
$$

只保留 $d<1$ 且低於 tights top cutoff 的節點。每個 stitch node 可有多個 copies；HTML 以代表 node 計算動態，再把位置同步到所有 copies。Rise patch 回傳 contactFaces=[]。

### 4.4 Native stitch graph

native silk_stitch_build_topology() 從實際 stocking triangle indices 建立 shared stitch nodes：

1. 以 hash table 將共享位置／接縫對應到代表 node。
2. 從有效 triangles 建立 node adjacency edges。
3. 排序並去重 edges，建立 adjacency offsets/counts。
4. 為需要共享 seam 或 face normal 的 nodes 建立 incident face lists。
5. 建立 particle-to-node mapping，供 CPU patch selection 與 GPU compute 使用。

silk_stitch_begin_patch() 從抓取 particle 對應 node 開始沿 adjacency traversal，依相同橢圓距離與權重指數設定 node weights。CPU 更新 stitch node buffer；GPU shader 以 representative particle 更新 node，再把結果寫入該 node 的 copies。

這種設計把共享 stitch 的動態自由度集中到 representative，避免多個 copy 各自演化後產生接縫分離。其精確性仍取決於 node topology、representative 選擇、GPU dispatch 與 rest data 一致性。

## 5. HTML 的 particle collision

### 5.1 Per-height radial collider

HTML clearLegSurface() 依粒子高度定位相鄰 collider rows，對 radial samples 作角向與高度插值。每個 row 儲存 leg centre $(c_x,c_z)$、radial samples 及 broad-phase bound。

令粒子相對中心：

$$
d=(x-c_x,z-c_z),\qquad\rho=\|d\|
$$

若 $\rho$ 小於表面半徑 $R$，將其沿當前 radial direction 投影至 clearance surface：

$$
(x',z')=(c_x,c_z)+\frac{R}{\rho}d
$$

own leg clearance 為 0.005，peer leg clearance 為 0.010。peer projection 遇到接近中心（$\rho<0.0001$），或 previous position 相對 collider centre 的向量與目前 radial vector 的內積不大於零時，HTML 先改用 previous position 所代表的 entry-side direction，並依新方向重新取樣 radius。若重新取樣後仍有 $\rho<10^{-7}$，則以 $(-side,0)$ 作退化方向；其中 $side$ 是目前 leg 的側別符號。

### 5.2 Native radial collider

native scene construction 建立每側 257 個高度 rows，每 row 129 個 radial samples，左右合計 514 rows。資料由 C 建立後上傳至 D3D11 StructuredBuffer；HLSL silk_resolve_leg_surface() 依高度插值兩個 rows，再依角度插值 radial radius。

native 保留 own clearance 0.005、peer clearance 0.010、stance-height adjustment、broad-phase bound、peer entry-side fallback 及中心退化方向 fallback。

因此，native 已具備 per-particle own／peer leg collision。它與 HTML 的差異應具體指向 face-interior pass、patch update order 或實際數值差異，而不是籠統說 native 沒有腿部碰撞。

### 5.3 Rest-normal projection

一般 chart particle path 由 rest grid 的左右與上下鄰點取得未正規化法線；若法線長度平方不大於 $10^{-16}$，shader 使用 $(0,0,1)$ 作 fallback，否則正規化為單位法線 $n$。令 rest position 為 $r$、積分後候選位置為 $p^*$、候選速度為 $v^*$，signed offset 為：

$$
s=\langle p^*-r,n\rangle
$$

若 $s<-0.003$，程式將 signed offset 限制為 $-0.003$，並移除速度的 inward normal component：

$$
p=p^*+(-0.003-s)n,\qquad v=v^*-\min(\langle v^*,n\rangle,0)n
$$

這是以 rest surface normal 定義的單側限制，不是以目前變形面重新計算法線。Stitch patch 使用另一個 representative-normal 函式；若該法線退化，其 fallback 為 $(0,1,0)$。其位置限制門檻則是 $s<0$，將 inward offset 投影回零；它與一般 chart path 的 $-0.003$ 容許量及速度修正不是同一套更新式。

rest-normal projection 與 radial collider 是兩個不同約束：

- rest-normal projection：限制相對 cloth rest surface 的 inward displacement。
- radial collider：限制 particle 相對 body／peer-leg radial surface 的 penetration。

兩者不能互相替代。

## 6. HTML 的 face-interior correction

### 6.1 取樣規則

HTML clearPatchFaces() 只對一般 legPatch 的 contactFaces 執行。對每個 quad 的四個 corner indices $a,b,c,d$，測試：

- 三個線段中點：$a$–$b$、$a$–$c$、$a$–$d$。其中 $a$–$d$ 是 quad 的對角線，因此實際取樣是兩條相鄰邊及一條對角線中點，並非四條外框邊的全部中點。
- 兩個三角形的重心：$(a,b,d)$、$(a,c,d)$。

令目前頂點位置為 $p_a,p_b,p_c,p_d$，實際取樣位置是：

$$
m_{ab}=\frac{p_a+p_b}{2},\qquad m_{ac}=\frac{p_a+p_c}{2},\qquad m_{ad}=\frac{p_a+p_d}{2}
$$

$$
g_{abd}=\frac{p_a+p_b+p_d}{3},\qquad g_{acd}=\frac{p_a+p_c+p_d}{3}
$$

令 sample 原位置為 $q$，投影後位置為 $q'$，程式只保留 x、z 位移：

$$
\Delta=q'-q=(q'_x-q_x,0,q'_z-q_z)
$$

被該 sample 涉及的每個頂點均執行 $p_i^{new}=p_i+\Delta$。因此該 sample 的算術平均位置也平移相同的 $\Delta$，而頂點的 y 分量保持不變。每個 face 的修正會立即寫回共享 positions，後續 sample 讀到的是已更新資料，這是有順序的 serial mutation。

每輪掃描所有 faces 後，若有 sample 被修正，再對 patch nodes 重做 own／peer particle correction；最多三輪，若一輪完全沒有修正則提早停止。只處理高度不高於 3.23 的接觸面，並先用 collider row bound 作 broad-phase rejection。

### 6.2 這不是連續面片碰撞保證

三角形內任一 barycentric point 可寫為：

$$
p(\lambda)=\sum_{i=0}^{2}\lambda_i p_i
$$

$$
\lambda_i\ge0,\qquad\sum_{i=0}^{2}\lambda_i=1
$$

只測有限個離散 sample，不能覆蓋整個 triangle interior。對任意三角形，其內部點可由 barycentric weights 表示；有限 sample 全部通過，並不推出其餘所有 barycentric points 也通過。只有在另行證明 signed-distance function 及三角形插值滿足足以推出全域界限的條件（例如適用的凸性或誤差上界）時，才可能由有限 sample 建立整個面片的保證；目前程式沒有這類證明或界限。

所以 HTML 的 clearPatchFaces() 本身也是離散修正 heuristic，而不是嚴格的 continuous collision detection。它可降低長三角形弦線穿過腿部表面的機率，但不能宣稱提供數學上的全域非穿透保證。

### 6.3 Native parallel face-contact gather

native 已加入一般 legPatch 專用的 GPU face-interior correction。它不使用 one-thread-per-face 的共享頂點寫入方式，而由 one-thread-per-particle 負責輸出粒子，以避免相鄰 faces 同時寫入同一 particle。

對每個 active particle，shader 先確認其所在 leg 等於 drag anchor 所屬 leg，再最多檢查其所在 chart cell 周圍四個可能的 contact quads。只有 face 的四個 corner 都符合 native 的 patch weight 時，才會把該 face 視為有效 contact face；並使用 face anchor 的高度、peer collider row bound 及相同的 0.13 broad-phase margin 排除不可能接觸的 faces。每個有效 face 仍取 HTML 的五個離散 sample：$a$–$b$、$a$–$c$、$a$–$d$ 三個 midpoint，以及 $(a,b,d)$、$(a,c,d)$ 兩個 centroid。

每個 sample 只在其包含目前 target particle 時，才為該 particle 累積投影位移。位移只取 x、z 分量；同一粒子從相鄰 sample 收集到的 correction 以算術平均合併：

$$
p_i^{new}=p_i+\frac{1}{m_i}\sum_{k=1}^{m_i}\Delta_{i,k}
$$

其中 $m_i$ 是包含 particle $i$ 且成功投影的 sample 數；$m_i=0$ 時不改動該粒子。完成 gather 後，再對有 correction 的 active particles 依序套用 own-leg 與 peer-leg radial projection，並把 correction displacement 併入水平速度、限制速度分量在原有的 $[-4,4]$ 範圍。

這是 deterministic、per-particle-owned 的 Jacobi gather：一個 dispatch 內所有 sample 都讀取相同 immutable source-particle snapshot，而每個 thread 只寫自己的 destination particle。renderer 在原有兩次 half-step integration 後，對一般低位 legPatch 執行三次 gather dispatch；每次 dispatch 使用 ping-pong buffer，使下一輪讀到前一輪完整結果。只有 contact y 不高於 2.72 且未啟用 stitch/rise patch 時才啟用；risePatch 對應的 stitch_patch_active 路徑不執行此 pass。

**它不是 HTML serial mutation 的逐步等價實作。** HTML 在同一 sweep 中依 face/sample 順序立即修改共享 positions，後續 sample 會讀到已修正的位置；native 則從同一 snapshot gather contributions，再以平均值合併。native 固定執行三輪，沒有額外 GPU global reduction 來判斷是否可提早停止。此選擇定義了無寫入競爭的平行更新規則，但其位置誤差、最大 penetration、收斂率及額外 GPU cost 仍須以相同 pose 量測。

有限 sample 仍不是 continuous collision detection，也不保證三角形內所有 barycentric points 都不穿透。Windows UCRT64 workflow run 49456452477 已通過 HLSL compile 與 WARP synthetic regression：active quad 的 correction 發生，patch 外 particle 與另一條 leg 的對應 particle 均保持不變。這只驗證合成測例中的 shader 路徑，不代表真實 GPU 硬體上的視覺驗收。

## 7. Native GPU cloth 更新與同步

### 7.1 資料布局

HLSL SilkParticle 含 position、velocity、rest 三組 float4。GPU 資源包括 source particle StructuredBuffer、destination particle RWStructuredBuffer、stitch nodes、particle-to-node mapping、adjacency、incident faces 及 leg collider rows。

C 與 HLSL 的資料欄位、順序、stride、constant-buffer packing 必須一致。這些是 ABI 契約，不可為文件簡化而假設命名一致便代表布局一致。

### 7.2 Dispatch

silk_renderer_dispatch_cloth() 每個固定 cloth step 執行兩次 half-step：

1. 由 current particle SRV 讀取 source。
2. 以另一個 particle UAV 作 destination。
3. Dispatch $(N+63)/64$ 個 groups，每 group 64 threads。
4. 解除 SRV/UAV 綁定。
5. 交換 current particle buffer index。
6. 第二次 half-step 再反向使用另一組 buffer。

每個 thread 只寫自己的 destination particle index，因此 particle integration 本身沒有多 thread 寫同一 particle 的問題。Stitch copies 透過相同 representative 計算結果，不靠多個 threads 競爭寫同一輸出位置。

### 7.3 兩條 GPU 更新分支

- **一般 patch**：由 patch_weight() 判定每個 particle 是否在 drag region；用鄰接粒子 displacement coupling、spring、damping、rest normal projection 及 own／peer radial collider 更新位置。
- **Stitch patch**：由 particle-to-node mapping 找 node；只對有效且有權重的 node 使用 representative particle、stitch adjacency、incident face normals 或 finite-difference fallback 計算 node motion；再將同一 representative state 寫入對應 particle copies。

未被 patch 選中的 particles 在 drag dispatch 中回到 rest state；停止拖曳後 renderer 會執行一次 rest dispatch，並把 cloth accumulator 清零。這是目前 native shader 的實際狀態流程，不應將其描述成完整持續的自由布料 solver。

## 8. HTML 與 native skirt coupling

### 8.1 HTML

HTML 固定模擬步進的順序是：

1. 清空 dressHull。
2. 執行 physics(step)，更新 tights particles。
3. 對當前 grab patch nodes 完成位置／碰撞修正與 stitch copies 同步後，將其中符合高度條件的實際位置逐 node deposit 到 dressHull。
4. 執行 drape.step()，讓 skirt solver 讀取當前步進累積的 hull/contact data。
5. 固定步進結束後 flush skirt mesh，再 render。

因此 HTML 的 skirt contact hull 在該固定步進中包含由 tights physics 產生的逐粒子位置資訊。

### 8.2 Native

native skirt 是 CPU simulation：

- simulation grid 為 18 sectors × 9 phases 的週向節點配置，垂直方向 18 intervals。
- render mesh 為較高解析度網格；每個 render vertex 以四個 simulation nodes 及 bilinear weights 重建。
- constraint links 以 rest length 與 stiffness 建立，固定步進中進行三輪 link correction。
- 每輪 constraint 後對 simulation nodes 執行 skirt collision-hull projection。
- render mesh flush 可分成四個 CPU jobs；完成後重算法線、更新 hem／waistband，標記 GPU mesh dirty。
- renderer 只在 dirty 時上傳 skirt、hem、waistband 動態 vertex buffers。

native `silk_skirt_update()` 每個固定步進先清空動態 `hull_contact`。若 `stocking_active`，便沿拖曳路徑取五個位置樣本：

$$
c(t)=o+t\Delta,\qquad t\in\{0,\frac14,\frac12,\frac34,1\}
$$

其中 $o$ 是 stocking origin，$\Delta$ 是 drag displacement；只有樣本高度 $c_y(t)>2.54$ 時才 deposit 到 hull。接著 `silk_skirt_simulate_fixed_step()` 在 `stocking_held` 時，依各 skirt node 的 rest position 與 $o$ 的距離，以及 $\Delta$ 的分量，施加局部拖曳力。

因此 native 確實有動態 collision-hull contact deposit，但資料來自五個拖曳路徑樣本，不是從 GPU cloth particle buffer 逐粒子 readback 的實際 tights 變形位置。main loop 先執行 `silk_skirt_update()`，再呼叫 `silk_renderer_draw()`；cloth compute dispatch 發生在後者內部，故 native skirt step 並未消費同一 frame 剛完成的 GPU cloth positions。

### 8.3 兩者差異的意義

HTML 在 tights patch node 完成位置修正及 stitch copies 同步後，逐個讀取符合高度條件的 node positions deposit 到 dressHull；native 則每固定步進沿拖曳 displacement 取五點寫入 hull_contact，再用同一拖曳輸入對 skirt simulation nodes 施力。前者依賴實際布料變形後的 patch nodes，後者依賴固定五點的路徑近似；兩者的資料來源及空間分布不等價。這可能影響 skirt 對局部 tights 變形的反應，但目前不能僅由 test10_3 截圖判定它就是三角形異常的唯一根因。

直接每個固定步驟 readback 整個 GPU particle buffer 會引入 GPU/CPU synchronization，可能抵銷 GPU solver 的效能收益。較好的後續方向是先量化需要多少接觸資訊，再評估 GPU-side compact contact reduction、延遲讀回或共用 GPU collision representation；但任何替代方法都必須與 HTML 的接觸效果比較，不能先假定等價。

## 9. test10 各現象的分開判讀

### 9.1 test10_1：briefs／rise geometry

已確認的 source-parity 差異是 leg normal seam；native 已補上。仍需區分：

- briefs rest geometry 與 HTML 是否一致；
- tights rise patch 的 active nodes／stitch copies 是否涵蓋實際接觸區；
- particle 相對 briefs triangles 的 signed separation；
- 有效 indices、draw order、depth state 是否造成畫面上的「穿出」錯覺。

HTML 沒有獨立 briefs dynamic collider。若未來考慮新增 collider，必須先以實機資料證明 rest-geometry parity 修正後仍有穿插，再評估新增功能是否會改變原始執行效果。

### 9.2 test10_2：腿內側／前側裸露

native 已有 radial particle collision。主要尚待確認的是：

- 實際被拖曳的 triangle 是否屬於一般 legPatch；
- active patch nodes 的 own／peer clearance；
- 兩條 quad 邊及一條對角線中點、兩個 triangle centroids 的 penetration；
- face correction 對共享 vertices 的影響；
- native parallel gather 在相同實機 pose 下的最大 penetration、位置誤差、收斂率及 GPU cost。

若可見裸露來自 risePatch，不能套用 HTML 一般 legPatch 的 clearPatchFaces() 作為原始等價解法。

### 9.3 test10_3：裙內交錯三角形（使用者已回報解決）

使用者已確認 test10_3 的視覺問題已解決，因此不再將它列為本輪待修復項目。以下仍保留原始診斷方法，供未來回歸時使用：分辨 skirt simulation mesh、render interpolation、panel separation、collision hull 與 GPU upload。native skirt mesh 在 CPU 更新後才標記 dirty 並上傳；若問題重現，應記錄同一時刻 simulation nodes、render vertex mapping、collision projection 前後的位置，以及上傳前 mesh indices。不能僅因畫面有交錯三角形就先改 shader 或加強裙子碰撞。本次沒有足夠資料把 test10_3 的解決歸因於特定程式碼變更。

## 10. 效能與正確性評估

| 項目 | HTML | native | 判斷 |
|---|---|---|---|
| Rest geometry normals | 面積加權 normals + seam post-process | C 面積加權 normals + 對應 seam helper | 已恢復此項 parity |
| Briefs fitted triangle | 兩三角形 cell interpolation + normal ease | 相同 diagonal／weights + normal ease | 公式相符；需測實際頂點誤差 |
| Own／peer particle collision | CPU radial projection | GPU radial projection | 規則大致對應；仍須以相同輸入比較數值 |
| Face-interior correction | 一般 legPatch 的 serial discrete samples，最多 3 passes | 一般 legPatch 的 per-particle Jacobi gather，3 GPU passes | sample set 相同；更新順序與合併算子不同，仍需實機數值／視覺驗證 |
| Rise patch | stitch graph、代表 node、copies sync、無 face list | stitch graph、representative、GPU copies | 架構對應；需比較更新規則及位置 |
| Cloth execution | JS CPU simulation | D3D11 compute、64 threads、ping-pong | native 平行度較高；未提供實機 benchmark |
| Skirt contact coupling | 每固定步驟由 grab patch nodes deposit 到 dressHull | CPU skirt solver 沿 drag displacement 取五點 deposit 到 hull_contact；沒有逐粒子 GPU readback | 資料來源不同，效果需驗證 |
| Skirt mesh update | CPU simulation／mesh update | CPU solver、四段 job flush、dirty GPU upload | native 已做 CPU 工作分段；未量測實際收益 |

理論上較高的平行度不等於已證明較高 frame rate。必須量測 GPU dispatch、CPU skirt step、dynamic mesh upload、driver synchronization 及 frame pacing，才可對效能作定量結論。

## 11. 後續驗證所需資料

### test10_1

- 最接近的 briefs triangle indices、三個頂點及 closest point。
- tights particle／triangle 到 briefs triangle 的 signed separation。
- 對應 stitch node、representative、copy count、rest/current position。
- 該三角形是否在有效 draw indices 中，以及 depth state／draw order。

### test10_2

- active patch nodes 與各自 own／peer radial clearance。
- 可見穿透三角形的三個頂點、三條 edge midpoints、兩個 triangle centroids 到 peer-leg surface 的距離。
- 該 face 是否屬於一般 legPatch 或 risePatch。
- 對 parallel gather 記錄每輪最大 penetration、位置誤差、修正量及 GPU cost；WARP synthetic regression 驗證被拖曳 leg 的 active quad 會修正、patch 外 particle 與另一側 leg 的對應粒子不變。

### test10_3

- skirt simulation nodes 與 render vertex 的四點 mapping／weights。
- collision hull radii/contact values。
- constraint correction 前後位置及 panel separation 前後位置。
- GPU dynamic upload 前的 vertex/index 資料。

test10_1、test10_2 的上述資料應來自同一個實際互動 pose；靜態 geometry tests、WARP shader compilation 或 CI build 不能替代實機視覺驗收。test10_3 已由使用者回報解決，不再要求作為本輪驗收項目。

## 12. 來源與程式位置

所有分析依據本分支原始碼，沒有引用外部二手說明或未核實的學術引文。

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- HTML leg grid／normal seam：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39525-L39615
- HTML fitted briefs surface：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L40017-L40115
- HTML rise／leg patch：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L42395-L42545
- HTML collision／physics：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L43020-L43245
- Native geometry：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c
- Native stitch topology：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c
- Native GPU cloth shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl
- Native GPU face-contact regression：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tools/shadercheck.c
- Native GPU dispatch／draw：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c
- Native CPU skirt solver：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/skirt.c
- Native main-loop order：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/main.c
- Native scene build：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/scene.c
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md

## 13. 數學表述與 Markdown／LaTeX 規則

### 13.1 數學表述

- 不使用矩陣、行列式，也不以 `matrix`、`pmatrix`、`bmatrix`、`array` 等環境包裝數值。
- 三維向量以分量有序組表示；二維位置或位移以分量有序對表示。
- 向量運算使用明確算子：加法、純量乘法、內積、外積、範數、帽號單位化及投影。
- 線性或非線性映射以已定義的符號／算子表示；需要展開時，直接列出輸出分量。
- 不使用文字型 LaTeX 運算子命令；例如正規化以帽號符號表示，不把英文操作名稱排成數學運算子。
- 幾何插值、平均及累積使用有限求和與權重；三角形內點使用 barycentric weights。
- 每個符號第一次出現時須交代意義、索引範圍及適用條件；涉及退化情況時明確寫出 fallback，不能默認除數非零。
- 公式只保留解釋演算法或支撐推論所需的部分；不以形式化符號重複正文已清楚表達的內容。

### 13.2 Markdown／LaTeX 排版

- 行內公式一律使用單錢字號，例如 $p_x$；錢字號與公式內容之間不留空格。
- 區塊公式一律使用雙錢字號；開啟與關閉的分隔符各自獨立成行，公式前後保留空行。
- 區塊公式的數學內容盡量維持單一原始碼行；只有分段函數等數學結構確有必要時，才使用其內部的 LaTeX 換行命令，不把一條公式任意拆成多個 Markdown 行。
- 不使用以反斜線搭配圓括號或方括號的 inline／display 公式分隔符。
- 不把 LaTeX 公式放進 Markdown code fence；公式必須以一般 Markdown／LaTeX 文字呈現，確保能渲染。
- 不把公式與 Markdown heading marker 放在同一行；標題獨立成行，公式置於標題之後並留空行。
- 區塊公式不要以井字號開頭；需要表示索引、編號或集合時，改用明確的數學命令或正文說明，避免被 Markdown 誤判為標題。
- 不把單獨的單錢字號放在一行作為多行公式分隔符。

這些規則同時約束本文後續新增或修改的數學內容。

## 14. test11 未變形邊界異常與平行 face-correction 修正

### 14.1 圖片觀察與程式碼時間線

- test11_1：兩個紅框區域位於受拉布料與外圍區域的交界附近，局部出現不自然的凹凸／暗折線。
- test11_2：紅框區域同樣沿著接觸修正區域的邊界出現局部形狀不連續。
- test11 圖片不是幾何數據，不能單憑它們判斷是頂點位置、法線、貼圖或自遮蔽；但兩張圖共同指向局部 patch 邊界，而不是整體 rest geometry。
- face-interior correction 在 test10 ordinary legPatch 工作中新增，早於 test11 upload；因此它是優先檢查對象。原始 HTML `clearPatchFaces()` 對每個 contact sample 直接平移參與 sample 的頂點；native 則以每個 particle 收集 incident face sample 的 correction，作 Jacobi arithmetic-mean reduction。這是更新算子差異，不是嚴格等價的平行化。
- native 原本對任何正值 patch weight 都施加完整的平均 face correction。patch weight 在 patch 邊界按 `(1-d)^{2.35}` 連續趨近零，但 face correction 沒有使用該權重；因此拖曳力已衰減到近零的邊界粒子，仍可能承受與 patch 中央同量級的碰撞面修正，形成位置／法線的局部梯度突變。

### 14.2 修正

- `shaders/cloth_cs.hlsl` 現在只計算一次 target particle 的 `patch_weight)，並以該值乘上平均 face-contact displacement。
- face correction 因此沿用原本 drag patch 的連續權重衰減；patch 中央（weight 接近 1）保留完整接觸修正，邊界（weight 趨近 0）則平順減弱。
- 保留原有五種離散 sample、最多四個 incident quads、三輪 GPU ping-pong gather、own／peer particle projection、velocity update、rise patch 排除條件及 C/HLSL constant-buffer ABI。沒有新增 readback、資源、dispatch 次數或同步點。
- 此修正是對原有 parallel Jacobi approximation 的邊界穩定化，不是對 HTML serial in-place mutation 的逐步數值等價；邊界附近容許較小的 residual face penetration，換取不把 full correction 突然施加在幾乎不受拉的粒子上。

### 14.3 Regression 與驗收界線

- WARP regression fixture 改為讓 quad vertices 位於 peer collider 外、face samples 位於 collider 內，避免用「粒子本身已穿透」的案例混淆 face-interior correction 與 particle projection。
- regression 比較 patch 中央粒子與低權重邊界粒子的位移，要求邊界修正小於中央修正的 25%；並持續檢查 patch 外粒子及對側 leg 不變。
- 必須由 Windows UCRT64 workflow 實際執行 HLSL compile、WARP regression、native build、format checks 後，才能宣稱自動化測試通過。即使通過，仍須在實體 D3D11 GPU 重做 test11_1／test11_2 的相同拖曳位置與視角，才能確認視覺修復。
