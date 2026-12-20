# 本輪工作報告：測試夾具隔離與 HOSIERY skin／yarn-shadow receiver（2026-12-20）

## 1. 基線與工作範圍

已依 docs/WORK_PROMPT.txt 指定順序讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log、tests/compile.log，再讀取 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、D3D11.1 optimization guide 與 naming conventions。以 native-d3d11-dev 本 branch 的 CPU-authoritative geometry／renderer owner／build policy 為準；foundation branch 僅作局部 WIC pattern 參考，未複製其 GPU particle、StructuredBuffer 或 compute pipeline。

本輪沒有要求實機測試圖片，未產生或內嵌圖片。歷史 tests/debug.log／tests/compile.log 未修改，不能當成本輪驗證。

## 2. 使用者回報的 math_test 失敗

回報：
- tests/math_test.c:7252：silk_body_pose_initialize(&pose, scene) 失敗。
- tests/math_test.c:7411：silk_test_body_pose(&scene) 失敗。

### Source-level 根因

兩個先前的 stocking regression fixture 將 scene->skirt_hull shallow-copy 後，只替換 radii／contact，未隔離可變的 hanging、base_row_max_radius、row_max_radius。Contact deposit／clear 因此透過 row_max_radius 指標寫入正式 scene owner；後續 body-pose initializer 執行完整 silk_scene_validate_geometry 時，原始 scene 的 row maxima 已與 canonical hull state 不一致而遭拒絕。7411 是上層測試傳遞失敗，不是已證實的第二個 pose transaction 缺陷。

### 修正

- tests/math_test.c：heap-backed collision fixture 現在自行配置並複製 hanging、base_row_max_radius、row_max_radius，並沿用自己的 radii／contact；cleanup 釋放所有新配置陣列。
- CPU-reference fixture 使用獨立 stack arrays 複製同一組 mutable hull state，避免 contact deposit/clear 回寫 scene。
- 每個會修改 scene-owned stocking state 的 regression 後立即呼叫 silk_scene_validate_geometry，讓未來污染在第一個 owner boundary 被發現。
- 未修改或放寬正式 silk_scene_validate_geometry、body-pose initializer、collision solver 或 row-max production logic。

測試修正 commit：63bd805594b238e2a949169487ad765f19897d7c。

這是依 source pointer ownership／mutation path 得出的根因與修正；因本環境不能執行 UCRT64 test，不能宣稱已透過實際重跑確認 PASS。

## 3. HOSIERY 外觀實作

### 獨立 skin maps 與 WIC

既有三張 skin assets 保持各自獨立，沒有合併成 atlas：
- textures/skin_dermis.jpg（768×768）
- textures/skin_grain.png（192×192）
- textures/skin_photo.png（256×512）

新增 src/resources.c／src/resources.h：
- 從 executable-adjacent textures/ 以絕對路徑載入。
- WIC decoder frame 0 → RGBA8 converter → dimensions／byte-size guard → CopyPixels。
- COM 只有在 CoInitializeEx 成功時才配對 CoUninitialize；RPC_E_CHANGED_MODE 不錯誤 uninitialize。
- 三張圖各有獨立 D3D11 texture／SRV。依格式能力選擇 mip autogen，否則使用單層 texture。
- Photo linear clamp；dermis wrap／anisotropy 8；grain wrap／anisotropy 4。Packed data maps 不自動當 sRGB 解碼。
- WIC top-down rows 直接對應 D3D texture v=0；不再套用第二次 vertical flip。此方向仍須由目標平台畫面驗證。

### Skin shader 與 yarn-shadow consumer

新增 shaders/skin.hlsl：
- skin_vs_main／skin_ps_main，使用原始 HTML skin map sampling、albedo／normal／roughness、skin lighting、hem 與 seat contact response。
- t0/t1/t2 分別取 photo／dermis／grain；t3 取既有 192×1 edge hem/contact input；t4/t5 取該腿自己的 yarn depth／coverage。
- Skin pixel shader 對 local position 使用既有已 bias 的 D3D row-vector light matrix，實作 IMPLEMENT_DETAIL §7.10.2 的 depth bias、distance step、weighted 3×3 PCF、coverage/contact attenuation 與 16-weight normalization。
- 左右腿各自綁定相應 shadow targets，不交叉共用；skin opaque pass 位於既有 transparent HOSIERY pass 之前。draw 後解除 t0…t5 SRV，避免下一幀將 shadow resource 重新綁成 output 時產生 hazard。
- Skin UV 使用獨立 immutable vertex stream；位置與 normal 仍使用原本 dynamic vertex stream。褲襪仍走既有 HOSIERY shader／transparent double-sided pass，沒有把 skin shader 當作 hosiery shader。

### Build 與資源生命週期

