# test10_1／test10_2：原始 HTML 與 native 流程、數學模型及差異分析

日期：2026-12-15
分析基準 HEAD：9e1c63b1a28731f5cecbb406e435071f9d012743
silk.html：43,937 行，blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec
命名規範：docs/NAMING_CONVENTIONS.md，blob 39151c985d9222d0b7d24af0a917091797d6956c

本文件不使用矩陣或行列式。向量運算使用內積、外積、範數、逐分量運算與求和。座標以 body-local space 表示。

## 1. 問題與證據界線

### test10_1

使用者實際拉動確認褲襪能從內褲表面拉起，並指出褲襪表面陷入內褲幾何。這支持兩表面幾何穿插的判斷，但仍須定位發生於 rest geometry、動態 rise patch、stitch duplicate synchronization、GPU particle/render vertex 對應，或繪製深度關係。單張截圖不能唯一決定根因。

### test10_2

大腿內側裸露延伸到前側。上一輪 WARP fixture 只測試人工構造的 edge／triangle，不含真實 stocking indices、兩腿 collider、拖曳 patch、briefs 或 body mesh，故不能作為實際模型已修復的證據。

已確認的程式事實：
- HTML clearLegSurface() 是逐粒子 owner／peer radial collider projection。
- HTML clearPatchFaces() 對一般 leg patch 的 quad edge midpoint 與 triangle centroid 做離散 sample correction。
- HTML risePatch() 回傳 contactFaces=[]；physics() 只在非 rise patch 呼叫 clearPatchFaces()。
- Native cloth kernel 有 radial own／peer particle collision，但沒有 briefs mesh collider。
- 上一輪 face pass 是 numthreads(1,1,1) 的單 thread serial scan，最多十輪。

## 2. 原始 silk.html 流程

### 2.1 Rest geometry：briefs 與 tights

```mermaid
flowchart TD
 A[Body anatomical geometry] --> B[Briefs mesh construction]
 A --> C[Tights geometry construction]
 C --> D{Course height}
 D -->|y < 2.94| E[Leg surface point]
 D -->|y >= 2.94| F[tightsSupport]
 F --> G[tightsForm and finite differences]
 G --> H[Seam / anterior normal blending]
 H --> I[overBrief offset and inguinal recess]
 E --> J[Tights rest vertices]
 I --> J
 B --> K[Briefs triangles]
 J --> L[Tights triangles]
```

tightsSupport(theta,s,y) 的計算：

\[
\mathbf p_0=tightsForm(\theta,s,y)
\]
\[
\mathbf a=tightsForm(\theta+\epsilon_\theta,s,y)
-tightsForm(\theta-\epsilon_\theta,s,y)
\]
\[
\mathbf b=tightsForm(\theta,s,y+\epsilon_y)
-tightsForm(\theta,s,y-\epsilon_y)
\]
\[
\mathbf n=
\frac{-s(\mathbf a\times\mathbf b)}
{\|\mathbf a\times\mathbf b\|}
\]

令 smoothstep 函數為 S，Gaussian weight 為 G。seam 與 anterior 權重分別為：

\[
w_s=S(.48,\sqrt{1/2},-\cos\theta)
S(cutHeight(\theta)-.10,cutHeight(\theta),y)
\]
\[
w_a=S(.06,.29,p_{0z})
[1-S(.46,.68,|p_{0x}|)]S(2.97,3.17,p_{0y})
\]

法線依 seam 權重混合 saddle normal，再依 anterior 權重混合至前向方向。briefs 覆蓋權重：

\[
w_b=S(-.16,.012,y-cutHeight(\theta))
[1-S(-.020,.075,y-briefWaist(\theta))]
\]

rest point：

\[
\mathbf p_r=\mathbf p_0+(.004+.019w_b)\mathbf n+(0,0,\Delta z)
\]
\[
\Delta z=w_a\,inguinalRecess(p_{0x},p_{0y})
-w_b(.039)G(p_{0x};0,.13)G(p_{0y};3.48,.30)
S(.17,.43,-p_{0z})
\]

這是 rest surface 的造形與 offset，並不是每個 simulation step 對 briefs mesh 做 collision query。

### 2.2 risePatch 與 legPatch

