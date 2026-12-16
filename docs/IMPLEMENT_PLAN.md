# Native D3D12 / RTX 4060 遷移實作計畫

查核日期：2026-12-16  
目標 branch：native-d3d12-rtx4060-dev  
建立基底：main，commit `a9fd4787c8d7bb1a63190e26ace492cae9afd88c`  
D3D11 參考基底：native-d3d11-foundation，commit `ba5337de39fff0e67f136de963a6f2a4629bb7ea`

## 1. 計畫目的與不可變條件

本計畫不是把 D3D11 API 名稱逐一替換成 D3D12 API，也不是以「使用更多 GPU 功能」作為優化成功的定義。真正目標是保留 `silk.html` 可觀察的幾何、服裝外觀、拉扯狀態、碰撞、相機操作及每個 fixed step 的資料相依，再選擇能在 RTX 4060 上經量測證明更有效率的執行方式。

本分支必須固定下列專案條件：

1. 純 C 與 HLSL；Windows 目標為 MinGW-w64 UCRT64 x86-64；正式建置入口只使用 `scripts/build.sh`。
2. 執行檔可離開 MSYS2 環境獨立執行。執行檔旁固定使用 `shader/`、`textures/`；shader 在建置時預先編譯，不在正常執行時呼叫 DXC 或編譯 HLSL。
3. 黑色、plain、120D 褲襪；彈性採原始預設值 65，不提供彈性調整介面。短裙固定原始預設 cut／pleat／wool appearance，不提供款式選單。
4. 不移植手／手套模型，但必須保留 ray picking、drag plane、stocking patch、rise seam 與完整拉扯回應。
5. 不做 tear、hole、fray、undo、repair、梯度破損或修補；不播放背景音樂。不應將「沒有撕裂」錯誤解釋成可以刪除完整絲襪的 yarn coverage 或 skin contact shadow。
6. 相機維持正交檢視；yaw／pitch 盡可能自由，近距離可辨識針織紋理；按住滑鼠右鍵時，視角沿 camera screen-right／screen-up 平移，不可沿 world X/Y 固定軸平移，也不可把右鍵重新指定成 orbit。
7. 原始 HTML 的預設彈性 65 與專案固定黑色 120D 是兩項不同設定：HTML 初始 denier 為 20，本專案明確覆寫為 120。不得把 20D 當成遷移驗收基準。

## 2. 現有 repository 狀態與必要前置工作

### 2.1 新分支目前不是可編譯的 Native 專案

本分支依要求從 `main` 建立，而不是直接從 D3D11 foundation 建立。建立時的 `main` HEAD 為 `a9fd4787c8d7bb1a63190e26ace492cae9afd88c`（commit message：Delete src directory）。在該基底檢查下列路徑均不存在：

- `scripts/build.sh`、`Makefile`、`.clang-format`
- `src/`、`shaders/`、`textures/`、`tests/`、`tools/`
- `docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/NAMING_CONVENTIONS.md` 等文件

所以本分支目前只有 HTML／web 專案基底與本次新建的文件；不能直接開始 D3D12 renderer port，更不能宣稱已經可以編譯。

### 2.2 第一階段必須先恢復 Native D3D11 foundation

第一個程式提交應從 `native-d3d11-foundation` 取回一份已知可編譯的 C／HLSL baseline，再以該 baseline 為起點建立 D3D12 後端。至少必須恢復：

- `src/`、`shaders/`、`textures/`、`tests/`、`tools/`
- `scripts/build.sh`、`Makefile`、`.clang-format`
- foundation 已使用的錯誤處理、測試程式、shader validation、package 與 runtime path 處理

恢復時應保留本分支從 `main` 建立的歷史，不得用 foundation branch 取代本分支，也不得未經比較便覆蓋本分支的 `silk.html`。先以獨立 commit 恢復 baseline，執行原 D3D11 build／test，確認可重現後，才開始替換 renderer。否則一旦 D3D12 遷移失敗，就無法判斷問題是基底缺失、既有程式錯誤，還是新後端造成。

foundation 的建置設定已明確使用 UCRT64、`gcc -dumpmachine == x86_64-w64-mingw32`、`-std=c11 -O3 -Wall -Wextra -Werror`、靜態連結 GCC runtime，並檢查 executable 不匯入 MSYS2／MinGW runtime DLL。這些應保留為 D3D12 build 的基礎驗收條件，而不是另建一套不一致的 build entry point。

### 2.3 HTML 版本差異是正式前置關卡

本次取得的兩份 HTML 並非同一 blob：

| 來源 | Blob SHA | 檔案大小 |
|---|---|---:|
| 本分支建立時的 `main/silk.html` | `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57` | 1,639,246 characters；7,454 lines |
| D3D11 foundation 所依據的 `silk.html` | `3d303ec2fd11c47990f9ad715b72a2d09ec246ec` | 1,935,711 characters；43,937 lines |

本次已讀取 foundation 的 `IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md`，並直接讀取 main 的 HTML，確認新的 HTML 仍包含 app script、主要幾何／拉扯／動畫函式及褲襪 shader；但兩份 HTML 的格式與版本不同，不能僅以函式數量相同或片段相似，推論所有語意、常數及流程完全相同。

因此在恢復原始碼後，必須以 main blob `a9f6f100...` 重新建立 app-only function inventory，逐一核對幾何 profile、stocking shader、pull target、physics、collision、camera、短裙與 animation 的常數及分支。foundation 的行號、舊 blob 的行號、舊 `SILK_REF.md` 的結論只能用作索引，不得直接當成新 HTML 的已核實事實。若重新核對發現資料流或數值不同，必須同步更新後續以原始碼為依據的文件。

### 2.4 文件現況

本分支已按要求從 foundation 原樣複製下列三份文件，且保留 `docs/` 路徑：

- `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`
- `docs/NAMING_CONVENTIONS.md`
- `docs/SILK_REF.md`

並已建立空的 `docs/LAST_WORK_REPORT.md`、`docs/IMPLEMENT_DETAIL.md`。接著新增本文件 `docs/IMPLEMENT_PLAN.md`。其中複製的 `SILK_REF.md` 仍明確指向舊 HTML blob；在完成 §2.3 的重新核對前，不可把它標成已更新到 main HTML。

## 3. RTX 4060 的 D3D12 能力選擇原則

NVIDIA 的 RTX 4060 規格頁列有 Ada Lovelace、3,072 CUDA cores、8 GB GDDR6、第三代 RT cores、第四代 Tensor cores 及 DirectX 12 Ultimate 支援。這代表硬體具有多種可能的 D3D12 路徑，但不代表每一項功能都能改善本專案，也不代表程式可以不查詢 runtime／driver 就假定某個 feature tier。

