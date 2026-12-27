# Native D3D11 專案工作狀態

更新日期：2026-12-22
工作分支：native-d3d11-dev
本輪工作：回讀 candidate_02_run01 的實際輸出，依逐列 POM 設計 candidate_03，放寬 recovery-only CLI 的 course lambda 輸入上限，並同步更新文件。
本輪 source change：僅修改 tests/regarment.c 的 course lambda parser／CLI guard（上限 2.0→3.5）；新增 tests/regarment/target_8447658270157-1_candidate_03.csv。沒有修改 production C／HLSL 或幾何。
文件同步：GARMENT_RECOVER.md §§4.3、4.6、4.7、9；HOSIERY_PHYSICS_ROADMAP.md §§8.3.3–8.3.4；WORK_STATUS.md、WORK_LOG.md、LAST_WORK_REPORT.md。
實際產物：candidate_02_run01 的 report／preset／POM／axial POM／metrics／SVG 已存在；candidate_03 preset 已新增；candidate_03_run01 尚未執行，沒有新 report／CSV／SVG。
candidate_02 實測：ordinary-leg proxy 左右 0.178216807／0.177597318；flat-width max/min 1.575／1.554；invalid metric 14／15（均 rise bridge）；atlas inverted 1／0；max edge residual 25.510%／25.346%。
candidate_03 預估：seat_rise lambda_course=2.90，其他 zone 不變；flat-width max/min 約 1.198／1.181，ordinary-leg proxy 約 0.169822／0.169473。這些只是一階估算，不是 CLI 數據。
驗證邊界：沒有 MSYS2 UCRT64／MinGW-w64／Windows runtime，未執行本輪 recovery C compile、recover CLI、preset round-trip 或 candidate_03 atlas generation。tests/debug.log 為 0 bytes；tests/compile.log 是既有 Debug／Release build/regression/shader/PE 記錄，不包含 recover。兩份人工 logs 未修改。
目標圖：ref/8447658270157-1.png 已讀取並目視檢查；沒有 pixel segmentation、尺寸標定或 contour extraction。
文件職責：本文件是唯一 current-state 摘要；技術決策與遞迴影響見 WORK_LOG.md；本輪完整結論見 LAST_WORK_REPORT.md。

## Current checkpoint（2026-12-22：candidate_02 run01 read-back and candidate_03 seat/rise trial）

- candidate_02_run01 的 geometry hash 為 d72cdeb6cd40b2af、preset hash 為 9aace3eb05738356。實際 mean relaxed circumference／axial length：left 1.068361345／2.997364167，right 1.071936438／3.017884641；ordinary-leg proxy 0.178216807／0.177597318。
- 從實際 pom.csv 計算 flat-width max/min：left 1.575、right 1.554。平均 proxy 看似接近舊視覺先驗，但腿筒寬度沿高度仍有明顯變化。
- Metrics：left/right valid elements 34,962／34,961（各自總數 34,976）；invalid rise-bridge elements 14／15；ill-conditioned positive metrics 2／1；atlas inverted triangles 1／0。Edge residual mean/RMS/max：left 1.604%／2.784%／25.510%，right 1.436%／2.632%／25.346%。兩側 element 34176 都是 body-metric-not-positive-definite，support area 約 1.1117e-19 model units²。
- 新增 candidate_03，只把 seat_rise.lambda_course 由 2.00 調至 2.90；其他 zone course 值與所有 wale 值沿用 candidate_02。Course CLI guard 由 2.0 擴至 3.5，wale 仍為 2.0；這只代表輸入/search 範圍，不是材料物理上限。參數仍是 VISUAL_PRIOR。
- candidate_03 first-order estimates：flat-width max/min 1.198／1.181、mean flat width 0.509019／0.511449 model units、ordinary-leg proxy 0.169822／0.169473。估算使用 candidate_02 row POM 回推 worn circumference，再套新 course interpolation；尚非實際 CLI 輸出。
- Recursive impact：只改 recovery-only CLI 的 preset／override／final validation guards 及 help/error text，另新增獨立候選 CSV、更新文件。沒有改正式 geometry、UV／indices／rise topology、P2 intrinsic asset、P3 solver、production solver、HLSL／CSO、renderer、camera／pointer、runtime、Makefile、build script 或 package。Candidate output path 是新目錄，不覆寫先前產物。
- 本環境沒有 MSYS2 UCRT64／MinGW-w64，沒有編譯或執行 recovery CLI；candidate_03_run01 不存在。沒有宣稱 source build／preset round-trip／POM generation／atlas visual PASS。
- tests/debug.log 為 0 bytes；tests/compile.log 的既有 238-line Debug／Release PASS 不包含 recover，不能驗證本輪修改；兩份 logs 保持未修改。
- 下一步：在 UCRT64 執行 GARMENT_RECOVER.md §4.7 的命令，檢查新 report、preset hash、逐列 POM、axial POM、metrics、atlas residual／inversions 與 SVG，再決定是否保留 seat_rise 2.90。Full panty／seat／rise mapping 與 image pixel calibration 仍 pending。
## Previous checkpoint（2026-12-22：candidate_01 run01 feedback and report proxy）

- 目標 PNG 是腰頭／臀片與兩條腿連接的完整平放褲襪；普通腿筒 proxy 仍定義為 `r_leg=(0.5*mean relaxed circumference)/mean relaxed axial length`。0.5 是圓筒前後兩層重合的理想化寬度，不代表 panty／rise 裁片寬度。
- 已回讀 repository 的 `tests/regarment/target_8447658270157-1_candidate_01_run01/`：left/right relaxed circumference=1.048282179／1.050187083；relaxed axial length=2.997364167／3.017884641；proxy=0.174867／0.173994。它落在先前人工估計的 0.16–0.18 範圍，故保留 candidate_01 的六區 course／wale lambda。
- run01 每側 metric valid=34,960、invalid=16（總數 34,976）；16 個 invalid elements 均在 rise bridge。Atlas 每側有 28,928 triangles、43,633 unique edges；inverted triangles left/right=1／0；edge residual mean/RMS/max left=1.567%／2.757%／26.604%，right=1.421%／2.650%／26.767%。最大局部 residual 仍高，atlas 未達可忽略失真的狀態。
- 完整 U-ring circumference 與 V-column axial POM 只涵蓋 saddle start row 以下；panty／seat／gusset／rise 尚未形成完整 panel atlas。不可用普通腿筒平均 ratio 宣稱全件平放輪廓相符，也不可因 top zone lambda 未被 POM 覆蓋而盲目繼續加大。
- `tests/regarment.c` report writer 新增 idealized ordinary-leg flat-width／axial-length proxy 輸出：`0.5 * mean relaxed circumference / mean relaxed axial length`。這只在下一次 recover 執行後出現在新 report；不回寫既有 run01 artifact，也不改 solver／geometry。
- 遞迴影響：新增輸出僅讀取既有 chart summary fields；不改 lambda、preset hash、metric／POM／atlas 計算、mesh／UV／indices／rise graph、P2 intrinsic asset、P3 dressing、production solver、HLSL／CSO、renderer、camera／pointer、build graph 或 package。
- GitHub source read-back 確認修改後字串及換行 escape 正確。未能在目前環境執行 UCRT64 compile／CLI／preset round-trip；`tests/compile.log` 與 `tests/debug.log` 未修改，不能作為本次 source change 的 PASS。既有 run01 artifact 只能用來評估 candidate_01 的輸出，不是新 report line 的執行驗證。
- 下一步：在目標 UCRT64 重建並執行 recover，以確認新增 proxy；後續先解決 rise／panty mapping 及 atlas 局部誤差，再以完整 panel contour 做 image calibration。

## Previous checkpoint（2026-12-22：regarment report path and iterative preset loading）

- tests/regarment.c 的預設輸出目錄由 build/regarment/ 改為 tests/regarment/；Makefile recover 不再覆寫成 build 目錄，直接使用 CLI 預設路徑。既有 --out DIRECTORY 仍可保留候選輸出。
- 新增 --preset FILE：只接受 schema 1、algorithm ID regarment-cpu-atlas-v3、六個完整且不重複的 zone、相符 anchor 與 VISUAL_PRIOR 標記；讀取六區 lambda_course／lambda_wale，並於本輪重新計算 hash。命令列由左至右套用，後續 --set-zone 可覆寫載入值。
- 本次只改 diagnostic CLI、獨立 recover recipe 與文件；不修改 production geometry、profile、solver、HLSL／CSO、renderer、camera／pointer、drag owner 或 runtime startup。tests/regarment/ 中既有產出沒有重新生成。
- `worn_front.svg` 直接繪製固定 `rest_positions`；lambda 調整不會改變穿著表面輪廓，只會改變 rest metric／POM／2D atlas。商品圖的 3D 穿著輪廓擬合仍需後續 image-conditioned geometry 或 dressing solve。
- 可用迭代命令：tests/regarment.exe --preset tests/regarment/preset.csv --set-zone calf:1.18:1.09 --out tests/regarment/candidate-calf。數值僅是示範 CLI 用法，不是推薦材料值或對目標圖片的擬合結果；比較時應固定相機、姿勢、光照與背景。
- GitHub source read-back／靜態結構檢查完成；尚無 UCRT64 compile、CLI 執行、preset round-trip 執行或新 SVG／CSV。tests/compile.log 是既有 238 行人工 build 紀錄，tests/debug.log 為空檔；兩者未修改。
- 參考 PNG URL 在目前下載與網頁來源環境皆不可讀取，因此不能推定其視角／輪廓特徵，也沒有改動原六區參數。R5 image calibration 仍 pending；P2 intrinsic asset 與 P3 shell dressing 仍維持既有 blocked／planned 狀態。

## Previous checkpoint（2026-12-22：regarment compile qualifier and POM validity fix）

- 修正 tests/regarment.c：silk_regarment_write_outputs 改收 mutable SilkRegarmentFit *，因其呼叫 silk_regarment_calculate_pom 並更新 chart POM summary fields；不使用 const cast。唯一呼叫端的 local fit 本來就是 mutable。
- silk_regarment_calculate_pom 現在在 dereference 前檢查 fit/chart/mesh/POM stream；成功條件要求至少一個完整 128-segment U ring 及一個完整 113-segment V column，避免 axial summary 為零仍回報成功。
- 深入檢查 metrics CSV 34-column formatting、POM output/report ordering、edge table sizing、atlas iteration、winding test、CLI parsing 與 mesh/chart cleanup；本輪沒有再發現需要另改的 source defect。
- tests/compile.log 顯示既有 Debug regression、shader build 與 PE audit 成功，並有 3,315,630 assertions、Win32 pointer 17/17；但 log 不含 recover target。tests/debug.log 是 0-byte empty file。使用者提供的 recovery compiler error 是本輪錯誤證據。
- 本環境無 UCRT64 compiler；修正後尚未重編譯 tests/regarment.exe，不得標示 recovery build PASS。完整記錄見 docs/WORK_LOG.md 與 docs/LAST_WORK_REPORT.md。
## Current checkpoint（2026-12-22：CPU garment-recovery inverse-fit prototype source added）

### Implementation state

- 新增 tests/regarment.c：直接使用既有 profile、stocking geometry、rise-stitch graph builders，計算左右 chart 的 source triangle body metric／rest metric；off-diagonal term 保留作 shear metric。
- 每個 source triangle 均保留 indices、validity 與 failure/warning category；CSV 包含 support area／quality／edge lengths、UV/body/rest determinant 與 metric components，rise bridge 另記 band／station interval／triangle half。Invalid geometry 不以 epsilon、abs(det)、改 winding 或刪面方式修復。
- 六區 lambda_course／lambda_wale 為 VISUAL_PRIOR，支援 --set-zone、--axis-swap、--iterations 與 --out。120D 僅記為 yarn linear density，elastic=65 不映射為 constitutive coefficient。
- POM 以實際 support chart positions 逐 segment 計算；平均值只納入完整 U rings／V columns。輸出 report.txt、preset.csv、pom.csv、axial_pom.csv、metrics.csv、worn_front.svg 與左右 rest atlas SVG。
- 2D atlas 是 row/column initial layout 加 shared-edge length relaxation 的近似（algorithm ID `regarment-cpu-atlas-v3`；校正位移方向已修正，未計算 metric 欄位輸出 NaN），不是完整 isometric unfolding、自由 3D garment 或 dressed equilibrium。inversion 判定依 source UV winding；rise/panty chart 尚未展開。
- 新增 Makefile recover target，script entry 為 bash scripts/build.sh recover。此 target 與既有 test/package/verify path 隔離；clean 同時移除 tests/regarment.exe。
- 已更新 GARMENT_RECOVER.md、HOSIERY_PHYSICS_ROADMAP.md、WORK_STATUS.md、WORK_LOG.md 與 LAST_WORK_REPORT.md，納入 peer-reviewed knitted-textile mechanics references 及測量限制。

### Recursive impact review

- 未修改現有 src production geometry、body profile／scene owner、mesh positions／UV／indices／winding／normals、hosiery solver、HLSL／CSO、renderer ABI、camera／pointer／drag ownership。
- 新程式只借用既有 profile／geometry 建構 API，owns 自己的兩份 SilkStockingMesh、rise graph 與 diagnostic arrays；不寫回正式 scene，也不載入 P2 intrinsic asset。
- Makefile 新增的 recover target 不成為 all、test、package、verify 的 dependency；普通 debug/release build graph 未刻意加入 recovery CLI。scripts/build.sh recover 只執行 recovery build/run；scripts/build.sh clean 與 make clean 都清除其執行檔。
- Preset hash 逐欄位計算並包含 algorithm ID；不依賴 struct padding 或字串 pointer。

### Validation boundary

- GitHub source read-back 與靜態檢查完成；metrics.csv header 有 34 欄，format string 也核對為 34 個 conversion specifiers。
- Linux container 有 /usr/bin/gcc 14.2.0 與 clang，但沒有 x86_64-w64-mingw32-gcc、MSYS2 UCRT64、Windows SDK 或 Wine；GitHub raw download 亦因 DNS 無法解析而失敗。因此未執行本輪修正後的 Windows C compile/link、tests/regarment.exe、CLI、POM/atlas generation 或 target runtime。
- tests/compile.log 完整記錄既有 Debug regression、shader compilation／PE audit 與 Release build/package／PE audit；它沒有包含 recover target 的 compile command。tests/debug.log 為 0 bytes。這兩份紀錄均未修改；本輪 compiler error 來自使用者提供的 recovery build 輸出，修正後仍須另跑 recover target。
- 指定的 superstellar.us Shopify PNG 無法由目前工具環境成功取回；未看見目標圖片，不能宣稱 atlas 已擬合該輪廓。

## Current checkpoint（2026-12-22：intrinsic rest metric 首個 rise-bridge body-metric failure）

- 使用者新輸出：intrinsic-metric-build 在 left chart item 34176 失敗，indices=(15947,15818,14916)，UV determinant=2.2322e-6，但 support area=1.1117e-19；p0 與 p2 幾乎重合。
- src/geometry.c 的 grid stride=129；三個 IDs 分別為 (row 123,column 80)、(row 122,column 80)、(row 115,column 81)。mesh 先輸出 34,176 個 base triangles，再 append 8 bands × 100 triangles；該 item 是第一個 rise-bridge face。
- silk_hosiery_intrinsic_build_element 由 UV differential 計算 body metric。對使用者提供的 body metric 分量計算，det(G_body) ≈ -4.656612873077393e-10，relative determinant 約 -3.7649719370065618e-16。因此問題在 body support metric 階段已經 non-positive-definite；zone sample／lambda prior 尚未執行。原本 code 20 是由後續 rest-metric determinant guard 才看見此 rank loss；rest_area=nan 是未到計算該值的結果。
- source path 顯示 bridge band vertex 由 station edge position 複製，再依 blend 縮放 x 並加 normal/bow offset；當端點 offset 未造成可辨識的 y/z 位移時會與原 station vertex 幾乎重合。這可支持「首端 triangle 退化」的判斷，但尚不能決定應在 topology 中排除 zero-area face，或修正 station／bow geometry；本輪不作 geometry fix。
- 本輪新增 code 40 element-body-metric-not-positive-definite，輸出 AB／BC／CA lengths、support quality、body determinant／relative determinant、zone／lambda 狀態、vertex grid coordinate 與 rise-bridge band/interval/half。新 test 會在 bake asset recipe 前確認這個特定 failure 定位。未增加 numeric tolerance、未 skip triangle、未改 UV／positions／indices／normals／rise graph。
- Diagnostic structure 為 transient；SILKIM1 schema version、92-byte header、payload、hash／CRC、writer／atomic publish 均未改。舊 failure enum values 0–39 保留，新增 code 40。
- P2 intrinsic stage 仍 blocked，P3 pre-dressing solver 未實作。一般 Debug／Release app/package 不依賴 Stage 2 asset；make test／Debug build 的 intrinsic asset prerequisite 仍會因此 unresolved triangle fail。
- 目標 Windows／MSYS2 UCRT64 未執行本輪 C build／regression／bake；compile.log、debug.log 依使用者要求不作證據且未更新。下一次目標機 bash scripts/build.sh debug 應先顯示 diagnostic regression pass，再在 bake CLI 顯示 code 40 與完整 triangle context；整體 build 仍預期以此 unresolved geometry failure 結束。

## 前一追加 checkpoint（2026-12-22：120D hosiery coverage／microstructure；已由本文末端的 skirt／hosiery follow-up supersede）

### Source diagnosis and fix

- 新增 source commit：f35eceb647c5f053bc6d37066c3170bb7dce9a09；HLSL blob：7f70d5daa763abc88e95b62500d0d9f03a4a4663。
- release1 近距規律明暗對應舊 shader 的 knit／filament／slub／wale 與獨立 rib periodic lanes。pixel-footprint attenuation 在 minification 時才衰減；近距放大時 pattern 恢復，因此無法解決近距規律顏色不均。
- release2 矩形露膚的一項有力候選根因是舊 stretch-retention alpha path：active solver patch 對局部 mesh vertices 寫入 stretch，舊 shader 再以 R(e)=1/(1+2.65e) 降低 alpha coverage。面向 view 的 baseline=0.966 時，忽略 K term，e=0.5／1.0 將 sheet coverage 降至約 0.766／0.604；這能把 solver patch 的局部形狀顯示成矩形半透明區。但它只在 active／release-settling patch 尚存時成立；patch 完全 park 後 stretch 清零，單純 body reflex 且無 active patch 不會自行寫入該值。檔名 release 不足以判斷截圖處於 release-settling。故此為 conditional source-supported hypothesis，尚待新實機圖確認。
- 本追加修改移除 native hosiery PS 的 periodic knit／filament／slub／wale／rib color／coverage terms，以及 stretch-to-alpha、thin-sheet 與 stretch color tint。alpha 回到 view-angle empirical baseline；stretch 只留作 restWale 與 UV tangent 的 blend，保留既有 GGX sheen。
- review 了 leg skin／hosiery chart、saddle cut／rise bridge reserved vertices、body-pose 同步位移及 renderer front/back transparent passes。未找到足夠證據將該局部現象歸因於 topology；本輪未改 mesh、renderer、solver 或 camera／pointer／skirt drag。

### Recursive impact review

