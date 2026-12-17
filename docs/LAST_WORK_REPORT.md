# 工作報告：全專案實作流程總圖與執行順序規劃

日期：2026-12-17
目標分支：`native-d3d11-dev`

## 1. 工作依據

- 已完整閱讀 [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)，遵守其來源優先序、固定功能範圍、D3D11.1／純 C 平台限制、工作紀錄要求及 HLSL optimization 前置閘門。
- 已讀取本 branch 的 [silk.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html)、[SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)、[HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md)。
- 參考 [foundation IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)、[foundation SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)、[foundation HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)；只把 foundation 文件／實際 native source 作為先前分解、資源布局、worker／dispatch 與測試經驗，不視為本 branch 現況。
- 完整讀取 [D3D_11_1_OPT_GUIDE](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/D3D_11_1_OPT_GUIDE)；它是快速索引，HLSL／D3D11 optimization 的 API 與功能主張仍須回查 Microsoft 官方文件。本次僅規劃文件，沒有執行 shader optimization。

## 2. 修改內容

### `docs/IMPLEMENT_PLAN.md`

- §7：將 runtime flow 分成 display-frame pre-step、每個 fixed substep 的 transaction、post-substep render preparation；標示 reflex／pose 使用 display dt，physics／drape 使用 1/90 s。
- §8.2：將 optimization candidate 改為依序評估 immutable precompute、安全 CPU parallelism、資源 dirty update、render／shader candidates、完整耦合 simulation GPU migration。
- §8.4：新增 HLSL／D3D11 optimization 前置閱讀、Microsoft official documentation 回查及指南維護閘門。
- §12：新增 Mermaid 全專案流程總圖與階段交付表；流程包含 geometry DAG、renderer baseline 與 CPU reference 雙工作流、整合、correctness baseline freeze、profiling、optimization branches、逐步驗證及 release。
- §15：更新 Plan-to-Detail 索引，仍維持 Plan 概括／Detail 逐函式規格的文件分工。

### `docs/IMPLEMENT_DETAIL.md`

- §0.4：加入 Plan 階段至 Detail 函式／章節的定位表，不重複 Plan 的工作敘述。
- §2.5、§3.7：統一初始化 DAG。body／leg skin 與 hosiery chart 可在 immutable profile 完成後平行；rise graph 待 chart 完成後建立；再依序建立 pelvicSaddle、modalBriefs、dressHull、skirt rest／simulation mapping，最後建立 pose rows、colliders、attributes 並做 completeness validation。修正 pelvicSaddle 同時出現在 body job output 與 barrier 後再次建立的責任歧義。
- §4.11：將 pointer／patch、display-frame reflex、fixed-step stocking collision/contact、skirt 同步消費、post-substep flush／derived data 分段；明確標記 no-tear 下 damage-dependent `updateContactSkin` 與 intact-yarn shadow 的不同責任。
- §7.3：將 HLSL 前置閱讀閘門落實到 shader build／optimization 工作入口。
- §8–§8.1：將 `silk_app_run_frame` 的 display clock、fixed-step simulation、post-substep rendering 分開；serial CPU reference 保持權威，parallel job schedule 只作經過驗證的候選。

## 3. 關鍵流程判斷

1. 本 branch 原始 HTML 的 `tickReflex(dt)` 在 accumulator 前以 display dt 執行；它會透過 `setLegPose` 更新 pose、leg collider row centers、normals／bounds。此工作不等於 1/90 s physics substep。
2. 每個 fixed substep 的規範順序是 `dressHull.clear` → `physics(step)`（包含 stocking update、collision、copy／seam 與完成碰撞後的 contact deposit）→ `drape.step(step)`（讀取同一步 contact）→ accumulator decrement。所有 substeps 結束後才 flush skirt render mesh 一次，再更新 render-derived data 並繪製。
3. foundation branch 的實際 native frame 曾先呼叫 CPU `silk_skirt_update`，再於 renderer 中執行 GPU stocking compute；其 contact 是 drag-path approximation。這是另一 branch 的 implementation trade-off，不可當成 native-d3d11-dev 的 source-equivalent schedule。
4. 侵略性優化不等於先搬 GPU：先建立可重複 CPU reference、數值／畫面基準與 end-to-end profile；安全的 disjoint CPU work 和 dirty resource updates 優先。若 GPU 取得 stocking authoritative state，必須一起處理 contact reduction、skirt solver、derived geometry、shadow 與 picking ownership，不能每 substep readback 拼接兩個 solver。
5. no-tear scope 可以排除 hole-dependent relief branch，但不能因此刪除 intact hosiery coverage、yarn shadow 或必要 garment/skin shading。

## 4. 覆核與限制

- 已核對 Plan／Detail 原有 H2 主章節結構未改動；新增 Detail §0.4，原有章節編號與順序保留。
- 已檢查 Mermaid code fence、Plan-to-Detail anchors、display-frame／fixed-step 分段及初始化 DAG 的交叉引用。
- 本次僅修改文件；沒有修改 C/HLSL、Makefile、`scripts/build.sh`、CSO、textures 或 tests。
- 未執行 UCRT build、PE import audit、shader compilation、D3D11 runtime／WARP、GPU timestamp、visual screenshot、CPU/GPU fixed-step comparison 或 benchmark。因此本次沒有程式功能、視覺等價或效能提升的通過宣稱。
- 另依 WORK_PROMPT，已追加 `WORK_STATUS.md`，並完全覆寫本報告以反映本次工作。

## 5. 本次提交

| 檔案 | Commit |
|---|---|
| `docs/IMPLEMENT_DETAIL.md` | b945d6a788169eb94cad4a1bb1927b07ce8d7a0e |
| `docs/IMPLEMENT_PLAN.md` | dc6603b063cf4a842d9d486fe2dda072afb2c369 |
| `docs/WORK_STATUS.md` | 3687ea612fe04448acd782016c05e066cf3f18e7 |

## 6. 來源定位

- [WORK_PROMPT.txt — target branch](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
- [silk.html — geometry and scene construction](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L40920)
- [silk.html — stocking physics and contact deposit](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43033-L43324)
- [silk.html — pose/reflex and derived attributes](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43325-L43555)
- [silk.html — animate and fixed-step order](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43820-L43895)
- [SILK_REF.md — initialization, source execution and function contracts](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)
- [foundation IMPLEMENT_DETAIL.md — historical native runtime flow](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md#L1-L62)
- [HOSIERY_DENIER_AND_RENDERING.md — 120D/material calibration scope](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md)
- [D3D_11_1_OPT_GUIDE — shader optimization precondition](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/D3D_11_1_OPT_GUIDE)
