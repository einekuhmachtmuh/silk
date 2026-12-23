# 本輪工作報告（2026-12-23）

## 結論

已在 `native-d3d11-stable-0.0` 完成一項以 profiling 證據選出的 skirt CPU hot-path 優化：將 hem-facing mesh 每列共用的 row metadata 從 per-vertex 重算改為每列預先計算一次，並新增該階段的 Debug-only 子計時與 near-limit drag regression coverage。

這是已提交的 source-level optimization，**尚未取得本輪修改後的 Windows build、regression、D3D11 runtime 或新 timing 結果**；因此不宣稱已改善實測毫秒數或 FPS。使用者回報本輪開始前最新 Debug／Release 實機畫面正常；這不等於本輪修改後已重新驗收。

起始 HEAD：`154f8f64289b2686e86e1531c8c5c97185ade0ec`。

## 工作狀態與修改前證據

- 最新修改前人工 `tests/compile.log` blob：`0879f5f9a5fb8ce6b7f7ee5f90b572f3a74e07ba`。記錄 Debug／Release builds、19 個 Shader Model 5.0 entrypoints、math suite 3,315,630 assertions、jobs／wool tests、Win32 input integration 17/17，以及 package／PE import audit PASS。
- 最新修改前人工 `tests/debug.log` blob：`7d95e520222d10c9317a98b10db5ae3ae7b1eb68`。記錄 779 frames、11 GPU metrics、20 CPU metrics、GPU query errors 0、dropped samples 4。
- CPU `skirt.render_flush` 平均 10.8179 ms，其中 `mapping` 0.7994 ms、`panel_separation` 2.5328 ms、outer `normals` 1.6189 ms、`normal_seam` 0.0021 ms、`bounds` 1.0058 ms、`hem_facing` 4.7957 ms、`edge_shadow` 0.0588 ms。Hem-facing 是這次選擇的明確 CPU hot stage；其內部在修改前沒有更細的 attribution。
- GPU `scene_draw_gpu` 平均 34.6140 ms，不包含 Present；`base_geometry_gpu` 18.0246 ms、`skirt_gpu` 3.9000 ms、`hosiery_left_gpu` 3.6116 ms、`hosiery_right_gpu` 4.6710 ms。Scene parent 與各 child scopes 巢狀，不可相加或稱為完整 frame time。
- 兩份 log 均為本輪 source 修改前的最新人工紀錄；它們保留原 blob，沒有被重寫，不能把其中 PASS 轉移到本輪新 source。

## Source 與 regression 變更

### `src/skirt.c`

- 新增 `SilkSkirtHemFacingRow` 與 `silk_skirt_build_hem_facing_rows`。每次 dirty hem-facing rebuild 時，依原有 `silk_skirt_get_hem_turn` 建立 45 組 row descriptors，保存 `v`、`inset`、`drop`、outer render lower-row index 與 interpolation fraction。
- Hem-facing mesh 有 45 rows × 577 columns，共 25,965 vertices。舊路徑每個 vertex 都重算所屬 row 的 `get_hem_turn`、row position、`floor` 與 fraction；新路徑只建立 45 組 row descriptors，所有 vertex workers 唯讀共用所屬 row。
- Row position 在 `floor`／`size_t` conversion 前檢查 finite 與 non-negative；clamp 後再次確認 lower row 有效。資料來自原 helper，per-vertex position／normal interpolation、radial handling、normal-facing turn、inset/drop offset、UV values 與 output index 均保持原運算順序。
- Row descriptors 是 stack-owned；`silk_jobs_parallel_for` 在返回前等待 batch pending 歸零，確保 caller 與 worker ranges 全部完成後 stack data 才離開 scope。Workers 只讀 row descriptors，各自寫入不重疊的 output vertex；沒有新增 heap allocation、跨-frame cache、mutex 或 atomic。
- 保留原有 `skirt.render_flush.hem_facing` parent timer，新增五個 Debug-only children：`skirt.hem_facing.row_setup`、`vertices`、`normals`、`seam`、`bounds`。現有 CPU metric capacity 32，修改前 log 有 20 個 labels，新增 5 個仍在容量內。Release 沿用 no-op timer macros。

### `tests/math_test.c`

擴充既有 `silk_test_skirt_direct_drag`：完成 near-limit target 與八個 fixed steps、flush 後，除原有 outer mesh finite／cyclic angular-order checks 外，另逐一檢查 hem-facing mesh 的 positions／normals／UV finite，並確認每一 row 的 577 個 UV-v 值完全相同。這是已加入的 regression coverage，未執行前不標示 PASS。

