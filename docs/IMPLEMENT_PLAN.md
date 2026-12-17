# Native D3D11 移植計畫（概括與索引）

狀態：設計規格；不是已完成的 C/HLSL 實作或效能報告。  
目標 branch：`native-d3d11-dev`（由 `main` 建立）。  
最高行為基準：本 branch 的 `silk.html`；逐項語意參考：`docs/SILK_REF.md`。

## 1. 目的與驗收定義

本計畫將 silk.html 的可見場景、身體／服裝幾何、黑色絲襪、預設短裙、絲襪拖拉及相機互動，移植為 MinGW UCRT 編譯的原生純 C Windows Direct3D 11.1 應用程式。移植目標不是重製瀏覽器 UI 或 Three.js 物件模型，而是在固定專案範圍內重建其可觀察的幾何、狀態轉移、材質與互動效果。

「等價」須分層驗收，不能只以一張畫面或 FPS 認定：

1. 幾何等價：固定輸入參數時，關鍵頂點、索引拓樸、rest pose、曲面及 garment boundary 與來源一致，差異有明確容差。
2. 狀態轉移等價：對每一個固定時間步，CPU reference 與候選最佳化 solver 的位置、速度、patch state、contact field、stretch 及 skirt nodes 可逐項比較。
3. 渲染等價：相同相機、姿勢、解析度、曝光／光源與資產條件下，檢查 silhouette、透明排序、黑色 coverage、紗線方向性高光、短裙褶皺及接觸陰影。
4. 互動等價：左鍵拖拉、背景旋轉及右鍵平移的 hit selection、座標轉換、拖拉方向及 release 行為可重複測試。
5. 效能改善：在同一硬體／driver／場景／畫質基準上量測 CPU frame time、GPU pass time、記憶體流量及同步等待；不能以「使用 GPU」或「增加執行緒」作為改善證明。

本 branch 起始於 `main`，不含 foundation branch 的原生程式碼。本文及 `IMPLEMENT_DETAIL.md` 是實作規格，不表示相關模組已經存在或通過編譯。

## 2. 權威來源與衝突處理

規格優先序如下：

1. 本專案提示與本文件明列的固定限制。
2. 本 branch 的 silk.html 實際 application code、shader 公式及預設參數；它是原始顯示與互動行為的主要證據。
3. 本 branch 的 docs/SILK_REF.md：函式級語意、數學模型、執行次序、Three.js API 審計與底層實作契約。
4. foundation branch 的 docs/IMPLEMENT_DETAIL.md：只用來參考先前 native 分解方式、已知差異、測試及建置經驗。它描述的是另一 branch 的 C/HLSL 現況，不能視為本 branch 已有程式，也不能把其已完成狀態直接移植成目標規格。
5. foundation branch 的 docs/HOSIERY_DENIER_AND_RENDERING.md：用來界定 denier、褲襪結構、渲染研究、校準資料與可採用候選模型的證據範圍。它是材料研究依據，不得凌駕本專案固定需求或 silk.html 的畫面基準。
6. 本 branch 的 docs/NAMING_CONVENTIONS.md 與 docs/GITHUB_MARKDOWN_LATEX_RULES.txt：分別約束程式識別字及文件數學排版。

每一項與來源不同的行為必須標記為「專案覆寫」，例如固定 120D、自由 yaw/pitch、右鍵 pan、移除手模型與 skirt grabbing，以及 no-tear 拉伸上限。不得把專案覆寫寫成 HTML 原有行為；也不得把 foundation 分支的歷史 native 實作描述成此 branch 的現況。

## 3. 固定功能範圍

### 3.1 必須保留