正式啟動時應列舉 DXGI adapters，記錄 adapter description、VendorId、DeviceId、DedicatedVideoMemory、driver version；正式 RTX 4060 測試應確認選到 NVIDIA adapter，而不是 WARP、整合式 GPU 或其他 adapter。RTX 4060 的 NVIDIA 規格頁列有 DirectX 12 Ultimate；本專案正式 target profile 預期為 D3D_FEATURE_LEVEL_12_2。啟動時先以 D3D12_FEATURE_FEATURE_LEVELS 查詢 12_2、12_1、12_0，再以查到的最高層級呼叫 D3D12CreateDevice。Release／RTX4060 acceptance mode 必須要求 driver 明確回報 12_2；若未回報，顯示 adapter、driver、runtime 與查詢結果並判定目標驗收失敗。12_0／12_1 僅可供 bring-up、相容性除錯或 WARP regression 使用，不能標註為 RTX 4060 target pass。Microsoft 文件特別指出 runtime 不會從其他 capabilities 自行推論 12_2，driver 必須明確報告。若目標機器不具備要求的最低層級，必須顯示 adapter 與 HRESULT，不可靜默改用軟體 renderer 當作已符合 RTX 4060 要求。

每次建立 device 後，將 capability query 結果記錄到 log。至少查詢：

| 能力 | 查詢項目 | 本專案用途與取捨 |
|---|---|---|
| Feature Level | `D3D12_FEATURE_FEATURE_LEVELS` | RTX 4060 release target 要求 12_2；查詢最高受支援層級，12_0／12_1 僅供明確標記的 debug compatibility path。 |
| Shader Model | `D3D12_FEATURE_SHADER_MODEL` | 12_2 target 的基準為 Shader Model 6.5；啟動時 query 實際 shader model，只有在 driver 與 DXC 都支援時才選擇更高版本，debug compatibility path 可另編譯較低版本。 |
| Wave Operations | `D3D12_FEATURE_DATA_D3D12_OPTIONS1` | 查詢 `WaveOps`、`WaveLaneCountMin/Max`；只有 reduction／scan／lane 協作能降低工作量時才使用，不把 32 或 64 lane 寫死。 |
| Raytracing | `D3D12_FEATURE_DATA_D3D12_OPTIONS5` | 目前 HTML 是 raster + depth／coverage shadow，不需要為了使用 RT cores 而改寫成 DXR。 |
| VRS | `D3D12_FEATURE_DATA_D3D12_OPTIONS6` | 褲襪紋理是高頻細節，不可在該區域任意降低 shading rate；只有低頻背景／非關鍵區域經影像驗證後才考慮。 |
| Mesh Shader／Sampler Feedback | `D3D12_FEATURE_DATA_D3D12_OPTIONS7` | 靜態網格與材質組合尚不足以證明 mesh shader 優於 indexed draw；目前貼圖集固定且小，沒有 sampler-feedback streaming 需求。 |
| Enhanced Barriers | `D3D12_FEATURE_DATA_D3D12_OPTIONS12` | 只有在 OPTIONS12 回報支援時才可採用 enhanced barriers；Microsoft 文件指出此 capability 需要 Agility SDK 1.6+，未提供該 runtime 時該欄位會是 FALSE。第一版以傳統 resource barriers 作為可靠基線；若啟用 Agility SDK，另核對 SDK runtime／side-by-side package 與 executable-relative deployment。兩種路徑都必須正確表示 UAV、copy、vertex/index、shader-resource 與 present 狀態轉移。 |
| Root Signature | `D3D12_FEATURE_ROOT_SIGNATURE` | 以實際支援版本建立 root signature；避免不必要的 descriptor table／root parameter。 |

RTX 4060 的硬體規格不會自動證明目標作業系統、DirectX runtime 及顯示 driver 已開放所有 optional feature。各項功能均以 query 結果為準；不支援時採用已驗證的基礎路徑，並記錄原因。

### 3.1 哪些硬體資源值得用，哪些不應為使用而使用

- **CUDA cores / D3D12 shader ALUs**：布料 integration、projection、normal、材質與 raster work 直接由 compute／graphics shaders 使用，是本專案最主要的 GPU 執行單元。
- **Wave Operations**：適合同一 wave 內的 reduction、prefix／ballot 或小型協作；若演算法每 thread 已獨立且無 lane 間運算，使用 wave intrinsic 不一定更快。
- **RT cores / DXR**：目前原始效果由自訂 yarn depth／coverage shadow、radial collision 及 rasterization 產生。改成 ray tracing 會改變 filtering、遮蔽與時間成本，故不屬於第一輪等價移植。
- **Mesh Shader**：目前 body／hosiery／skirt 以固定 indexed mesh 及少量 draw ranges 為主。先 benchmark vertex/index pipeline；若之後有可見度剔除或大量 meshlet 工作，再比較 mesh shader。
- **VRS**：可降低部分像素 shading 成本，但會直接降低細紗／針織紋理解析度，主要視覺目標恰好是高頻材質，所以預設不用於絲襪。
- **Sampler Feedback**：目前 texture 集合有限、固定且不需 residency streaming；除非未來資產規模改變，現階段無實際效益。
- **Tensor cores**：本專案沒有 matrix-heavy ML inference／training 工作；不應把 fabric shader 改造成不相干的 ML workload 來宣稱使用 Tensor cores。
- **Async Compute**：只有在 compute work 與 graphics work 有真正可重疊、且不讀取同一 substep 尚未完成資料時才建立獨立 compute queue。絲襪 patch／裙布更新會在同一 frame 供後續 draw 使用，初版應先在同一 direct queue 保持順序。
- **多執行緒 command recording**：D3D12 可讓不同 CPU threads 記錄不同 command lists，但本場景 draw 數量不大；先量測 CPU submission cost。只在 command recording 成為瓶頸時，才按獨立 pass 分派 command allocator/list，不應把一個很短的 draw list 拆成大量工作。

## 4. 目標程式架構與資料責任

先恢復 foundation 的 C module 邊界，再把 D3D11 renderer implementation 換成 D3D12 implementation。現階段不建議大規模重命名或合併模組；必須先保留可測試基線。

| 模組 | D3D12 目標責任 |
|---|---|
| `main.c` | 保留 Win32 entry point，初始化 app、回報最上層錯誤、執行與結束。 |
| `win32_app.c` | window／message pump、DPI／resize、pointer capture、keyboard、QPC clock、右鍵 pan／左鍵 pull 輸入。 |
| `geometry.c` | profile／Hermite、body／leg／briefs／skirt rest geometry、UV／index／bounds。 |
| `stitch.c` | rise stitch representatives、adjacency、chart copies、joined normals。 |
| `skirt.c` | skirt sparse solver、link graph、contact hull、render-to-simulation mapping、flush。 |
| `wool.c` | 固定預設 skirt wool tile 生成；初始化一次，不在每 frame 重建。 |
| `jobs.c` | CPU worker pool，負責互不依賴的初始化任務及可能的 CPU preparation。 |
| `resources.c` | WIC texture load、runtime path、texture metadata；不得把工作目錄當成唯一資產路徑。 |
| `renderer.c` | DXGI adapter／device／queues／swapchain／descriptor heaps／frame resources／fences／PSO／root signatures／resource lifetime。 |
| `renderer_draw.c` | command recording、compute dispatch、barriers、render passes、present、GPU timestamp。 |
| `renderer_pick.c` | NDC ray、nearest hit／blocker、barycentric mapping、drag plane；與實際變形表面同步。 |
| `shaders/*.hlsl` | HLSL 6.x shader source，入口與 C 命名遵守 `NAMING_CONVENTIONS.md`。 |
| `tools/shadercheck.c` | 驗證 build-produced DXIL／shader reflection／C-HLSL layout，並報告編譯階段與 shader entry。 |