- C-side SilkRendererHosieryVertex、VS／PS entrypoint、input layout、constant-buffer ABI、texture/sampler slot、兩個 GGX directional lights、hem／seat contact、雙面 cull／blend/depth states 均未改；沒有新增或刪除跨語言結構欄位。
- 移除的 HLSL helpers silkBand／silkHash／silkNoise／silkKnitDetail 只服務於 hosiery periodic channels；已回讀 shader 確認沒有剩餘呼叫。ddx／ddy 仍只用於 pixel UV tangent construction；GGX NDF 與既有 0.5*silkTau=π normalization unchanged。
- 未修改 silk.html 原始基線，也沒有把 native shader 的 fallback 回寫至 HTML；SILK_REF 明確區分 legacy source formula 與 native current path。
- outer-skirt drag source、pointer lifecycle、skirt PBD pin ordering、body reflex 與 stocking solver 均未修改。

### Verification boundary

- GitHub read-back 確認 shader 目前不含 silkBand／silkHash／silkNoise／silkKnitDetail、stretch-retention、thin-sheet 或 stretched-knit output；alpha density expression 不讀 input.stretch；GGX calls、entrypoints 與 CB 定義仍存在。
- 已以數值計算核對舊 coverage formula 對 e=0.25／0.5／1.0 的影響；這是公式檢查，非 shader execution。
- 沒有可用的 Windows/UCRT toolchain、D3DCompiler、D3D11.1 runtime 或 GPU；本追加沒有執行 SM5 compile／CSO、Debug／Release build、regression、real-GPU pixel compare 或新實機 capture。tests/compile.log／tests/debug.log 未修改；歷史 PASS 不涵蓋新 HLSL。
- 需要目標端重建 Release 後，以同 zoom／view／lighting／pose 重拍兩張測試；若相同幾何位置仍出現露膚，再開 skin-only／hosiery-only／depth diagnostic 查 mesh/depth overlap，不應先回復 stretch alpha。

### Updated design records

- IMPLEMENT_DETAIL.md §7.10／§7.10.1：更新 native shader material contract，區分 HTML legacy retention 與 native coverage fallback。
- SILK_REF.md §§4.2–4.3：保留 HTML 公式的索引，同時標記 native override。
- HOSIERY_DENIER_AND_RENDERING.md：新增本輪 screenshot root-cause hypothesis、公式數值、shader changes 與實機驗收門檻。
- WORK_LOG.md／LAST_WORK_REPORT.md：記錄遞迴影響與測試限制。

## 本輪實作 checkpoint（2026-12-22）

### 已提交 source changes

- 86f63a77889e0f95651869a4539ae6b33d13e6a8：新增 direct outer-skirt drag owner。新增 SilkSkirtDrag／pin API，從 nearest visible BLOCKED＋SKIRT triangle 透過 barycentric 與四節點 mapping 建立 pin set；固定步進在 edge sweep 後、body collision 前投影；Win32 release/cancel/resize/close/main-shutdown 會清除 pin allocation。絲襪 drag owner 與相機控制未共用 state；waistband／hem-facing 保持 blocked。
- ce61164e4d26e4ac433b045644116b3c48159599：將 hosiery specular candidate 從 hand-authored Gaussian strips 改為 provisional anisotropic GGX dielectric reflection；knit／filament／slub／wale 均使用 pixel-footprint resolve。
- 7d2f9bc798ac25d696dbc828b0536c1f2ab825dd：修正 GGX NDF normalization；既有 silkTau=2π，因此分母使用 0.5*silkTau=π。

### 驗證狀態與限制

- 已從 branch head 回讀 source，核對新增 API、fixed-step call graph、pointer dispatch call sites、pin validation／release、main shutdown cleanup 與 shader normalization。tests/math_test.c 已新增 direct-skirt synthetic-hit／pin／release regression；pointer owner regression 亦涵蓋 SKIRT_DRAG。
- tests/win32_input_test.c 本身只是呼叫 silk_win32_run_input_integration_tests() 的 runner；本輪沒有增加 Win32 message replay。Win32 owner lifecycle 的實機驗收仍未完成。
- 本工作環境是 Linux x86_64，沒有 MinGW UCRT cross compiler、Windows SDK／D3DCompiler、D3D11 runtime、dxc 或 glslangValidator。因此沒有執行專案 Debug／Release build、make test、SM5 HLSL compile、CSO regeneration、FL 11_1 runtime 或 GPU image comparison。新增 C regression 目前只是 source 已加入，不能標示 PASS。
- tests/compile.log 與 tests/debug.log 未修改；其既有 PASS 仍只代表歷史 revision 與既有測試範圍，不覆蓋本輪改動。
- F0=0.04、wale/course roughness=0.34/0.48 是 provisional 未校準值；0.966 alpha coverage 仍為 legacy heuristic。尚無真實 120D hosiery 的 BRDF／透射量測，不能宣稱已完成物理光學真實度。

### 下一個 gate

先在目標 Windows／UCRT 主機執行完整 Debug regression 與 Release shader checker；確認 SM5 compilation、Win32 capture loss／resize／close cleanup，再用固定 lighting／exposure／background 做 skirt drag 與 hosiery reference captures。物理校準仍須等待可追溯樣本及量測資料。

## 方向修訂紀錄（2026-12-22：物理真實度優先於 HTML solver parity）

### 決策

- 專案主要目標改為建立更接近真實世界 hosiery 的 interactive simulation：mechanical response、wale／course anisotropy、shear／bending、hysteresis／recovery、body contact／friction／slip、garment geometry 與 optical appearance。
- `silk.html` 保留為 scene／geometry／interaction 起點、legacy behavior audit 與 A/B baseline；其 spring constants、solver update order、scalar stretch、collision approximation、denier-derived alpha 與 hand-authored reflection 不再是物理模型規範。
- 固定 scope 不變：黑色 120D、elastic setting 65、HTML 預設短裙、不移植手／手套／tearing／holes／額外 wardrobe；既有 camera yaw／pitch、右鍵 camera-basis pan、wheel zoom anchor、nearest visible surface picking 與 pointer lifecycle 均為不可回歸互動契約。
- `elastic=65` 只保留為專案設定；未取得該 slider 與材料參數的對應前，不解讀成 elastane percentage、Young's modulus 或 constitutive coefficient。120D 只直接給出 yarn linear density；shell areal density 仍需 yarn length per fabric area。
- 現有 `silk_stocking_step_cpu_reference` 與 `shaders/hosiery.hlsl` 是 legacy baselines，不是已校準的 physical reference。未來 target constitutive model 必須另立 state、materials schema、CPU reference 與 tests；是否採 anisotropic shell／FEM、discrete cloth 或 hybrid，先比較候選與量測，不先假設最終答案。

### 文件修訂

- 新增 `docs/HOSIERY_PHYSICS_ROADMAP.md`：定義機械模型目標、SI／材料欄位、候選模型、drag/contact 分離、optical 分層、實作階段與 acceptance。
- `WORK_PROMPT.txt`：重排權威來源與效能／驗證原則，明定 HTML trajectory parity 不再是預設要求，也不要求上傳大型 capture pairs 才能開始物理模型工作。
- `IMPLEMENT_PLAN.md`：重寫目的、來源優先序、CPU reference 定義、material shader 原則、implementation phases 與驗收矩陣；Stage 5 full HTML oracle 不再阻擋物理／材質模型設計。
- `IMPLEMENT_DETAIL.md`：明定現有 stocking CPU reference 是 legacy solver，更新階段索引並將 HTML V1/V2/V3 captures 定位為 legacy repeatability／compatibility utilities。
- `SILK_REF.md`：明定其為描述性 HTML source audit，不再作為 constitutive model 規範。
- `LAST_WORK_REPORT.md`：以本輪方向修訂、影響檢查及驗證界線完整覆寫。

### 現況與下一個 gate

- 現有 stocking solver 仍為 HTML-derived patch spring model；目前並沒有實物測量支撐的 constitutive coefficients。現有 hosiery HLSL 仍使用 0.966 legacy coverage term 與手工反射項；目前不能宣稱已完成物理材質校準。
- 下一階段先建立 sample metadata／measurement protocol，整理可取得的 yarn construction、course／wale density、stitch length、areal mass、directional tensile／biaxial／shear／bending／cyclic recovery、friction 與受控 optical data；缺少實物數據時先以明確標記的 provisional parameters 做 prototype／sensitivity tests。
- 接著比較 discrete cloth、anisotropic shell／continuum FEM 與必要的 yarn／loop offline/hybrid model；選定後建立 target-model CPU reference，再整合 body contact、friction、drag handle、rise／seam 與 skirt contact。
- HTML ordinary／rise V3 initial + 150-frame summaries仍只代表各自 legacy scenario repeatability；不代表 native equivalence 或 physical validation。原始 JSONL pairs 未提交 repository 的事實仍成立，但不再是新模型研發 blocker。若需 legacy comparator，優先本機 streaming comparison 與 compact diagnostics。
- 既有 camera／pointer regression、D3D11.1／UCRT build／package 限制、CPU/GPU ownership、安全同步與 HLSL performance optimization 文件閘門均保留。

### 驗證界線

- 本輪僅透過 GitHub connector 修改／讀回規格文件；沒有修改或執行 native source、HLSL、HTML app、test harness、build scripts 或 test binaries。
- 沒有執行 Windows/UCRT64 Debug／Release build、math/jobs/wool regression、Win32 runtime replay、D3D11 runtime、real-GPU pixel test 或物理材料測量。
- `tests/compile.log` blob `719fb9f278359bffe9006a879761d7eaa61cffe0` 與 `tests/debug.log` blob `293005da7893718b6d3e8a5f89fb5bc36c4f1bcd` 未修改；其 PASS 只沿用各自記錄的既有測試範圍，不覆蓋本輪文件，也不證明物理真實度。

## 歷史測試紀錄（2026-12-22：V3 ordinary／rise 150-step repeatability）

### 比較結果

- [ordinary_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/ordinary_diff.txt)：Initial state + 150 frames；7,777 numeric fields、91,986,453 numeric values；91,986,453 個數值完全相同；typed-array bitwise-equal 91,929,092 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- [rise_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/rise_diff.txt)：Initial state + 150 frames；7,776 numeric fields、102,961,815 numeric values；102,961,815 個數值完全相同；typed-array bitwise-equal 102,852,741 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- Comparator 的數值相等判斷使用 `Object.is`（並把成對 NaN 視為相同）；typed-array 原始 bytes equality 是另外統計的欄位。兩個統計不可混用，也不能由 bitwise-equal 未達 100% 推論數值有差異。Comparator 未套用 tolerance；兩份摘要均記錄所有數值 exact match。

### 判斷與邊界

- ordinary 與 rise 各自的兩份 V3 captures 已通過 comparator 的 header／scenario／clock／input／topology／per-frame layout 驗證及 150-frame streaming comparison；兩個 scenario 各自達成 HTML capture repeatability gate。
- 這只表示同一 scenario 在 comparator 檢查的 Initial state + 150 frames 內可重複；ordinary 與 rise 不互相比較，也沒有任何 native state 參與比較。它不是 native equivalence、per-field tolerance acceptance 或 Stage 5 freeze。
- `silk_M.html` 仍輸出 `comparisonReady=false`、`tolerances=null`；這是正確狀態，因 comparator 只檢查 HTML capture repeatability，並未建立 accepted golden 或 native tolerance。不得把它們改成 ready／非 null 來代表這次 repeatability PASS。
- GitHub `tests/html_test/` 目前只有兩份 diff 摘要、HTML test page、comparator 與 Chrome launcher，沒有原始 `.jsonl`／`.jsonl.gz` capture pairs。摘要不能重建每一欄的數值，因此本 branch checkout 目前沒有可供 native decoder／comparator 讀取的 HTML golden files，也無法在此重新執行完整 compare。

### 下一個實作閘門

1. 先讓 ordinary 與 rise 的原始 V3 JSONL（或 JSONL.GZ）capture pair 可由 native test environment 讀取；不要以 diff 摘要代替原始資料。
2. 依 V3 header／frame schema 將 HTML initial、stocking／contact／drape／skirt 與 per-step derived-render fields 映射到 native owners，建立 streaming decoder／comparator；明確定義每欄數值語意、單位、精度及容許誤差。
3. 將有實際 HTML golden input 的比較接入 Debug regression，再以同一固定 150-step input 驗證 native 結果。完成前不宣稱 Stage 5 freeze，也不開始 authoritative solver／HLSL optimization。

本次只更新狀態與規格文件，沒有修改 `silk_M.html`、comparator、authoritative `silk.html`、native C／HLSL／CSO／ABI、build scripts 或人工 `tests/compile.log`／`tests/debug.log`。本次沒有重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。

## 最新追加狀態（2026-12-22：V3 static skirt／hem index buffers header correction）

### 直接根因

- 使用者回報 ordinary／rise 都在 V3 header validation 被拒。Comparator 的 validateCapture() 要求 initial.skirtRenderIndex 與 initial.hemFacingIndex，而 silk_M.html::runCapture() 的 initial object 原先未提供這兩欄；它們錯誤地位於每一個 derivedCheckpoint。
- DERIVED_CHECKPOINT_INDICES 是 0–149，因此兩個 static index arrays 被每一步重複序列化 150 次。這不只是 header schema mismatch，也是不必要的輸出資料量。
- Capture UI 的 rawBytes 是 UTF-8 未壓縮 JSONL 大小，storedBytes 是 gzip output 經 FileSystemWritableFileStream 寫出的 byte 數。700–800 MiB 與 400–500 MiB 的差異可由壓縮解釋，不能單憑此差異判定 stream 被截斷；此句記錄的是該次 schema correction 當時的驗證邊界；後續 ordinary／rise V3 repeatability 結果見本文件最前面的最新狀態，原始 capture pairs 仍未提交到 repository。

### Source／comparator 修正

- tests/html_test/silk_M.html source commit 2430c2c23a18c46933608c0ddc7a3470be8e732b，blob 31db9445387dd697cc5efb058cd6bb610987cd73：將 skirtRenderIndex、hemFacingIndex 從每步 derivedCheckpoint 移至 V3 initial header；新增 meta.staticIndexBufferLayout='initial-header-only'。所有每步位置、法線、絲襪／skin render arrays 與 edge-shadow pixels 都保留。Capture UI 明確標示未壓縮 JSONL 與實際 gzip／plain file size，並說明兩者差異是壓縮結果。
- tests/html_test/reference_repeatability.html commit 7f939a4ec53c7e1e39cc300706acc1bac11ef2b1，blob dc08de9f7358ad144d29779ce7b4f4302eef35a9：新增 staticIndexBufferLayout compatibility check；V3 header 驗證 index typed-array 類型、triangle-list 長度及每個 index 小於對應 render position 的 vertex count；若 frame 重複包含 static index buffers，立即回報格式錯誤。
- docs/IMPLEMENT_DETAIL.md §10.3 commit 7fd509fa7e64b5d54127d650e90f461362c2516c，blob b4f65ac719b501d763ed79c6c3b893a7bf2e707b：同步 static index ownership、comparator validation 與 raw/stored byte 定義。

### 影響界線

- 修改僅涉及 test-only reference capture／repeatability comparator 與相應文件。authoritative silk.html、原始 update order、fixed dt、wind clock、150-step input／release trajectory、physics／drape solver、rendering、camera／picking、native C／HLSL／ABI、build/package scripts 與 native runtime 均未更動。
- skirt／hem geometry index buffers 是 immutable topology；從 per-step payload 移至 initial header，不會改變任何每步 vertex positions／normals，也不會減少 150 個 solver steps 或 render-derived samples。
- tests/compile.log 與 tests/debug.log 保留原樣；其人工 native PASS 不涵蓋本輪 HTML 修改。未使用 native-d3d11-foundation 原始碼，因這次缺陷完全位於 V3 JSONL schema ownership，native branch 沒有可直接適用的修正依據。
- IMPLEMENT_PLAN.md 與 SILK_REF.md 未修改：§8.1 every-step render-output acceptance 與 authoritative silk.html semantics 均未變。Stage 5 correctness baseline 仍未 freeze。

### 本輪驗證與待實機項目

- V8 syntax parse：silk_M.html 主 app script、profiler script 與 reference_repeatability.html comparator 均 PASS。
- Source assertions：skirt／hem index buffers 位於 initial header，frame capture 不再包含它們；metadata staticIndexBufferLayout 與 raw／stored size labels 存在。
- Synthetic V3 header／frame validation：合法 header／frame 皆 0 errors；缺 hem index、越界 index、錯誤 static layout 被拒；frame 重複 static index 被拒。index helper 也拒絕 missing、非 triangle length、錯誤 typed-array type。這些不是 Chrome integration test。
- 上述 syntax／source／synthetic checks 是 static-index correction 當時的驗證，不是該次修改的 Chrome integration。其後提交的 ordinary／rise diff 已記錄兩組 V3 capture pairs 完成 150-frame streaming comparison；最新數值見本文件最前面的 repeatability section。
- 原始 JSONL／JSONL.GZ capture pairs 沒有提交在 GitHub tests/html_test；因此即使 HTML repeatability gate 已通過，native decoder／comparator 仍缺可讀取的逐欄原始資料。Stage 5 尚未 freeze，仍須原始資料、per-field tolerances 與 native regression。

## 最新追加狀態（2026-12-22：V3 reference capture frame index 修正）

### 根因與修正