- 原始 body、leg、pelvic saddle、briefs、stocking、預設 skirt、hem／waist support 等構成預設畫面的必要幾何及 shader。
- 單色墨黑絲襪，固定 120D；原始 elastic 預設為 65，專案固定保留 65。
- 原始預設短裙樣式、褶皺、wool 外觀及必要的裙擺支撐／碰撞／動態下垂。
- 左鍵命中可見絲襪表面後建立普通 leg patch 或 rise stitch patch，拖拉後能伸展、回復及更新材質。
- 左鍵拖曳空白區域旋轉 camera yaw/pitch。
- 右鍵按住並移動時，沿 camera screen-right 與 screen-up 平移焦點／視角。
- 遮擋面阻止從皮膚、briefs 或其他前景表面穿透拾取背後絲襪。
- 透明絲襪的 alpha blending、depth test、depth-write disabled、雙面繪製及遠近腿排序。
- 完整的絲襪 coverage 與必要的 garment/skin contact shading；不能把完整紗線遮蔽與 tear-only damage mask 混為一談。

### 3.2 明確排除

- 背景音樂、music controls、音樂下載／解碼路徑。
- 手、手指、手套、袖口或以手模型作為拖拉條件的任何 mesh。
- 設定列表、衣料／顏色／denier／elastic 選單與 swatches；所有指定參數固定在程式設定，不提供使用者選單。
- tear、hole、frayed yarn、gradient damage、undo、repair、rip pulse 及只為破損服務的 shader／texture channels。
- HTML 不屬於預設畫面的其他 wardrobe、魚網、蕾絲、tartan 或替代服裝。
- 原始右鍵 orbit 行為；它被專案要求的右鍵 pan 取代。
- 不在需求內的 skirt grabbing、額外 UI、自由換材質、照片／模型替代資產或未經證明的額外物理效果。

非音樂 cloth sound effects 與背景音樂在來源中是不同路徑；本次可視覺移植的最低範圍不要求音效，先不建立音訊子系統，避免擴大目標。若日後要求音效，應獨立提出，不得把 rip cue 帶回本專案。

## 4. 原始頁面參數與不可混淆的物理意義

`silk.html` 中 `fabric` 初始值為 `denier: 20`、`elastic: 65`、`skirt: 0`。本專案把 denier 覆寫為 120，elastic 與 skirt 保持預設值。HTML 原始 UI denier slider 雖然最大可到 120，但初始化並非 120。

黑色 hosiery shader 的染色值為約 `(0.092, 0.091, 0.098)`。原始 coverage heuristic 包含：

$$b=0.246+0.0060d$$

其中 d 是 denier；120D 時 b=0.966。它是來源 shader 的畫面 coverage 起點，不是實際褲襪孔隙率、透明率、紗線質量分率或光學透射率。來源另以 facing、stretch retention、knit／loop／slub／wale 訊號及 anisotropic reflection 改變輸出。這些視覺訊號應按原始公式和畫面比對移植，不可把 120D 單獨換算成 IOR、fiber diameter、roughness 或實際 coverage。

短裙 brushed-wool source tile 為 512×512，LCG seed 13259，生成 17,500 fibre strokes，其中末段約 1,250 條採 raised-fibre 路徑；pile layer 的法線 offset 約 0.0048 model units。這些是程式可直接核對的視覺參數，不是紡織品實測值。

Denier 是紗線線密度：120D = 13.333 tex = 133.333 dtex；它不是布料厚度、透明率、孔隙率、紗線直徑或單位面積覆蓋率。從 120D 無法單獨推導 DPF、filament count、纖維截面、針織密度或放鬆／伸長後的透射率。HTML 的 base = 0.246 + 0.0060 * denier 在 120D 得到 0.966，必須視為原始 shader 的 empirical visual coverage term，而非實測物理量。後續任何 material model 改動，先保持 HTML baseline 可重現，再以實際 120D 樣本、紗線 COA、顯微影像及受控光學照片校準；沒有資料時，把參數標成 uncalibrated，不可填入貌似精確的 IOR、roughness、孔隙率或 fiber diameter。

