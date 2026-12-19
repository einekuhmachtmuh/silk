# Latest Work Report — 2026-12-19

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev  
工作範圍：依 WORK_PROMPT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL 與 SILK_REF，繼續裙腰／褲襪交界的獨立幾何驗證；補充 triangle-level regression 診斷並同步更新專案文件。

## 0. 結論

- **裙腰／褲襪穿出問題仍未修復。**依最近使用者回報，Debug／Release 畫面與前次相同；本輪沒有收到新的實機截圖或人工 build/runtime log。
- 本輪在 `tests/math_test.c` 新增來源 indexed triangles 的水平徑向 ray 診斷。它檢查 skirt waist row 36 的 577 個頂點及 576 條 seam segment 的各一個中點，共 1,153 個 sample，並直接檢查 renderer static diagnostic pass 上傳的八組 rest meshes：torso yoke／abdomen、左右 leg skin、pelvic saddle、briefs、左右 hosiery。這補足了舊 regression 只比較共享邊、再查離散 collision hull 的主要證明缺口。
- 新測試會輸出 hits／misses、候選 triangle 數、最小 radial clearance、最大 penetration、hull underestimate，以及其 sample column、segment fraction、mesh 和 triangle index；也新增 ray hit／miss／parallel／coplanar fixtures。
- **本輪沒有修改 skirt geometry、waistband、collision hull 或 renderer。**目前沒有實際量測結果能證明是哪個三角面、哪個高度或哪一段 hull interpolation 造成畫面縫隙。先套入 seam offset 或全域擴大 hull，會是沒有證據的猜測，也可能破壞 HTML rest geometry。
- 新增的 C test source 與文件修改均已提交至目標 branch；但沒有在本工作環境執行 UCRT64 Debug／Release build、math tests 或 D3D11 runtime。現有 `tests/compile.log`、`tests/debug.log` 是前一版 source 的人工紀錄，不能當作本輪新增診斷的 PASS。

## 1. 本輪實作

### 1.1 Triangle-level radial support diagnostic

`tests/math_test.c` 新增：

- `silk_test_ray_triangle_intersection`：two-sided Möller–Trumbore ray／triangle test，使用 double intermediate。
- `silk_test_ray_horizontal_triangle`：處理射線位於水平三角形所在平面的退化情況；把 triangle 投影至 x/z，以 ray／edge intersection 求射線離開三角形的最遠非負參數。
- `silk_test_ray_mesh_support`：利用 triangle y bounds 排除不可能候選後，逐一檢查 indexed triangles，記錄每個 mesh 的最大 radial hit 與 triangle index。
- `silk_test_sample_skirt_triangle_clearance`：對給定 skirt edge sample 建立水平徑向射線，檢查八個原始 mesh owner：`scene.torso.yoke`、`scene.torso.abdomen`、`scene.leg_skin[0]`、`scene.leg_skin[1]`、`scene.pelvic_saddle`、`scene.briefs`、`scene.stockings[0]`、`scene.stockings[1]`；並將 triangle-derived support 與 `silk_skirt_sample_collision_hull` 的輸出比較。
- `silk_test_measure_skirt_triangle_clearance`：取樣 row 36 的所有 577 個 vertices，並對 576 條相鄰 seam segments 各取一個中點，共 1,153 個 sample；輸出 clearance、penetration、hull underestimate 與來源 triangle。
- `silk_test_triangle_ray_reference`：覆蓋一般命中、外部 miss、平行射線及水平共面 triangle。

診斷只在 `silk_test_scene_geometry_owner` 建立完整 scene 後執行；原有 577 點共享邊不變式與 hull clearance assertion 仍保留，作為不同檢查項目。

### 1.2 量測解讀與限制

- `minimum_clearance = skirt radial - maximum source-triangle radial support`。負值代表該 sample 的來源 triangle support 超出 skirt seam radius；`maximum_penetration` 是其正值幅度。
- `hull_underestimate = source-triangle radial support - sampled collision-hull radius`。正值代表在該 sample，離散 hull sample 低於直接 triangle support。
- `misses` 表示在指定高度及方向上，八個 mesh 都沒有取得有效 ray／triangle hit；不可把 miss 靜默視為 clearance=positive。測試目前記錄 miss，並只要求整組測試至少有一個 hit，實際 UCRT64 輸出必須檢查 miss 數。
- 對 seam segment 目前只檢查 endpoints 與單一 midpoint；它不是連續 segment proof，也不是整片 skirt surface 的全域 collision proof。
- 這是 rest-pose、水平徑向截面診斷，並不涵蓋 dynamic pose、裙面內部所有 triangles、waistband row 1–16、GPU rasterization、transparent blending 或 draw order。
- Ray／triangle traversal 目前逐 sample 掃描各 owner 的完整 index arrays，僅以 y bounds 做 early rejection。實際執行時間尚未測量；若成為 test bottleneck，再以不改變 query semantics 的候選 triangle acceleration 改善，並與此 reference 比較。

## 2. 原始碼／圖學基線仍成立