```mermaid
flowchart TD
 A[beginGrab: stocking contact] --> B{contact.y > 2.72?}
 B -->|Yes| C[risePatch]
 B -->|No| D[legPatch]
 C --> E[Traverse shared rise stitches]
 E --> F[Distance and tightsTop filter]
 F --> G[Collect all stitch copies]
 G --> H[contactFaces empty]
 D --> I[Build local leg nodes]
 I --> J[Build quad contactFaces]
 H --> K[physics]
 J --> K
```

risePatch node 距離：
\[
d_i=\sqrt{
((x_i-x_c)/.68)^2+
((y_i-y_c)/.73)^2+
((z_i-z_c)/.68)^2}
\]
保留 d_i<1 且 y_i<tightsTop-.012 的節點。權重：
\[
w_i=(1-d_i)^{2.35},\quad
\ell_i=(1-d_i)^{1.35}
\]
每個 stitch node 可能有跨 chart 的 copies，必須同步。

### 2.3 HTML physics(dt)

```mermaid
flowchart TD
 A[physics dt] --> B[Spring / coupling / damping]
 B --> C[Integrate node velocity and displacement]
 C --> D[One-sided rest-normal constraint]
 D --> E[Write owning cloth position]
 E --> F{Rise patch?}
 F -->|Yes| G[Height-limited owner / peer radial collision]
 F -->|No| H[Owner / peer radial collision]
 H --> I[clearPatchFaces]
 G --> J[Reconcile displacement and velocity]
 I --> J
 J --> K{Rise patch?}
 K -->|Yes| L[Sync all stitch copies]
 K -->|No| M[Sync U seam]
 L --> N[Deposit deformed positions to dressHull]
 M --> N
```

鄰接 coupling：
\[
\mathbf a_i=\sum_{j\in N(i)}(\mathbf d_j-\mathbf d_i)
\]
速度與位移：
\[
\mathbf v_i^+=e^{-\gamma\Delta t}
[\mathbf v_i+\Delta t(k(w_i\mathbf t_i-\mathbf d_i)+c\mathbf a_i)]
\]
\[
\mathbf d_i^+=\mathbf d_i+\Delta t\mathbf v_i^+
\]

rise friction 將拖曳向量 t 分解為：
\[
q=\mathbf t\cdot\mathbf n,\quad L=\max(0,q),\quad
\lambda=.08+.60S(.09,.44,L)
\]
\[
\mathbf h=\mathbf t-q\mathbf n
\]
\[
\mathbf t'=\lambda\mathbf t+[(1-\lambda)L+.25\|\mathbf h\|]\mathbf n
\]

one-sided rest-normal constraint：
\[
r=\mathbf d_i^+\cdot\mathbf n_i
\]
若 r<0：
\[
\mathbf d_i^+\leftarrow\mathbf d_i^+-r\mathbf n_i
\]

此條件只限制相對 rest surface 局部切平面的負向位移，不推出對 briefs 曲面的全域非穿透；切向移動仍可能進入彎曲的 briefs 表面。

### 2.4 clearLegSurface

對腿側 s 的粒子 x=(x,y,z)，令 stance shift 為 sigma_s(y)，高度 row 座標：

\[
h=256\frac{y-\sigma_s(y)}{H},\quad
j=\lfloor h\rfloor,\quad \alpha=h-j
\]

兩 row 中心插值：
\[
\mathbf c=(1-\alpha)\mathbf c_j+\alpha\mathbf c_{j+1}
\]
\[
\boldsymbol\delta=(x,z)-\mathbf c,\quad d=\|\boldsymbol\delta\|
\]

角度座標：
\[
u_\theta=\frac{\operatorname{atan2}(\delta_x,\delta_z)}{2\pi}+\frac12
\]

由 129 個 radial samples 做角度及高度插值，得 R_s(y,u_theta)。clearance：
\[
R_{\rm own}=R_s+.005,\qquad R_{\rm peer}=R_s+.010
\]
若 d<R，投影：
\[
\mathbf x'_{xz}=\mathbf c+R\frac{\boldsymbol\delta}{d}
\]
peer collider 在穿越中心或 entry direction 反轉時使用 previous XZ 方向。這是 radial cross-section approximation，不是任意三角 mesh 的 exact closest-point collision。