HOSIERY_DENIER_AND_RENDERING.md 專門記錄材料定義、公開研究、校準資料缺口與可考慮的 rendering research。Plan 只規定本專案應採取的決策順序，詳細研究不在本文件重複。foundation 研究文件頂端的 50D temporary runtime override 僅是來源 branch 的歷史比較設定；本 branch 仍固定 120D。

## 5. 系統架構

架構分成 platform、scene data、simulation、renderer/resource、diagnostics/build 五層。模組邊界依資料擁有權與相依方向劃分，不為追求層數而拆分。

| 子系統 | 建議模組 | 擁有資料／責任 |
|---|---|---|
| Win32 application | `src/main.c`、`src/win32_app.c` | Window、message pump、pointer capture、resize、QPC frame clock、shutdown |
| Core types/math | `src/silk_types.h`、`src/math.c` | 對齊 C/HLSL 的型別、向量／矩陣／曲線數學、有限值檢查 |
| Scene/geometry | `src/scene.c`、`src/geometry.c` | profile、body、legs、briefs、stockings、rise、skirt rest geometry、colliders |
| Jobs | `src/jobs.c` | CPU worker pool；僅負責可獨立工作的初始化／預計算 |
| Stocking simulation | `src/stocking.c`、`src/stocking.h` | patch、stitch、drag target、CPU reference、stretch、collision |
| Skirt simulation | `src/skirt.c`、`src/skirt.h` | 固定預設裙型、rest/prev/pos、PBD constraints、wind、hull contact、render mapping |
| Camera/input | `src/camera.c`、`src/renderer_pick.c` | 無限 yaw/pitch orientation、camera basis、pan、nearest-hit picking |
| Renderer | `src/renderer.c`、`src/renderer_draw.c` | D3D11 device/context/swap chain、buffers、passes、states、present |
| Resources | `src/resources.c`、`src/wool.c` | WIC textures、預設 wool tile、資源檢查及釋放 |
| Shader build | `tools/shadercheck.c`、`shaders/*.hlsl` | HLSL entry compilation、diagnostics、CSO staging |
| Diagnostics | `src/debug.c`、`tests/*` | Compile-time debug instrumentation、log、CPU/GPU timing、test fixtures |
| Build/package | `scripts/build.sh`、`Makefile` | debug/release/clean、shader precompile、static link、deployment audit |


C 程式模組在 build time 編譯並靜態 link 進單一 executable；不設計 LoadLibrary plugin 或執行時 C/DLL module discovery。Runtime 只載入 executable 旁 shader/ 的 CSO 與 textures/ 的必要 image assets。HTML 中的 Data URI skin images 必須在 asset preparation 階段抽出原始 bytes；程序式 wool、dynamic edge texture 與 per-leg yarn shadow target 則分別由 CPU generator 或 GPU pass 建立，不是磁碟貼圖。逐檔 manifest、WIC decode、CSO binary read 與 ABI validation 細節見 IMPLEMENT_DETAIL §§7.1.1–7.1.3、7.5.1。

此清單是目標組織，不表示目前 repository 已有這些檔案。命名遵守 `docs/NAMING_CONVENTIONS.md`；新 C 函式採 `silk_<module>_<verb>_<object>`，型別採 `SilkPascalCase`，變數採 `lower_snake_case`，巨集採 `SILK_UPPER_SNAKE_CASE`。

## 6. 建置、部署與平台硬限制