專案自有 C functions 使用 `silk_<module>_<verb>_<object>`；型別使用 `SilkPascalCase`；變數、參數、結構成員使用 `lower_snake_case`；HLSL 函式、變數及資源同樣使用 `lower_snake_case`。Windows、DXGI、D3D12、HLSL semantic 與系統 API 名稱保留原樣。所有 C 原始碼使用 Tab 縮排及 Allman braces，並以 foundation 的 `.clang-format` 作為機器格式化基線。命名或排版提交不得混入 solver、resource layout 或數學公式修改。

## 5. 建置、shader 與獨立部署流程

### 5.1 Build pipeline

唯一正式 build entry 為：

~~~sh
bash scripts/build.sh release
bash scripts/build.sh verify
bash scripts/build.sh clean
~~~

`scripts/build.sh` 先驗證 `MSYSTEM=UCRT64`、`gcc`、`make`、`objdump` 與 target triple；再呼叫 Makefile。D3D12 新增建置依賴前，必須明確檢查 DXC executable 版本、D3D12 headers/import libraries 及必要的 MinGW UCRT 套件，錯誤訊息要指出缺失的工具／版本。不得讓 release mode 靜默跳過 shader compilation。

原 D3D11 的 `.cso` 是舊 shader pipeline 產物，不能把它直接當成本專案的 SM6 DXIL。D3D12 shader source 以 DXC build-time 編譯為 DXIL，runtime 只讀取編譯後的 binary。對每一個 entry point 以 `*_6_5` 作為 12_2 target baseline，執行指定 profile、`-E`、`-T`、`-Fo`；compiler stdout／stderr 必須保存，compile 失敗時顯示 source file、entry point、profile 及錯誤行號。測試階段另執行 DXIL validation／reflection check。

建置產物結構固定為：

~~~text
dist/
    silk_native.exe
    shader/
        *.dxil
    textures/
        skin_dermis.jpg
        skin_grain.png
        skin_photo.png
~~~

執行時先以 `GetModuleFileNameW` 取得 executable directory，再以該目錄組合 `shader/` 與 `textures/` 的絕對路徑；不可依賴使用者從哪個 current working directory 啟動。正常 runtime 不載入 DXC DLL、不編譯 HLSL、不要求 MSYS2 PATH。系統提供的 D3D12／DXGI／WIC DLL 屬於 Windows runtime，不等同 MSYS2 runtime dependency。

### 5.2 shader entry 清單

第一輪依 foundation 的現有 shader entrypoint 保留功能邊界，再依 D3D12 新資源／PSO 結構作必要調整：

| 功能 | Entry point |
|---|---|
| Solid | `solid_vs_main`、`solid_ps_main` |
| Stocking | `stocking_vs_main`、`stocking_ps_main` |
| Stocking compute | `cloth_cs_main`、`cloth_faces_cs_main`、`cloth_projection_cs_main` |
| Skirt | `skirt_vs_main`、`skirt_ps_main` |
| Skirt pile | `skirt_pile_vs_main`、`skirt_pile_ps_main` |
| Skirt hem／waistband | `skirt_hem_ps_main`、`skirt_waistband_ps_main` |

總數為 13 個 entry points。可為 D3D12 建立不同 shader source／entrypoint，但不得因檔案拆分而遺漏 pass；C 端 PSO 建立表、DXC 編譯表、shader validation、測試與 build dependency 必須同步更新。Root signature、descriptor register、constant buffer offset、vertex semantic 與 structured-buffer stride 都是 ABI，必須有程式化 layout validation，不可只靠命名一致判定相容。

## 6. D3D12 renderer 與 resource lifetime

### 6.1 初始化流程

依序建立，任何步驟失敗都回報具名階段並安全釋放已成功建立的資源：

1. 取得 executable directory，驗證 `shader/`、`textures/` 及所需 binary 存在。
2. 建立 DXGI factory，列舉 adapters，記錄 adapter／driver／memory。
3. 執行 feature-level 與 options query；正式模式要求硬體 adapter，debug 測試模式才允許明確指定 WARP。
4. 建立 D3D12 device；啟用 debug layer（若安裝），建立 info queue filter、DRED 設定與 device-removal diagnostics。
5. 建立 direct queue、fence、event；若未來量測證明必要，再建立 copy／compute queue。所有 queue 間交接需有 fence signal/wait。
6. 建立 HWND swapchain、RTV heap、back buffers、depth-stencil resource、viewport／scissor。
7. 建立 root signatures、PSO、shader-visible CBV/SRV/UAV heaps、sampler heap。
8. 建立 static geometry、index buffers、particle buffers、texture upload resources 及 per-frame resources。
9. 建立 command allocators／command lists；執行初始 resource uploads、GPU compute initialization 與 skirt pre-simulation。
10. 完成 resource state／fence 檢查後才進入 message loop。

### 6.2 Frame ring 與同步

使用 2 或 3 個 frame contexts，最後數量由 GPU latency、記憶體及實測決定。每個 frame context 分別保存 command allocator、descriptor subrange、constant upload region、transient upload region、fence value。重用 allocator／upload region 前，必須等待該 frame 對應 fence 已完成；不能只看 CPU frame counter 就覆寫 GPU 尚未讀完的資料。

同一 substep 的 compute→compute、compute→vertex shader、copy→shader、render-target→present 等相依，均以明確 resource state transition 或 UAV barrier 表示。若兩次 UAV dispatch 對同一 resource 有 write-after-write／write-after-read dependency，需在 consumer 前建立正確 UAV ordering；不得假設 D3D11 immediate context 的隱式序列化在 D3D12 仍存在。

### 6.3 Heap 與 buffer 更新

- 不變的 profile、index、rest geometry、stitch graph 及靜態材質 tile，建立在 DEFAULT heap；透過 UPLOAD staging copy 一次上傳。
- CPU 每 frame 更新的少量 constants，使用每 frame UPLOAD ring，CBV GPU address 依 256-byte alignment 配置。
- GPU compute 輸出的粒子／動態 vertex data 優先留在 DEFAULT heap，避免每 frame readback 再 upload。
- 若 CPU skirt solver 是當前權威 solver，先比較 UPLOAD-heap vertex buffer 直接供 GPU draw 與 DEFAULT-heap + copy staging 的成本；不可只因 DEFAULT heap 常被稱為高速記憶體就忽略額外 copy 與 synchronization。
- texture row pitch／placement alignment 使用 `GetCopyableFootprints` 計算；不可假設每列 pitch 等於 width × bytes-per-pixel。
- READBACK heap 僅用於測試、錯誤診斷、GPU timestamp／少量 profiling；不得每 frame 把整份 cloth state 讀回 CPU。
- buffer 記錄 capacity、valid count、stride、format、state、owner、last fence；超容量擴充走明確重建流程，不允許 runtime buffer overflow。

### 6.4 GPU memory 基線

foundation 的兩腿 stocking grid 各為 U=128、V=140；每腿 vertex count：

$$
(128+1)(140+1)=18,189
$$

兩腿總數：

$$
N_p=2(129)(141)=36,378
$$

