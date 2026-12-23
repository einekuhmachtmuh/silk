# 本輪工作報告（2026-12-23）

## 結論

已依據 `IMPLEMENT_PLAN.md` 的 profiling-first CPU optimization 原則，接續優化裙面 hem-facing derived geometry。此次只改 `src/skirt.c` 的 per-vertex magnitude arithmetic，沒有動物理 solver、HLSL 或 D3D11 rendering ownership。

- Source：[204361c73c6f9f9d3861c166791e98734eea678c](https://github.com/einekuhmachtmuh/silk/commit/204361c73c6f9f9d3861c166791e98734eea678c)
- `IMPLEMENT_DETAIL.md`：[a7dd236188329572f08a1bfc47f2b65e813f5fb3](https://github.com/einekuhmachtmuh/silk/commit/a7dd236188329572f08a1bfc47f2b65e813f5fb3)
- `SILK_REF.md`：[5bae01b74bc09bf29004299b4e96171f95538091](https://github.com/einekuhmachtmuh/silk/commit/5bae01b74bc09bf29004299b4e96171f95538091)
- `WORK_LOG.md`：[36c55cd60e5da6fd88ba60cc2b9f0812cc5e9cf8](https://github.com/einekuhmachtmuh/silk/commit/36c55cd60e5da6fd88ba60cc2b9f0812cc5e9cf8)
- `WORK_STATUS.md`：[9ca90206c6b01f05a29a5e7770969c4947fddf4f](https://github.com/einekuhmachtmuh/silk/commit/9ca90206c6b01f05a29a5e7770969c4947fddf4f)

**本輪 source 已完成 GitHub read-back 與靜態影響檢查；沒有完成本輪 Windows/UCRT build、native regression、Release packaging 或 D3D11 runtime。** 因此不宣稱本輪已 compile／regression／visual PASS，也不宣稱已有實測效能提升。

## 工作基線與狀態核對

本輪起始 branch HEAD 為 `242032a276bb3ba4acb9531fee04641e3509aa6a`。與上一個 source commit `a13408ed736308166eeb990ef3f47ab91344ce1b` 比較，後續六個 commits 只更新文件及人工測試 logs，沒有改動 `src/skirt.c`；故下列 logs 是上一個 source revision 的有效驗收基線。

最新起始人工 `tests/compile.log` blob：`3d99409c4ccdd75585a6ca62bee51493801bdb20`。

- Debug math／profile／geometry／skirt regression：**3,388,956 assertions PASS**。
- Native stocking-to-skirt serial／parallel trajectory：**113 fixed steps matched**；jobs、deterministic wool tests PASS。
- Win32 input integration：**17/17 PASS**。其中 `WM_ACTIVATEAPP(FALSE)` 是注入訊息，不等同實體 Alt+Tab。
- Debug／Release app build、**19 個 SM5.0 shader entrypoints**、package／PE audit 均記錄成功。
- App 沒有 MSYS2／MinGW runtime DLL 或 D3DCompiler runtime dependency；build-time shader checker 不在正式 package。
- Release 依專案政策不執行 standalone math／jobs／wool／Win32 regression executables。

最新起始人工 `tests/debug.log` blob：`381dc3f930a6244fd4ec49266fd813a25a2ac95c`。

- D3D11 Feature Level 11_1；正常初始化及 shutdown。
- **1,377 frames、29 CPU metrics、11 GPU metrics、0 GPU query errors、4 dropped GPU queries**。
- Hem-facing parent：n=1,373、平均 **3.8476 ms**；children：row setup **0.0018 ms**、vertices **1.4559 ms**、normals **1.5487 ms**、seam **0.0025 ms**、bounds **0.8365 ms**。
- 同一 log 的 skirt render-flush parent 平均 **9.0423 ms**。Parent／children 為巢狀量測，不可相加；GPU scopes 亦不是完整 frame time 或 FPS。
- Log 有 ordinary／rise stocking drag、skirt drag、release settling／re-grab 路徑及正常 shutdown。

以上數字是本輪算術改動前的 profiling／build 基線。使用者於本輪開始時回報 Debug／Release 實機畫面正常；該視覺回報也屬於本次 source 修改前基線，不延伸成修改後驗收。

## 本次 source 修改

### Hem-facing vector magnitudes

修改位置：`src/skirt.c::silk_skirt_update_hem_facing_range`。

固定 hem-facing mesh 有 **25,965 vertices**。原始每頂點計算：
- radial length：一次 `hypot`；
- normal length：nested `hypot` 兩次；
- tangent length：nested `hypot` 兩次。

因此每個 vertex 共五次 `hypot`，每次完整 dirty flush 最多有 **129,825 次**此類呼叫。現在分別先以 double 計算 radial／normal／tangent squared magnitude，再各執行一次 `sqrt`。這是靜態操作數減少，不是已量測的時間收益。

數值界限：
- Positions／normals 來自 fixed skirt render grid 的 finite-float attributes。
- Hem row interpolation fraction 限制在 [0,1]。
- Collision hull 的 `center_z` 由 `silk_skirt_hull_is_usable` 驗證為有限的固定常數。
- 在這個固定 geometry domain，position differences、radial components 與 normal components 的平方和遠低於 `DBL_MAX`；新程式保留 squared magnitude 及 `sqrt` result finite checks。
- 若日後將此 helper 擴用到 arbitrary imported geometry，必須重新評估數值界限。

保留：
- radial、normal、tangent length 小於等於零時以 1.0 作為原 fallback；
- crease turn、inset／drop、output point 與 UV 公式；
- row descriptors、worker grain／partition、disjoint output writes 及 synchronous join；
- dirty ownership、fail-fast 行為與整體 render-flush stage order。

`hypot` 與 squared-sum／`sqrt` 的 double rounding 可能造成末位差異；不宣稱 bitwise identity。

## 遞迴影響檢查

- 修改只涉及 hem-facing CPU derived geometry 的 per-vertex arithmetic；沒有改 mesh topology／indices、outer／hem-facing normal accumulation、normal seam、bounding sphere、edge-shadow profile、dirty flag 或 flush stage ordering。
- 沒有改 stocking／skirt solver、contact、fixed-step、camera／input、renderer／GPU ownership、HLSL／CSO／ABI、build scripts、`tests/math_test.c` 或 authoritative `silk.html`。
- 既有 `silk_test_skirt_direct_drag` 八步 near-limit fixture 已檢查 outer／hem-facing finite geometry、zero-or-unit normals、bounding-sphere containment、UV row consistency 與 cyclic hem ordering；本輪沒有更改 fixture。但舊 log 不涵蓋本輪 source，仍須重新執行。
- `IMPLEMENT_PLAN.md` §8.2／§8.5 已規定 profiling-first、安全 disjoint writes 與同步 barrier；本輪沒有改寫總體計畫。HLSL 前置閱讀閘門不適用，因為沒有規劃或修改 shader。

## 驗證界線

已完成：
- GitHub source commit diff 與 read-back。
- 靜態檢查確認 hem-facing range 不再呼叫 `hypot`，三組 squared magnitude／`sqrt` 存在，finite checks 與三種 zero-length fallback 保留，position／UV writes 未變。
- 回讀 `IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`WORK_LOG.md`、`WORK_STATUS.md)，確認本次計算界限、source index、歷史紀錄及 current-state checkpoint 已同步。

未完成：
- 執行環境是 Linux；沒有 MinGW/UCRT compiler、D3DCompiler、Wine 或 D3D11 runtime。
- 未執行 `scripts/build.sh debug`、完整 `make test`、`scripts/build.sh release`、SM5 compile／package audit 或本次 source 的 Feature Level 11_1 runtime。
- 沒有本次修改後的 Debug／Release 實機畫面或新 `skirt.hem_facing.vertices` timing。不能由 hypot 呼叫數下降直接推論 FPS／ms 已改善。

## 下一個驗收閘門

1. 在目標 Windows/UCRT 主機執行 `scripts/build.sh debug`，確認完整 regression，特別是八步 near-limit skirt drag／hem-facing geometry checks。
2. 執行 `scripts/build.sh release`，確認 19 個 SM5.0 entrypoints、package 與 PE audit。
3. 在 FL 11_1 runtime 重做相同 skirt drag／release-settling 操作，檢查 hem-facing 外觀、UV／seam、normal、bounds、拖曳及 shutdown；比較 `skirt.hem_facing.vertices` 與 parent／其他 children。Parent 與 children 不可相加。
4. 取得新 log 後，才判定本次算術替換是否有實際效能收益，再選擇下一個 hot path。
