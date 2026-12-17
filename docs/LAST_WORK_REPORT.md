# 工作報告：逐函式執行總圖與全專案執行流程規格

日期：2026-12-17
目標分支：`native-d3d11-dev`

## 1. 工作依據

- 已閱讀本 branch 的 [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)，以本 branch `silk.html` 與現有規格為行為依據；`native-d3d11-foundation` 的 native source／文件只作設計與歷史實作參考，不視為 dev branch 已有程式。
- 已核對本 branch 的 [silk.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html)、[SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)、[HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md)。
- 已讀取 foundation branch 的 [IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)、[SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)、[HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)，用於交叉核對函式分解、native 排程經驗與材料模型限制。
- 本 branch 原有 Plan 已有階段式建置／驗收流程圖；本次新增的是與之分工的函式級執行總圖，不重複複製階段交付表。

## 2. 修改內容

### `docs/IMPLEMENT_PLAN.md`

- 在 §12 新增 §12.1「逐函式執行總圖」，串接 build-time shader／ABI validation、C translation units 靜態連結、WinMain、scene build DAG、renderer initialization、pointer picking／patch construction、display-frame reflex、fixed-step solver/contact、post-substep render 與 shutdown。
- scene DAG 直接列出 `silk_geometry_build_body`、`silk_geometry_build_leg`、`silk_geometry_build_stocking`、rise bridge、briefs／saddle、skirt hull／rest solver、colliders／pose rows 的依賴次序及 job barrier。
- 更新 §15 的 Plan-to-Detail 索引，將函式級執行鏈指向 Detail §8.2；原 §1–§15 主章節與原有階段圖保留。

### `docs/IMPLEMENT_DETAIL.md`

- 新增 §8.2「全專案逐函式執行鏈與責任邊界」，依序規範 Build-time、Runtime startup、Pointer event、Display-frame pre-step、Fixed substep、Post-substep/render、Shutdown。
- 加入 HTML operation 到 native target function 的 mapping 表，並列出 foundation branch 歷史 native frame order 與本 branch source schedule 的差異。
- 更新 §0.4 階段索引指向 §8.2；既有 §§0–12 主章節順序與原有函式規格保留。

### 工作紀錄

- 更新 `docs/WORK_STATUS.md`，記錄新增內容、順序覆核及本次未執行的測試。
- 依 WORK_PROMPT 的工作報告要求，完整覆寫 `docs/LAST_WORK_REPORT.md`。

## 3. 重要執行順序判斷

1. `silk_body_calculate_pose_travel` 是 scene build 時建立 pose rows／collider travel 的預計算；`silk_body_update_reflex_pose(display_dt)` 對應 `tickReflex(dt)`，在 fixed-step accumulator 前每個 display frame 執行一次。兩者不能放入 1/90 s solver loop。
2. `silk_body_update_pull_swing(step)` 對應 HTML `physics(step)` 的開頭，應在每個 fixed substep 執行，即使沒有 active stocking patch 也不能跳過 swing／tension 更新。
3. 每個 substep 的資料依賴為 `dressHull.clear → stocking integration／collision → contact max-deposit → skirt step`。`silk_skirt_step_cpu_reference` 讀取同一步完成的 contact；不能提前執行或與 deposit 並行。
4. 所有 fixed substeps 結束後才 dirty-flush 一次 skirt render mesh；接著更新 body transform／world matrix、active patch strain／normals／seams、dirty yarn shadow，最後 draw／Present。此順序已逐項對照本 branch `silk.html:animate(ms)` 與 `physics(dt)`。
5. foundation branch 的舊 native 實作是先 CPU skirt update，再於 renderer draw 中執行 GPU stocking compute，且 contact 使用 drag-path approximation。那是另一 branch 的 implementation trade-off，不能當成本 branch 的 source-equivalent schedule。
6. 固定 120D 的 HTML shader `base=0.966` 是視覺經驗式，不是實測 opacity／porosity。材料研究文件提出的 layered BSDF、pore/transmittance separation、多尺度 knit 僅為待量測校準的候選方向。

## 4. 覆核與限制

- 已從 GitHub 讀回修改後的 Plan、Detail、WORK_STATUS；並確認 WORK_PROMPT、silk.html、SILK_REF 與 HOSIERY 文件均可讀取。
- 已核對 Plan §12.1、Detail §8.2、Plan §15、Detail §0.4 的 cross-reference；Mermaid／Markdown code fences 成對；原 Plan §13–§15 與 Detail §9–§12 主章節仍存在且未重排。
- 本次只修改 Markdown 規格與工作紀錄；沒有修改／新增 C、HLSL、Makefile、`scripts/build.sh`、CSO、texture assets 或 tests。
- 未執行 UCRT build、PE import audit、HLSL compilation、D3D11 runtime／WARP、GPU profiling、visual screenshot comparison、CPU/GPU fixed-step numerical regression 或 benchmark。因此不能宣稱程式功能、視覺等價或效能提升已通過驗收。
- Mermaid 僅作原始碼文字與 fence／結構檢查，沒有在 GitHub renderer 或 Mermaid parser 中實際渲染驗證。

## 5. 本次提交

| 檔案 | Commit |
|---|---|
| `docs/IMPLEMENT_PLAN.md` | `4a47fb5d4c1cc74e1fd8a8b958d257b5a02ee973` |
| `docs/IMPLEMENT_DETAIL.md` | `3fa50b334fe579ad3f36ffd30c6b9f9aadc96f66` |
| `docs/WORK_STATUS.md` | `53d0b1aa4233575f3f8896e62c422c0a5e101024` |

## 6. 來源定位

- [WORK_PROMPT.txt — native-d3d11-dev](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
- [silk.html — geometry and initialization](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L40920)
- [silk.html — stocking physics and contact deposit](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43033-L43324)
- [silk.html — pose/reflex and derived attributes](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43325-L43555)
- [silk.html — animate and fixed-step order](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43820-L43895)
- [SILK_REF.md — original execution and function contracts](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)
- [foundation IMPLEMENT_DETAIL.md — historical native frame schedule](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md#L1-L62)
- [HOSIERY_DENIER_AND_RENDERING.md — denier limits and rendering research](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md)