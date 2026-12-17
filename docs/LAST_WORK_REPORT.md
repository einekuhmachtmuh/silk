# 工作報告：D3D11.1 HLSL 優化準則與逐函式規格深化

日期：2026-12-17  
Repository：einekuhmachtmuh/silk  
目標分支：native-d3d11-dev  
本次報告性質：文件規格與來源核對；不是 native renderer、HLSL shader 或 GPU solver 的實作完成報告。

## 1. 執行摘要

已依使用者指定順序先修改 WORK_PROMPT，再核實與重寫 D3D_11_1_OPT_GUIDE，之後才深化 IMPLEMENT_DETAIL，最後只在必要處更新 IMPLEMENT_PLAN 的索引。原有 Plan 的章節分段與 Detail 的 §§0–12 主體章節均予保留；新增的 compute solver 規格放在 §7 renderer/HLSL 下的 §7.11，並未升格為新的主章。

本次完成的文件修改：

1. WORK_PROMPT 增加 HLSL 優化前置閱讀閘門。
2. D3D_11_1_OPT_GUIDE 重新整理為 D3D11.1 Feature Level 11_1／HLSL Shader Model 5.0 的速查表，修正規格錯誤並補入 Microsoft Learn 來源標題與作者標示狀態，以及三篇 GPU architecture／shared-memory 同儕審查研究。
3. IMPLEMENT_DETAIL 新增 skin、hosiery、skirt 的 HLSL 計算契約、stage-specific resources、幾何與 vertex/index data；並新增候選 compute solver 的 buffer ABI、Dispatch mapping、物理與碰撞數學、同步、CPU/GPU ownership、picking 與驗收規格。
4. IMPLEMENT_PLAN 僅更新 Plan-to-Detail 索引，沒有重複貼入逐函式方程或 buffer 規格。
5. WORK_STATUS 已追加工作與最終公式格式覆核紀錄；本檔已完整覆寫為本次工作報告。

## 2. WORK_PROMPT 前置閘門

已在效能與等價性規則段落加入要求：任何 HLSL／D3D11 shader 優化的規劃、評估、選擇或實作之前，必須先完整閱讀 docs/D3D_11_1_OPT_GUIDE。

該指南明確定位為快速記憶與風險索引，不取代規範性文件。API、Feature Level、Shader Model、同步語意及效能結論仍須回查相應版本的 Microsoft 官方文件；效能主張須標明 GPU／driver／compiler／場景與量測條件。不得將特定 GPU 架構慣例推廣成 D3D11 通則，也不得把可能風險寫成必然結果。

文件：
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt

## 3. D3D_11_1_OPT_GUIDE 核實與修正

### 3.1 主要修正

| 主題 | 核實後的規則 |
|---|---|
| Feature Level 11_1 options | D3D11_FEATURE_DATA_D3D11_OPTIONS 的 FL11_1 回報值，除 SAD4ShaderInstructions 與 ExtendedDoublesShaderInstructions 外，其餘列出的 options 為 TRUE；仍須確認 runtime 與實際建立的 Feature Level。 |
| UAV binding | FL11_1 將 UAV binding 擴展到各 shader stage，提供 64 個 UAV bind slots；這不代表 64 個 RTV，也不代表任一 entrypoint 可任意使用全部 slots。 |
| Constant buffer offset | SetConstantBuffers1 的 first/count 以 16-byte shader constants 為單位，且各自需符合 16-constant 邊界；不等同任意 byte offset。 |
| Map 與 Copy flags | D3D11_MAP_WRITE_DISCARD／WRITE_NO_OVERWRITE 與 D3D11_COPY_DISCARD／COPY_NO_OVERWRITE 是不同 API 操作與契約，不再混為一談。 |
| ByteAddressBuffer.Load4 | byte address 只要求 4-byte multiple，不是 16-byte alignment；bounds 仍須另行驗證。 |
| firstbithigh／firstbitlow | 沒有匹配 bit 時回傳 0xFFFFFFFF（signed view 為 -1）；使用結果前須處理 sentinel。 |
| Gather4 | 使用 sampler addressing mode 並取 mip pyramid top level；四個 samples 的排列為 counter-clockwise，從 query location 左下角開始，offsets 為 (-,+)、(+,+)、(+,-)、(-,-)。 |
| Compute shader | cs_5_0 每 group 最多 1024 threads，X/Y 各上限 1024、Z 上限 64；Dispatch 各維 group count 上限 65535。 |
| groupshared | cs_5_0 的 group shared memory 上限為 32 KB；不再把固定 32 banks／4-byte bank 或固定 padding 當作 D3D11 通用規則。 |
| Derivatives | HLSL fwidth(x)=abs(ddx(x))+abs(ddy(x))，且僅 pixel shader 支援；不能直接將 screen-space derivative 材質計算搬入 VS／CS。 |
| Synchronization | group barriers 僅同步同一 thread group；不存在單次 Dispatch 內可供所有 groups rendezvous 的全域 barrier。D3D11.1 的 UAV accesses 在 Draw／Dispatch 內不保證依 shader 指令 issue order 完成，但在該 Draw／Dispatch 結束時已完成。 |
| Performance claims | 移除固定 FP64:FP32 throughput 比例、固定 bank geometry 和未有跨硬體證據的必然效能退化說法；group size、padding、atomics、memory access 均改為待量測候選。 |