- 唯一建置入口：`scripts/build.sh debug`、`scripts/build.sh release`、`scripts/build.sh clean`。
- 使用 MinGW-w64 UCRT toolchain；最終 exe 不得匯入 MSYS2 runtime DLL。需檢查實際 PE import table，不能只因使用 `-static` 就宣稱獨立。
- D3D device 建立必須明確取得 Feature Level 11_1；若系統不支援，顯示可定位錯誤並停止，不可靜默降低要求。
- HLSL 在 build time 編譯為 DXBC CSO；runtime 只載入 CSO，不讀取 HLSL。CSO 是可攜 DXBC，不是目標 GPU 最終 ISA；driver 可能仍執行硬體專屬轉換。
- 可執行檔旁 runtime shader 目錄固定為單數 `shader/`；source HLSL 目錄固定為複數 `shaders/`；貼圖位於執行檔旁 `textures/`。
- release package 應只包含 exe、所需 CSO、必要 textures 及明確允許的 runtime data。禁止依賴建置機的工作目錄或 MSYS2 路徑。
- C translation units 靜態編譯／連結；runtime 不載入專案 DLL／plugin。Runtime image assets 及 CSO 的種類、路徑、抽取來源與失敗回收，以 IMPLEMENT_DETAIL §§7.1.1–7.1.3、7.5.1 為準。
- 所有 API failure 應記錄 API／階段／HRESULT 或 Win32 error；device lost 另取得 `GetDeviceRemovedReason`。部分初始化失敗必須釋放已取得的 COM／heap 資源。

## 7. Frame、simulation 與資料流

使用 QPC 取得 display dt，將 dt 上限限制在 0.055 秒，再累積 fixed-step accumulator。來源固定 simulation step 為 1/90 秒。每一個 substep 的資料依賴應保持：

1. 清除本 substep skirt hull contact。
2. 更新 stocking patch／rise stitch、own／peer leg collision。
3. 將當前步驟的有效 stocking contact deposit 到 skirt hull。
4. 執行 skirt drape step，讀取同一 substep 已完成的 contact。
5. 扣除 accumulator。

一個 render frame 可執行零個、一個或多個 substeps。固定步驟後才 flush skirt render mesh 一次；更新 pose、strain、normal、bounds、shader inputs，再執行 render passes。不要把 render-frame dt 直接當作 solver dt。

初始化依賴順序：數學/profile lookup → body/leg skin → stockings/rise bridge/stitch → briefs/saddle → skirt hull → skirt fitted rest mesh/simulation mapping → leg colliders／attributes → GPU buffers與shader資源。工作可平行的前提是輸入已就緒且寫入區域彼此獨立；不得在 body/rest geometry 尚未建立時建依賴它的 skirt hull。

## 8. CPU／GPU 分工與侵略性最佳化政策

### 8.1 先建立可驗證的 reference

先實作清楚、可測試的 CPU baseline，保留來源更新次序。CPU reference 不必在 release 每 frame 執行，但必須能由測試程式以固定輸入執行，輸出每一步的粒子位置、速度、contact、stretch、skirt node 及 render vertex。其存在不是效能目標，而是 GPU 替代方案的可信比較基準。

### 8.2 優先候選

- Profile、lookup、mesh topology、stitch graph、render-to-sim mapping、collider radial samples 及固定 procedural wool texture 在初始化預算一次。
- CPU worker pool 平行處理不相依的 body／leg rest geometry、紋理像素區域及每-row collider 建置；完成後設明確 barrier。
- GPU structured buffers 保存粒子／stitch／collider；compute shader 使用 ping-pong state，避免同一 dispatch 同時讀寫鄰居狀態。
- GPU render pass 處理 vertex/fragment shading、shadow map 及不需 CPU readback 的可見資料。
- 對動態裙 mesh，只有 dirty 時 Map／upload；可考慮 persistent staging、分塊更新或 GPU mapping，但必須量測頻寬、同步及 API 成本。
- 將昂貴的 shadow/render auxiliary pass 依 geometry/material/light version 做 dirty gating。
- 以 GPU timestamp query ring 非阻塞回收舊 frame 結果；禁止每個 dispatch 後阻塞 GetData／Flush。
- 將 hosiery 的 shading detail 優先留在 pixel shader；只有經過 footprint、ALU、texture bandwidth 與 image error 比較後，才加入 LUT、額外 render target 或顯式 yarn geometry。
- 對每個資源記錄 owner、CPU/GPU residency、更新頻率及同步點；避免為了 profiling 而引入每 frame 的 GPU readback。

### 8.3 必須先證明再採用的優化

