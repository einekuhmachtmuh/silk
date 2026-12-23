# 本輪工作報告（2026-12-23）

## 結論

已依指定的 `WORK_PROMPT.txt`，核對 `IMPLEMENT_PLAN.md` §§8.2–8.5、`IMPLEMENT_DETAIL.md` §5.5，並使用 `SILK_REF.md` §14.17 定位 native skirt source。延續最新 profiler 指向的 render-column collision hot path，完成一項低風險的 derived-coordinate reuse：row-maximum broadphase 現同時把 exact hull sampler 所需的 clamped row 與 vertical interpolation fraction 傳給 narrow phase，避免候選點重算同一組 y mapping。

- Source commit：[`8536ac5734963a361207e1ed493da3962e0379c2`](https://github.com/einekuhmachtmuh/silk/commit/8536ac5734963a361207e1ed493da3962e0379c2)
- Source：[src/skirt.c private sampler、public wrapper](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/skirt.c#L558-L687)、[render collision helper](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/skirt.c#L2444-L2524)、[shared broadphase／simulation-node collision](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/skirt.c#L3149-L3270)
- 規格與索引：[IMPLEMENT_DETAIL.md §5.5](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/IMPLEMENT_DETAIL.md#L718-L742)、[SILK_REF.md §14.17](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/SILK_REF.md#L1536-L1570)
- 決策／影響紀錄：[WORK_LOG.md §39](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/WORK_LOG.md#plan-39)
- Current status：[WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/WORK_STATUS.md)

**本輪 source 已由 GitHub read-back，並完成函式呼叫點、數值路徑、所有權及下游 flush 順序的靜態檢查；本 source commit 後的 Windows/UCRT build、regression、Release package／PE audit、D3D11 runtime、實機畫面與新效能量測尚未執行。** 因此不能標示本 source 的 compile／regression／visual PASS，也不宣稱已有可量測的效能提升。

## 工作基線與目前工作狀態

- 起始 branch HEAD：`cbb7e46b73b2baff8a78b7d769c081a7ccfd3ecc`。從上一個 source commit `11ffd6e46176cf155b2cf5b050afcafdefa13ecf` 到此 HEAD 的七個 commits 只更新 docs 與人工 tests logs，沒有 source 變更。因此下列 logs 是本輪新 source 修改前、但已涵蓋上一輪 conditional-sqrt source 的最新 baseline。
- 最新人工 [tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/compile.log) blob：`2433e0be57df9f5ef76a6bf7450ba4a797b097f2`。記錄 Debug math/profile/geometry/skirt suite 3,388,956 assertions、113 fixed-step serial／parallel stocking-to-skirt trajectory match、jobs 與 wool tests、Win32 input integration 17/17；Debug／Release app build、19 個 SM5.0 shader entrypoints、package／PE audit 成功。Win32 `WM_ACTIVATEAPP(FALSE)` 使用 message injection，不等同實體 Alt+Tab 測試。Release 依專案政策不執行獨立 regression executables。
- 最新人工 [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/debug.log) blob：`f689b8aca356a3bc5c51cb27719a5dba542a790b`。記錄 D3D11 Feature Level 11_1、1,308 frames、29 CPU metrics、11 GPU metrics、4 dropped GPU query samples、0 GPU query errors 與正常 shutdown。
- 本輪目標 scope 的最新 baseline：`skirt.panel_separation.columns` n=1,305、平均 2.6815 ms；parent `skirt.render_flush.panel_separation` 平均 2.7710 ms。Parent 包含 child，不可相加。Columns scope 包含 synchronous jobs dispatch／join 與 render-column transform；當前 log 沒有 collision sampler 的獨立子計時，不能把整個 scope 時間歸因於 y mapping。
- 其它相關 Debug CPU scopes：render-flush parent 9.6584 ms、mapping 0.8135 ms、outer normals 1.3668 ms、outer bounds 0.7877 ms、hem-facing parent 3.8519 ms。巢狀 parent／child 不可相加；這些不是 Release 或完整 frame time。
- 使用者在本次工作要求中回報最新 Debug／Release 實機畫面正常。這是本 source 修改前的視覺基線；本回合沒有取得或重驗本 source 修改後的畫面。

## Source 修改

### 1. Shared vertical coordinate

`silk_skirt_collision_hull_broadphase_radius` 現回傳原本的 broadphase radius bound，以及可選的 `sample_row`、`vertical_fraction`。其 clamp 使用和原 public sampler 相同的條件順序；完成 clamp 後只執行一次 `floor`，再計算 `vertical - row`。

新增 private `silk_skirt_sample_collision_hull_at_vertical`，接收已驗證的 row／fraction，保留原本 exact angular／height sampling body。Render-vertex collision 與 simulation-node collision 在 global row-maximum broadphase 通過後，直接重用這組 scalar values。Public `silk_skirt_sample_collision_hull` signature 與 header 不變；其一般呼叫者仍依原公式計算 row／fraction，再呼叫相同 private sampling body。

### 2. 未改變的碰撞契約

`atan2`、angular floor、四個 support corner、`fmaxf`、double bilinear interpolation、contact-expanded support、effective padding、radial projection scale、`1.0e-6` degeneracy threshold、conditional-sqrt 的 32·DBL_EPSILON boundary guard 與 finite-output checks 均保留。這不是近似 support、不是改用 nominal angle，也沒有跳過 exact collision-hull sampling。

## 遞迴影響檢查

- **API／ABI：** 不修改 `src/skirt.h` public function signatures、struct layout 或其他 headers。
- **數值：** row、vertical fraction 的公式、clamp conditions、floor 與 subtraction 沿用 sampler 所使用的計算；exact angular mapping 與 interpolation 次序不變。
- **Ownership／concurrency：** row／fraction 是 call-local scalars；沒有新增 heap allocation、persistent cache、shared mutable data、atomic、worker state 或 synchronization。既有 disjoint column writes 與 synchronous join 不變。
- **Simulation／render lifecycle：** 不修改 PBD／fixed-step、contact deposit／clear、dirty ownership、mapping、panel separation 次序、normal／seam／bounds／hem-facing／edge-shadow derivation、GPU buffer upload 與 renderer immediate-context ownership。
- **Reference／build：** 不修改 authoritative `silk.html`、HLSL／CSO、shader entrypoints、Makefile、build scripts、package policy 或 tests source。這是 CPU data reuse，沒有觸發 HLSL optimization guide gate。
- **測試涵蓋：** 現有 public sampler tests、serial／parallel trajectory regression 與 `silk_test_skirt_direct_drag` 八步 near-limit flush fixture 未修改；但必須在新 source revision 後重跑，不能沿用舊 log 標示 PASS。

## 文件同步

已更新：
- `docs/IMPLEMENT_DETAIL.md` §5.5：記錄 broadphase row／fraction reuse、private sampler 與保留的 exact support contract。
- `docs/SILK_REF.md` §14.17：刷新目前 source line anchors，加入 private/public sampler、broadphase 與 simulation-node collision 索引。
- `docs/WORK_LOG.md` §39：記錄 source commit、baseline profile、影響檢查與新驗收 gate。
- `docs/WORK_STATUS.md`：本輪 current-state 摘要與驗證界線。
- `docs/LAST_WORK_REPORT.md`：本份完整報告，覆寫上一輪報告。

沒有修改 `docs/IMPLEMENT_PLAN.md`：§8.2 已明列 immutable／derived data reuse 為 CPU optimization 優先方向，既有 §§8.2–8.5 足以規範本切片，無須重複政策文字。沒有覆寫人工 `tests/compile.log` 或 `tests/debug.log`，避免將修改前紀錄錯記成修改後驗收。

## 未完成驗證與下一 gate

目前所見 logs 都早於 source commit `8536ac5`；本回合沒有目標 Windows/UCRT64 build 環境及 D3D11 runtime 可執行以下工作：

1. 在目標環境執行 `scripts/build.sh debug`，確認 math／jobs／wool／Win32 regressions 與八步 near-limit drag fixture。
2. 執行 `scripts/build.sh release`，重新確認 19 個 SM5.0 shader entries、package 與 PE imports。
3. 使用相同 scene／camera／drag／release-settling workload 重取 `skirt.panel_separation.columns` Debug QPC distribution；需與同條件 baseline 比較，不能只看單次平均。
4. 在 Debug／Release 目標實機檢查外裙／hem-facing geometry、normals、bounds、cyclic hem order 與正常 shutdown。

完成以上 gates 以前，本 source 的 build／regression／visual／performance status 仍是 **pending**。使用者提供的修改前畫面及上述 pre-change logs 不會被描述成新 source 已驗收。