### 3.2 官方文件與書目核對原則

Microsoft Learn 來源的頁面標題均列於指南；官方頁面沒有標示個人作者時，明確記為「未標示個人作者」，發布者／平台列為 Microsoft Learn。已納入 Feature options、D3D11.1 Features、Map／Copy、constant buffer offset、compute shader、numthreads／Dispatch、barriers、minimum precision、bit intrinsics、ByteAddressBuffer、Gather4、fwidth、packing、OutputMerger、early depth、threading 與 dynamic linking 文件。

指南列入三篇研究，供理解 GPU architecture 與 shared-memory bank conflict 的架構相依性；它們不是 D3D11 API 規格：

- Sunpyo Hong、Hyesoon Kim（2009），“An analytical model for a GPU architecture with memory-level and thread-level parallelism awareness”，Proceedings of the 36th Annual International Symposium on Computer Architecture (ISCA 2009)，pp. 152–163，DOI: https://doi.org/10.1145/1555754.1555775
- Chunyang Gou、Georgi N. Gaydadjiev（2013），“Addressing GPU On-Chip Shared Memory Bank Conflicts Using Elastic Pipeline”，International Journal of Parallel Programming 41，pp. 400–429，DOI: https://doi.org/10.1007/s10766-012-0201-1
- Adrian Horga、Ahmed Rezine、Sudipta Chattopadhyay、Petru Eles、Zebo Peng（2022），“Symbolic identification of shared memory based bank conflicts for GPUs”，Journal of Systems Architecture 127，102518，DOI: https://doi.org/10.1016/j.sysarc.2022.102518

研究僅用於支持 memory parallelism、shared-memory bank conflict 與實際存取模式具架構相依性；沒有用它們推導 D3D11 的通用 bank count、bank width、wave size 或 FP64 throughput。

文件：
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/D3D_11_1_OPT_GUIDE

## 4. IMPLEMENT_DETAIL 深化內容

### 4.1 HLSL stage 與 material 數學：§7.10.2

新增 skin、hosiery、skirt 的 vertex／pixel shader stage contract 及計算細節：

- 說明 GLSL 到 HLSL 的 semantic 對應、SV_POSITION／SV_TARGET、ddx／ddy、Texture2D.Sample、SV_IsFrontFace 與 rasterizer／blend／depth state 的關係。
- 定義 row-vector matrix convention、world/local position 分工、normal transform 的 non-uniform scale 注意事項。
- 依 silk.html 原始 shader 與 foundation HLSL reference 寫出 skin 的細／低頻座標、blood／pigment／follicle albedo、grain／ridge normal perturbation、roughness 及簡化 dielectric microfacet lobe。
- 補入 hemLight、seatCavity／seatContact 的 body-local 使用界線。
- 補入 stocking strain／rise stitch、screen-space band、wale/course tangent、strip reflection、knit relief 及 distant footprint attenuation。
- 補入 skirt pile UV、wool slope、flannel lighting／grazing、ribbon、hem／waistband 與 pile alpha/discard 契約。
- shader binding 表按 VS、PS、compute 分拆，避免把 vertex-stage SRV 誤記為 pixel shader 一定使用的 SRV。

### 4.2 Geometry、buffer 與 ownership：§7.10.3

- 靜態 body／briefs／skirt topology 由 CPU 建立，固定 index topology 不逐 frame 重建。
- hosiery grid 使用 grid_u=128、grid_v=140；每腿 18,189 個 grid particles，兩腿總數 36,378。
- 說明用 SV_VertexID 對應 structured particle buffer 的候選 draw path、fixed index buffer、seam duplicate 與 16-bit index 範圍檢查。
- 明定 C/HLSL stride、CB offsets、SRV/UAV slots、sampler slots 要由 sizeof／offsetof／_Static_assert 與 D3DReflect 驗證。
- 說明 dynamic skirt render upload 的 Map 區段所有權，不得覆寫 GPU 尚在讀取的範圍。

### 4.3 候選 GPU solver：§7.11.1–7.11.6

新增的 compute solver 仍是 candidate design，不是本 branch 已有功能。