- Makefile 新增 src/resources.c、ole32／windowscodecs link、skin_vs.cso／skin_ps.cso 的 SM5.0 shader-checker rules。
- 現有 runtime/package texture staging 已包括三張獨立 skin files，不增加重複副本。
- Renderer 初始化載入 skin maps 並建立 skin pipeline；共同 destroy 先 ClearState，再釋放 SRV／texture、sampler、constant buffer、input layout、shader 與 UV VB。
- 已核對 dynamic geometry helper 只用於兩張 leg-skin charts；skirt outer／hem-facing streams 保留原有 upload/update 路徑，沒有新增 skin texture 或 UV 相依。
- 修正 WIC byte-size guard，避免 64-bit build 對 pixel_bytes > SIZE_MAX 產生恆真比較警告。

本輪沒有建立 pattern-only yarn map：plain black 120D 仍是 patterned=0。三張圖是 skin maps；192×1 edge map 是 hem/contact input；每腿 yarn depth／coverage 是 runtime render targets，三者不可混稱。

## 4. 遞迴影響檢查

- Test 修改只改測試夾具的 ownership；正式 hull data layout、deposit／clear algorithm、body pose transaction 與 scene validation 契約不變。
- Skin UV 參數化不隨 pose 改變，因此 UV stream immutable；pose 仍只同步既有 dynamic position／normal streams。
- 所有 WIC 與 D3D resource 的建立／釋放歸 renderer owner；partial initialization failure 沿用共同 destroy。
- Skin draw 只讀相應 leg 的 shadow SRV，執行後 unbind；既有 HOSIERY far/near ordering、transparent blend、camera/input、solver 與 skirt collision path 未改。
- C side 已用 _Static_assert 固定 skin constant-buffer size／offset；實際 HLSL reflection／compiler compatibility 尚未驗證。
- Output 目前沿用既有 UNORM/backbuffer path；sRGB conversion／encoding 未完成或確認。不能宣稱 skin output color-space 正確，也不能宣稱 120D 材質已校準。

## 5. 文件與 source commits

已更新：
- docs/IMPLEMENT_DETAIL.md：新增 §14.28，記錄 WIC、texture ownership、shader slots、CB ABI、PCF 與驗證限制。
- docs/IMPLEMENT_PLAN.md：新增 §24，記錄測試隔離與 skin／shadow receiver source slice。
- docs/SILK_REF.md：新增 §14.28，索引新 source、shader 與 build rules。
- docs/WORK_STATUS.md：新增 §24，記錄根因、遞迴影響與待驗證項目。
- 本文件完整重寫。

主要 source commits：
- 測試夾具隔離：63bd805594b238e2a949169487ad765f19897d7c
- WIC resources：9c3fa6da957cb31019f90db22505d13d7dc6ece9、4f0be9443cf60ce5e88d0f702a44258595dead6e、49d99e9f05d040ab5036d5c9f617e6ceba6721b8、4ec0df7f2bf3b5370ecda7ff2486152133cb522a
- Skin shader：f00886280fddf62183751920874a6f620e3ef4e2、d11b2991a2d320c6683a04c5e1009445dbe07e1b、312ca3bdda720adf5c62ab169935d1c260457295
- Renderer／build integration：1dc67f0907ee5c73e7c869d81b07923e0dfa477a、1e4c2c980893bc01107da5a1c327d9e1d30d3761、def3aee0c76a905f563504f6ee2ee630bb727630、f4c5c515d96b269e6731e9d1f2bd8ffd5b6ac509、fb894ec0a56843717af56e10e6676a405e97e28e、cee67168496a2bde7a5b18656938f4d8286adeb8、ccf41cea1751e4429bb6d62916ce975fa6b8f0cd、cdeeebe41b3897ec2eadc51a1a2a3abe3679696d、b67356b92d1b77be03a4598e374a7387ec9eb5ed。

## 6. 驗證狀態與必要下一步

本環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK headers、WIC、D3DCompiler 或 D3D11.1 runtime，因此本輪未執行：
- make test／math_test.exe／jobs_test.exe；
- scripts/build.sh debug／release；
- skin VS／PS D3DCompile；
- application/package link 與 PE import audit；
- Windows D3D11 debug-layer、GPU capture 或實機畫面測試。

GitHub Actions 對已查詢的 source commit 未回傳 workflow runs，故沒有 CI PASS 證據。舊 tests/compile.log／tests/debug.log 僅是先前版本的歷史紀錄。不得以本輪 source commit 或舊 log 代替實際驗證。

目標環境應依序執行 make test、Debug／Release build、shader checker、package／PE import audit；再用 D3D11 debug layer／GPU capture 檢查 WIC loading、texture orientation、SRV/RTV hazards、light matrix UV/depth、每腿 PCF、透明 hosiery pass、sRGB output。Stage 3A 仍 incomplete；完整外觀與效能驗收未完成。