`SilkParticle` 由 3 個 float4 組成，stride=48 bytes。因此單份 particle state 為：

$$
36,378\times48=1,746,144\ \text{bytes}\approx1.665\ \text{MiB}
$$

Source／destination ping-pong 至少需要兩份，即 3,492,288 bytes（約 3.33 MiB），未包含 stitch graph、faces、render vertices、normals、stretch、descriptor、shadow map、texture、frame upload 及 swapchain。此大小不構成 8 GB VRAM 的壓力；更應注意 dispatch、memory traffic、barriers、透明 fill-rate 與高解析 shadow sampling，而不是為了「減少幾 MiB」犧牲演算法或紋理品質。

C 結構與 HLSL 結構都必須驗證 size、stride、offset、alignment；使用 `_Static_assert` 驗證 C ABI，shader reflection 驗證 DXIL resource／constant-buffer layout。不得假定 C struct packing 與 HLSL cbuffer packing 自然相同。

## 7. 按照原始執行流程重建場景

### 7.1 Geometry dependency order

初始化不可任意重排：

1. 讀取固定 profile／landmark，建立 Hermite slope／lookup data。
2. 建立 arch offsets、body／leg rest surfaces、skin textures 與 body vertex/index data。
3. 建立兩腿 stockings、兩張 UV charts、rise bridge、stitch representatives、adjacency、chart copies、rest wale、rise weave、joined normals。
4. 建立 pelvic saddle、opaque briefs；這些 surface 是 skirt collision support 的輸入，不得以單一 skin shell 取代。
5. 從 legs／briefs triangles 建立 radial collider、dressHull base support、liners 與 hanging field。
6. 建立預設 fitted skirt geometry、pile shell、hem facing、waistband 與 skirt render-to-simulation map。
7. 建立 skirt solver nodes／links，執行 208 個 `1/90 s` gravity pre-steps，將結果保存為 calm pose。
8. 建立 GPU resources、shadow maps、pick structures 與 frame resources。

對互不依賴的 profile／texture／個別 mesh construction 可以使用 CPU worker pool；briefs、dressHull、skirt 等依賴前置 mesh 的步驟必須等待其資料完成。Worker 只能寫入各自擁有的 output range；共享 vertex、stitch representative 或 hull contact 不可無鎖並行寫入。

### 7.2 必須保留的 geometry 數學

腿部與骨盆輪廓不是一般 primitive model。profile 由 landmarks、shape-preserving tangent limiter 與 cubic Hermite evaluation 形成。對相鄰 secant slope 異號或其中之一為零的節點，內部 tangent 設為零；否則使用 weighted harmonic mean。若以 lookup table、SIMD 或 GPU evaluation 取代 CPU function，必須對 landmarks、端點、極值、saddle／seam 高度及所有 mesh sample 做結果比對。

Stocking／rise topology 需分清三個概念：

- render vertex：保存 UV、rest position、normal、yarn direction 等顯示資料；
- stitch representative：跨兩腿 UV charts 的物理共享節點；
- chart copies：同一 stitch 在不同 UV chart 的 vertex copies，更新位置及 joined normal 時必須同步。

不能只以 index welding 合併 UV，也不能只合併 normal 卻讓物理位置分離。法線應以 incident triangles 未正規化 cross products 累加後再 normalize，保留 area weighting。

### 7.3 預設短裙必須保留的幾何及物理接口

短裙 render grid 為 576 columns ×36 rows，即 21,349 vertices；simulation grid 約為 162 columns ×19 rows，即 3,078 nodes。Render vertex 以四個 simulation nodes 的 bilinear weights 重建位置。低解析度 solver 不是把高解析 render mesh 直接當粒子。

`dressHull` 不只是 skirt bounding volume。它在高度與 azimuth 上保存基礎 radial support、brief／stocking liners、hanging field 及每個 fixed substep 的 transient contact。sample 用於裙面支撐與碰撞；deposit 只累積本步絲襪受拉所產生的 contact。兩者必須分離。

skirt mesh 的 phase warp、pleat fold、gutter、layer spacing、hem、waist fitting 與 body-support interaction 都是 default skirt appearance 的一部分。不可只生成 18 條 sine folds 或以一個 cone 代替。若為 GPU vertex shader 將 fittedPleat 函式化，需保持 input u/v、phase、waist support、hanging support 與 seam output 等價。

## 8. 每個 frame 與 fixed substep 的正確資料流

### 8.1 Display frame

每個顯示 frame 的大致執行順序：

1. Win32 message pump；若視窗最小化／不可見，可依既有 idle policy 停止不必要的 render，但不可累積無界 dt。
2. 以 QPC 取得 display dt，限制異常長時間間隔；處理 camera input、keyboard input 與 pointer capture 狀態。
3. 更新 camera yaw／pitch／focus／orthographic lens。
4. 更新非 tear load response／reflex pose；若 pose 改變，需同步 skin、stocking rest／collider center 與 bounds。
5. 將 display dt 累加到 fixed-step accumulator。
6. 執行零個或多個 fixed substeps。
7. substeps 完成後，對 dirty skirt state 執行一次 flush；對 dirty normals／bounds／shadow 更新一次。
8. 依 pass 順序建立 command list：compute、depth/shadow、opaque、transparent stocking、skirt/pile/hem/waistband、present。
9. Execute command lists，signal frame fence；不等待 GPU 完成後才開始下一個 CPU frame，除非 resize／shutdown／必要資源重建。

原始 HTML 用 `Δt=1/90 s`；display frame dt 與 simulation dt 不相同。固定步長可避免物理結果隨顯示刷新率直接變化。不得為了 120/144 Hz 顯示而把物理步長改成 `1/120` 或 `1/144`，除非重新核實整個動態 response。

### 8.2 同一 fixed substep 的跨衣物相依

必須保留的核心順序：

1. 清除本 step 的 transient dressHull contact。
2. 更新 stocking patch／rise patch 的 state、own／peer collision、face-interior correction。
3. 將本 step 最新絲襪位置按原條件 deposit 到 dressHull contact。
4. skirt solver 讀取剛才同一 substep 的 hull contact，更新 Verlet state、constraints、pin、radial collision。
5. 更新 accumulator，進入下一個 fixed step。

可表示為：

$$
H_n\leftarrow0
$$

$$
S_n=F_{\mathrm{stocking}}(S_{n-1},\Delta t,\mathrm{input})
$$

$$
H_n=\operatorname{deposit}(H_n,S_n)
$$

$$
D_n=F_{\mathrm{skirt}}(D_{n-1},H_n,\Delta t,\mathrm{wind},\mathrm{pin})
$$

其中 `S` 是絲襪狀態，`H` 是裙布 hull 的本步 contact field，`D` 是 skirt solver state。把 `F_skirt` 移到 deposit 之前會讀到舊 H；把兩個 solver 任意放到不同 queue 但不建立 fence dependency 也會讀到未完成資料。

### 8.3 CPU/GPU authority 與資料同步政策

首版採取「每一類 state 只有一個 authoritative owner」，且不可忽略 GPU stocking 與 CPU skirt 之間的跨裝置資料成本：