### 文件更新

- `docs/IMPLEMENT_DETAIL.md` §5.6：記錄 row descriptor reuse、synchronous join lifetime、五個 Debug metrics 及 regression。
- `docs/SILK_REF.md` §14.17：更新 stable source line index，新增 hem-facing precompute 與 worker update 定位。
- `docs/WORK_STATUS.md`：更新 current-state、修改前 log SHA、效能數據、驗證界線及下一 gate。
- `docs/WORK_LOG.md`：加入日期化 source／test／影響檢查紀錄。
- `docs/IMPLEMENT_PLAN.md`、`silk.html`、`WORK_PROMPT.txt` 未修改；既有優化順序已涵蓋 immutable／derived row-data reuse，不需重複改寫計畫。

## 遞迴影響檢查

- 對照 `silk.html` 的 `hemTurn` 與 `updateHemFacing`：10 個初始 turn、grid rows 3–36 及最後 v=1 turn，與 native `silk_skirt_get_hem_turn` 的資料路徑一致。HTML 僅作 legacy geometry／behavior reference，本輪沒有修改 HTML source。
- 對照 `src/skirt.c`：row metadata 的來源 helper 未改；每個 output vertex 仍讀取相同 outer mesh 的相鄰 rows／column、使用相同 interpolation fraction 並寫回相同 index。改變的是共用 row metadata 的計算次數，不改 geometry formula。
- 對照 `src/jobs.c`：parallel_for 會等待 `batch.pending == 0` 後才返回；stack descriptor lifetime 覆蓋完整 callback execution。Parallel partition、grain=64、worker count 與 write ownership 未改。
- `silk_skirt_flush_render_mesh` stage order、dirty flag clearing、fail-fast error path、outer／hem dynamic VB upload、waistband static mesh、index buffers及 renderer state 均未改。
- 沒有修改 stocking／skirt solver、PBD constraints、contact field、fixed-step transaction、collision hull、pose／picker／drag、GPU resources、HLSL、CSO、ABI、build scripts 或人工 logs。
- 分支 compare（起始 HEAD 至目前 source/docs 狀態）確認檔案影響範圍只包含預期的 `src/skirt.c`、`tests/math_test.c` 及工作／實作文件；沒有 renderer／shader 或 build system 變更。

## 已完成的靜態檢查

- GitHub read-back 確認 source／test／docs 的最終 blob。
- 靜態核對確認 `silk_skirt_get_hem_turn` 僅由 row builder 呼叫；per-vertex worker 不再呼叫該 helper 或執行 `floor`，並讀取全部五個 cached fields。
- 核對五個 child metric labels 各出現一次；確認新增 regression 讀取 hem-facing mesh 並對每個 vertex 驗證 finite position／normal／UV 及同列 UV-v equality。
- 核對 `silk_jobs_parallel_for` 的 pending wait／join 路徑；沒有發現 stack descriptor 會早於 worker completion 失效的路徑。
- 核對 `SILK_REF.md` §14.17 的行號與目前 `src/skirt.c` 對應函式位置。

## 未執行與限制

目前工作環境為 Linux x86_64，只有 native Linux GCC；沒有 MinGW-w64 UCRT compiler、Wine、D3DCompiler 或 D3D11 runtime。因此本輪未執行：

- `scripts/build.sh debug`（包含完整 regression suite）
- `scripts/build.sh release`、SM5 shader compilation、package／PE audit
- Windows FL 11_1 D3D11 runtime、Debug／Release 畫面檢查與新的 CPU／GPU timing capture

因此目前能確認的是 GitHub source／test／docs 已提交與靜態結構檢查；**不能確認本輪 C source 已通過編譯、擴充 regression 已 PASS、畫面在本輪修改後仍正常，或 row reuse 已取得實測效能收益。**

## 下一個工作閘門

在目標 Windows／UCRT 主機依序執行 `scripts/build.sh debug`、`scripts/build.sh release`。確認 hem-facing regression 通過、Release 不包含 Debug QPC timer calls，且 Debug／Release 實機畫面維持正常；接著用同一場景操作更新 `tests/debug.log`，比較 parent `skirt.render_flush.hem_facing` 與五個 `skirt.hem_facing.*` child metrics。依 vertices、normals、seam、bounds 的新分布決定下一個 CPU optimization；在沒有新 GPU evidence 前，不從本輪數據推論需要改 HLSL 或 GPU solver。