- 原始普通 stocking patch 先讀鄰接位移，再更新節點；直接原地多執行緒寫會讀到部分新狀態。需 ping-pong 或相依排程。
- Rise stitch 共用跨 UV chart representatives；不能單純按左右腿各自 dispatch。
- Face-interior correction 在每 face 內有 AB、AC、AD、ABD、ACD 次序，face 間又有共享 vertices 的依賴。可使用 vertex-disjoint wavefront，但 wave 順序需與來源 row-major dependency 一致並有 barrier。
- Skirt constraints 是三輪 sequential in-place PBD，奇數輪反向 edge order；普通 Jacobi 同時更新會改變結果。未有每步對照前不可替換。
- CPU/GPU 混合時避免每粒子 readback；由單一 solver 擁有 authoritative state。
- D3D11 immediate context 不可由多執行緒無同步地同時呼叫。Deferred context／command lists 必須先測試 driver feature、記憶體與實際收益。
- 「減少指令」、「增加 threads」、「提高 shader complexity」不是可量化優化；必須記錄前後 build hash、硬體、driver、場景、影像條件及量測分布。

### 8.4 Direct3D 11.1 執行模型與同步界線

- Feature Level 11_1 是本專案必要目標，不等於可使用任意較新 shader feature。HLSL entrypoint、resource binding、thread-group size 與 UAV 操作必須符合實際編譯 target/profile 及 D3D11.1 API 限制。
- D3D11 immediate context 由 renderer-owning thread 序列化提交；不得假設它是可由任意 worker thread 同時呼叫的 concurrent command queue。CPU jobs 可準備資料，但不能在缺少明確同步與 context ownership 設計時操作同一 immediate context。
- D3D11.1 threading capability flags 只描述 runtime/device 支援的功能，不代表本程式已啟用 deferred contexts、command lists 或多 context submission。這些路徑必須先核對 capability，再量測 command-list recording、execution 與 resource synchronization 的總成本。
- D3D11 compute shader 與 graphics pass 共用 D3D11 command stream；不可把它描述成具有獨立 asynchronous compute queue。dispatch 後的 UAV/SRV hazard、resource unbind 與後續 draw 的順序要明確處理。
- build-time CSO 是 D3DCompiler 產生的 DXBC bytecode，不是可攜的最終 GPU ISA。runtime driver 仍可能在 Create*Shader 階段作 adapter／driver-specific translation；不得把 CSO 當成已離線固定的硬體機器碼。
- GPU query 只用 timestamp/disjoint query，透過多 frame ring 非阻塞回收。資料未 ready 就略過該 slot；不可用 Flush、同步 readback 或 per-particle GetData 取得會改變執行節奏的數字。

## 9. Render pass 與視覺重建

建議 pass 順序依來源物件相依核實後固定：skin/body → briefs → opaque skirt → skirt pile overlay → hem/facing → waistband → stocking legs（遠腿先、近腿後）。遠近腿必須依 HTML 的 predicate `0.78*sin(yaw)+0.10*cos(yaw)>0` 決定，不可只按固定 side order；每腿先執行 back-face pass（Cull Front），再執行 front-face pass（Cull Back）。絲襪使用 alpha blending、LESS_EQUAL depth test、depth write disabled。這是 per-leg ordering 與每腿 two-sided passes，不是 per-triangle sorting 或 OIT。

Hosiery shader 保留原始黑色 dye、denier-derived coverage heuristic、view-angle compensation、fiber retention、knit/loop/slub/wale、screen derivative filtering、rest wale tangent frame 及 strip reflection。移除 tear/hole/fray-only branches，不移除完整衣料覆蓋及必要 shadow。短裙使用 default `fittedPleat` geometry、wool tile、flannel response、pile／hem／waistband；不建立其他 wardrobe branch。