- §7.11.1：列出 particle ping-pong、stitch node／adjacency／face、collider、stock attribute、correction state 與 SilkClothCB 的 reference element layout、stride、SRV/UAV owner。
- §7.11.2：推導 129×141 grid stride、36,378 particle IDs；按 foundation 的 numthreads(64,1,1) 得 main Dispatch(569,1,1)，尾端 38 threads 必須 guard；列出 patch projection Dispatch 與 face wavefront 單 group barrier 邊界。64 threads 僅為參考值，benchmark 仍須比較其他 group size。
- §7.11.3：列出 ordinary leg patch 的 spring／neighbor coupling／damping update、rise canonical stitch BFS／3D ellipsoid、257 height rows × 129 angle samples 的 radial collider、own／peer padding、previous-position fallback、五個 face-interior collision samples 與最多三輪 correction。
- §7.11.4：說明 stocking contact deposit 與 skirt PBD 的資料相依；若 stockings 移到 GPU，不能每 substep readback 完整 contact field 再交由 CPU skirt 消耗。兩個可接受方案是保留整段耦合 solver 在 CPU，或把 contact、skirt PBD、collision 與 render mapping 一起遷移。
- §7.11.5：列出 vertex gather normal／strain、canonical stitch face-normal reduction、render attribute prepass 與 bounds reduction 的候選方式。
- §7.11.6：定義 CPU／GPU authoritative state、immediate/deferred context thread ownership、GPU-only geometry 對 picking 的影響，以及逐 fixed-step position／velocity／collision／contact／skirt／render-data 對照與 CPU/GPU timing 驗收。

foundation reference 的 HLSL 與 C buffer layout 均明確標為另一 branch 的參考，不代表 native-d3d11-dev 已實作或 ABI 已通過 reflection。

### 4.4 Source links

Detail 的 §12 新增 foundation branch 實際參考檔案連結：
- solid.hlsl
- stocking.hlsl
- skirt.hlsl
- cloth_cs.hlsl

並保留 silk.html 為本 branch 原始視覺／CPU 行為來源，以及 SILK_REF、HOSIERY_DENIER_AND_RENDERING 的定位。

文件：
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/solid.hlsl
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/stocking.hlsl
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/skirt.hlsl
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl

## 5. IMPLEMENT_PLAN 更新

Plan 沿用原有系統架構概括與索引角色，僅調整 §15 Plan-to-Detail mapping：

- §8 CPU/GPU optimization 與 synchronization 索引到 Detail §7.11.1–7.11.6。
- §9 render pass／material 索引到 Detail §7.10.3。

未把逐函式數學、buffer ABI 或 Dispatch 計算複製到 Plan，以避免兩份文件內容重複或後續不同步。

文件：
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md

## 6. 最終檢查

已透過 GitHub Contents API 讀回修改後文件，檢查結果：

- WORK_PROMPT 的 HLSL 優化前置閘門存在一次。
- Guide 有 Feature Level/API、compute/barrier、HLSL intrinsics/sampling、performance hypothesis、Microsoft Learn source list 與三篇研究書目。
- Detail 原有 §§0–12 主體章節保留；§7.10.2、§7.10.3、§7.11.1–7.11.6 anchors 存在；§7.11 保持在 §7 之下。
- Plan 原有章節與順序保留；§8、§9 的 Detail index 已更新。
- Detail 31 行 display math、Plan 1 行 display math，均以一個實體行完成、兩側留空行；兩文件沒有 operatorname。
- Detail 引用了四個 foundation HLSL 檔案，且文字說明其來源 branch，沒有冒稱它們已在 dev branch。
- WORK_STATUS 已追加工作紀錄與公式覆核結果。

## 7. 尚未執行／不可宣稱完成

這次工作只修改規格與報告文件，沒有修改 C/HLSL source、build script、Makefile、CSO、texture assets 或 tests。因此下列工作均未執行，也不能宣稱通過：

- HLSL compiler／DXBC shader compilation、D3DReflect ABI runtime check。
- MinGW UCRT build、PE import audit、package。
- D3D11.1 FL11_1 hardware runtime 或 WARP execution。
- GPU solver 與 CPU reference 的逐 fixed-step 數值對照。
- D3D11 debug layer、GPU timestamp、CPU timing、readback latency。
- 畫面／pixel difference、collision penetration、picking correctness 與效能 benchmark。

尤其 GPU compute solver、resource ABI、GPU picking 與 skirt PBD migration 都仍是待實作候選規格；在 source、shader compilation、runtime tests 及數值驗收完成之前，不應視為已決定的最終架構或已證明的效能優化。

## 8. 主要文件變更 commits

- WORK_PROMPT HLSL 前置閘門：4148e3ada19472be5f994a93b008b0ecf8587c0c
- D3D11.1 HLSL guide 初次重寫：8b31be2e3836d89ccffb8921f1e0e3c2c95abd49
- IMPLEMENT_DETAIL shader／compute 展開：b76f7b48a9c9a9b87a60309927788c907b5d2d12
- IMPLEMENT_PLAN index：d5b4212df065f6b8bf253fe5ef030cb8599dbe76
- Guide thread／derivative limits：b6dc7c0c5e839da8d3d2e2fa9e082e9942139c72
- Guide official source titles／author metadata：6887f4002dae7074110fa3ef525d2d19253c0376
- Detail stage binding／rise patch mapping：ae10ed46cab7fa1a00d599d9c08fd8e274ec577f
- Detail foundation HLSL source links：37e33d5731c0e86109044d425c66362c4126f224
- Detail final formula-format audit：f05ae4566984ad86c61f252f922a4283342e8c5a
- WORK_STATUS final audit record：5ca552c4df02addf9191c44317aaa2d01e8f4edf

本報告只記錄本次已完成的文件更新與可核實檢查，不代表程式實作或效能驗收。