- Stocking particle／patch：正式運行路徑由 GPU compute 持有權威 state，C 保存命中、patch metadata、scene／resource metadata；不要每個 node readback。
- Skirt solver：先保留 CPU reference solver 作為數值 oracle，完成原始 deposit 規則與順序的驗證。若在診斷模式中讓 GPU stocking 餵給 CPU skirt，必須讀回精確的 compact contact field，並將同步 readback 成本明確計入；不可用舊 drag-line proxy 假裝等價。
- 效能目標路徑應評估 GPU stocking → GPU dressHull deposit → GPU skirt 的同 queue／明確 fence dependency，避免整份 particle state readback。若 constraint dependency DAG 的 dispatch/barrier 成本過高，保留 CPU solver 作 reference，並實測 CPU／GPU contact 交接是否仍可接受；沒有可驗證的 exact same-substep 資料流前，不宣稱完成裙布互動移植。
- Static geometry／profile／topology：CPU 建立一次，上傳至 GPU；除非證明 GPU generation 更快且結果可驗證，否則不重寫已有的固定輸入函式。
- Render geometry：由 GPU compute 產生的動態 position／normal／stretch 留在 GPU，直接供 vertex shader 使用；CPU 不應為了 log 每 frame 把它們整份讀回。
- CPU picking 若使用變形 mesh，需要能讀取當前可見位置或使用不阻塞的 GPU picking path；不可繼續以 stale rest mesh hit 卻聲稱命中的是目前畫面。

## 9. Stocking compute：保留公式與合法平行化

### 9.1 拉扯 patch 的數學定義

一般 leg patch 依命中 UV 建立橢圓支撐範圍。每個候選節點的 normalized distance 為 `d_i`；僅 `d_i<1` 納入：

$$
w_i=(1-d_i)^{2.35},\qquad
w_{L,i}=(1-d_i)^{1.35}
$$

其中第一個是位移影響權重，第二個是 load weight。rise patch 不可簡化成命中腿的 UV rectangle；它必須以共享 stitch representative 為節點，沿 adjacency graph BFS，更新完再複製到所有 UV chart copies。

原始 pull target：

$$
L_{\mathrm{pull}}=0.29+0.56(0.65)+120(0.0022)=0.918
$$

這是 model-space 的目標限制尺度，不是公尺，也不是 tear threshold。專案移除 tear branch 後，`tension` 可以繼續作為 strain／visual response 輸入；不得在 tension 達 1 時呼叫 tear、rip sound 或 release 來截斷拉扯。數值防護只應防止 NaN／Infinity 或超出 solver 可處理範圍，不可暗中恢復原 tear 行為。

每個 patch node 的 spring／neighbor coupling 需保留 node weights、adjacency、held/release 狀態與 rise 特殊分支。拉扯後仍需執行 rest-normal half-space restriction、own radial collider、符合高度條件的 peer collider；普通 leg patch 還需 face-interior correction。

### 9.2 Face-interior correction 的執行順序

原始一般 patch 每個 quad 會檢查五個 samples：AB edge midpoint、AC edge midpoint、AD diagonal midpoint、ABD centroid、ACD centroid。每個 sample 穿入 peer collider 時，將 correction 分配回該 sample 所屬 vertices；同一輪後面的 sample 會讀到前面修改過的位置。最多三輪，若該輪沒有 correction 就 early exit；每輪末重新作 node projection。

這是 serial in-place algorithm，不是五個 sample 同時讀取 snapshot 的 Jacobi update。D3D11 foundation 已採 wavefront／dependency-preserving correction 的 GPU 實作方向；D3D12 port 必須先讀懂該 HLSL 的 touched flags、wave key、UAV synchronization、最後一輪 velocity clamp 與 seam column 行為，再決定是否只移植資源／barrier layer。不可將一整個 face correction 改成無同步的全域 parallel writes。

### 9.3 Compute dispatch 基線

對 36,378 個 particles，以 `numthreads(64,1,1)` 時：

$$
G=\left\lceil\frac{36,378}{64}\right\rceil=569
$$

最後一個 group 的越界 threads 必須先檢查 particle index。source／destination particle buffers 使用 ping-pong；每輪由一個 thread 擁有一個輸出 particle，鄰點只讀上一階段的 source state。C 不得在 dispatch 尚未完成時 map、release 或改寫該資源。

D3D12 中每個 compute stage 的 input/output resource state、UAV barrier、ping-pong index 及 fence 都由 renderer 顯式持有。原本 D3D11 context 中隱含的 ordering 不會自動移植到 D3D12。WaveOps 可以用於局部 reduction，但 dispatch 的正確性不可依賴未 query 的 lane count 或 wave 排列。

## 10. Skirt solver：先恢復語意，再決定 GPU 化

### 10.1 必須保留的 Verlet 與 PBD

原始 skirt particle position update：

$$
p_{n+1}=p_n+D(p_n-p_{n-1})+a_n(\Delta t)^2
$$

$$
D=\exp(-\gamma\Delta t)
$$

其中加速度 `a_n` 包含 gravity、rest memory、calm pose、風壓／drag／lift、stocking pull 等項。constraint 端點 a、b 的位置差 `d=p_b-p_a`、長度 `ℓ`、rest length `ℓ₀`、mobility `m_a,m_b` 與 stiffness `k`，position correction：

$$
c=\frac{\ell-\ell_0}{\ell}\frac{k}{m_a+m_b}
$$

$$
p_a\leftarrow p_a+m_a c d,\qquad p_b\leftarrow p_b-m_b c d
$$

若 `ℓ≤10⁻⁶` 或 `m_a+m_b=0`，該 link 不更新。每 fixed step 三輪；偶數輪正向、奇數輪反向。link 集合包含 circumference neighbor、2-hop、pleat-memory、vertical、diagonal shear、2-hop bend。只保留 horizontal／vertical nearest-neighbor 會改變布料 response。

### 10.2 可以精確平行的候選：constraint dependency graph

原始 in-place PBD 不是所有 links 都互相依賴。若兩條 link 沒有共享 endpoint，且 correction 只寫回各自 endpoints，兩次 position correction 讀寫互不重疊，兩者交換次序不改變結果。若共享 endpoint，則必須保留原始 link index 的先後次序。

令 link `e_i` 的兩端集合為 `V_i`。建立 dependency DAG：

$$
e_i\rightarrow e_j
\quad\text{當且僅當}\quad
i<j\ \land\ V_i\cap V_j\ne\varnothing
$$

對 DAG 做 topological levelization；同一 level 中的 links 不能有共享 endpoint，可以並行處理。不同 level 之間必須有 GPU global ordering（獨立 dispatch 加 UAV barrier，或其他經驗證的全域同步方案）。此排程保留所有有資料依賴的原始先後關係；無共享 endpoint 的 links 因為互不讀寫相同位置，才允許重排。

但「數學上可並行」不代表「GPU 一定更快」。若 level 數量過多，dispatch + barrier overhead 可能高於 CPU／單群組 solver。必須量測每一步 level count、每次 dispatch 時間、active link 數、GPU occupancy、總 solver latency；若無效益，保留 CPU solver。禁止直接把全部 links 改成 Jacobi snapshot solver，因為那會同時改變所有共享節點的更新時序。

### 10.3 現有 Native 與 HTML 的已知差異