絲襪除主材質 pass 外，必須保留完整 intact-yarn shadow 對皮膚的遮蔽。silk.html 的 yarn shadow 是每腿獨立 1024×1024 color/depth target，沿固定 softbox direction 建立 orthographic caster pass；skin shader 以 shadow depth、coverage 及加權 3×3 PCF 查詢。移除 tear/hole/fray 後，只能刪除 damage-only channels／frayed contribution，不能刪除 intact coverage、depth map 或 yarn shadow 的 dirty dependencies。完整函式規格見 IMPLEMENT_DETAIL §7.9。

拉伸絲襪時，非破損的 load-induced pose/reflex 與 body swing 是可見場景的一部分；不移植 hand/glove mesh 不代表可以把它們一併刪掉。移植的是由 stocking pull state 驅動的 pose／collider／skin／cloth state update，並移除 tear-only pulse。逐函式規格見 IMPLEMENT_DETAIL §4.9。

任何 shader 的參數調整都應先與原始公式及 reference screenshot 對照。當畫面無法判定時，以幾何、數值、光照與 sampling 的嚴格檢查釐清，不憑「看起來比較漂亮」任意改公式。研究提出的 fiber BSDF、孔隙模型或 multi-scale aggregation 不是預設替代方案；須先保持 HTML shader baseline，再證明目標樣本上的效果等價或更好且成本合理。

## 10. Camera 與 input

### 左鍵

- pointer down 先轉 NDC，取得最近 scene hit。
- 前景 skin、briefs 等 hit 必須阻擋後方 hosiery hit；只有最近有效 stocking hit 可開始拉扯。
- hosiery hit 由 triangle barycentric weights 映射到 chart／stitch patch，並在開始時鎖定 camera-facing drag plane。
- pointer move 將 ray-plane intersection 位移從 world 轉 body-local，再求 drag target；pointer up／capture loss／focus loss 均須一致結束 held state，啟動 release settling。
- 最近 hit 是 stocking 才可開始 patch drag。最近 hit 若是 skirt、hem、waistband、body、yoke、pelvic saddle 或 briefs，按本專案 scope 不啟動拖拉，也不可穿透該表面抓後方絲襪。
- 只有 ray 沒有任何 scene hit 的空白背景，左鍵才進入 camera orbit。背景旋轉和布料 drag 狀態互斥；不移植 skirt pinch／skirt grabbing。

### 右鍵

- 按住時只執行 camera pan，沿 camera right/up basis 更新 focus。
- orthographic view height 為 H、viewport pixel height 為 P，pixel displacement 的 world scale 是 H/P；x、y 分量分別投影到 camera right 與 camera up。滑鼠座標 y 向下的符號須以實測核對。
- 右鍵 pan 不改變 yaw/pitch、不沿 forward 移動，也不固定沿 world X/Y。
- context menu 禁用；capture loss 必須解除 pan。

### 自由 yaw/pitch

HTML 的 positionCamera 以 radius=7 的 orthographic orbit model 建立相機；本專案保留可觀察的相機中心與 orthographic projection，但取消 HTML pitch target 的窄 clamp。yaw 可累積任意圈數；pitch 亦不得被 clamp 或在穿越垂直方向時反向摺返。實作應保存 unit quaternion orientation：yaw 以 world-up 為軸累積，pitch 以當前 camera-right 為軸累積，並由 quaternion 取得 right/up/forward。不要每次以固定 world-up 與 forward 外積重新建立 camera-right，因為視線穿越 pole 時該基底會退化／翻轉。右鍵 pan、左鍵空白 orbit、orthographic pick ray、drag plane 與 view matrix 必須使用同一份 orientation。

## 11. Diagnostics 與 Debug

Debug build 由 C macro 啟用 instrumentation；Release 不包含 profiling/test-only 路徑。Debug 應：