### 2.5 clearPatchFaces

對 quad (a,b,c,d) 檢查：
\[
m_{ab}=(p_a+p_b)/2,\quad m_{ac}=(p_a+p_c)/2,\quad
m_{ad}=(p_a+p_d)/2
\]
\[
g_{abd}=(p_a+p_b+p_d)/3,\quad
g_{acd}=(p_a+p_c+p_d)/3
\]

sample 若進入 peer radial surface，就把該 sample 的 XZ correction 加到其 edge／triangle 頂點。最多三輪；每輪後再做 patch node own／peer projection。這是離散 heuristic，不保證 sample 之間或 triangle 內部每一點都無穿透。

## 3. Native 流程

### 3.1 Geometry build

```mermaid
flowchart TD
 A[silk_scene_build] --> B[Build body and pelvic saddle]
 A --> C[Build stocking particles / UV / indices]
 A --> D[Build static briefs mesh]
 B --> E[Build shared stitch topology]
 C --> E
 C --> F[Build 257-row leg colliders]
 D --> G[Briefs render buffers]
 E --> H[GPU stitch buffers]
 F --> I[GPU collider buffer]
```

Native tights point 在 y<2.94 使用 leg surface，否則使用 tights support。Native briefs 是另一張 mesh，由 sample_brief_surface 建構 panel、saddle join 與 under panel。scene 同時持有 briefs mesh 與 stocking particles，但 cloth compute constant/buffer layout 沒有 briefs collider SRV 或 triangle query。

### 3.2 D3D11 cloth update

```mermaid
flowchart TD
 A[Dispatch cloth] --> B[Prepare constant buffer]
 B --> C[Bind current SRV and alternate UAV]
 C --> D[cloth_cs_main half-step 1]
 D --> E[Swap particle buffer]
 E --> F[cloth_cs_main half-step 2]
 F --> G[Swap particle buffer]
 G --> H[Unbind resources]
 H --> I[Draw current stocking particles]
```

每個 half-step 的時間為 dt/2。每個 thread 更新自己的 destination particle，使用鄰接位移、drag target、stiffness、damping；一般 leg patch 再做 rest-normal one-sided projection 及 own／peer radial collision。stitch path 使用 representative particle、stitch adjacency coupling、stitch face normal，並按 rest height 決定腿部 collider 呼叫。

Native radial collider 使用相同的 257 rows、129 samples、stance-height correction 及 .005/.010 margins。呼叫條件與 HTML active nodes 集合仍須按實際拖曳姿勢逐 index 對照。

## 4. 差異與根因分析

| 項目 | HTML | Native | 判斷 |
|---|---|---|---|
| tights rest surface | overBrief offset / recess | 對應 support function | 靜態造形不等於動態 briefs collision |
| briefs mesh | 獨立 mesh | scene->briefs | native GPU cloth 無 briefs collider |
| rise patch | shared stitches、friction、rest normal、copies sync | representative / adjacency / face normal | 需核對 active nodes 及 copies |
| briefs collision | 沒有獨立完整 triangle-mesh collider | 沒有 | 兩邊主要依賴 rest support 與 one-sided normal |
| thigh particle collision | radial owner / peer | radial owner / peer | 方法相似，active set 和呼叫條件需驗證 |
| leg face contact | 五個 samples／quad，最多三輪 | 前輪新增 serial pass，本輪撤回 | synthetic WARP 不足以證明畫面 |
| rise face contact | contactFaces empty | 無 briefs face collision | 不能把 thigh face pass當作 briefs collision |

## 5. test10_1：非穿透條件

令 briefs surface 為三角形集合 B，tights surface 為 T(t)。定義 briefs 有號距離 phi_B，外側為正、內側為負。理想條件：
\[
\forall x\in T(t),\quad \phi_B(x)\ge\varepsilon
\]
epsilon 必須依幾何尺度與 tessellation error 驗證，不能任意調大。

rest-normal 條件
\[
(x-x_0)\cdot n_0\ge0
\]
不推出
\[
\phi_B(x)\ge0.
\]
所以 native 需要可查詢的 static briefs collision representation，例如經驗證的 spatial bins/BVH 或有誤差界的 surface samples。closest point q 與外法線 n_B(q) 的局部投影可寫：
\[
x'=x+\max(0,\varepsilon-\phi_B(x))n_B(q)
\]
但必須驗證最近點、法線方向、縫線／邊界、相鄰粒子翻轉、self-intersection 及 stitch copies synchronization。