foundation 的 Native skirt contact 曾以少量 drag-line samples 近似 contact；HTML 是每個 fixed substep 清空 contact，從當步絲襪狀態 deposit，再讓 skirt solver 立即讀取。這是影響短裙受拉支撐的資料來源差異，應優先補正，不能把畫面相似當成數學等價。

另需逐項核對：
- Native skirt 是否保留原 HTML 的 208 pre-steps、1/90 fixed step、rest memory、wind envelope、link insertion order、三輪 forward/reverse PBD、pin、collision 與 six-round panel separation。
- Native stocking stretch 目前的鄰接方向最大長度比，與 HTML 的 tangent-frame area ratio、axial ratio、anchor load 計算不是同一數學量；須在相同 geometry／patch 狀態下比較 `e` 的值及 shader coverage，必要時調整 Native metric。
- Native 已有的 stocking compute／face correction 須以每 fixed step 的 positions、velocities、contact、stretch、joined normals 作 reference comparison，不可以 WARP shader 能 dispatch 就當成與 HTML 等價。
- 原始 HTML 的 load-driven reflex／leg pose response 不是 tear 專屬功能；應保留正常拉力下的 pose response，僅刪除 tear pulse／rip branch。

## 11. D3D12 render pipeline 與材質

### 11.1 Render pass 次序與透明褲襪

先保持可核對的 pass 分組：

1. depth／yarn shadow pass（若當前材質需要）。
2. opaque body／skin。
3. opaque inner briefs。
4. opaque skirt、必要的 pile／hem／waistband geometry。
5. transparent stockings：依 yaw 判斷 far leg first，再 draw near leg。
6. present。

透明絲襪原始狀態為 DoubleSide、alpha blend、depth test 啟用、depth write disabled。每腿依原始 renderer 語意先提交 back-face，再 front-face；兩腿再依 camera yaw 遠近排序。這只是 object／leg order 與 per-leg two-sided pass，不是 per-triangle sort 或 order-independent transparency。不能把它改成一般 opaque depth-write，亦不能只畫一次而未驗證背面法線及光照。

### 11.2 120D 黑絲襪 coverage

HTML shader 的基礎 coverage：

$$
b=0.246+0.0060d
$$

專案固定 `d=120`：

$$
b=0.246+0.0060(120)=0.966
$$

視角補償：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|N\cdot V|^{0.71})}
$$

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,\operatorname{clamp}(e,0,5)}
$$

Plain stocking 的 thin-sheet coverage：

$$
\rho_s=1-(1-\operatorname{clamp}(\tilde\rho,0.001,0.992))^{r(e)}
$$

另保留 stretched-knit contribution、wale／course tangent frame、高光、grazing／rim response 及影像 footprint attenuation。黑色染料依 HTML 的黑色 dye channel，不得只以單色黑 RGB 加透明度替換整個 shader。120D 的 0.966 是 base parameter，不是最後 fragment alpha；最後 coverage 還受到 view angle、knit detail、stretch、integrity（本專案固定 intact）及 blend policy 影響。

原始 knit detail 使用 UV frequency 約 `(242,660)`，以 `fwidth`／screen-space footprint attenuation 降低遠距高頻訊號，抑制 aliasing／moiré。D3D12 HLSL 對應為 pixel shader derivatives；不可在 vertex shader 用不等價的常數尺度代替。拉伸的 coverage、rib emphasis 與 yarn reflection 必須讀取同一套已驗證的 stretch descriptor。

### 11.3 移除 damage path 但保留 intact yarn shadow

本專案無 tear／hole，因此可把完整布料狀態固定為 intact，移除 opening、fray、tear lip、tear relief、mask mutation、repair 及相應 dirty flags。若完整 yarn shadow 仍用 integrity texture 表示，可用固定全覆蓋資料或等價 shader constant，省去 1024×1536 可寫入 damage mask 的 CPU/GPU 管線。

但 shadow pass 還包含完整紗線的 depth／coverage；它會讓皮膚 shader 呈現完整絲襪的 yarn occlusion。不可因刪除 damage RGB channel 而把整個 yarn shadow 刪掉。shadow 更新應由 cloth position／normal version、light direction、camera／light projection、材質常數等真正影響輸出的項目控制；未變時不重新繪製。

## 12. 相機、Picking 與使用者輸入

### 12.1 Orthographic camera 與 RMB pan

正交 camera 的視野高度為 `H_view`，viewport pixel height 為 `H_px`。每 pixel 對應的 world-space 位移：

$$
s_x=\frac{H_{\mathrm{view}}}{H_{\mathrm{px}}}\Delta x,\qquad
s_y=\frac{H_{\mathrm{view}}}{H_{\mathrm{px}}}\Delta y
$$

令 camera world-space 的單位 screen-right、screen-up 為 `R_c`、`U_c`，則 focus 更新：

$$
\Delta F=-s_xR_c+s_yU_c
$$

其中 pointer y 向下為正；若實際座標投影採相反 convention，須由操作測試調整符號，但不能換成 world X/Y。zoom 改變時 `H_view` 也會改變，所以同樣 pixel drag 必須對應不同 world displacement。Pan 只改變 camera focus，不可偷改 model transform 或 garment rest geometry。

yaw 建議先 normalize 到有限範圍以避免浮點精度隨無限圈數下降，但不得對使用者施加有限 yaw clamp。pitch 以穩定 camera basis／quaternion 計算，靠近 pole 時維持可用的 screen-right fallback，避免 `world_up × forward` 接近零而產生 NaN。視覺上應可接近垂直觀察；若採 ±89.9° 安全界限，須確認不影響主要操作感及 pan basis。

### 12.2 Close-up、zoom 與 picking 必須共用同一投影狀態

提高 zoom factor 時，必須同時更新 orthographic projection、viewport、near/far bounds、frustum、ray generation 與任何 pick acceleration structure。不能只縮小 view height，卻讓 picking 使用上一 frame 的 inverse projection 或讓模型被 near plane 剪掉。

近距離驗收以能清楚辨識 120D knit／wale/course 細節為準，不以無限放大作目標；過近時須避免 near-plane clipping、浮點 depth 精度惡化、camera focus 脫離可見 cloth、透明面排序異常。若高頻紋理仍不清楚，先檢查 shader footprint、mip／anisotropic sampling、render resolution 與 texture filtering，不能單純增加 geometry density。

### 12.3 Picking 與拖曳表面

HTML 的 hit 順序具有 blocker 語意：前方 skin／briefs 不可讓 ray 穿透後抓到後方 stocking；stocking hit 需要 triangle index、UV、barycentric weights、local/world hit point 及 owner leg。drag plane 在 begin 時用 camera direction 與 hit point 建立，整次 pointer drag 保持同一平面；pointer ray 與平面相交後才轉為 local displacement。

foundation Native 的 picking／live geometry path 必須再次核對：若 ray test 仍用 rest vertices，或 bounds 沒有涵蓋 GPU deformation，就可能顯示 mesh 在 A 處、實際 hit 卻在 B 處。候選方案為 CPU 可用的 conservative BVH／refit，或非同步 GPU ID／depth picking；每一種都需保留 nearest hit、blocker、UV、barycentric、surface owner 及 frame-state 對齊。禁止每次 pointer move 同步 readback 全部 vertex buffer。