- 優先 attach parent console；沒有 console 時再建立 console，將可用診斷送至 stderr。
- 把人工 log 寫至 `tests/debug.log`；記錄 timestamp、thread、module、event、重要數值、HRESULT／Win32 error。
- QPC CPU scopes 聚合 count、min、max、average、total。
- GPU timestamp／disjoint query 以多 frame ring 延遲非阻塞讀回；不在 dispatch 後等待，不呼叫 Flush 來取得單次數字。
- 收集關鍵物理與渲染資料：patch size、rise-node count、substep count、collision corrections、face samples、skirt constraints、upload bytes、draw calls、shader failures、device removed。
- 使用者按下視窗關閉、正常 shutdown 或 fatal shutdown 時輸出完整 summary；log flush 後關閉。
- 缺少 GPU timing support 時保留 CPU timing／錯誤記錄，不使 renderer 初始化失敗。

測試優先使用上述人工 debug data。仍需自動化的 regression 才加入 tests executable；測試碼必須受相同 compile-time debug/test 設定約束。

## 12. 實作階段與完成閘門

| 階段 | 交付內容 | 進入下一階段前的驗收 |
|---|---|---|
| 0. Repository／spec | 此文件、IMPLEMENT_DETAIL、WORK_PROMPT、規則／來源檔 | 所有來源路徑、分支、blob 與規格衝突清楚記錄 |
| 1. Toolchain／window | UCRT build script、Win32 app、D3D11.1 device、debug/error handling | debug/release/clean；FL 11_1；無 MSYS2 DLL import |
| 2. Geometry baseline | Math/profile/body/legs/briefs/stockings/skirt rest geometry | topology、數值、bounds、normals regression |
| 3. Camera／picking | free orientation、right pan、nearest-hit picking、drag plane | yaw/pitch 全域測試；遮擋測試；pan 像素尺度測試 |
| 4. Hosiery interaction | leg/rise patch、spring、collision、strain、non-tear pose/reflex、release | CPU reference 每步數值、跨 rise seam、no-tear 上限與重複拖拉測試 |
| 5. Skirt | fitted rest mesh、wool、drape、hull、flush、stocking-induced indirect force | PBD 每步 reference、208-step calm pose、contact coupling、default appearance |
| 6. GPU simulation | proven compute kernels、ping-pong、barriers | WARP/硬體逐步 comparison；不增加不當 CPU/GPU stalls |
| 7. Rendering | all shaders、textures、shadow、blend/depth/cull/order | target GPU screenshot set、alpha order、aliasing |
| 8. Optimization | profiling-driven CPU/GPU improvements | benchmark report、畫面及 state equivalence |
| 9. Release | package、standalone verification、clean | clean machine launch、resource error tests、close summary |

任何一階段若無法達標，保留上一個已驗證 baseline，將差異記入 `WORK_STATUS.md` 和 `LAST_WORK_REPORT.md`，不要用未驗證的最佳化覆蓋正確版本。

## 13. 驗收矩陣

最低測試場景：

- 幾何：兩腿 UV seam、rise bridge、medial saddle、briefs fit、skirt hem／waist seam、bounds、zero-normal vertex。
- 拾取：前景 body/briefs 遮擋、絲襪各區段、兩腿、極端 yaw/pitch、視窗縮放後 ray mapping。
- 拉伸：普通 leg patch、跨 rise stitch patch、四周鄰接、own/peer radial collision、五種 face interior samples、release settling、超過原 tear threshold 的 bounded no-tear policy；確認 pointer 保持 active，沒有 tear/release side effect。
- Pose：在相同 pull trajectory 下比較 onset、reflex response、反側 leg follow、body balance、collider row center、skin/cloth vertices、normals/bounds；確認移除 tear pulse 不會移除非破損 pose response。
- Yarn shadow：靜止、拉伸、不同 body orientation 與 geometry dirty 時比較 intact coverage、depth、PCF skin shading；確認 no-tear path 不會把完整 yarn shadow 清空。
- Camera：yaw 多圈連續旋轉、pitch 穿越垂直方向、右鍵上下左右 pan、不同 zoom 下相同 pixel displacement、focus loss/capture loss。
- Renderer：每個 pass 的 blend/depth/cull state、兩腿順序轉換、近遠透明交疊、intact yarn shadow 與 dirty refresh、貼圖缺失／CSO 缺失／resize／device removed。
- Hosiery material：固定 120D／65 elastic／black dye；以相同 view/light/scale 比較 coverage、stretch retention、knit frequency、fwidth minification、wale direction 與 anisotropic strip lobe。所有未經產品測量的物理參數須標示 uncalibrated。
- Skirt：重力初始 calm pose、wind cycle、stocking contact deposit、三輪 constraints、separatePanels、hem-facing／edge shadow 更新。
- Packaging：debug/release/clean；執行檔旁的 shader/、textures/；UCRT imports；不在 MSYS2 環境下啟動。
- Diagnostics：stderr、tests/debug.log、每個 fatal path、視窗關閉 summary、GPU query ring 未完成資料的安全關閉。