- skirt outer seam 是 `SilkSkirtRestGeometry.render_mesh` row 36；waistband interface 是 `waistband_mesh` row 0。HTML 與 C 都由同一 skirt cut edge 建立 waistband row 0，所以 point equality 本身只證明共享邊。
- foldDepth normalization 仍是符合 HTML 的 source-port correction，但在 top row (v=1) `pleating=0` 且 `drop=0`，不會移動 waist cut edge。
- renderer static opaque order skirt → hem-facing → waistband 保留為 HTML order parity；它不是幾何非穿透的證明。使用者回報該次排序修改後畫面未變。
- `SilkSkirtCollisionHull` 的 liners 由 briefs／hosiery triangles 與固定高度切面建構，儲存到 polar grid 後再 bilinear sample。這是 source 的離散 support approximation，不是逐位置的 continuous triangle collision。HTML `dressHull` 也採取同類型的 polar-grid approximation，因此 source-parity 不會自動證明沒有局部低估。
- `silk_skirt_sample_waist_support` 會混合 torso section radius 與 collision-hull layer support；此外 renderer static diagnostic pass 也會上傳兩側 leg skin 與 pelvic saddle，因此新的 direct triangle test 同時納入八組 rest meshes，避免只檢查 hosiery／briefs。

## 3. 變更範圍與提交

本輪程式變更僅涉及 `tests/math_test.c`；沒有改動 production C、HLSL、HTML、shader、build script、camera 或 renderer。

依序提交：

1. `dbeed2fbf9614c03a4bd41eb34fcf61a48e77377` — 初版 skirt seam triangle diagnostic。
2. `18a4ecf14aed5c6f626cf02f242a17e506d46e30` — 修正 diagnostic 的輸出型別及初始化次序。
3. `acb109ae534dbf156dc91a12b7ae508f5eb24132` — 加入 torso yoke／abdomen 支撐面及 max-hit triangle bookkeeping。
4. `2219410c21897b1bdc465e3519963234321a4272` — 加入 ray／triangle reference fixtures。
5. `34b1f5443527f1b6006dc26f9017c95ee2a1e3b1` — 加入 horizontal coplanar triangle fallback 與 fixture。
6. `d07064068f50460a45e7c7056124888633d8db17` — 將直接量測擴充至 renderer diagnostic pass 實際上傳的八組 static scene meshes。
7. `0d1feac448359f3bef344d30179414f81460b7c8` — 修正八組 mesh 對應的 `surface_index_counts` 陣列長度。

文件更新：
- `docs/IMPLEMENT_DETAIL.md`：§3.5 說明新診斷的取樣範圍、輸出與證明限制。
- `docs/IMPLEMENT_PLAN.md`：更新 Stage 2／3A／3B／4 的驗收狀態，明確標記 diagnostic 尚未 build／run。
- `docs/WORK_STATUS.md`：更新工作日期、裙腰問題狀態及下一步驗收程序。
- 本文件為本輪完整工作報告，取代前一份過時結論。

## 4. 驗證狀態

| 項目 | 本輪狀態 |
|---|---|
| WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、debug.log、compile.log 順序閱讀 | 已完成 |
| IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF 與相關 source／tests 閱讀 | 已完成 |
| Triangle-ray source 與 fixtures | 已提交，未編譯／未執行 |
| 新增 regression assertion 結果 | 未知；不得宣稱 PASS |
| UCRT64 Debug／Release build、PE audit | 本輪未執行 |
| D3D11 runtime／新截圖 | 本輪未執行／未收到 |
| skirt／waistband／hull production geometry fix | 未修改；問題仍未解決 |
| Camera wheel／pan／yaw／pitch、white diagnostic background | 未修改，維持既有驗收契約 |

目前分支中的 `tests/compile.log` 記錄前一版 Debug／Release 各 2,705,143 assertions PASS 與 PE import audit；`tests/debug.log` 記錄 D3D11 Feature Level 11_1、4,774 frames 及正常 shutdown。這些紀錄的結果依 WORK_PROMPT 信任，但它們早於本輪測試 source，故不能表示新測試已通過。

本工作執行環境無法直接取得 repository working tree 並執行 UCRT64／Windows D3D11 build；GitHub commit 及 file content 可確認已提交，不代表能在此執行目標平台測試。亦未取得與本輪 head 對應的 GitHub Actions run。

## 5. 下一步

1. 在目標 UCRT64 主機執行 `./scripts/build.sh debug` 與 `./scripts/build.sh release`，確認 ray fixtures 及整體 regression 可編譯／執行；保留新 `tests/compile.log`。
2. 檢查輸出是否有 1,153 samples、hit／miss 分布、minimum clearance、maximum penetration、maximum hull underestimate 與來源 mesh／triangle index。若有 misses，先確認是否來自高度邊界或共面／截面幾何，不可把它解讀成無穿透。
3. 若 clearance 為負，依指定 column／fraction／mesh／triangle 回查原始 triangle、裙腰 point 與 HTML 同一參數 (u,v)；若 hull underestimate 為正，再區分 source hull approximation 與 native implementation drift。
4. 只有量測能定位原因後，才修改對應的 hull sampling、waist support 或 skirt geometry；修改後建立針對失敗位置的獨立 regression，並重新檢查 mesh ownership、render mapping、waistband／hem-facing dependency、scene validation、destroy path、build graph 及相機輸入不變式。
5. 數值診斷仍不足以解釋實際畫面時，才依 `IMPLEMENT_DETAIL.md` §10.1 要求必要的目標機截圖；不要以 opaque diagnostic screenshot 代替正式透明材質驗收。

**最終狀態：triangle-level diagnostic source 已加入；裙腰／褲襪穿出問題仍未修復，新增測試尚未執行。**