## 13. Error handling、diagnostics 與資源生命週期

錯誤處理應在模組邊界提供一致診斷，而非只在最上層顯示「初始化失敗」。至少包含：

- Win32：API 名稱、`GetLastError()`、視窗大小／DPI／adapter 狀態。
- DXGI／D3D12：操作階段、HRESULT、adapter description、feature query 結果、device removal reason。
- Debug layer／InfoQueue：保存 severity、message ID、description；開發版啟用 GPU-based validation，必要時啟用 DRED breadcrumbs／page-fault diagnostics。
- Shader：source path、entry point、target profile、DXC version、compiler log、DXIL validation failure。
- Resource：名稱、size、stride、format、heap type、resource state、descriptor slot、last-use fence。
- Fence／queue：signal、wait、timeout、device removed、command allocator 尚未完成重用等錯誤。
- Asset：絕對執行檔相對路徑、缺失檔名、WIC decode HRESULT、texture dimensions／format。
- Partial initialization：每個 owner 只釋放已建立資源；COM interface 設為 NULL 後再 release；同一資源不允許多重 owner 無規則釋放。

Release build 仍保留可理解的錯誤訊息；debug layer 不應成為正式包的必要 DLL。device lost／removed 後不得繼續使用失效 queue、fence 或 descriptor。若嘗試 recovery，必須重建 device-dependent resources；無法 recovery 時明確退出並留存診斷。

## 14. 分階段實作與驗收關卡

### Phase 0 — 恢復可重現基線

恢復 foundation 的原始碼、build、shader、texture、test、tool 與 clang-format；在 UCRT64 執行既有 D3D11 build／tests／WARP regression。更新或核對最新的 `LAST_WORK_REPORT.md`，確認舊報告與 commit 狀態一致。

**Gate：** 能在乾淨 UCRT64 terminal 重建 executable／package；沒有 MSYS2 runtime DLL imports；D3D11 regression 全通過；產物在非 MSYS2 路徑啟動，能從 executable sibling folders 讀取 shader／textures。

### Phase 1 — 重核 main HTML 行為基準

以 main 的 HTML blob `a9f6f100...` 重新建立 source inventory；補做 app functions 的語意 diff 與新行號索引。逐一核對 `SILK_REF.md` 所記錄的 profile、mesh topology、120D override、pull limit、cloth physics、collider、skirt solver、camera、shader、shadow 與 frame order。將舊 foundation 差異列成獨立表，更新所有已被新來源推翻的舊分析。

**Gate：** 每項需要移植的功能都有 main HTML source location、輸入／輸出 state、公式或明確流程、數值常數、degenerate fallback、與 D3D11 current implementation 的差異。無法確認的項目標為未驗證，不猜測。

### Phase 2 — D3D12 device／build skeleton

建立 DXGI adapter query、feature capability log、device、direct queue、fence、swapchain、RTV／DSV heaps、root signature、minimal PSO、present loop。先只繪製已驗證的簡單 opaque geometry，不同時搬入整套 cloth solver。新增 DXC build-time compile 與 DXIL reflection/validation，正式 runtime 只載入 DXIL。

**Gate：** 以 UCRT64 build 成功；在 RTX 4060 查到預期 adapter、D3D_FEATURE_LEVEL_12_2、shader model、optional feature；debug layer 無 critical errors；package 可獨立執行；WARP／12_0 compatibility 測試另行標記，不可充作 RTX 4060 驗收。

### Phase 3 — D3D12 resource／frame infrastructure

建立 frame ring、per-frame allocator／command list、descriptor allocator、upload ring、default heaps、texture upload、resource state tracking、UAV barriers、fences、timestamp query。重點先驗證 resource lifetime 與 resize／shutdown，不做尚未需要的多 queue／async compute。

**Gate：** debug layer／GBV 無 resource-state、descriptor、lifetime、UAV hazard errors；反覆 resize、minimize、restore、device shutdown／reinitialization 測試不洩漏、不死鎖。

### Phase 4 — Graphics shader／render pass 移植

搬移 solid、skin、stocking、skirt、pile、hem、waistband shader；建立匹配的 root signature、PSO、vertex/index layout、sampler、blend、depth-stencil、rasterizer state。先以靜態 pose 核對幾何、材質、雙面透明與 shadow，暫不引入 GPU simulation 的額外變數。

**Gate：** 多 yaw／pitch、近距離／遠距離、兩腿重疊及裙擺接觸畫面與 reference comparison 通過；透明遠腿先畫／近腿後畫，back/front pass 正確；沒有用單一 opaque shader 取代原材質。

### Phase 5 — Stocking GPU compute 與完整 drag

先移植粒子資料布局、normal／strain attributes、patch metadata、rise graph、integration、face correction 與 projection。保留 ping-pong、每個 substep 的 barrier 與既有 D3D11 的 face wavefront dependency。實作 no-tear pull policy；保留正常 tension／pose response。逐步把 shadow coverage／normal dirty update 接回 GPU render。

**Gate：** CPU reference 與 D3D12 compute 在每一個 fixed step 比較位置、速度、stretch、stitch copies、joined normals、collider projection、face correction sample；不同拖曳方向、腿部交界、接近裙擺與 release settling 都通過。差異超出預先定義 tolerance 時不可進下一階段。

### Phase 6 — Skirt same-substep coupling 與 solver 選擇

先將 HTML 的 `clear → stocking physics/deposit → skirt step` 時序重建到 Native，消除舊 drag-line proxy 和 HTML contact 的差異。先以 CPU skirt solver 對照，確認 contact field、Verlet、links、pin、collision、panel separation、flush 都正確。之後量測 dependency-DAG GPU solver；只有在 per-step 數值保持與 CPU reference 等價、且 RTX 4060 實測更快時才取代 CPU solver。

**Gate：** 每個 substep contact field 對照一致；三輪 PBD／link dependency order 等價；skirt hit、hem mapping、stocking pull 及多 substeps／display frame 的順序一致。若 GPU DAG dispatch 不減少總 frame cost，則保留 CPU solver，不把「更多 compute dispatch」當優化。

### Phase 7 — Camera／picking／asset／UX

實作可自由 yaw／pitch、右鍵 screen-basis pan、zoom anchor、近距離 texture inspection、live mesh picking、nearest blocker 與 lost capture／window blur cleanup。移除 background music、settings／material controls、tear／hole／repair、hand model；材質與 skirt 款式設為固定 config。

**Gate：** RMB pan 方向與縮放尺度正確；yaw 長時間旋轉不失精度；高低 pitch 不出現 NaN／翻轉；近距離不被 clip；視覺 hit 與實際 drag anchor 對齊；禁止功能在 UI、audio、shader 與 C state 中都沒有殘留可達分支。

### Phase 8 — RTX 4060 profiling 與優化

按 CPU／GPU pass 分別量測，不先假設瓶頸。使用 D3D12 timestamp queries 量 compute、shadow、opaque、transparent、post／present GPU time；使用 QPC 量 CPU update、command recording、submission、wait；以 PIX GPU captures／timing 驗證 pipeline stalls、barriers、memory pressure、descriptor churn、overdraw、texture fetch 與 shader occupancy。