未在目標 GPU 上實際執行，不得宣稱通過視覺驗收；CI／WARP 成功也不能取代真實硬體透明排序、shader precision 與效能量測。

## 14. 來源索引

### 本 branch 的原始來源

- `silk.html`：本 branch 從 `native-d3d11-foundation` 複製的來源版本；主要程式索引見下列連結。
- [Textile generation / brushed wool](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38342-L38600)
- [Material/shader/shadow setup](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38601-L39103)
- [Profile/body/leg/tights geometry](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L39886)
- [Briefs/skirt rest geometry/hull](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39887-L40920)
- [Skirt drape solver](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40922-L41348)
- [Camera/picking/drag input](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L41749-L42783)
- [Collision/stocking physics](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43033-L43324)
- [Pose/strain/animation order](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43325-L43895)
- [Yarn shadow pass and update invalidation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L41457-L41555)

### 規格文件

- `docs/SILK_REF.md`（本 branch）：完整函式契約及 Three.js r174 API 執行審計；另以 [foundation branch 原始版本](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md) 比對。
- [Reference IMPLEMENT_DETAIL](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)：舊 native 實作／測試設計參考；不得視為本 branch 目前實作。
- [HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md)：本 branch 120D 單位、針織結構、外觀模型及量測限制；[foundation 原始研究文件](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md) 中的 50D temporary override 不套用到本 branch。
- `docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`：識別字與 Markdown 數學格式。

## 15. Plan 與逐函式規格索引

本文件只回答「系統要建什麼、為何這樣分層、哪些優化值得測試、何時才可宣稱通過」；逐函式輸入輸出、資料 owner、狀態轉移與退化條件統一放在 `docs/IMPLEMENT_DETAIL.md`，避免兩份文件維護相同公式或函式敘述。

| Plan | 逐函式細節 |
|---|---|
| §4 原始參數、材料意義與校準界線 | IMPLEMENT_DETAIL §§0.3、7.10–7.10.1 |
| §5–6 架構、build/package、runtime module boundary | IMPLEMENT_DETAIL §§1–3、2.5–2.7、7.1.1–7.1.3、7.5.1 |
| §7 fixed-step 與主要資料相依 | IMPLEMENT_DETAIL §§2.6、5、8–8.1 |
| §8 CPU/GPU 最佳化與同步 | IMPLEMENT_DETAIL §§2.4–2.7、3.7–3.8、4.6–4.9、5.3–5.7、8–8.1 |
| §9 材質、陰影與 draw passes | IMPLEMENT_DETAIL §§7.1–7.2.1、7.5–7.10.1 |
| §10 相機、拾取及 pointer | IMPLEMENT_DETAIL §6、§4.1–4.5 |
| §11 debug／量測 | IMPLEMENT_DETAIL §§2、10 |
| §12–13 階段／驗收 | IMPLEMENT_DETAIL §§9–11 的錯誤、測試及非宣稱邊界 |

尚未實測的 policy 及未校準材料參數，必須在 Detail 中標示狀態與驗收方式；Plan 不得只因列出候選優化，就把它們視為已批准或已達成。