- 使用者回報 `Capture 失敗：nextFrameIndex is not defined`。檢查 `runCapture()` 的 closure scope 後確認：`afterFrame` 讀取、傳遞及遞增 `nextFrameIndex`，但原始碼沒有在該函式或外層宣告它；因此第一個 reference frame callback 便拋出 `ReferenceError`，既有 catch path abort 未完成檔案。
- 在每次 `runCapture()` invocation 啟動時宣告 `let nextFrameIndex=0`。Callback 仍先驗證 clock，接著以當前 0-based index 建立 snapshot，再遞增；150-step loop 原有的 `i+1` counter 與 `stepIndex===i` 雙重檢查保留。每次 ordinary／rise 重跑都從 0 開始。
- Source commit：[`ee898cd3e15cf80da8d830afccec792b64a0980a`](https://github.com/einekuhmachtmuh/silk/commit/ee898cd3e15cf80da8d830afccec792b64a0980a)；更新後 `silk_M.html` blob：`96801a5a608f62ee1410e771b68ebb7c7b476431`。

### 影響檢查與驗證

- 只改 test-only `runCapture()` lexical state；不改 authoritative `silk.html`、`animate()`、1/90 s fixed dt、wind clock、input trajectory、solver／collision／contact／drape update order、render pass、JSONL payload、File System Access writer 或 V1／V2／V3 comparator。
- Capture IIFE 通過 V8 syntax parse；`nextFrameIndex` 宣告位於 callback 使用前且在 `runCapture()` scope，修改後共 1 個 declaration + 6 個 references。Comparator inline script syntax parse PASS。
- Synthetic callback-loop check 以原 clock contract 跑完 150 步，驗證 frame indices 0–149、每步 counter 由 `i` 增至 `i+1`，PASS。這不是目標 Chrome runtime／filesystem integration test。
- `tests/compile.log` 與 `tests/debug.log` 保留原樣；其記錄的 native build／regression／D3D11 runtime 結果仍按 log 所列範圍引用，但不包含這次 browser capture 執行。尚未在目標 Chrome 實際輸出 ordinary／rise V3 JSONL 或驗證 gzip／File System Access。

Stage 5 correctness baseline 仍未 freeze。下一個 gate 是在固定 browser／GPU／driver／viewport／DPR／camera／lighting 下，ordinary 與 rise 各取得至少兩份成功 V3 capture，透過 `reference_repeatability.html` 比較後才能決定 per-field tolerances、native decoder／comparator 與 native regression；此前不開始 authoritative solver／HLSL optimization。

## 最新追加狀態（2026-12-22：V3 per-step derived-render JSONL reference capture）

### 使用者提供的 ordinary／rise 比較結果

- [ordinary_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/ordinary_diff.txt)：5,879 numeric fields、11,657,016 numeric values 全部數值相同；typed-array bitwise-equal 為 11,599,955 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- [rise_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/rise_diff.txt)：5,878 numeric fields、14,951,040 numeric values 全部數值相同；typed-array bitwise-equal 為 14,842,266 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- 數值 exact equality 與 typed-array byte equality 是兩個不同統計；不能把後者未達 100% 解讀成數值欄位有差異。這兩份結果支持各 scenario 內 initial state + 150 frames 的 repeatability，不代表 ordinary／rise 彼此相等，也不是 native equivalence、per-field tolerance acceptance 或 Stage 5 freeze。

### V2 缺口與 V3 實作

- 重新核對 IMPLEMENT_PLAN §8.1、IMPLEMENT_DETAIL §10.3、SILK_REF §14.8 與 authoritative silk.html geometry／drape flush：V2 每步已有完整 solver／contact／drape dynamic state，但 hosiery patch／skirt／hem／edge-shadow derived outputs 僅在九個 checkpoints 保存，未滿足 every-step render vertex oracle 的資料覆蓋要求。
- tests/html_test/silk_M.html 改為 schemaVersion=3 JSON Lines：一行 header 加 150 行 frames。每步除了原有 V2 dynamic state，還保存兩腿 hosiery cloth position／normal／stretch、skin position／normal、patch node／canonical-copy derived outputs、skirt render position／normal、hem-facing position／normal、edge-shadow pixels；initial 保存兩腿 cloth／skin static topology、indices、rest／pose／collider 與 render baseline arrays，另保存 skirt／hem render index buffers。metadata 明確記錄 captureFormat、captureLayout、derivedFrameCount=150 及 indices 0–149。
- V3 透過 File System Access API 開啟使用者選定的 tests/html_test 目錄；支援 CompressionStream 時逐行寫 .jsonl.gz，否則寫 .jsonl。每一步的 JSON serialization／encoding／I/O 都在該次 animate() callback 返回後、下一 fixed step 開始前執行；不在 physics()、drape.step()、drape.flush() 或 render pass 內，不改 fixed dt、wind clock、input trajectory 或 solver ordering。只保留單一 header／frame 的序列化暫存，不建立整份 150-frame report。寫入錯誤會 abort 不完整檔案並將 capture 標示失敗。
- tests/html_test/reference_repeatability.html 新增 JSONL／gzip streaming reader 與 V3 frame validator，先檢查 header／initial state，再逐對比較 150 frames、檢查 EOF；保留 V1／V2 single-JSON reader，格式必須同版本配對。Comparator 不載入整份 V3 capture；不選 tolerances、不比較 native、不接入 native regression。

### Commits 與遞迴影響檢查

- V3 capture 初始提交：b988a86ca47bdc6e90afa45cd711274ef737f4c7；writer setup hardening：44beaabd9d2117c743da3f6ccc0f54c0bf7e2205；static skirt／hem index buffers：b954f66174c75e4a248a44d416ac0af0e2f9d5d5；最終縮排修正：49509c23c04af66304655b3e011e27446d75b995（最終 silk_M.html blob 4df806c5fdf1e7bdae74519f7c0c418915a53eb6）。
- V3 comparator validation hardening：7a5e1611cf390bb682c46328561e2ada380daa68；static skirt／hem topology validation：c3297656f30d4fb7fc5558b43b940a443c054713（最終 blob b41ea99d473a0985e381e3514daec8b35c59bc88）。
- IMPLEMENT_DETAIL §10.3 已更新 V3 payload、stream writer、streaming comparator 及 I/O boundary；本文件與 LAST_WORK_REPORT 同步。IMPLEMENT_PLAN.md 與 SILK_REF.md 不修改：acceptance wording／authoritative HTML semantic 沒變，只是依既有每步 render state 要求增加 test-only serialization。
- 遞迴檢查範圍：V3 新增資料均讀取既有 geometry／solver arrays；fixed-step animate()、physics、collision、contact、drape step／flush、normal／seam／hem／edge update order、camera／picking、正常 RAF 與 visual renderer 均未修改。未修改 authoritative silk.html、native C／HLSL／CSO／ABI、build／package scripts、native tests 及人工 tests/compile.log／tests/debug.log；未使用 native-d3d11-foundation source。

### 驗證與尚未完成

- V8 syntax parse：修改後 silk_M.html 的 file-output IIFE 與 reference-capture IIFE 通過；reference_repeatability.html comparator script 通過。
- Synthetic validation：V3 header 正向 fixture 0 errors，derivedFrameCount=149／缺少 skirt index 的負向 fixture 均被拒；V3 frame valid fixture 0 errors，錯誤 nodeState length 被拒；V1／V2 舊格式 compatibility fixtures 均為 0 errors；JSONL reader 用分段 mock stream 驗證跨 chunk newline。另以兩份 151-line mock JSONL 執行完整 compareJsonLinesFiles 控制流程，完成 header／150 frames validation、配對讀取與 EOF；該項將 compareNode 替換為計數 stub，只驗證 stream control flow，不驗證實際數值／typed-array comparison。
- 以上均為 source／synthetic checks。執行環境沒有 DOM／File System Access／ReadableStream browser runtime，沒有在目標 Chrome 執行 V3 capture、實際 gzip／filesystem write 或 streaming comparator；也沒有執行 Windows/UCRT64 build、native regression、D3D11 runtime 或 GPU profiling。人工 logs 維持原樣，其既有 PASS 不覆蓋本輪 HTML 變更。
- Stage 5 尚未 freeze。下一步須在目標 Chrome 固定 browser／GPU／viewport／DPR／camera／lighting，ordinary／rise 各至少重複兩份新的 V3 150-step capture，使用 V3 comparator 核對 repeatability；之後才可建立 per-field tolerances、native decoder／comparator 並接入 regression。V3 capture candidate 的存在及 synthetic tests 不構成 Stage 5 PASS；在此 gate 前不修改 authoritative solver 或 HLSL。






## 前一輪狀態（2026-12-21：ordinary／rise initial wind-state normalization）

### compare 結果與判斷

- ordinary：5,879 numeric fields／11,657,016 values；11,656,629 exact、11,599,571 typed-array bitwise-equal；6 個 differing fields。
- rise：5,878 numeric fields／14,951,040 values；14,950,551 exact、14,841,780 typed-array bitwise-equal；6 個 differing fields。
- 兩種 scenario 的六個差異全部在 `initial.drape.lastGust`、`windX`、`windZ`、`airSpeed`、`flowDelay`、`exposure`；結構／非數值差異為 0，其餘 initial fields 與所有 150 frame fields 相同。diff 尚未套 tolerance。
- 根因是 `drape.reset()` 不重設 wind state，而 capture 在第一個固定 wind time 傳入前即序列化 initial drape。一般 RAF 先前推進的 wind cycle 污染 initial snapshot；solver fixed-step trajectory 並未在 diff 中出現差異。

### 本輪修正

- `silk_M.html` 在 test-only drape API 暴露 `prepareReferenceWind()`，僅包裝既有 `updateAir()`；在 initial snapshot 前用 `STEP_SECONDS`、strength 1 做 wind-only pre-evaluation，再保存初始 drape state。沒有呼叫 `step()` 或改變 solver／render state。
- V2 metadata 新增 `windInitialization` 與 `initialWindTimeSeconds`。`reference_repeatability.html` 將兩欄列入 compatibility keys，且 V2 validation 嚴格要求該值；舊 V2 captures 缺少 contract 時會被拒絕。V1 reader 未改。
- Commits：`silk_M.html` `4a7fc2fc03705e0d58265a380078bd2f1aa6700e`（blob `0906c79a7b2f683b8c5ce8a08b33009eb4260fe4`）；`reference_repeatability.html` `7a76ba2d293c2812898e4dab2f8a631a6049b644`（blob `061d3c4e5cd37def8e9b8939634405210a63702d`）；`IMPLEMENT_DETAIL.md` `b3a72210f764e7e8294e1d9b924b008c1251719d`（blob `b5dc505ca97d443908a80eb017f4a71657c7d52e`）；`WORK_LOG.md` `f18f1c108638bf492640abb505d24c619fa83852`（blob `ee2388acb5d4eea82566c97f48c03acd529a7a00`）。

### 驗證與尚未完成

- 修改後 test page 七個 inline scripts 及 comparator script 的 V8 syntax parse PASS。
- 以實際 `updateAir()` 函式建立 synthetic repeatability fixture；cold／stale-cycle／repeated first-step initialization 在 `time=1/90`、`strength=1` 下，wind direction、gust cycle 與三個 wind arrays 逐值相同。
- 此為 source-level synthetic validation，未在目標 Chrome 執行。尚需 ordinary／rise 各至少兩份新 V2 capture，再執行 comparator；確認 repeatability 後才可決定 per-field tolerances、native decoder／comparator，並審查九個 derived checkpoints 是否足以滿足 IMPLEMENT_PLAN §8.1 每步 render-output 要求。
- Stage 5 correctness baseline freeze 尚未完成；Stage 6 profiling 數字仍不能授權修改 authoritative solver 或 HLSL。沒有執行 Windows/UCRT64 build、native regression 或 D3D11 runtime；人工 compile/debug logs 未修改，其既有 PASS 範圍不延伸到本輪 test page。

## 最新追加狀態（2026-12-21：interaction-conditioned profiler 與 ordinary／rise capture 分析）

### 最新 30 秒 profiler JSON

- [ordinary：silk_M_perf_1797858383783.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797858383783.json)：268 rendered frames、8.89 Hz、callback CPU mean 87.488 ms、1,319 fixed steps；skirtStep 24.876 ms、skirtFlush 28.186 ms、skirtFlushHemFacing 13.596 ms、scene GPU 29.983 ms、yarn-shadow GPU 3.788 ms。
- [rise：silk_M_perf_1797858484049.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797858484049.json)：223 rendered frames、7.39 Hz、callback CPU mean 101.330 ms、1,099 fixed steps；skirtStep 28.510 ms、skirtFlush 34.835 ms、skirtFlushHemFacing 16.936 ms、scene GPU 30.835 ms、yarn-shadow GPU 4.031 ms。
- 兩份 capture 的互動分布不同（ordinary／rise：stocking held 54／21 frames、settling 114／55、skirt pinched 25／45、camera orbit 15／8）。skirtConstraints 巢狀於 skirtStep；flush 的 mapping／separation／normals-bounds／hem-facing／edge-shadow 巢狀於 skirtFlush；reflexNormalRebuild 巢狀於 reflexPose。不可相加 parent／child。約 30 ms 的 sceneRender 是 GPU pass elapsed，rendererSubmit 是 CPU submission。pointerdown Raycaster 為事件驅動，不是 per-frame。
- 即使只看 skirtPinched=false（ordinary n=243、rise n=178），step mean 為 24.663／28.547 ms，flush mean 28.166／35.401 ms，hem-facing mean 13.611／17.237 ms；因仍不是相同 scripted trajectory，這只是後續 profiling 線索，不能當作 rise patch 的因果歸因或 optimization acceptance。
- 兩份均為 profilerVersion 2026-12-21-substage-v1 的 unscripted performance capture，不是 150-step HTML golden/reference JSON，也不能完成 Stage 5。

### 本輪 test-page 修改

- tests/html_test/silk_M.html 新增 summary.stageByInteraction，由既有 callback-entry frame.interaction 分組八個 boolean flags 的 true／false rendered frames；每組輸出 frame count、callback CPU、fixed-step 數及完整 stage distributions，記錄 unclassified frame count。這些是 capture 完成後的衍生摘要，不增加 RAF 內 timer 或更動 solver／render 路徑。
- 新版 profilerVersion 為 2026-12-21-substage-interaction-v1；既有兩份 JSON 保留原樣，不會偽裝為新版結果。更新後 test-page blob：26bbfff098b8cbd2e8dd393f5ee7757150e94af9。
- docs/IMPLEMENT_DETAIL.md §10.3、docs/WORK_LOG.md §64 與本文件已同步。V8 syntax parse 和 synthetic interaction-group assertions PASS；這不是目標 Chrome／WebGL runtime 驗證。

### 目前 gate 與限制

- Stage 0–4 已有大量實作及既有測試證據；tests/compile.log 記錄 Debug／Release build、math/profile/geometry/skirt regression 3,272,315 assertions、113-step native serial／parallel trajectory、jobs／wool／Win32 input 17/17 與 shader／PE audit PASS。tests/debug.log 另有既有 D3D11 runtime smoke。這些 logs 沒有因本輪文件／test-page 更新而重新產生，不應視為本輪 source 的重新驗收。
- Stage 5 correctness freeze 仍未完成。需在目標 Chrome 固定 browser／GPU／viewport／DPR／camera／lighting，ordinary／rise 各至少重複兩份 150-step capture；用 reference_repeatability.html 驗證同 scenario 的初始 pick、clock／trajectory、完整 state repeatability；再決定 per-field tolerances、完成 native decoder／comparator 並接入 regression。新收到的 30 秒 perf JSON 不含這個 correctness contract。
- Stage 5 前不修改 authoritative stocking／skirt solver 或 HLSL。Stage 6 performance attribution 亦須以已凍結的正確性基線作依據。沒有在本輪執行 Windows/UCRT64 build、native regression、目標 Chrome capture 或 D3D11 runtime。

## 最新追加狀態（2026-12-21：fixed-step reference clock 修正與最新 profiler 數據）

### 指定的兩份 30 秒 profiler JSON

- [silk_M_perf_1797857324302.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797857324302.json)：Chrome 159／Windows 10、1920×911、DPR 1；276 rendered frames、effective RAF 9.16 Hz、callback CPU mean 90.084 ms；1,361 fixed steps。主要 CPU stage mean：`physics` 12.187 ms、`skirtStep` 26.233 ms、`skirtConstraints` 23.707 ms、`skirtFlush` 30.557 ms、`skirtFlushHemFacing` 14.634 ms、`rendererSubmit` 2.686 ms。
- 第一份 GPU query：`sceneRender` n=273、mean 30.398／p50 31.028／p95 32.052 ms；`yarnShadow` n=274、mean 3.756／p50 4.902／p95 5.058 ms；disjoint／errors／dropped／skipped 均為 0，pendingAtEnd=5。
- [silk_M_perf_1797857407858.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797857407858.json)：相同 browser／viewport／DPR；252 rendered frames、effective RAF 8.35 Hz、callback CPU mean 98.536 ms；1,247 fixed steps。主要 CPU stage mean：`physics` 15.356 ms、`skirtStep` 26.900 ms、`skirtConstraints` 24.190 ms、`skirtFlush` 30.440 ms、`skirtFlushHemFacing` 14.679 ms、`rendererSubmit` 2.731 ms。
- 第二份 GPU query：`sceneRender` n=249、mean 31.436／p50 31.645／p95 32.188 ms；`yarnShadow` n=249、mean 4.412／p50 4.906／p95 5.095 ms；disjoint／errors／dropped／skipped 均為 0，pendingAtEnd=6。
- 兩份 profiler report 的 rendered callbacks 均執行 4–5 個 fixed substeps，沒有 zero-fixed frame。它們是 30 秒 unscripted performance capture，不是 150-step ordinary／rise correctness capture。Scene GPU scope 是該 pass 的 GPU elapsed，不是完整 frame/presentation；`rendererSubmit` 是 CPU submission。Parent／child stage 巢狀，不可相加。資料可顯示 GPU scene rendering 與 skirt step／flush 都有負載，但尚不能單獨歸因某個 shader／mesh；Stage 5 完成前不據此修改 solver 或 HLSL。

### Reference capture 時鐘錯誤與修正

- 使用者回報：`固定步長時鐘偏離預期：fixedSteps=0, dt=0.011111111111110858`。此錯誤來自 test harness：它將 `lastClock` 設為 `windEpoch`，再傳入 `windEpoch+n×STEP_SECONDS×1000`；`animate(ms)` 透過絕對 timestamp 相減重建 `dt`。回報 dt 比 IEEE-754 的 `1/90`（`0.011111111111111112`）少 `2.5326962749261384e-16`。Accumulator 當時為 0，因此嚴格的 `accumulator >= step` 不成立，該 frame 執行 0 個 substeps。這是 test-only clock quantization，不是原始 `silk.html` solver bug。
- `tests/html_test/silk_M.html` 現由 harness 對每個人工 callback 直接提供 `fixedDtSeconds=1/90` 及 `fixedWindTimeSeconds=(stepIndex+1)/90`；capture 時直接將當步 wind time 傳給 `drape.step()`，並 bypass idle-RAF gate。每個 frame 嚴格檢查恰好 1 step、dt 精確等於 `STEP_SECONDS`、accumulator 為 0、wind time 正確；每步及整次 capture 都清除 override。新增 `meta.clockMode=explicit-fixed-dt-and-step-wind-time`。
- 一般 RAF path 不變：仍由 display timestamp 計算 dt/wind，idle gate 與原 solver 的嚴格 `>=` 均保留；沒有 epsilon、solver、物理公式或 update order 變更。Authoritative `silk.html` 未修改。
- Test-page commit：[a630807](https://github.com/einekuhmachtmuh/silk/commit/a630807459514a5f4d0fec839986a24cf2581822)，blob `e3c34e4167438371ab6cd37f704bcca15d0df9be`。Repeatability utility commit：[0237e2d](https://github.com/einekuhmachtmuh/silk/commit/0237e2d67f678c244fad37f16510aba81168dacc)，blob `b3f690fc18bc13a9372e027e89df8a020c927b47`；`clockMode` 已納入 compatibility keys，缺少或不同值的 capture 會被拒絕混比。

### 驗證與限制

- V8 Function parser 已通過修改後的 `animate()`、reference capture harness 與 repeatability utility inline script。Synthetic arithmetic test 重現舊 dt 會執行 0 steps；新直接傳入 `STEP_SECONDS` 後 150 frames 恰好執行 150 steps，每 frame 一步且 accumulator 全為 0。Source checks 也確認 clockMode metadata／validation 及 override cleanup。
- 這些是 syntax／synthetic clock tests，不是目標 Chrome／WebGL integration。尚未執行 ordinary 或 rise 真實 capture，尚未產生 reference JSON，亦未確認目標 Chrome File System Access 寫檔。
- `tests/compile.log` 與 `tests/debug.log` 未更改；其中現有 Debug／Release、native regression 與 D3D11 runtime PASS 仍只適用原記錄的 source revision，不能當作本輪 HTML test-page 的實機驗證。本輪沒有執行 Windows/UCRT64 build、native regression 或 D3D11 runtime，也沒有使用 foundation branch source。
- Stage 5 correctness freeze 仍未完成。下一步須在目標 Chrome 固定 browser／GPU／viewport／DPR／camera／lighting，ordinary 與 rise 各自至少重複兩次；使用更新後的 `reference_repeatability.html` 比較初始 pick 與 150-step state。之後才可建立 per-field tolerances、native decoder／comparator 並接入 regression。在此 gate 完成前不修改 authoritative solver 或 shader。

## 前一輪狀態（2026-12-21：rise reference capture 搜尋修正）

### 問題與根因

- 使用者指出目前 fixed-step JSON 均為 ordinary；選擇 rise 時 exporter 顯示找不到可見 hosiery hit。
- 檢查 findPick('rise')、hitCloth()、beginGrab()、risePatch() 及原始 silk.html 語意後，確認失敗發生於 patch 建立之前的 picker：舊 findPick() 對 ordinary／rise 共用四個 cardinal yaw 與固定 10×11 NDC grid。rise 只接受 body-local contact y>2.72，且是兩個 hosiery UV charts 的窄 shared-stitch region；稀疏螢幕格點不是完整搜尋，會產生 false negative。錯誤訊息因此把「固定取樣沒命中」誤報成「找不到可見 hosiery hit」。
- beginGrab() 的 rise 分支仍依實際 hit barycentric anchor，透過 leg.riseIds 進入 risePatch() 的 shared riseStitches adjacency；並沒有證據顯示 rise solver／patch 演算法本身是此次啟動失敗原因。

### 修正

- ordinary 搜尋維持原本 10×11 NDC grid，不改其選點路徑。
- rise 專用搜尋從兩側 hosiery mesh 的非退化三角形建立 barycentric interior candidates；只有候選高度 y>2.72 且其 anchor 有有效 riseIds 才納入。
- 在八個 yaw views 投影候選點至 NDC，按 320×320 screen cells 去重，先測試畫面中心附近候選。每個候選仍呼叫原始 hitCloth() nearest-hit，因此前景 skin／briefs／其他 blocker 仍阻止穿透。
- 取得實際 hit 後，以實際 face／barycentric anchor 呼叫 risePatch() 作 read-only preflight；只有有效 anchor 且 nodes 非空才接受，避免 beginGrab() 後才因空 patch 進入失敗。
- reference JSON 的 meta.pick 增加 searchMethod、searchDiagnostics，記錄 candidate samples、projected cells、ray tests、visible hosiery hits、high hits 與 valid rise patches。搜尋失敗訊息也帶這些計數，便於區分幾何無候選、畫面無投影、被遮擋及 patch topology 無效。
- 同步強化 tests/html_test/reference_repeatability.html：ordinary 必須帶 coarse-ndc-grid 且 rise diagnostics 為 null；rise 必須帶 projected-rise-mesh-candidates，且 candidate／projected／ray／visible／high／valid-rise-patch 計數皆為正。舊格式或未完成 rise preflight 的 JSON 不會被當成同一個 capture contract 比較。Comparator blob：edd25ac3c45819f4167c27e93efc6cbc78eeff72。
- Rise picker source commit：cdc34a139bb3f48af5359bec0fca081761f34651；follow-up ordinary-height preservation commit：ae858dd79dd43f1da7bd26f6b144bc41e05eafe8；final test-page blob：82573dbb080fab54e87bcb9005c3ec00e7de4d3f。Authoritative silk.html 未修改。
- 遞迴檢查另確認 ordinary 必須保留舊條件 0.02≤body-local y≤2.72；已補回原高度排除條件，避免普通測試誤選 rise surface。

### 驗證與界線

- Rise search function 通過 V8 syntax parsing；synthetic fixture 證明原 10×11 coarse grid 不含測試投影點，但 mesh-projected candidate 可以找到對應 hit。
- Synthetic negative cases 驗證 nearest-hit blocker 不會被穿透，且 risePatch 回傳空 nodes 時候選不會被接受。
- 尚未在目標 Chrome／WebGL 實際執行 rise capture；目前不能宣稱 rise JSON 已成功產生。仍須以此版本在使用者環境執行一次 rise capture，確認真實可見表面及 150-step exporter 完成。
- 本輪未執行 Windows/UCRT64 build、native regression 或 D3D11 runtime；tests/compile.log／tests/debug.log 保持原樣，其人工 PASS 不受本輪 test-page 修改影響。Stage 5 仍未 freeze，ordinary／rise 各至少兩次重複性驗證與 native comparator／tolerances 仍待完成。


## 前一輪狀態（2026-12-21：新 profiler capture 與 HTML reference repeatability checker）

### 指定的兩份 30 秒 profiler JSON

- [silk_M_perf_1797855051198.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797855051198.json)（blob fe6d9f3a83232802c3930e5c96954cf4aca45189）：Chrome 159／Windows 10、1920×911、DPR 1；301 rendered frames、9.97 Hz；callback CPU mean 82.590 ms（p50 75.5／p95 128.2 ms）；1,473 fixed steps，mean 4.894／rendered frame。CPU stages：skirtStep 24.597 ms、skirtConstraints 22.175 ms、skirtFlush 30.432 ms、skirtFlushHemFacing 13.472 ms、skirtFlushSeparation 9.237 ms、skirtFlushNormalsBounds 6.671 ms、reflexPose 11.563 ms、reflexNormalRebuild 20.237 ms（147 samples）。
- [silk_M_perf_1797855095333.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797855095333.json)（blob 84540f9ca64dc0d33287be7403123c839b4fc90f）：相同 browser／viewport／DPR；259 rendered frames、8.59 Hz；callback CPU mean 93.074 ms（p50 90.6／p95 149.5 ms）；1,274 fixed steps，mean 4.919／rendered frame。CPU stages：skirtStep 25.470 ms、skirtConstraints 23.047 ms、skirtFlush 32.412 ms、skirtFlushHemFacing 14.909 ms、skirtFlushSeparation 9.315 ms、skirtFlushNormalsBounds 7.120 ms、reflexPose 16.252 ms、reflexNormalRebuild 22.375 ms（163 samples）。
- 第一份 GPU query：sceneRender n=297、mean 29.959／p50 30.959／p95 31.682 ms；yarnShadow n=298、mean 3.039／p50 4.827／p95 6.834 ms。第二份：sceneRender n=256、mean 27.362／p50 27.318／p95 31.589 ms；yarnShadow n=256、mean 3.762／p50 4.896／p95 6.813 ms。兩份 dropped／disjoint／errors／skipped 均為 0，pendingAtEnd 分別 7／6；樣本數與各自 301／259 rendered frames 相稱，沒有前一 capture 累加的跡象，與本輪前置修正的 per-capture reset 相符。
- 兩份均為 unscripted user interaction，不是固定輸入的 A/B 或 correctness capture。主場景 GPU scope 約 27–31 ms p50，是值得後續 attribution 的成本；尚無足夠 per-object GPU evidence 指定 shader／mesh 根因。rendererSubmit 是 CPU-side WebGL submission，不等於 GPU time，也不包括 display presentation。
- Parent／child stage 嵌套，不得相加：skirtConstraints 在 skirtStep 內；skirtFlushHemFacing／Separation／NormalsBounds 在 skirtFlush 內；reflexNormalRebuild 在 reflexPose 內。兩份共同顯示 in-place skirt constraints 是 step 的主要已量測子階段，hem-facing 與 panel separation 是 flush 的主要子階段；這只作 bottleneck attribution，不授權在 Stage 5 前改變 solver／derived-data order。
- renderBufferDirect raw timeline 各保存 4,096／實際 dropped 2,250、1,749 筆；GL API raw timeline 各保存 8,192／dropped 800、229 筆。完整 per-pass／per-method summary 仍由獨立 accumulator 計算。Raycast 分別為 56／75 次，全部來自 pointerdown，不是逐 frame picking。

### 新增 HTML reference repeatability checker

- 新增 [tests/html_test/reference_repeatability.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/reference_repeatability.html)，目前 blob baad4eb8b048ef3a0fc33ff6939b2b402b42e5d2。它是獨立 test page；使用者選取同一 scenario 的兩份 .json／.json.gz 後，驗證 schema／source hashes／browser／viewport／project overrides／wind／pick／150-step clock／release boundary，再逐欄位比較 initial state 與 150 frames。
- 比較器解碼 little-endian base64 typed arrays，列出 exact values、typed-array byte-equal count、最大 absolute／relative difference、first differing index，以及 structural／categorical mismatches；對不同 scenario、source、pick 或測試條件會拒絕當作同一組 repeatability sample。
- 它不自動產生 tolerances、不標記 comparisonReady、不比較 native、不接入 native regression；只解決 HTML capture 的前置重複性量測。獨立 HTML 不載入 silk_M.html／silk.html，故不增加 performance profiler 的量測開銷或改變 app runtime。
- 驗證：GitHub read-back blob baad4eb8b048ef3a0fc33ff6939b2b402b42e5d2；inline script 通過 V8 Function parser。Synthetic fixtures 通過 schema／150-step validation、array／object type mismatch、typed-array byte/value diff、full compare UI flow；這不是實際 Chrome file picker、gzip 或大型 JSON capture 驗證。

### 本輪影響與下一個 correctness gate

- 僅新增獨立的 test-only comparison page，並更新 IMPLEMENT_DETAIL §10.3、WORK_STATUS、WORK_LOG、LAST_WORK_REPORT。未改 silk_M.html profiler／capture code、authoritative silk.html、native C／HLSL／CSO／ABI、build scripts、native regression source、tests/compile.log 或 tests/debug.log；未使用 native-d3d11-foundation source。
- Stage 5 correctness freeze 仍未完成：目前沒有使用者提供的 ordinary／rise fixed-step reference JSON；新比較器只能檢查兩份 HTML references 是否可重現，並非 native comparator。仍須 ordinary 與 rise 各重複至少兩次，檢視所有 150-step state 差異、建立有依據的 per-field tolerances，再實作 native decoder／comparator 並接入 regression。
- 在上述 gate 完成前，不修改 stocking／skirt authoritative CPU solver、不做 HLSL／D3D11 shader optimization。現存 tests/compile.log 與 tests/debug.log 的既有 PASS 僅適用其原先已測 source revision；本輪沒有重新執行 Windows/UCRT64 build、native regression 或 D3D11 runtime。


## 前輪狀態（2026-12-21：HTML profiler substage 與 GPU query reset）

### 最新兩份 30 秒 capture

- `silk_M_perf_1797853407860.json`（blob `f0f723edeb65fee24acac240c88373e053700ff5`；[source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797853407860.json)）：Chrome 159／Windows 10、1920×911、DPR 1；322 rendered frames、effective RAF 10.89 Hz、rendered callback CPU mean 80.445 ms；1,544 fixed steps，mean 4.795／rendered frame。CPU stage mean：`reflexPose` 13.119 ms、`physics` 8.761 ms、`skirtStep` 23.570 ms、`fixedStepTransaction` 32.417 ms、`skirtFlush` 27.529 ms、`rendererSubmit` 2.577 ms。
- 該 capture 的 GPU query 回報：`sceneRender` n=320、mean 28.728 ms、p50 31.011 ms、p95 32.535 ms；`yarnShadow` n=321、mean 3.101 ms、p50 4.897 ms、p95 6.389 ms；dropped／disjoint／errors／skipped 均為 0，結束時 pending 3。這份數據與單次 capture 的 frame count 大致相符，但因舊版 profiler 沒有 per-capture reset，若錄製前同頁面已有其他 capture，仍可能累積；故只能暫作參考，不能當成已證實的獨立 GPU baseline。
- `silk_M_perf_1797853462015.json`（blob `86a0e7a3584909153527810269c09b8afd70fb10`；[source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797853462015.json)）：相同 browser／viewport／DPR；311 rendered frames、effective RAF 10.32 Hz、rendered callback CPU mean 79.684 ms；1,487 fixed steps，mean 4.781／rendered frame。CPU stage mean：`reflexPose` 11.313 ms、`physics` 10.283 ms、`skirtStep` 23.188 ms、`fixedStepTransaction` 33.560 ms、`skirtFlush` 27.507 ms、`rendererSubmit` 1.869 ms。
- 第二份 JSON 的 GPU query count 為 `sceneRender` 628、`yarnShadow` 630，約為該次 rendered frames 的兩倍。source audit 確認當時 `createGpuTimer().start()` 沒有清空上一輪 samples／counters，而 File System Access handle 允許同一頁面連續錄製。因此，在同一頁面連續錄製的使用情況下，第二份 GPU 統計包含先前 capture 樣本，**不能視為第二次獨立 GPU 測量**。舊 JSON 不保存 page-session boundary，無法只靠檔案確認錄製間是否重載頁面；故對第二份 GPU 數據採保守作廢處理。其 CPU frames／stages 在每次 capture 重新建立 report，仍可獨立解讀。
- 兩份 capture 都是未固定互動軌跡的 performance run，不是 A/B 測試或 HTML fixed-step oracle。兩份 CPU 數據一致指出裙料 `drape.step` 約 23.2–23.6 ms／rendered frame、`drape.flush` 約 27.5 ms、reflex/pose 約 11.3–13.1 ms；這些是 parent scopes，彼此及內層 scope 不可重複相加。GPU 第一份主場景約 31 ms p50 是待重新驗證的高成本候選，不足以作 mesh／shader root-cause attribution。Renderer CPU submission 約 1.9–2.6 ms；pointerdown raycast 是事件驅動而非每幀 picking，不能據此解釋持續掉幀。
- renderBufferDirect 的最慢 CPU calls 多次落在 yarn-shadow caster mesh（18,189 positions／104,928 indices），個別約 11–17 ms；這是 CPU-side per-call submission timing，不是該 mesh 的 GPU 執行時間。buffer upload 約 2.1 MB／rendered frame。不能把這些觀察直接等同某一 shader 或 GPU bottleneck。

### 本輪 test-page 修正

- `tests/html_test/silk_M.html` 新增 `profilerVersion=2026-12-21-substage-v1` 的 CPU substage timing：`drape.step` 拆為 `skirtAir`、`skirtIntegration`、`skirtConstraints`、`skirtQuietTail`；`drape.flush` 拆為 mapping、panel separation、normals/bounds、hem-facing、edge-shadow；`tickReflex`／`setLegPose` 拆為 state update、pose application、normal/seam rebuild、bounds rebuild、joined normals。子階段均巢狀於舊 parent scope，報表不可把 parent 與 children 相加。
- HTML instrumentation commit：[a3ef0ba](https://github.com/einekuhmachtmuh/silk/commit/a3ef0ba37646a5c0ff0dc2be915a971259d03940)；同檔後續修正 GPU query lifecycle 的 commit：[97e53aa](https://github.com/einekuhmachtmuh/silk/commit/97e53aa0cf76fd342fdef2b70dc9ac831f8c4f53)；目前 HTML blob `cccb52f8ef40c29e6a3a328328cff61eb3bd449e`。
- 修正 `gpuTimer.start()`：每次 capture 開始時清空 `yarnShadow`／`sceneRender` 樣本陣列並重設 dropped／disjoint／errors／skipped counters，確保同一頁面連續錄製的 JSON 不再累加前一次 GPU 樣本。
- `docs/IMPLEMENT_DETAIL.md` §10.3 已同步 CPU stage 邊界、巢狀規則及 GPU query reset；commit：[67f2e0e](https://github.com/einekuhmachtmuh/silk/commit/67f2e0e34e7f0835d2892b1d192680066ba85533)。

### 影響檢查與驗證邊界

- 僅修改 test-only `tests/html_test/silk_M.html` profiler timing／GPU query bookkeeping，以及 `docs/IMPLEMENT_DETAIL.md`。沒有更改 authoritative `silk.html`、HTML fixed-step reference capture、physics／drape／collision／render update order、native C／HLSL／CSO／ABI、build scripts、pointer input 或人工 `tests/compile.log`／`tests/debug.log`；沒有使用 `native-d3d11-foundation` source。
- 修改後的 main HTML script 與 profiler script 均通過 V8 Function syntax parsing。另以 mock WebGL query context 抽取並執行同一 `createGpuTimer()` 實作，驗證第一輪樣本／disjoint counters 與第二輪新樣本彼此獨立；這是 synthetic lifecycle test，不是 Chrome／GPU 驗證。
- 本輪沒有在目標 Windows Chrome／GPU 重跑 profiler；沒有執行 MSYS2 UCRT64 Debug／Release build、native regressions 或 D3D11 runtime。既有人工 logs 沒有修改，不能視為本輪驗證。
- **Stage 5 correctness freeze 仍未完成**：ordinary／rise HTML fixed-step reference 仍待各至少重複兩次、逐欄位檢查 repeatability、建立 tolerances 並接入 native comparator。故本輪不改 native solver／renderer／shader，也不宣稱已找到可直接實作的性能根因。
- 下一步：在目標 Chrome 以修正版頁面重新載入，固定 viewport／DPR／camera／lighting／GPU，連續至少兩次錄製 30 秒 profiler，確認每份 GPU sample count 約與各自 rendered frames 同量級且 counters 不累加；之後使用新增 substage 數據定位 skirt PBD/collision、flush derived work、reflex geometry rebuild 的相對成本。Stage 5 golden baseline 仍是任何 authoritative solver 變更的前置 gate。


## 前次人工驗證證據（2026-12-20；目前最新人工 logs 見本文末端 checkpoint）

### tests/compile.log

- Debug：math／profile／geometry／skirt regression **3,272,315 assertions PASS**；stocking-to-skirt native serial／parallel fixed-step trajectory **113 steps matched**；jobs regression PASS；wool deterministic test PASS（512×512 RGBA8、26,165 raised-fibre pixels、green channel [72,229]）；Win32 input integration **17/17 PASS**。
- Debug 與 Release 各編譯 **19 個 SM5.0 shader entrypoints**；兩者的 package／PE import audit PASS。
- Release 按政策不建置或執行 standalone math／jobs／wool／Win32 regression executables。
- App 的 PE imports 沒有 D3DCompiler、MSYS2 或 MinGW runtime DLL dependency；build-time shader checker 的 D3DCOMPILER_47.dll 不屬於 app package。

### tests/debug.log

- Win32 integration session 17/17 checks PASS；隨後 app 成功建立 **D3D11 Feature Level 11_1** device，不再出現舊版 SDKLayers 缺失造成的 DXGI_ERROR_SDK_COMPONENT_MISSING。
- Skin、torso、briefs、hosiery、skirt／wool／hem、per-leg yarn-shadow 等 renderer resources／material pipelines 初始化成功。
- Debug app 執行 **176 frames**，含 ordinary leg patch、rise patch、release settling 與 settling 期間 re-grab 路徑，最後正常 shutdown。
- Log 結算 13 CPU metrics、2 GPU metrics、4 dropped GPU queries、0 GPU query errors。`renderer.scene_draw_gpu` 平均 **27.8526 ms（n=172）**，`renderer.yarn_shadow_gpu` 平均 **0.7736 ms（n=77）**；兩者是局部 GPU scopes，均不是完整 frame time 或 FPS。

使用者本輪另回報最新 Debug／Release 畫面顯示正常。這是使用者提供的實機視覺觀察；Debug log 記錄的是 Debug runtime，Release 證據則是 compile/package log 加上使用者回報，不能混寫成 Release runtime log。

## 目前實作狀態

- **Core scene／geometry／interaction**：native geometry owners、camera、ray picking、pointer lifecycle、ordinary／rise patch、stocking CPU solver、release settling、body reflex／pose、body transform 與 skirt CPU simulation 已整合。
- **Renderer／materials**：11-slot renderer、skin／torso／briefs／skirt 專用 passes、hosiery far-to-near ordering 與兩側透明 passes、intact-yarn shadow caster／receiver，以及 skirt hem-edge map 的 GPU consumer 已 source-integrated；最新 Debug runtime log 記錄相應 resources／pipelines 初始化。逐材質 pixel/reference comparison 與實物 120D calibration 仍未完成；額外 D3D11 Debug Layer validation 屬 optional diagnostic，不是一般 Debug／Release 啟動 gate。
- **Stage 3B input**：Win32 integration replay 17/17 PASS；它使用 production WndProc，但 `WM_ACTIVATEAPP(FALSE)` 是注入訊息，不等同跨 process Alt+Tab，也不等同實體滑鼠硬體測試。
- **Stage 4 solver**：stocking→contact deposit→skirt fixed-step transaction 已整合；113-step native serial／parallel trajectory 已匹配。這只能證明該 native trajectory 的兩個執行路徑相同，不代表與 HTML 完整等價。
- **Stage 5 correctness freeze**：仍未完成。完整、獨立的 HTML fixed-step reference dataset 與 per-field/per-step tolerances 尚不存在。現有 no-pinch pull-swing checkpoints、mixed display/fixed-step clock regression 及 native serial／parallel comparison，皆是局部測試，不可替代完整 HTML oracle。
- **Build／package**：最新 compile log 的 Debug／Release build、19 個 SM5.0 entrypoints、package／PE audit 均 PASS；clean-machine deployment／首次啟動驗收尚未完成。
- **Performance**：目前有 native Debug CPU QPC／局部 GPU timestamp，以及 HTML test page 的 30 秒 CPU stage／WebGL／非同步 GPU profiler。最新 unscripted capture 約 10.3–10.9 rendered Hz，HTML skirt step 約 23 ms、flush 約 27.5 ms／rendered frame；第一份主場景 GPU p50 約 31 ms 仍待修正後重測，第二份舊 GPU 統計受跨 capture 累加缺陷影響，不採用。這些不是穩態 FPS baseline，也未證明單一 shader／mesh root cause。Stage 5 correctness freeze 之前不改 authoritative CPU solver。Picker 仍是 triangle scan；BVH/refit 是待 profiling 證實收益後才考慮的 optimization，不列為 correctness blocker。


## 前輪 HTML profiler 更新

- HTML test profiler attribution commit：[15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf](https://github.com/einekuhmachtmuh/silk/commit/15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf)；frame interaction follow-up commit：[b15647a8e82dbc03fd16fec317714ccd2ace2a48](https://github.com/einekuhmachtmuh/silk/commit/b15647a8e82dbc03fd16fec317714ccd2ace2a48)。兩者只修改 `tests/html_test/silk_M.html`，final blob `c512e62d90f3be420afabeed61ad392d87f23815`。原始 `silk.html`、native C／HLSL／CSO、build scripts 與人工測試 log 未修改。
- 保留原有 15 秒 capture、callback／frame interval、clamped display dt、accumulator remainder、實際 fixed-step count、CPU scopes、GPU timer capability check、input timing、Raycaster 與 WebGL draw／buffer counters。
- 新增 renderer `renderBufferDirect()` per-call CPU timing：記錄 `yarnShadow`／`sceneRender` pass、object／material name/type、material side／transparency／depthWrite、geometry position/index count、group range 和 per-call duration；raw sample 上限 4096，summary 提供 by-pass 與最慢呼叫。
- WebGL draw／buffer methods 現在保存 per-call method/category/frame/duration，raw sample 上限 8192；summary 按 API method 分組並列出最慢呼叫。這些時間均巢狀於 renderer CPU submission，不可與外層 scope 相加，也不代表 GPU execution time。
- 每個 RAF frame 增加 read-only interaction snapshot：stocking held／settling、skirt active／pinched／pinned、camera orbit、pointer capture、keyboard；draw／GL API samples 用 frame index 對回狀態，讓慢呼叫能與實際操作階段關聯。
- 修正 Raycaster input attribution：測試頁的 `capturePointer(e)` 以 `hitCloth(e.type)` 傳入 pointer event type，nearest-hit tag 將事件型別附加至對應 Raycaster sample；其他 raycast 仍可標記 `other`。
- `yarnShadows()` 與主場景 `renderer.render()` 外的 profiler-only pass marker，令 GPU timer extension 不支援時仍可分類各自 CPU draw submissions。GPU query 如有支援仍只非阻塞 poll；不呼叫 `gl.finish`、Flush 或同步 readback。
- 遞迴影響檢查：`hitCloth` 只新增診斷參數，不改變 nearest-hit、blocker／hem／mask、return value、pointer capture、patch／drag 或 solver；renderer／GL wrappers 只在 recording 時呼叫原方法，保留 receiver／arguments／return／exception；pass marker 不改動 render order。探針有額外 CPU timing／sample allocation overhead。
- 驗證：前輪 GitHub read-back 確認兩個 profiler commits 均只改一個 test HTML file，profiler script 及修改後 `hitCloth()`／`animate()` function bodies 通過 V8 syntax parsing，各次 source replacement anchors 均唯一命中。其後指定的 15 秒 JSON 已包含 per-draw／per-API samples、frame interaction snapshots 與 pointerdown Raycaster attribution；但本輪剛調整的 30 秒版本尚未在 Chrome／WebGL 實機執行。

## 最新 HTML 性能資料（2026-12-21 17:19 capture）

- 來源：[tests/html_test/silk_M_perf_1797844796969.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797844796969.json)，blob `4324b1f45dc2607392ad690854ac0ea7b2a9431e`。Capture `2026-12-21T09:19:40.546Z` UTC（台北 17:19:40）、Chrome 159／Windows 10、1920×911、DPR 1、15 秒。
- 14 rendered callbacks；frame interval mean **1,192.269 ms**、p95／max **1,550 ms**，effective RAF **0.84 Hz**。Callback CPU mean **308.586 ms**、p95／max **624.5 ms**；14 個 display dt 全部 clamp 至 55 ms；實際 fixed steps **69**（mean 4.929／callback，max 5）。
- CPU stage mean：`rendererSubmit` **179.007 ms**；`skirtStep` 33.021 ms；`skirtFlush` 35.693 ms；`physics` 21.000 ms；`reflexPose` 19.464 ms；`yarnShadowUpdate` 12.200 ms。Fixed-step transaction 54.079 ms 包含內部 solver stages，不可與子 stages 相加。
- `renderBufferDirect` 有 **317** samples（295 sceneRender／22 yarnShadow）；mean **6.850 ms**、p95 **13.9 ms**、max **241.2 ms**。最慢呼叫屬 sceneRender、21,349 positions／124,416 indices、transparent=true、depthWrite=false；objectName／materialName 均為 null，尚不能精確辨識 mesh。單次慢呼叫不能直接代表每 frame 穩態成本。
- `drawElements` 317 calls：mean **0.991 ms**、max **161.9 ms**；`bufferSubData` 161 calls：mean **2.021 ms**、max **160.3 ms**；`bufferData` 44 calls：max **0.3 ms**。這些是巢狀於 renderer submission 的 JavaScript／WebGL API CPU 呼叫時間，不是 GPU execution time，也不可與外層 scope 相加。
- Input events **218**；Raycaster **40** 筆且全部正確標記為 `pointerdown`，mean **25.075 ms**、p95 **53.6 ms**、max **101.4 ms**。Pointer event 到下一個 rendered RAF callback 返回的平均值約 **396–426 ms**（依事件類型），max **809.9 ms**；event timestamp age 不是 OS hardware latency 或實際 display presentation latency。
- `EXT_disjoint_timer_query_webgl2` supported，但 yarnShadow／sceneRender 都沒有已完成 samples；capture end 尚有 **28 pending**，disjoint／errors／skipped 均為 0。GPU 執行時間與 driver/backpressure 因果仍未確定；不得由 CPU GL call duration 推論 shader 是唯一瓶頸。
- 結論：嚴重 frame starvation 已再次重現；15 秒仍只有 14 個 callbacks，故延長至 30 秒以取得更多歸因樣本。這不是穩態 FPS 測量，也不會自行改善掉幀。測試頁 profiler 已改成 30 秒、64 query slots；尚未經 Chrome／WebGL 實機確認。

## Stage 5 correctness baseline

- **仍未完成**。現有 profiler 只輸出 timing／WebGL counters，沒有逐 fixed substep 的 stocking node／velocity、collision／stitch-copy、contact field、skirt pos／prev 或 tolerances；native serial／parallel matching 不能充當 HTML golden oracle。
- 下一個正確性閘門仍是獨立、可重複的 HTML reference capture：凍結 deterministic initial state、display/fixed clock、input／wind trajectory，逐 substep 保存必要 state，再接入 native regression。不能用 unscripted performance run 產生的 state 或 native 自產資料冒充 oracle。


## 本輪 profiler 30 秒延長（2026-12-21）

- Source commit：`19c83a5b69ab73d559b88e6aee2fd9517855d8f9`；`tests/html_test/silk_M.html` 的 `DURATION_MS`／按鈕標籤改為 30 秒，WebGL asynchronous query pool 由 32 增至 64。Profiler 其餘 timing scopes、input attribution、interaction snapshots 與應用程式更新順序未改。
- Detail commit：`c06a5c9bee7d40eb061973c76f76181300ade556`；同步 `docs/IMPLEMENT_DETAIL.md` §10.3。
- WORK_LOG commit：`40f52f1737f12f6a2b21ccce4d0a00f4381e9463`；記錄 JSON 判讀、改動與影響界線。
- 這只是測試採樣容量調整，沒有證明 GPU queries 會在 30 秒內完成。仍使用 availability polling，禁止同步 query wait／`gl.finish`／Flush；Chrome／WebGL 新 capture 待實機測試。
- 本輪沒有修改 authoritative `silk.html`、native solver／renderer／HLSL、build、ABI 或人工測試 logs；沒有重跑 Windows build／native regression／D3D11 runtime。

## 已核實、不得再列為「尚未實作」

1. `src/renderer_pick.c::silk_renderer_pick_surface` 讀取 pose 後的 live leg-skin／stocking mesh arrays；skirt simulation initialized 時讀取 simulation-owned current outer／hem meshes。`src/main.c`、renderer、picker 與 drag 共用同一 `SilkBodyTransform`。
2. Yoke／abdomen／pelvic saddle／briefs／waistband 是 body-local 靜態 geometry，並非缺少每幀獨立 deformation update；它們隨共同 body transform 映射。不可把「靜態 rest mesh」誤判成 picker 未同步。
3. Skirt simulation owner 在 dirty flush 時產生 192-bin RGBA hem-edge profile；renderer 建立／更新 192×1 texture，HOSIERY／skin／briefs shader consumers 取用。它不是每腿 1024×1024 intact-yarn depth／coverage target。
4. Hosiery far-to-near transparent draw ordering、Cull Front／Cull Back passes、alpha blending、depth-write disabled，以及 per-leg intact-yarn shadow passes均已 source-integrated；尚待的是逐材質 reference／pixel acceptance，不是缺少這些 source paths。
5. 一般 Debug 使用 Direct3D core runtime，不強制要求 SDKLayers／D3D11 Debug Layer；Feature Level 11_1 仍是硬性要求。

## 下一個工作閘門

1. **先完成 performance attribution retest**：以更新後的 `tests/html_test/silk_M.html` 固定 viewport／DPR／camera／lighting／browser／GPU，重做 30 秒裙料／絲襪拖動及左右鍵 orbit；檢查 `summary.renderBufferDirect`、`renderCalls[]`、`summary.glApiCpuMs`、`glApiCalls[]` 與已修正 pointerdown association 的 `raycasts[]`。在得到這份新 JSON 前，不宣稱本輪找到單一 draw／API root cause，也不據此提交 renderer optimization。
2. **Stage 5 correctness freeze 仍是 solver 修改前的硬閘門**：獨立建立 deterministic HTML reference capture，凍結 initial state、display/fixed clock、input／wind trajectory，逐 substep 保存 stocking node／velocity、collision／stitch-copy、contact field、skirt simulation state 及 tolerances，再接入 native regression。不能用 unscripted performance capture 或 native 自產資料冒充 HTML golden oracle。

其餘未完成 acceptance：逐材質 pixel/reference comparison、120D 實物校準、真正 OS Alt+Tab/deactivation 與實體滑鼠 smoke、clean-machine deployment、完整 Release frame pacing／性能基線。只有 Stage 5 correctness freeze 完成，且 profiler 證實 picker 是瓶頸時，才評估 BVH/refit。

## 測試與驗證政策

1. `scripts/build.sh debug` 必須持續執行完整 `make test`；目前所有 math／geometry／camera／picking／physics／jobs／wool／Win32 tests 仍保護 active contracts，不因單次 PASS 而退役。
2. `scripts/build.sh release` 不執行 standalone regression executables；仍須完成 app／CSO build、package 與 PE audit。
3. 不修改或覆寫人工 `tests/compile.log`／`tests/debug.log` 以製造本輪測試結果。這次讀取的是 repository 現存 blob；本輪沒有在此環境重跑 Windows/UCRT64 build 或 D3D11 runtime。
4. 白色 diagnostic background 依 WORK_PROMPT 保留，除非使用者明確要求移除。
5. 本輪沒有修改 C／HLSL／CSO／Makefile／build script，也沒有複製 `native-d3d11-foundation` 程式碼。

## 本輪進度（2026-12-21）：最新性能 JSON 與 HTML fixed-step capture

### 最新性能 JSON

- 檢查 tests/html_test/silk_M_perf_1797848605577.json，blob 10d5c2e2c5ba94fe43b79aa4df3580a526843edc。30 秒 capture 僅 31 rendered callbacks，effective RAF 0.97 Hz；callback CPU mean 229.574 ms／max 709.6 ms。
- rendererSubmit CPU mean 133.49 ms／p95 334.3／max 518.9；skirtStep mean 28.126 ms、skirtFlush 29.429 ms、physics 20.165 ms。renderBufferDirect 688 samples mean 5.602 ms／max 448.7 ms；drawElements max 152.8 ms，bufferSubData max 164 ms。Renderer／GL timings are nested CPU submission scopes and are not GPU elapsed time。
- Raycaster 36 次、mean 20.047 ms／max 46.9 ms，尚不足以把 BVH 列為優先瓶頸。GPU timer 僅完成 1 筆 sceneRender sample（697.641 ms），結束時 60 pending；不能據此推論 GPU 穩態或指定 shader／mesh／driver 為根因。
- 此 JSON 是 30 秒、非固定互動軌跡的 performance capture，不包含逐 substep solver state；不得作為 Stage 5 correctness oracle。故本輪不改 renderer、HLSL 或 authoritative solver。

### HTML reference capture 工具

- Test-page commits c90009d5de47df806372e0c1f40e13b1ac246e26（初版）及 aac1a6a9a328411ca16211e35b2895d11dadf508（狀態欄位補全）；最終 tests/html_test/silk_M.html blob 為 c5841798da668b2269615aa1742bec2ab5395bf3。新增 ordinary leg patch 與 rise stitch patch 兩種 capture；透過既有 hitCloth()／beginGrab()／targetFromVector()／release() 建立場景和輸入，不重寫 solver。
- 每個 synthetic display frame 固定 1/90 s 且驗證恰好一個 fixed substep；總共 150 frames：前 45 個 frame 執行 world-space drag，step index 45 release，之後 104 個 frame settle。風固定為 enabled／strength 1，capture 暫時覆寫 reduced-motion simulation 差異，並將偏好與來源版本寫入 metadata。
- 保存 initial patch topology／neighbors／copies、legs rest／calmRest／pose／colliders、dress-hull fields、drape constraints／exposure／mapping，以及每步 stocking node／velocity／position／normal／stretch／copies、grab anchorIndex／anchorRest／contactNode／releaseLift、tension、planeNormal、leg pose／collider centers、contact field、drape position／previous／airSpeed／flowDelay／exposure、skirt／hem render state、edge-shadow pixels、reflex／swing／body matrix。Typed arrays 使用 little-endian base64，優先 gzip JSON。Capture 結束後在恢復正常 RAF 前重設 synthetic clock／accumulator，避免時間戳交接造成額外 fixed-step burst。
- docs/IMPLEMENT_DETAIL.md §10.3 已同步上述 input、clock、state coverage、輸出格式及限制；最終 detail commit 612b4d1394cfa1b78e948a64fbaef0ff76dc1ce4，blob 8baafb44eb1b53104dc13efdc2ae33760a93b86e。
- Harness output 故意標示 comparisonReady=false、tolerances=null。它不 dispatch DOM PointerEvent，也不取代 Win32 input replay；尚需 ordinary／rise 各重複擷取、檢查 bitwise／numeric repeatability、制定逐欄 tolerances，並接入 native regression，Stage 5 才能完成。

### 影響與驗證界線

- 本輪變更檔案包括 tests/html_test/silk_M.html、docs/IMPLEMENT_DETAIL.md、docs/WORK_STATUS.md、docs/WORK_LOG.md 與 docs/LAST_WORK_REPORT.md；authoritative silk.html 保持 blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec。沒有修改 native C／HLSL／CSO／ABI、build scripts、manual tests/compile.log／tests/debug.log，也沒有使用 native-d3d11-foundation source。
- GitHub read-back 後，最終 test-page blob c5841798da668b2269615aa1742bec2ab5395bf3 的 7 個 script blocks 均通過 V8 syntax parsing；source structure 確認只存在一個 after-frame hook，並確認 exposure／calmRest／anchorRest／contactNode／planeNormal 等欄位存在。此為 syntax／structure check，不等於 Chrome／WebGL runtime test。
- 本環境沒有執行 Chrome／WebGL capture、Windows/UCRT64 build 或 D3D11 runtime；尚未產生 ordinary／rise reference JSON。既有 Debug／Release PASS 記錄只適用於先前已測試的 native source revision，不覆蓋本輪 test-page change。

### 下一個工作閘門

1. 在目標 Chrome／GPU 環境分別執行 ordinary 與 rise capture；各至少重複兩次，下載輸出的 JSON／JSON.GZ，核對 metadata、150 frames、固定 dt／substep count 和重複性。
2. 取得資料後建立 native decoder／comparator，對照每步 stocking、contact、drape／skirt 與 derived states，再以數據決定逐欄 tolerances；完成 Stage 5 freeze 前不改 authoritative solver。
3. 另外的性能根因仍需同條件下可完成的 GPU samples 與 mesh／draw identity 證據；目前 30 秒 JSON 不足以支持 renderer／shader 優化決策。


## 本輪進度（2026-12-21）：HTML test JSON 直接寫入資料夾

- tests/html_test/silk_M.html source commit：6266e06717d6206c44a29951c28b3afb45cf5370；blob：50714c4d80bf895b2d02de2c7a409566fc1f4060。共用 window.__silkTestOutputDirectory 以 File System Access API 取得 readwrite directory handle。第一次按下 profiler 或 ordinary／rise capture 時選取 tests/html_test；同一頁面工作階段共用，重新載入後重新選取。
- 30 秒 performance JSON 與 150-step ordinary／rise reference JSON／JSON.GZ 皆直接寫入授權目錄；檔名帶 timestamp。capture 完成後才執行 write／close，不在 render／fixed-step 迴圈做 file I/O。寫入失敗保留報表並允許重新選取資料夾重試；reference report 待存期間會鎖住下一次 capture，避免覆寫。
- silk_M_chrome.bat、GPU flags、authoritative silk.html、native C／HLSL／CSO／ABI／build、tests/compile.log、tests/debug.log 均未修改。
- 驗證：GitHub read-back 的 6 個 inline JS blocks 通過 V8 syntax parser；確認舊 createObjectURL()／anchor download 匯出路徑為 0，共用 writer 與兩個輸出流程均存在。Mock File System Access 測試通過 picker／handle reuse／file handle／writable／write／close 路徑。
- **未完成實機驗證**：本環境無法啟動使用者的 Windows Chrome --app／HD 4400，也未實際呼叫 folder picker 或寫入目標磁碟；不能宣稱已確認目標 Chrome policy／driver 可成功儲存。首次使用須在 picker 選取 tests/html_test。未重跑 native build／regression／D3D11 runtime。


## 本輪進度（2026-12-21）：HTML profiler raw sample overflow 完整統計

### 指定 30 秒性能資料

- `tests/html_test/silk_M_perf_1797852364549.json`（blob `0c48c1d395d06b87021e2f9362565dbc062dbe5c`）：Chrome 159／Windows 10、929×973、DPR 1；capture 30 秒。257 callbacks／246 rendered frames，effective RAF 8.51 Hz；callback CPU mean 99.857 ms，rendered callback mean 104.319 ms。1,195 fixed steps，mean 4.858／rendered frame。
- 該次 CPU stages mean：`reflexPose` 16.837 ms、`physics` 19.111 ms、`skirtStep` 26.437 ms、`fixedStepTransaction` 45.684 ms、`skirtFlush` 31.765 ms、`rendererSubmit` 2.084 ms；transaction 與其內部 fixed-step stages 不可重複相加。`renderBufferDirect` raw samples 4,096，overflow 1,409；GPU timer extension 不支援。
- `tests/html_test/silk_M_perf_1797852527077.json`（blob `02b83bba2608a399b4eb3947da0dff0e8d8c3dde`）：相同 browser／viewport／DPR；297 rendered frames，effective RAF 9.84 Hz；callback CPU mean 87.963 ms。1,457 fixed steps，mean 4.906／rendered frame。
- 該次 CPU stages mean：`reflexPose` 15.256 ms、`physics` 10.450 ms、`skirtStep` 26.386 ms、`fixedStepTransaction` 36.938 ms、`skirtFlush` 29.212 ms、`rendererSubmit` 1.911 ms。`renderBufferDirect` raw samples 4,096，overflow 2,595；`glApiCalls` raw samples 8,192，overflow 1,417；GPU timer extension同樣不支援。
- 兩份 capture 都是 unscripted performance run，不是 fixed-step correctness oracle。兩次均未取得 GPU elapsed samples，故不能作 GPU bottleneck 判斷。CPU stages 是 profiler scopes，transaction 包含內部工作；不能把所有 stage 相加，也不能僅憑這兩份報表決定改動 solver／renderer。RendererSubmit 是 CPU WebGL submission，不是 GPU 執行時間。

### 本輪修正

- `tests/html_test/silk_M.html` 最終 source commit：`835366fa774e329f1929cba575ed99e0756e87ab`；blob：`dc413ec177d649912af4ed478eba0ca31b82c74b`。
- Raw per-call timeline 上限仍為 `renderCalls=4096`、`glApiCalls=8192`。每次攔截到的 render call duration 另寫入 per-pass numeric accumulator；draw／buffer API duration 另寫入 per-method accumulator。Summary 的 render count／distribution／pass distribution，以及 GL method count／distribution／total，現在以完整 capture 的 accumulator 計算，不再只看 raw prefix。
- 新增線上 bounded top-K retention：全程最慢 16 個 render calls、12 個 GL API calls；不需為此保存所有 per-call object。新增 `rawSamplesStored`／`rawSamplesDropped` 與 `glApiRawSamplesStored`／`glApiRawSamplesDropped`，並在 metadata 說明 raw timeline 是 bounded detail、summary 涵蓋全程。Top-K 以未四捨五入 duration 排序，輸出時才按既有精度格式化。
- 此修改不會回填已產生的兩份舊 JSON；被 raw sample cap 丟棄的逐呼叫紀錄無法從既有檔案還原。完整 per-call distribution 必須由新版測試頁重新 capture。
- `docs/IMPLEMENT_DETAIL.md` §10.3 已同步；detail commit：`b5311359de73497a991721bb65afd5ad16fc66cb`，blob：`26b6e90b093e09b331b3bad628ce64e15a90d518`。

### 遞迴影響與驗證界線

- 修改只在 test-only profiler wrapper／summary accumulator；沒有改變 HTML `animate()`、`physics()`、`drape.step()`、`drape.flush()`、pointer handling、reference capture clock／input path、File System Access writer 或 authoritative `silk.html`。沒有修改 native C／HLSL／CSO／ABI、build scripts、native tests、`silk_M_chrome.bat` 或人工 `tests/compile.log`／`tests/debug.log`；沒有使用 `native-d3d11-foundation` source。
- 驗證：GitHub read-back 確認修改後 profiler script 通過 V8 Function syntax parsing；synthetic accumulator test 以 6,000 render samples 與 10,000 GL samples 驗證完整統計 count／mean／percentile／max、raw cap／overflow 及全程 top-K retention。此為 source／synthetic test，不是 Chrome／WebGL runtime test。
- 尚未在目標 Chrome／GPU 重跑 profiler，故本輪不能宣稱實際報表已證明新的 overflow summary 行為；尚未重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。人工 build/debug logs 保持原樣，原有 PASS 仍只對應其測試版本。
- Stage 5 correctness freeze 仍未完成；ordinary／rise HTML reference capture 的至少兩次重複性驗證、native decoder／per-field comparator、tolerance 建立與接入 regression 仍是下一道 correctness gate。

## 最新追加狀態（2026-12-21：150-step reference capture schema V2 與指定 profiler JSON）

### 使用者指定的最新 30 秒 profiler captures

- [ordinary：silk_M_perf_1797859895166.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797859895166.json)，blob 3c8acceb6a97214ad94bdd2df6152a8f18c4dd75：30 s、274 rendered frames、9.10 Hz、1,352 fixed steps；callback CPU mean 87.918 ms。主要 CPU means：physics 7.258 ms、skirtStep 26.779 ms、skirtConstraints 24.273 ms（巢狀於 skirtStep）、skirtFlush 30.364 ms、skirtFlushHemFacing 14.545 ms（巢狀於 skirtFlush）、rendererSubmit 2.008 ms。GPU query：sceneRender n=272、mean 29.778 ms；yarnShadow n=273、mean 4.266 ms；dropped／disjoint／errors／skipped 均為 0。
- [rise：silk_M_perf_1797859963705.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797859963705.json)，blob 9c8881edfeaf31947d89ef7ad0c01cbda1492c54：30 s、321 rendered frames、10.64 Hz、1,574 fixed steps；callback CPU mean 82.913 ms。主要 CPU means：physics 4.678 ms、skirtStep 26.995 ms、skirtConstraints 24.488 ms（巢狀）、skirtFlush 31.386 ms、skirtFlushHemFacing 15.010 ms（巢狀）、rendererSubmit 2.040 ms。GPU query：sceneRender n=319、mean 28.597 ms；yarnShadow n=319、mean 3.204 ms；dropped／disjoint／errors／skipped 均為 0。
- 兩份都是 30 秒 unscripted profiler captures，不是 150-step correctness oracle，也不是 matched ordinary/rise A/B。互動狀態與 frame／substep 數不同，不能把 callback／stage 均值差異歸因於 patch scenario。CPU parent／child stages 不可相加；rendererSubmit 是 CPU submission，sceneRender／yarnShadow 才是非同步 GPU query scope。兩檔的 bufferUploadBytes 約 695.9／715.6 MB 是 30 秒累計上傳流量，不是 JSON 檔案大小或常駐記憶體。

### V2 reference exporter

- 原 V1 每一 frame 都重複保存完整 skirt position／normal、hem-facing position／normal、edge-shadow pixels，並將每個 patch node 的 rest／position／normal／stretch 與 stitch copies 一起重存；這些大部分屬於固定資料或由每步 solver state 推導出的 derived outputs。
- tests/html_test/silk_M.html 現改用 schemaVersion=2：仍嚴格執行 150 次、每次 1/90 s 的 fixed steps，保留每步 stocking displacement／velocity／previous、leg pose／collider centers、reflex／swing／body transform、sparse contact field、完整 drape dynamic arrays 與 clocks／inputs；topology、rest、links、mapping 等固定資料只在 initial 存一次。
- Hosiery patch position／normal／stretch／stitch-copy outputs 與 skirt／hem／edge-shadow derived arrays 改為在 step indices [0,44,45,46,74,119,132,133,149] 保存完整 checkpoints；其餘 141 frames 不再重複寫入這些 derived render arrays。150 個 physics steps 未減少。
- tests/html_test/reference_repeatability.html 支援 V1 與 V2；V2 會驗證每步 8-float/node dynamic layout、9 個 checkpoint 的位置及 geometry descriptors，並逐欄比較所有 per-step dynamic state 與 checkpoint outputs；缺 checkpoint 或陣列長度錯誤會拒絕比較。不同 schemaVersion 不可混比。
- 這是對大檔案的結構性減量，尚未取得目標 Chrome 的實際 gzip 大小；不可宣稱已實測減少多少 MB。此格式將 full render-derived output 降為 checkpoints，與 IMPLEMENT_PLAN §8.1 原「每步 render vertex」資料要求存在明確差異；Stage 5 仍須確認這 9 個 checkpoints 是否足以作 acceptance，否則應進一步採用 streaming／binary trajectory 以保留每步 render vertices，不得宣稱已 freeze。

### 遞迴影響檢查、驗證與限制

- 僅修改 test-only tests/html_test/silk_M.html 的 reference serialization、tests/html_test/reference_repeatability.html 的 V1/V2 validation，以及 IMPLEMENT_DETAIL／WORK_LOG／WORK_STATUS／LAST_WORK_REPORT。沒有修改 silk.html、source solver／geometry／camera／input／render behavior、native C／HLSL／CSO／ABI、build scripts、native tests 或人工 tests/compile.log／tests/debug.log；沒有照搬 foundation branch 原始碼。
- V8 Function syntax parsing：capture harness 與 comparator inline script PASS。Synthetic tests：ordinary／rise V2、V1 backward compatibility、150-frame／9-checkpoint layout、dynamic patch 8 floats/node、derived output 7 floats/node／copy、empty patch、missing checkpoint／corrupt initial／missing metadata rejection、compatibility check 均 PASS。期間發現並修正 comparator geometryKeys scope bug，修正後全套重跑通過。以上不代表目標 Chrome／WebGL／File System Access integration。
- 本輪未執行 ordinary／rise 150-step capture，未產生新 oracle JSON，未量得新 gzip 檔案大小；未執行 Windows/UCRT64 Debug／Release build、native regression、D3D11 runtime 或 real-GPU tests。人工 logs 未更動，其既有 PASS 只適用原記錄的 source revision。
- Stage 5 未完成。除至少兩次 ordinary／rise V2 repeatability capture、合理 per-field tolerances、native decoder／comparator 與 regression 外，尚須決定 §8.1 每步 render-vertex oracle 的覆蓋方式。Stage 5 前仍不改 authoritative stocking／skirt solver 或 HLSL。


## 最新追加 checkpoint（2026-12-22：裙料拖拉 flush robustness／褲襪 microstructure）

### 最新人工測試結果（source changes 前）

- `tests/compile.log` 實際 blob：`a8194da424e09fd4e489a88644a003080a760be8`。記錄 Debug build、math 3,272,347 assertions、jobs／wool／Win32 input tests、19 個 SM5.0 shader compile outputs、package／PE audit。該檔未見 Release build invocation；不得視為 Release PASS。
- `tests/debug.log` 實際 blob：`8ac9f9cc82b433ec524547b0122c473bdf350eb6`。記錄 FL 11_1、1,123 frames、多次成功裙料／絲襪拖拉，最後於 `silk_skirt_flush_render_mesh(post-substep)` 發生 E_FAIL 並 fail-fast shutdown。該 log 沒有 flush stage attribution。
- 上述 logs 是使用者本輪人工測試的有效紀錄，但均早於以下 source commits；不覆蓋本次修改。

### Source changes

- `5c6a22de06b620609f07cd911bc9701e76dc5a4b`、`44655e44f7e2333830e23de6ee0a8de0ce38577f`、`c724e935ce7411d25edba08106d406f8e555285a`、`caa1a014f8a7f45a939bc3ca7b3a62a27f626af4`：hem angular ordering 改用 transformed-angle pool-adjacent-violators projection；render radial collapse 採 rest radial fallback；flush precondition／mapping／各後續 stages 加入分項 Debug diagnostics。
- `8e1a6ae91df3d7a26b0c7742e83efd7ddfde1392`／`98ef1fac5a513b2971c8928379166570970c86bb`：direct skirt drag regression 新增 8-step near-limit repeated pull，flush 後檢查所有 outer positions／normals finite，並檢查 hem row angular gap。
- `29f8a039ca8288391bc1c2b9d56ba0531e2d91a8`、`bf0e3d85a1a661cfd8b4d03a8aabce666ffb85af`、`5a56d4278ecccaaacc3dc91cb5e6b2dfcb82bfea`：恢復低振幅 knit／filament／wale diffuse microstructure（1.0%／0.6%／0.4%），採 pixel-stage fwidth attenuation；兩套 chart UV 先 lerp 成單一 microUv，再計算一次 fwidth-based microstructure，避免 derivatives 位於 non-uniform branch及 phase-offset patterns 疊加；不影響 alpha／stretch／GGX，不恢復 slub noise／rib lane。
- release2 的視覺改善仍不可歸因於「移除紋理」：前一輪同時移除了 stretch-to-alpha retention；該路徑可能令 active／release-settling patch 顯示為局部矩形半透明區。現行 alpha 不讀 stretch。其餘待區分候選包括 UV scale／rise chart transition、anisotropic GGX tangent／normal、seatContact／hemLight、skin occlusion、yarn-shadow 與 transparent draw order。
- 文件已同步更新 IMPLEMENT_DETAIL §5.5–5.6／§7.10.1、SILK_REF §4.3、HOSIERY_DENIER_AND_RENDERING 新 follow-up、WORK_LOG 與本報告；D3D_11_1_OPT_GUIDE 另以 commits `9f63442018e1d38851f81ec7605e2cf1e41ada2c`／`af8509e96f84a3b7fd32ce27c15e7032f5a9c4d6` 更新 derivative／flow-control 規則及 single-microUv HOSIERY usage note。

### Recursive impact review

- Skirt PBD topology／link order／simulation owner／drag pin API／camera and pointer lifecycle／rest geometry／renderer ABI 均未改。PAVA 只改 render hem angle projection；radial fallback 只使用 rest render vertex radius。新增 test 只在現有 direct-drag fixture 後加 repeated strong pull + flush finite checks，並驗證 hem row unwrapped angular gap。
- Hosiery 僅新增 PS microstructure helpers／locals；C/HLSL ABI、entrypoints、CB、resource slots、render states、coverage 與 GGX 保持。所有 derivatives 仍在 PS。未修改 silk.html，也未複製 foundation branch source。

### 驗證限制與下一 gate

- 本工作環境沒有 Windows/UCRT64 toolchain、D3DCompiler、D3D11.1 runtime 或 GPU。未執行 source commits 後的 Debug／Release build、math regression、SM5 compile、CSO generation、runtime replay 或 GPU pixel comparison。
- 裙子 angular inversion 是已由 source 發現的具體 failure candidate，但舊 log 未提供內部 stage，故不能宣稱唯一根因已證實。下一輪 Debug log 的分項 stage message 可確認是否仍有其他 mesh failure。
- 褲襪紋理係數尚未校準。需要新 Release build 後，以 release1 相同 close-up camera／lighting／background 重拍，確認 texture 可見但不再造成過強週期色帶，且 GGX sheen 保留。



## 最新追加 checkpoint（2026-12-22：skirt hem cyclic-order regression correction）

### 使用者回報

- 目標端 `./build/math_test.exe` 回報 `tests/math_test.c:3774` 的 `angle - previous_angle >= 0.00065` 失敗，導致 line 4664 的 `silk_test_skirt_direct_drag` 失敗。
- Repository 現存 `tests/compile.log` blob `a8194da424e09fd4e489a88644a003080a760be8` 記錄先前 3,272,347 assertions PASS；`tests/debug.log` blob `8ac9f9cc82b433ec524547b0122c473bdf350eb6` 記錄先前 skirt flush E_FAIL。使用者最新 standalone test output 尚未寫入人工 logs；兩個 logs 保留未改。

### 判斷與修正

- PAVA 的 0.0007 rad gap 約束的是 height-dependent twist 前的 hem-angle control sequence。每個 render vertex 隨後以各自 y 計算 twist weight、混合至該欄 waist angle；最終 render row 不保證每對 vertices 仍有固定 0.00065 rad gap。
- 舊測試的 `while (angle <= previous_angle) angle += TAU` 會把任意局部倒退當作 seam，可能隱藏真正 fold；固定 0.00065 門檻又誤把 control-space gap 當成 final mesh invariant。
- `tests/math_test.c` 現改為僅在跨越 atan2 的 ±π branch cut 時 normalize 相鄰角差；每個 signed cyclic step 必須為正，且整圈 seam closure gap 必須為正。失敗時列出 column／step／angles 或 seam gap。
- `src/skirt.c` 只補充 minimum-gap scope 註解，未改 runtime math／solver／geometry。IMPLEMENT_DETAIL §5.5–5.6 與 SILK_REF §14.14.1 已同步。
- Source commits：`6b35a45554bbfc3086999b6e4aa9b99d35821678`（cyclic-order regression）、`082c08b4ea7c924bad0b06a4d43dc0b1cf489f42`（診斷換行）、`b2508976bfcf7a28db9698cccce8ba5067c83c6b`（PAVA control-gap scope comment）。文件 commits：`dca096ca9f483e0e3dfca0285c3a7a8c1f995ee4`（IMPLEMENT_DETAIL）、`540d6ef30ac9b3c59add3afb3002535123c7eae4`（SILK_REF）、`d2ac4c01e8c5e364a5ef3b26f244e3502d02c1c5`／`8d88f3ec3dbc55812ca57c5413c81155c4a5a56f`（WORK_LOG）。
- `LAST_WORK_REPORT.md` 已完整覆寫；最新報告提交：`b2fd32ea989cd8a33821937a7102db8750a36958`，Markdown 修正：`683f73bd67de4339b6a3d1c75795390c9c72c1fd`。

### 影響與驗證

- PBD topology／constraint order／drag pin／camera／pointer／collision hull／render mapping／D3D11 ABI 均未改；本輪是 regression correction，並非新的物理 solver。
- GitHub read-back 已確認 source 與文件；本環境沒有 Windows/UCRT64 toolchain，未執行目標 Debug build／math suite／runtime。此修正尚未 PASS，需在目標端執行 `scripts/build.sh debug`。
- Stage 5 correctness freeze 仍未完成；依 IMPLEMENT_PLAN，不在缺少 target-model/material evidence 時改寫 authoritative stocking／skirt solver。下一個可實作工作需在 deterministic skirt interaction regression 通過後，沿 contact／garment integration 的已定義 gate 繼續。

## 最新追加 checkpoint（2026-12-22：hosiery microstructure LOD／beat correction）

### Source diagnosis

- 對照既有 `tests/test_tightsReflex_release1.png`、`silk.html` lines 38985–39103、`createLeg`／restWale／riseWeave、native geometry UV builder 與 `shaders/hosiery.hlsl`。原始 HTML 的 `resolved` 僅乘 filament；native 舊版卻將相同的 max(fwidth(yarn.x), fwidth(yarn.y)) gate 套在 knit、filament、wale 全部三個 channel。任一軸欠取樣即可連帶壓掉所有 channel，造成仍可解析的 knit detail 消失。
- Native 舊版另增加 U×157 wale harmonic，與 U×242／V×660 knit loop basis 無共同 phase；它可能產生額外 beat／moire。原始 HTML 雖有 slub／wale／rib，但它們不屬固定 black 120D 無 damage branch 的必要結構，且不可把舊手工週期全部複製回 native。
- 既有 screenshot 可見 loop pattern 與規律 tone variation，但單張圖不能把 diffuse pattern、GGX、normal／tangent、UV metric、contact、shadow、transparency 分離。以上是 shader-source 可證實的 gate mismatch 與 extra harmonic risk，不宣稱每條 screenshot band 已定位到唯一來源。

### Source change

- Commit `214ee4338c5e768c046327f85976138e869d4346`：`silkKnitMicrostructure` 改為兩個 coherent knit／loop harmonics + filament lane；各 knit harmonics 由自身 phase 的 `silkBand`／`fwidth` 過濾，雙軸 resolved gate 僅作用於 filament。Filament width 固定回 HTML source 的 0.090 UV units。
- 移除獨立 U×157 wale color lane；rest-wale tangent input 仍保留給 anisotropic GGX。Microstructure 改以暫定 5.5%／3.5% modulation 僅作用 black-dye diffuse，避免再乘整個照明 color；GGX、grazing／edge、alpha、coverage、solver stretch、renderer ABI／state、CPU geometry 均不變。
- `IMPLEMENT_PLAN`、`IMPLEMENT_DETAIL`、`SILK_REF`、`D3D_11_1_OPT_GUIDE`、`HOSIERY_DENIER_AND_RENDERING`、本狀態檔與 `WORK_LOG` 已同步記錄原因、模型邊界與驗收限制。

### Recursive impact review

- VS／PS entrypoints、input layout、36-byte hosiery attribute stream、128-byte cbuffer、resource slots、sampler、alpha formula、LESS_EQUAL／depth-write-disabled state、Cull Front／Cull Back order、far／near leg predicate、yarn shadow／skin pass、hem／seat contact 未改。
- `silk_geometry_build_stocking_mesh` 的 normalized UV、rest_wale derivation、rise bridge UV、positions／normals／bounds、picking、solver／strain state 都未改；shader 只改 microstructure locals/helper 與 diffuse accumulation。
- `native-d3d11-foundation` 未修改，也未整段移植其 source。`silk.html` 只作來源對照，未修改。

### Validation boundary

- GitHub source read-back 已確認本輪 HLSL／文件更新。沒有修改使用者管理的 `tests/compile.log`、`tests/debug.log`，也沒有新實機圖。
- 本環境缺 Windows/UCRT64、D3DCompiler、D3D11.1 runtime/GPU；未執行 SM5 compile、Debug／Release build、math suite、runtime A/B 或 pixel comparison。舊 logs 不能代表本輪 PASS。Stage 5 與 hosiery optical acceptance 仍未完成。
- 120D、242×660 UV frequency、5.5%／3.5% microcontrast 與 GGX F0／roughness 均未由本商品實物量測校準；不能宣稱物理參數已重建，或 screenshot tone band 已完全消除。
## 最新研究文件 checkpoint（2026-12-22：TIGHTS shader → real material／optics）

- 新增 `docs/TIGHTS_SHADER_TO_REAL.md`（commit `783aa20c29a9705383ecc19b8453091ff1fc6e32`，其後公式校正 `0faf109c664b2ec3213b3473d16bfb33e09698c7`）。文件以 release1 pre-fix historical snapshot `cfbb1c69d002025557cc187a932388e21e631a7e` 逐函式分析 CPU geometry／stocking solver／renderer upload & passes／HLSL，並列出所有 texture resource 的名稱、尺寸、owner 與實際用途。
- 主要結論：舊 HLSL 的 knit／filament/slub/wale/rib 是 UV surface procedural signals，不是 filament geometry；沒有單絲 3D 截面／方向場／內部遮蔽／fiber-level BSDF/BCSDF。這能解釋「看起來像表面裝飾」的模型層級差異，但不能僅憑 release1 screenshot 唯一定位每個 pixel artifact。
- 文件區分 release1 periodic pattern、release2 stretch-derived patch alpha、後續 microstructure reintroduction/removal，不把不同 commits 的 source 混成同一版本。明確指出 `stretch` 是 solver-derived scalar，不是 biaxial strain／stress／pore ratio；120D 是 yarn linear density，不決定 fiber diameter／filament count／optical constants。
- Texture inventory 確認沒有外部 hosiery bitmap；`hosiery.hlsl` 唯一 SRV 是 skirt-owned 192×1 `edgeShadowTexture`。`skin_photo.png`、`skin_dermis.jpg`、`skin_grain.png` 是 skin maps；每腿 1024² yarn shadow depth／coverage targets 是動態 light-space resources，非 fiber texture。
- 研究來源包括 Morooka 等褲襪 stitch geometry／reflectance／optical properties、Sirikasemlert/Tao/Dhingra knitted fabric goniophotometry、Poincloux 等 knitted mechanics、Dinh 等 mesoscale tensile/shear、Aliaga 等 textile fiber scattering；標題、作者、期刊與 DOI／來源 URL 已列於新文件。
- 本輪僅新增研究文件，另按工作流程更新本狀態與 LAST_WORK_REPORT；沒有修改 C/HLSL、shader、textures、renderer、build scripts、測試 logs 或既有模型參數。未執行 build／runtime／GPU 測試（本輪沒有實作變更）。
- 已閱讀 `tests/compile.log`（238 lines；含 Debug／Release compile、SM5.0 CSO、PE/package audit）及 `tests/debug.log`（155 lines；FL 11_1 runtime，1065 frames，GPU scene draw／yarn-shadow timing）；這些是 repository 最新人工紀錄，本輪不重跑或改寫。
- 未取得目標 120D 實物 yarn construction、filament microscopy、course/wale/stitch measurements、spectral reflectance/transmittance 或 BRDF/BCSDF。新文件是 source-to-science analysis，不是物理校準或最終材質方案。

## 最新文件複核 checkpoint（2026-12-22：TIGHTS_SHADER_TO_REAL implementation clarity）

- 依本輪要求再次閱讀 `docs/WORK_PROMPT.txt`，並重新核對 `docs/TIGHTS_SHADER_TO_REAL.md`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/HOSIERY_PHYSICS_ROADMAP.md`、`docs/HOSIERY_DENIER_AND_RENDERING.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`，以及目前 branch 的 `src/geometry.c`、`src/stocking.c`、`src/renderer.c`、`shaders/hosiery.hlsl`、`shaders/hosiery_shadow.hlsl`、`shaders/skin.hlsl`。
- `docs/TIGHTS_SHADER_TO_REAL.md` 已從 source-to-science 概述補強為 implementation reference：分開保存 release1 pre-fix 歷史 shader 與目前 branch shader；逐函式記錄舊版 `silkHash`／`silkNoise`／`silkKnitDetail` 及其 knit、filament、slub、wale、rib channels；另列目前 `silkKnitMicrostructure`、hem／seat helpers、anisotropic GGX、tangent frame 與 HOSIERY／shadow pixel shader 的具體公式。
- CPU 部分補明確 leg／rise patch 的 selection、BFS graph traversal、weight、stretch proxy、velocity/position integration、drag target、release settling 和 derived-data update 的資料流。明確標示這些是 legacy model-space heuristic，不是經 SI 校準的 constitutive law。
- GPU 部分補上 vertex attribute streams、SRV/RTV/depth resource ownership、各貼圖名稱／尺寸／格式／使用者，以及 hosiery visible pass 與 skin-side shadow receiver 的邊界。
- 實作參考新增有單位與 provenance status 的材料資料契約、120D denier 換算、knit unit-cell／yarn graph、triangle+barycentric surface binding、parallel-transport tube frame、shell/yarn mechanics 候選、reflectance/transmittance/coverage 分離、staged dataflow、ownership 和 acceptance matrix。
- 修正歷史與現況公式混用、rise BFS 敘述重複、行內／區塊數學排版、來源連結格式；目前文件約 902 行。引用列出 8 篇期刊研究的作者／題名／年份／卷頁／DOI／出版來源 URL，另列各期刊 peer-review policy/source URL；本文沒有使用逐字非中文引文。
- Source audit 所核對的目前 shader blob：`shaders/hosiery.hlsl` `c44b8183ff529f38a9ae0ccc4c4467c88e3db076`；`shaders/hosiery_shadow.hlsl` `124c85b1e58ea271ad07393800d52151e0694fa9`。歷史 release1 shader 固定於 `cfbb1c69d002025557cc187a932388e21e631a7e`。
- 本輪只修改 `docs/TIGHTS_SHADER_TO_REAL.md`、`docs/WORK_STATUS.md`、`docs/LAST_WORK_REPORT.md`。沒有修改 C/HLSL、textures、renderer、build scripts、tests、test logs、runtime settings 或 material constants。
- 已讀取 `tests/compile.log`（238 lines）和 `tests/debug.log`（155 lines）作為既有紀錄；本輪沒有執行 build、shader compile、unit tests、runtime、GPU capture 或 image A/B。舊 logs 不代表本輪 PASS。
- 目標產品的 yarn construction、filament count/DPF/cross-section、course/wale/stitch measurements、mechanical curves、spectral reflectance/transmittance 和 BRDF/BCSDF 仍是 UNKNOWN；文件已足以界定資料欄位、座標、算法步驟與驗收方式，但尚未完成產品物理校準或選定最終 runtime model。
## 最新文件複核 checkpoint（2026-12-22：target worn-garment model 與 microfiber hosiery evidence）

- 依本輪要求再次閱讀 `docs/WORK_PROMPT.txt`、`docs/TIGHTS_SHADER_TO_REAL.md`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/HOSIERY_PHYSICS_ROADMAP.md`、`docs/HOSIERY_DENIER_AND_RENDERING.md`、`docs/SILK_REF.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`、`docs/D3D_11_1_OPT_GUIDE`；另讀取既有 `tests/compile.log`（238 lines）與 `tests/debug.log`（155 lines）。
- `docs/TIGHTS_SHADER_TO_REAL.md` 已由「依 release1／目前 shader 逐函式作物理解釋」改為 target-first 的褲襪 rendering specification。新章節定義獨立 garment rest state、negative ease、worn equilibrium、POM contract、course/wale material coordinates、surface deformation gradient、anisotropic shell constitutive response、body unilateral contact/friction、zone construction、fiber/yarn/pore optical separation 與 shader/renderer data contract。
- 主模型決策：runtime mechanics 採 homogenized anisotropic shell；以 yarn/loop representative unit cell（RUC）或實物 biaxial tests 建立 constitutive response；顯式 yarn/loop geometry 用於 appearance／局部 reference，初期不逐根 filament 全身求解。舊 HTML／native shader／release1 只保留為 Appendix A legacy source audit，明確非目標模型規範。
- 已批判提示詞：zone-level body circumference / relaxed garment circumference 只給 fit ratio／negative ease，不是 local strain；UV Jacobian 未有物理 material metric 時不能當 strain；Fresnel 影響 reflection 而非 opacity；stretch 必須經 deformed knit geometry 推導 pore fraction／projected coverage，再分開計算 transmittance，不能直接以 stretch 乘 alpha。
- 新增同行審查 nylon pantyhose 研究 Tomovska et al. (2023) 的實測結構資料：44P、44M、66M、88CE 的 yarn notation、stitch density、areal mass、thickness、fabric density、air permeability、theoretical porosity；並列 44M／66M／88CE 在 relaxed 與 100／121／144% area states 的 cover factor。明確區分 2D image-based cover factor、theoretical volumetric porosity、water-vapour permeability 與 visible-light transmittance。
- 修正 microfiber DPF 假設：Tomovska study 將 44M／66M 標為 microfiber PA；按 22/20×2、33/34×2 yarn notation 解讀，單絲線密度約 1.10、0.97 dtex。故文件不再把 <1 dtex 當作 universal hard threshold，而要求取得目標商品實際 DPF distribution。
- 加入公開 120D 商品規格作範圍證據：Bellissima 88/10/2、Fiore 81/18/1、Knittex 95/4/1；另列 Abel & Lula maillot 的年齡／身高 size guidance。這些不是 target tech pack，也不提供目標商品 relaxed POM。
- 新增 Perky Peche sports tights 的 S/M/L laid-flat／unstretched POM 範例（waist、rise、thigh、leg opening、inseam），明確只作 POM 方法示例，不移植數值至 pantyhose。公開搜尋仍未取得目標 120D microfiber hosiery 的 paired relaxed garment POM／body target POM，因此未虛構目標 S/M/L 尺寸或 local stretch ratios。
- 更新研究與標準來源，列出 DOI、publisher/source URLs、作者／題名與中文暫譯；包含 Poincloux、Dinh、Aliaga、Tomovska、Morooka 1998／1999。標明各研究樣本與目標商品的外推限制；未使用逐字外文引文。修正 ISO 1144 URL 與 Appendix A 舊交叉引用。
- 本輪只修改 `docs/TIGHTS_SHADER_TO_REAL.md`、`docs/WORK_STATUS.md`、`docs/LAST_WORK_REPORT.md`。沒有修改 C/HLSL、textures、renderer、build scripts、tests、test logs、runtime settings 或 material constants。
- 本輪沒有執行 build、shader compile、unit tests、runtime、GPU capture 或 image A/B；既有 logs 僅作參照，不能當成本輪 PASS。文件 read-back 與數學／來源／交叉引用檢查已完成。
- 目標 120D 商品的 yarn component mapping、PA/elastane composition、filament DPF/count/cross-section、machine gauge、course/wale density、relaxed POM、biaxial/shear/bending curves、contact/friction、spectral reflectance/transmittance 仍 UNKNOWN；本文件是可實作的 target model specification，不是已校準商品模型。

## 最新文件複核 checkpoint（2026-12-22：visual-prior parameter inference 與 build-time pre-dressing bake）

- 依 WORK_PROMPT 要求，完整讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log（155 lines）與 tests/compile.log（238 lines）；另重讀 TIGHTS_SHADER_TO_REAL、HOSIERY_PHYSICS_ROADMAP、HOSIERY_DENIER_AND_RENDERING、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、Markdown/LaTeX rules 與 D3D11.1 optimization guide，並逐段核對 current geometry、body-pose、scene build、stocking 與 renderer owners。
- 現有幾何可直接確認：兩側 leg charts 各為 129×141 = 18,189 vertices；body/leg profile y 範圍 0–3.92 model units；rise bridge 使用 saddle rows 114–123 與 8 bands。每條 leg chart U seam endpoint 是 duplicate boundary vertex；完整環向周長必須只累加 128 segments。Saddle/rise 區不能當完整圓筒，須沿 canonical rise graph／pelvic saddle connectivity 求路徑。
- 現有 geometry 是 body-conforming hosiery support surface，與 skin 約有 0.004 model-unit offset；現有 SilkStockingMesh.rest_positions 不是 intrinsic free-garment rest geometry，也不是布厚。Repository 沒有 metres-per-model-unit，因此目前可推 geometry-derived lengths、curvature、area ratios 與 dimensionless fit ratios；不能從 source 單獨推成真實 cm、N/m、Pa 或 kg/m² 絕對係數。
- TIGHTS_SHADER_TO_REAL §10 已改為 appearance-driven inference：使用 SOURCE_FIXED、GEOMETRY_DERIVED、LITERATURE_PRIOR、VISUAL_PRIOR、UNKNOWN provenance；不把實驗室量測或完整 tech pack 設為 prototype 前置 gate。第一輪 zone lambda_course/wale、negative-ease ranges、120D／microfiber yarn priors、q／areal-mass／thickness／cover priors、normalized shell ratios、friction 與 recovery ranges 全部標示為 low-confidence / uncalibrated。
- 新增或加強研究先驗：Tomovska et al. (2023) 的 PA microfiber／covered-elastane pantyhose 結構與伸張 cover-factor data；Jovanović et al. (2022) 的 plated PA/elastane wale/course cyclic response 與 hysteresis；du Pasquier et al. (2026) 的 biaxial characterization → volumetric FEM → reduced-order strain-energy model／heterogeneous patchwork 方法。研究樣本與本專案 120D microfiber tights 不相同，數值只能作 weak prior，不可直接聲稱是目標材料常數。另核對 ISO 5971 tights size designation，但它不提供 garment relaxed POM。
- 新增 POM／geometry strategy：由現有 leg ring polygon circumference、axial meridian path、pelvic/rise topology 推 geometry-derived dimensions；zone lambda priors 反推 provisional intrinsic pattern lengths。U→course、V→wale 仍是需視覺／結構確認的起始假設，不是現有 UV 名稱所保證的物理方向。
- TIGHTS_SHADER_TO_REAL §11 已規劃 build-time pre-dressing bake：CPU-only tools/hosiery_bake.c 生成 build/hosiery/worn_rest_v1.bin；保存 intrinsic_material_rest 與 worn_equilibrium 兩種 state；以 quasi-static continuation 求 anisotropic shell、shear、bending、gravity、body contact/friction、waistband/seam/rise constrained equilibrium；再做 seam/contact/finite/hash/convergence validation 及 read-back。Asset 使用版本/hash／schema／little-endian／bounds-checked serialization；bake executable 不進 dist。
- 已明定 runtime loader 必須在 silk_body_pose_initialize 前載入 baked bind state，否則 body-pose initializer 會捕捉錯誤 rest baseline。最終 scene startup 要將 non-hosiery geometry 與 baked hosiery/rise asset owners 分開，避免每次 runtime 先重建 legacy stocking charts 又丟棄。Runtime 不重做全局 initial dressing，但仍需做 body pose、drag、incremental strain、normal contact、friction/slip、skin collision、rise continuity 與 recovery。
- docs/HOSIERY_PHYSICS_ROADMAP.md 已將主要實作階段改為 geometry extraction → visual/literature priors → intrinsic rest → build-time bake → runtime incremental solver → optics → visual acceptance；明確「視覺推估／未實測校準」不是「真實材料量測」。
- docs/HOSIERY_DENIER_AND_RENDERING.md Phase 0 已改為先做固定條件 runtime visual baseline，樣本量測改為可用時再替換／縮窄先驗，並非 prototype blocker。
- docs/IMPLEMENT_PLAN.md 已加入 planned CPU-only bake tool、baked runtime data asset、package hard-fail、Debug/Release same input hash，以及新的階段路線。docs/IMPLEMENT_DETAIL.md 已加入 planned §2.8 bake owner／data contract、build graph、dressing phases、asset schema、validation、runtime load order；清楚標示目前尚未實作。
- 本輪只修改 docs/TIGHTS_SHADER_TO_REAL.md、docs/HOSIERY_PHYSICS_ROADMAP.md、docs/HOSIERY_DENIER_AND_RENDERING.md、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/WORK_STATUS.md、docs/LAST_WORK_REPORT.md。沒有修改 C/HLSL、shader、textures、renderer、Makefile/build scripts、tests、人工 logs 或 runtime material settings。
- 本輪沒有新 target runtime screenshots，亦沒有執行 build、shader compile、unit/regression tests、D3D11 runtime、GPU capture 或 image A/B；本輪結果是文件規格與研究／source read-back，不代表 bake tool 已存在或通過測試。
- 本階段最重要的未知項目仍是 model-unit-to-metre scale、目標 120D label 指涉的 yarn component、PA/elastane construction、DPF／filament count／cross-section、實際 course/wale directions、局部 fit ratios、摩擦／回復歷史與 optical transmission。現有先驗供第一輪 prototype 視覺搜尋，不宣稱物理唯一識別。

## Geometry numeric inference supplement（2026-12-22）

- 再以 src/profile.c 的 profile points/slopes 與 src/geometry.c 的 profile/thigh/leg point evaluator 數學定義重建固定高度環線；每側 U 方向 128 segments、129 samples，gap=0.004 model units。
- 得到 profile evaluator source reconstruction：y=0.22 ankle C≈1.0744；y=0.48 distal calf C≈1.2614；y=0.87 calf C≈1.7345；y=1.08 upper calf C≈1.7360；y=1.62 knee C≈1.5946（左右略不同）；y=2.26 upper thigh C≈1.9577 model units。
- 套用相應 zone lambda_course priors 後反推的 intrinsic relaxed circumferences：ankle 0.9593–1.0331；distal calf 1.0339–1.1467；calf 1.4218–1.5769；upper calf 1.4230–1.5782；knee 1.3629–1.4903；upper thigh 1.6047–1.7798 model units。
- 這些不是從現成 SilkStockingMesh rows 直接讀取的精確 renderer circumference。當前 stocking builder 另經 silk_geometry_sample_tights_course 的 angle-dependent course offset；本次固定-height reconstruction 未包含此修正。數值只作 first-pass visual prior／sanity baseline，未轉成 cm，也不是物實量測。

## 2026-12-22 Stage 2：intrinsic hosiery metric intermediate（source partial）

### 本輪交付

- 新增 `src/hosiery_intrinsic.h`／`src/hosiery_intrinsic.c`：以現有兩側 `SilkStockingMesh` indexed triangles、UV differential 與 `SilkRiseStitchGraph` 產生 per-element intrinsic material metric。由 support triangle 的兩個 UV tangent 求第一基本形式，再以 provisional course/wale relaxation ratios 轉為 rest metric；保留 off-diagonal shear、rest area、course/wale tangent、zone bracket/blend。
- 新增 `tools/hosiery_intrinsic_bake.c`：重用 production profile、arch-offset、tights-course、stocking chart 及 rise graph builders，輸出 `build/hosiery/intrinsic_rest_v1.bin`。
- 新增 `tests/hosiery_intrinsic_test.c`：檢查左右 mesh/element mapping、positive-definite metric、rest area、zone provenance、rise canonical copies、deterministic byte output、wrong geometry hash rejection 與 CRC corruption rejection。
- Makefile 加入 bake/test targets。此中介 asset 只由 `make test` 生成；普通 `all/package` 不依賴它，不進 `dist/`，不由 runtime 載入，避免影響現有 app/release startup。
- Binary schema：`SILKIM1\0` v1，92-byte little-endian header；payload 逐欄序列化，保存 geometry/preset FNV-1a64 provenance hashes、counts、length、CRC32、unknown unit-scale 與 provisional-axis/visual-prior flags。FNV-1a64 不是 cryptographic hash；CRC32 只作 accidental-corruption detection。

### 模型與證據邊界

- U→course、V→wale 是 provisional axis mapping；目前只依 support chart 的 U/column、V/row parameterization 作起始假設，尚未由實物 knit direction 驗證。
- 每 zone 的 `lambda_course/wale` range 來自先前 appearance-driven VISUAL_PRIOR；本輪暫用相應 range midpoint 建立第一個 rest metric，仍屬 low-confidence／uncalibrated。Zone anchors 標 `GEOMETRY_DERIVED`，fit ratios 標 `VISUAL_PRIOR`。
- Support geometry 的約 0.004 model-unit gap 沒有被當成布厚。沒有 metres-per-model-unit，header 的 `unit_scale_to_m=0` 保留 UNKNOWN；不宣稱任何 cm、Pa、N/m 或物理 stiffness。
- Stage 2 intermediate 不是 free-garment 3D mesh，也不是 Stage 3 worn equilibrium。它不做 quasi-static shell/contact solve、不生成 `worn_rest_v1.bin`、不提供 runtime loader，亦不修改 `silk_body_pose_initialize)。

### Recursive impact review

- C integration 僅新增獨立 `src/hosiery_intrinsic.*` module、CLI host tool、專用 test 與 Makefile test graph；main app `SOURCES`、runtime scene owner、body pose、stocking/skirt solver、camera/pointer、renderer/D3D11 ABI、shader entrypoints、CB/resource layouts、transparency/depth/cull/shadow/contact passes 均未更動。
- `make test` 會額外編譯 production geometry/profile/math source 的獨立 executable，產生 build-only intermediate，再執行 deterministic/corruption regression；`all/package` 不觸發這個工具，`dist/` 不會多出未被 runtime 消費的 asset。
- 沒有修改 `silk.html`、`native-d3d11-foundation`、`tests/compile.log`、`tests/debug.log` 或任何 screenshot。Foundation branch 僅作歷史參照，沒有複製其 source。

### Validation boundary

- 較早的 intermediate snapshot 曾完成隔離 synthetic/stub geometry harness 的 C11 compile/test：64 assertions PASS；之後加入 allocation-overflow guards 與獨立重建 geometry 的 determinism regression，最後這些變更未再以該 harness 重跑。該 harness 不建立真正的 project leg charts/rise graph，不能替代 production source regression。
- 尚未在目標 MSYS2 UCRT64／MinGW-w64 執行 `make test`、Debug/Release build、D3DCompiler SM5 compile、D3D11.1 runtime、GPU capture 或 screenshot A/B。尤其 production geometry 中的 masked／rise triangles 是否全為 non-degenerate indexed elements，仍需 target regression 驗證；因此本輪不宣稱 Stage 2 PASS。
- 既有 `tests/compile.log`、`tests/debug.log` 是先前人工基線，不涵蓋本輪新增檔案；原始 logs 保持不變。
- Stage 3 quasi-static dressing solver、worn-equilibrium asset/loader、Stage 4 runtime incremental mechanics、optics calibration 與 visual acceptance 仍按原 plan pending。release3 的 low-contrast／gloss clue 未被用來調整 shader 或材質。



## 2026-12-22 Stage 2 intrinsic executable link failure 修正

### Cause

- 使用者回報 hosiery_intrinsic_test.exe 在 link 階段出現 undefined reference to silk_jobs_parallel_for，不是 C compile error，也不是執行時 worker-pool 初始化失敗。
- src/geometry.c 頂部包含 jobs.h；silk_geometry_build_leg_colliders（目前約 line 1671）直接呼叫 silk_jobs_parallel_for。獨立 intrinsic tool/test 都把完整 geometry.c translation unit 編入 executable，因此 linker 必須解析該 translation unit 的外部 symbol；即使這兩個程式目前不呼叫 collider builder，也不能只因該函式未被測試路徑執行就省略 symbol。
- 舊 HOSE_INTRINSIC_SOURCES 只有 hosiery_intrinsic／geometry／profile／math，漏掉 src/jobs.c；HOSE_INTRINSIC_HEADERS 亦漏列 src/jobs.h。既有 app、math test、Win32 input test 都有把 src/jobs.c 納入 source set，因此問題侷限在新加的 intrinsic targets。

### Fix

- Makefile::HOSE_INTRINSIC_SOURCES 加入 src/jobs.c，使 bake target 與 test target 由共用 source variable 一起連結 job-pool symbol。
- Makefile::HOSE_INTRINSIC_HEADERS 加入 src/jobs.h，讓兩個 target 對 API header 變更有正確 dependency tracking。
- 保留既有 -lkernel32 -lm；src/jobs.c 使用的 Win32 thread／synchronization APIs 由 kernel32 提供，jobs_test.exe 原本亦使用相同 link libraries。
- 不在 standalone bake/test 執行 silk_jobs_init。目前 intrinsic path 不需要 parallel collider build；若未來呼叫 silk_geometry_build_leg_colliders，未初始化 pool 的 silk_jobs_parallel_for 會依 jobs.h 契約退回 caller-thread execution。此修正只補齊 link implementation，不改變執行緒數或排程行為。

### Recursive impact review

- 同一 HOSE_INTRINSIC_SOURCES 同時供 hosiery_intrinsic_bake.exe 與 hosiery_intrinsic_test.exe 使用，兩者均補齊 symbol；避免只修 test 而 bake target 下一步再遇到同一 unresolved reference。
- src/geometry.c、src/jobs.c、src/jobs.h 的實作未修改；app SOURCES、TEST_SOURCES、WIN32_INPUT_TEST_SOURCES、runtime scene/job-pool ownership、shutdown order、renderer、HLSL、CSO 與 asset schema 均未更動。
- src/jobs.c 的 inclusion 不會初始化 pool；無 worker creation 或 additional runtime state。一般 all/package 也不依賴 intrinsic targets，既有 app package graph 不變。
- 未修改 tests/compile.log 或 tests/debug.log；兩份人工紀錄保留原樣。

### Validation boundary

- Source-level dependency check：geometry.c 中唯一的 jobs API external reference 是 silk_jobs_parallel_for；新增 jobs.c 提供其定義，jobs.h 對應 declaration。既有 jobs_test 的人工 compile record 顯示同一 src/jobs.c -lkernel32 link pattern 可正常使用。
- GitHub source read-back 及 Makefile source/header variable 檢查可在提交後完成；本工作容器沒有 MinGW UCRT64 cross-compiler（僅有 host /usr/bin/gcc），故不能在此重現 Windows target link 或宣稱 scripts/build.sh debug／完整 make test PASS。
- 本次修正後必須由使用者目標 UCRT64 執行 scripts/build.sh debug，確認原 linker error 消失，再以新人工 tests/compile.log 記錄完整 Debug suite 與 app package 結果；純 link failure 不需要 screenshot。

## 最新追加 checkpoint（2026-12-22：hosiery intrinsic bake diagnostics）

### Source changes
- `SilkHosieryIntrinsicDiagnostic`、`silk_hosiery_intrinsic_build_ex()` 與 `silk_hosiery_intrinsic_validate_ex()` 將 build failure 分類至 argument/destination、mesh／rise metadata、overflow／allocation、vertex／index、element UV／body metric／rest metric／zone sample、validation zone/chart/element metric 與 rise node/copy/adjacency/face；element failure 同時保存 chart、element index、vertex indices 與數值中間量。
- 舊 `silk_hosiery_intrinsic_build()` 保留並委派至 `build_ex(..., NULL)`，不要求既有 caller 改寫。
- bake CLI 將 profile、arch offsets、course map、left/right mesh、rise graph、intrinsic build、asset write/publish、published asset validation 分開記錄 begin／ok／failed；成功建好 mesh／graph 後亦列出 counts。
- regression 加入 copied-UV synthetic degenerate triangle，確認 diagnostic 回報 UV-degenerate、chart 0、element 0 及三個 vertex indices；另暫時將 copied rest element 的 `metric_uu` 設為 0，確認 detailed validator 回報 `element-field-invalid`，恢復原值後重新驗證成功。
- 修正舊錯誤訊息對「before asset publication」的錯誤概括：file write/publish 與發布後 validation 現在是兩個不同 stage。

### Recursive impact review
- metric differential 公式、`1.0e-12` UV determinant guard、`1.0e-18` rest-metric determinant guard、rest-area guard、zone priors、triangle acceptance/rejection policy 均未改。
- `SilkHosieryIntrinsicRest` payload 與 92-byte schema-v1 header、field ordering、hash、CRC、temporary-file／atomic-rename 行為均未改。
- `geometry.c` builders、mesh／rise graph layouts、runtime scene、solver、renderer、HLSL、D3D resources 與 package graph 均未改；新增資訊只透過 optional diagnostic API 輸出。
- regression 的 UV mutation 只作用於獨立複製的 UV array，不寫回 production mesh；舊 build API 仍由 repeat-build test 覆蓋。

### Validation boundary
- GitHub branch read-back 已核對四個 source/test files 與 IMPLEMENT_DETAIL 更新；沒有在本環境取得 Windows／MSYS2 UCRT64 compiler/runtime，故未編譯、未執行 bake、未執行 `make test`。
- 原本失敗根因尚未確定。production support mesh 的退化 UV triangle 仍是候選，不是已證實結論；下一次 bake 的 stage／diagnostic 輸出將用來區分 geometry/rise、intrinsic metric、asset write 或 published-file validation。
- 本輪沒有讀取或依據舊的 `compile.log`／`debug.log`，也沒有更新它們。
### Final-validation diagnostic extension
- 新增 `silk_hosiery_intrinsic_validate_ex()`，並保留舊 validate wrapper。最終驗證可定位 metadata、zone、chart metadata、vertex、index、element vertex mapping／field／metric、rise node/copy/adjacency/face；不再只回報通用 final-validation-failed。
- CLI 對 validation element-field／metric failure 亦輸出 metric intermediates。Regression 加入故意令 copied rest element 的 `metric_uu=0` 的 failure case，還原值後必須重新通過 validate_ex。
- 增補 source commits：953a1beda02dbb4ebb8d912eaf97a9ccb0ecae22、d3234b155d7ca4b6fcb2b2f25c1f5873e1b36e3a、a0a7b883e14a4850f19db6dfa03a821d3985d1e0、c316d2e5da057a64570e0326b8d0717de7e0e5ac、5c8f926e279072e246a27a6f42d981403f4291cb。
## 最新追加 checkpoint（2026-12-22：rise bridge UV singularity fix）

### Root cause and correction
- 使用者回報的第一個失敗元素為 left chart item 34176，vertex indices=(15947,15818,14916)。stocking grid 有 34,176 個 triangles，故 item 34176 正是第一個 appended rise-bridge triangle。
- 以 stride 129 解碼，三個 vertices 分別是 row/column=(123,80)、(122,80)、(115,81)。前兩個 boundary stations 使用相同 grid column，因此 U=80/128=0.625；station 0 的 seam interpolation 原本也等於 stations[0].u，故第三點 U 同樣為 0.625，UV determinant 精確為 0。
- src/geometry.c 現將 station 0 的 seam target 放在第一個 seam interval 的 midpoint。這保留所有 triangles，不改位置、index order、vertex/index count 或 winding；只改每側 bridge 首 station 各 band 的 UV。
- Source-formula numerical enumeration：兩側各 34,976 triangles；修正後 abs(det_uv)<=1e-12 數量為 0、negative UV determinant 數量為 0、最小絕對 determinant 約 2.232142857e-6，UV 仍在 [0,1]。此為獨立公式枚舉，非 production C／UCRT64 build。

### Diagnostic correction
- 使用者 log 中 item 34176 的非零 body/rest metric、rest area 與 centroid 不是該 triangle 的資料：builder 在整個 build 開始時 reset 一次 diagnostic，成功處理 item 34175 後寫入 metric；item 34176 在 UV guard 前失敗，只覆寫 uv determinant，故殘留上一個 triangle 的值。
- 每個 build_element 開始時現將元素數值重置為 NaN；UV guard 前便保存當前三頂點 positions、UVs、UV edge vectors、3D support area 與 centroid。CLI 對 UV failure 明確印出 metrics not evaluated，不再將 stale metric 當成失敗 triangle 的資料。
- regression 加入 assertion：synthetic degenerate UV triangle 的 UVs 與 determinant 必須反映當前失敗元素，body/rest metric 必須是 NaN；另於 production build 後逐一驗證兩側所有 indexed triangles 的 signed UV determinant 均大於 1.0e-12，避免反向 chart 被 abs(det) 驗證掩蓋。

### Recursive impact review
- Mesh positions、normals、rest_wale、vertex/index count、triangle index order／winding、rise stitch graph 及 solver input topology 不變。
- UV 變動限於兩側 rise bridge 的 station-0 vertices（每側 8 個 band vertices）；HLSL 取樣的局部 material UV 會相應改變。Intrinsic metric 與 geometry hash 依新 UV 重算；既有 schema/version、serializer layout、CRC 與 atomic publication 不變。
- Diagnostic struct 僅為 build-time/test diagnostic，不在 SilkHosieryIntrinsicRest payload 中；asset schema 不變。Metric equations、zone priors、UV/rest metric thresholds 及 triangle acceptance policy 均不變。
- 既有 build／validate API 保留；synthetic test mutation 只影響 cloned UV array／test rest data。

### Verification boundary
- GitHub read-back 已核對幾何修正、diagnostic source、CLI 與 regression source。公式枚舉涵蓋兩側實際 grid/bridge indexing、station rounding、first-band interpolation 與 winding。
- 本環境無法連線 GitHub clone，也沒有 Windows/MSYS2 UCRT64 toolchain；沒有完成 C compile、scripts/build.sh debug 或 production bake。新增 regression 尚未實際執行，不能標示 PASS。
- 下一步依專案規範在 MSYS2 UCRT64 執行 bash scripts/build.sh debug；該命令會自動跑完整 make test、package 與 verify。須回報新 compile/debug 結果，但不需實機截圖，除非後續問題涉及真實 D3D11 畫面。


## 最新文件設計 checkpoint（2026-12-22：GARMENT_RECOVER inverse-fit prototype）

- 新增 `docs/GARMENT_RECOVER.md`（commit `243a9d93907e30788d7817c6cf2b2b6728a58f98`），定義從 body-support hosiery geometry 反推 provisional intrinsic rest metric、relaxed POM 與 2D leg-chart atlas 的 diagnostic prototype。
- 核心語意：`SilkStockingMesh.rest_positions` 是既有 body-support geometry，不是真正未穿著的 relaxed garment shape；第一版不宣稱能由穿著曲面唯一還原自由懸垂 3D 褲襪。
- 文件整理 120D／elastic=65 的可確定語意、六區 lambda VISUAL_PRIOR、metric inverse equations、row／column POM、2D unfolding、rise-bridge invalid element 的保留與診斷政策。
- Diagnostic app 規劃為獨立 Debug executable，借用既有 scene、Win32 input、camera 與 renderer；worn target 沿用 hosiery shader，rest atlas 使用獨立 debug geometry，不改 HLSL ABI。
- 文件建議新增 `scripts/build.sh recover` diagnostic-only mode；目前尚未建立 executable、C module、Makefile target 或 build mode，不可視為已實作。
- Camera／pointer contract 明定沿用既有 yaw/pitch、right-button camera-basis pan、cursor-anchored orthographic zoom 1–8、resize 與 capture/focus cleanup；不建立第二套 camera path。
- 已知 P2 rise-bridge element 34176 的 support metric failure 仍未解決；prototype 只把 invalid elements 排除於可用 metric／atlas fitting，且必須保留原始 topology 與診斷標記，不得靜默刪面或放寬門檻。
- 遞迴影響：本段只新增 design document 並更新工作紀錄；沒有修改 C／HLSL／Makefile／build script／runtime geometry／camera／pointer／renderer／asset schema。工作紀錄不改變任何 source dependency 或 runtime ownership。
- 驗證界線：完成 GitHub source review 與文件建立；未執行 UCRT64 build、C regression、D3DCompile、D3D11 runtime、GPU capture 或視覺驗收。未讀取或修改 `tests/compile.log`、`tests/debug.log`。

- 後續文件補充 commit `1a9b5eebf8e27bac2215a89ce839484236833b80`：明確記錄 material point correspondence 也是未知量；第一版固定 chart UV／rise graph mapping 只作 deterministic prior，不代表實際 no-slip，且 rest atlas 保留回映到 worn-target source vertex／triangle 的索引。

## 2026-12-27 Markdown／LaTeX 全 branches 文件規則查核

- 依本 branch WORK_PROMPT 與 native-armv8-dev 的 GITHUB_MARKDOWN_LATEX_RULES，完成 repository 8 branches 的 40 份非核心文字文件掃描；本 branch 只有 2 份文件命中。
- 修正 docs/HOSIERY_DENIER_AND_RENDERING.md：7 個一般 inline math delimiters 改為 repository 反引號形式，1 個反斜線逗號型細空格改為 thinspace。Commit 7ad7cebe72f8c388abef01d0c95f33cf8e5bacca；blob 6dd8b04eb8caf1429c97f229b943ac3b8ea6db77。
- 修正 docs/TIGHTS_SHADER_TO_REAL.md：14 個反斜線逗號型細空格改為 thinspace，並保留命令後字母分隔。Commit 1b6214d77e34c78e5ce2587ffe39ce23529cbe76；blob 1406478abf83f8de5f01d84d00e80aefcd373063。
- 最終 read-back：兩文件分別含 15、275 個 math spans，違規均為 0。未修改 HLSL、C、build、tests、assets 或 runtime；未修改工作規範與最佳化指南。
- tests/compile.log 已讀取且未修改；tests/debug.log 是空檔（0 bytes），保持原狀。未執行本輪 build、regression、shader compile、D3D11 runtime 或實機測試；只有 source-level 靜態檢查通過。