目前不能只把 briefs mesh 每 frame 全部交給每個 particle brute-force 掃描；其成本可能是 O(N_particles N_brief_triangles)，不可接受。需先建立 spatial acceleration structure，再以 CPU reference 小樣本驗證 query，最後才移植 GPU。

## 6. test10_2：粒子與面內部條件

逐粒子 radial constraint：
\[
d_s(x_i)\ge R_s(y_i,\theta_i)+\eta_s
\]
own eta=.005，peer eta=.010。

但三個 triangle vertices 都滿足條件，不推出三角形內部所有點都滿足：
\[
\forall \lambda_a,\lambda_b,\lambda_c\ge0,\quad
\lambda_a+\lambda_b+\lambda_c=1:
\quad d_{\rm peer}(\lambda_ap_a+\lambda_bp_b+\lambda_cp_c)
\ge R+\eta.
\]

HTML midpoint／centroid checks 是有限 sample approximation。若 native 需要 GPU 平行化，安全的架構是兩階段 gather：
1. face/sample threads 只產生 correction records，不寫共享 particle；
2. particle threads 收集 incident-face corrections，依明確且可測試的規則合成；每個 thread 只寫自己的 particle。

不能未經驗證就把 correction 平均化，因為這未必等價於 HTML 的順序投影。

## 7. 本輪修正決策

撤回上一輪新增的單 thread serial face pass，而不是只把 10 輪改回 HTML 的 3 輪：
- 移除 cloth_face_cs_main 與 silk_patch_face_separate。
- 移除 renderer shader resource、startup compile/create、teardown release。
- 移除每次 drag 後的 serial dispatch。
- 移除僅供該 kernel 的 WARP fixture 與 shader entry。
- 保留原本 cloth_cs_main 兩個 half-step、GPU ping-pong、stitch topology、per-particle radial own/peer collision。

原因：每輪約執行 5Q 次面 sample 加上 N 次 node re-projection，卻由單一 GPU thread 序列處理；synthetic WARP pass 沒有實際畫面增益。移除後確定減少一個 drag-time dispatch 與 shader object；實際 FPS/frame-time 改善幅度仍需目標 GPU profiling。

**本輪沒有宣稱 test10_1 或 test10_2 已修復。** test10_1 尚缺 briefs collider；test10_2 尚需實際 topology／active node 診斷。

## 8. 下一步驗證計畫

1. test10_1：固定 rise patch anchor、drag path、frame time；輸出每個 tights particle 到最近 briefs triangle 的 signed distance、triangle ID、stitch representative/copy IDs。
2. test10_2：輸出 active node 的 owner／peer radial signed clearance，並記錄因高度、patch weight、invalid node 或 chart boundary 而 skip 的原因。
3. 以實際 stock_indices 檢查內側至前側三角形連通性、degenerate triangles、winding、duplicate seam 與裁切 indices。
4. test10_2 若確認需要 face contact，設計 parallel correction gather，禁止多 threads 直接寫共享 particle。
5. test10_1 先建立 briefs static collider acceleration structure；以 CPU reference closest-point／signed-side tests 驗證，再移植 GPU。
6. 使用實際 test10 pose 做 regression，並在目標 GPU 量測 drag frame time。WARP synthetic fixture 不能代替視覺驗收。

## 9. 檔案定位

HTML：tightsSupport、tightsGeometry、risePatch、legPatch、beginGrab、clearLegSurface、clearPatchFaces、physics、leg.colliders 建立區段。

Native：src/geometry.c（tights support、brief surface、brief mesh）、src/stitch.c（shared topology）、src/scene.c（scene/collider construction）、shaders/cloth_cs.hlsl（cloth_cs_main、silk_resolve_leg_surface）、src/renderer_draw.c（D3D11 half-step dispatch）、src/renderer.c（resource lifecycle）、src/silk_types.h（C/HLSL ABI）。

以上區分了程式事實、數學必要條件、根因假說與待量測事項；流程描述不等於已完成形式證明。