只接受同一場景、同一解析度、同一 camera／simulation trajectory、同一 VSync／frame cap 條件下可重複的改善。每項優化必須同時給出：
- 改動前後 p50／p95／p99 CPU frame time 與 GPU frame time；
- compute pass／transparent pass／shadow pass 的分項時間；
- VRAM／upload／readback bytes、dispatch 數、draw call 數及 fence wait；
- visual／numerical regression 結果；
- 受益條件與可能退化的 workload。

**Gate：** 未量測者不標註為 faster；未比較視覺／數值結果者不標註為 equivalent；未在實際 RTX 4060 驗證者不標註為 RTX 4060 optimized。

## 15. 等價性與效能的量測規格

### 15.1 Numerical oracle

建立 CPU reference fixtures，輸入固定 scene、固定 patch、固定 camera ray、固定 wind time 與固定 `Δt`。每 fixed step 匯出或測試：
- stocking particle position／velocity／stretch；
- rise representative／copies／joined normal；
- own／peer collider hit／projection；
- face correction 五個 sample 與每輪結果；
- dressHull base/contact/hanging fields；
- skirt node position／previous position／pin／link residual；
- render vertex position／normal／bounds；
- ray triangle、UV、barycentric、world hit、drag target。

對每個量測欄位定義 max absolute error、RMS error、相對誤差、退化點容差；位置、法線、coverage、shadow depth 不應全部使用相同 tolerance。對共享節點、collision boundary、transparent pass order 等離散語意，應比較狀態／順序，不只比較平均 float error。

### 15.2 Visual oracle

使用固定 camera pose 集合（正面、背面、左右側、斜上、接近 pitch pole、近距離絲襪紋理、兩腿透明重疊、裙擺接觸），固定 viewport／render resolution／tone mapping／exposure。保存 reference screenshots，採 image diff／局部 ROI 檢查絲襪 coverage、wale/course、rim reflection、shadow、rise seam、hem／waist line。不能只看一張正面圖，也不能以主觀「差不多」取代可重現比較。

### 15.3 Performance oracle

RTX 4060 實機上先 warm-up，再量測多個固定時間區間；同步記錄 adapter／driver／OS／DX12 feature level／shader model／resolution／VSync／power state。分別記錄：
- CPU frame orchestration、simulation preparation、command recording、submit；
- GPU stocking compute、face correction、projection、skirt compute、shadow、opaque／transparent rendering；
- fence wait、queue overlap、upload／copy、VRAM allocation；
- p50／p95／p99 frame time 及 frame pacing。

若 GPU time 不是瓶頸，就不能把所有 CPU work 搬到 GPU；若透明 overdraw 是瓶頸，就不能只優化 compute。若同一 pass 的 latency 降低但 synchronization／copy 增加令 total frame time 變差，該優化不算成功。

## 16. 目前尚未執行與不得預先宣稱的事項

本次工作是 repository 文件／分支操作與遷移規劃，沒有在本機取得 UCRT64 toolchain、RTX 4060、Windows D3D12 runtime 或 GPU profiler，因此以下事項尚未執行：

- 沒有恢復 Native D3D11 source tree，也沒有改寫任何 C／HLSL source。
- 沒有執行 `scripts/build.sh`、DXC、DXIL validation、C tests、WARP regression 或 package relocation test。
- 沒有建立 D3D12 device／PSO／shader dispatch，也沒有在 RTX 4060 執行程式。
- 沒有 GPU timestamp、PIX capture、FPS benchmark、VRAM profiling 或畫面 comparison。
- 沒有完成 main blob 與 foundation blob 的完整逐函式／逐常數語意差異審計；§2.3 已把這列為實作前 Gate。

因此本文件是可執行的設計計畫，不是已完成的 D3D12 port，也不代表已證明畫面相同或效能最大化。

## 17. 官方技術資料與 repository 依據

### Microsoft

1. **D3D12.h header** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/
2. **D3D12_FEATURE enumeration** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/desktop/api/d3d12/ne-d3d12-d3d12_feature
3. **D3D12_FEATURE_DATA_D3D12_OPTIONS1 structure** — Microsoft Learn；Wave Operations 與 lane count 查詢  
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_feature_data_d3d12_options1
4. **D3D12_FEATURE_DATA_D3D12_OPTIONS7 structure** — Microsoft Learn；Mesh Shader／Sampler Feedback tiers  
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_feature_data_d3d12_options7
5. **D3D12_FEATURE_DATA_D3D12_OPTIONS12 structure** — Microsoft Learn；Enhanced Barriers capability 與 Agility SDK 1.6+ 要求  
    https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_feature_data_d3d12_options12
6. **Enhanced Barriers** — DirectX-Specs  
   https://microsoft.github.io/DirectX-Specs/d3d/D3D12EnhancedBarriers.html
7. **Hardware Feature Levels** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/direct3d12/hardware-feature-levels
8. **New in DirectX— Feature Level 12_2** — Claire Andrews，Microsoft DirectX Developer Blog，2020-08-27；說明 12_2 能力表及 driver 必須明確報告 feature level
   https://devblogs.microsoft.com/directx/new-in-directx-feature-level-12_2/
9. **Queries** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/direct3d12/queries
10. **Counters, Queries and Performance Measurement** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/direct3d12/performance-measurement
11. **D3D12_HEAP_TYPE enumeration** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ne-d3d12-d3d12_heap_type
12. **Executing and Synchronizing Command Lists** — Microsoft Learn  
    https://learn.microsoft.com/en-us/windows/win32/direct3d12/executing-and-synchronizing-command-lists
13. **Important Changes from Direct3D 11 to Direct3D 12** — Microsoft Learn  
    https://learn.microsoft.com/en-us/windows/win32/direct3d12/important-changes-from-directx-11-to-directx-12
14. **GPU-based validation and the Direct3D 12 Debug Layer** — Microsoft Learn  
    https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-d3d12-debug-layer-gpu-based-validation
15. **DirectX Shader Compiler** — Microsoft DirectXShaderCompiler project  
    https://github.com/microsoft/DirectXShaderCompiler

### NVIDIA

16. **GeForce RTX 4060 Ti & 4060 Graphics Cards** — NVIDIA  
    https://www.nvidia.com/en-us/geforce/graphics-cards/40-series/rtx-4060-4060ti/
17. **DirectX 12 Ultimate API** — NVIDIA  
    https://www.nvidia.com/en-gb/geforce/technologies/directx-12-ultimate/

### SILK repository

18. **silk.html（main source blob a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57）**  
    https://github.com/einekuhmachtmuh/silk/blob/main/silk.html
19. **D3D11 foundation IMPLEMENT_DETAIL.md**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md
20. **D3D11 foundation SILK_REF.md**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
21. **D3D11 foundation SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md
22. **D3D11 foundation scripts/build.sh**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/scripts/build.sh
23. **D3D11 foundation Makefile**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/Makefile
24. **D3D11 foundation .clang-format**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/.clang-format

本計畫沒有引用未核實的學術論文，也沒有把尚未執行的效能推論寫成已測得結果。Microsoft／NVIDIA 來源用於確認 API、feature query、硬體規格及診斷能力；實際 SILK 行為仍以指定版本的 repository source 為準。
