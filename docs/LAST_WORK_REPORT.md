# 工作報告：骨盆、雙腿與褲襪幾何／碰撞／拉扯回彈規格深化

日期：2026-12-17
目標分支：`native-d3d11-dev`

## 1. 工作依據與文件角色

本次先讀取 [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)，並核對本 branch 的 `silk.html`、`SILK_REF.md`、`HOSIERY_DENIER_AND_RENDERING.md`。另參考 [foundation branch IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)、[foundation branch SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)、[foundation branch HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md) 與 foundation branch 的 C/HLSL 實際檔案。

文件角色維持原有分工：`IMPLEMENT_PLAN.md` 仍是架構與索引；`IMPLEMENT_DETAIL.md` 是逐函式、資料所有權、狀態轉移、退化條件與 CPU/GPU 候選資料流的細節規格。沒有把 Detail 的公式或函式敘述複製到 Plan。

## 2. 修改內容

### `docs/IMPLEMENT_DETAIL.md`

- **§3.9 幾何分區：** 將 pelvis/half-pelvis、左右 thigh skin、兩條 hosiery leg charts、rise/胯下襠底、hosiery pelvic section、pelvic saddle 與 opaque briefs panels/bindings 分開說明。補上各區域的建置依賴、資料 ownership、拓樸邊界與 renderer/solver 消費者。
- **§3.10 碰撞 proxy：** 區分 skin/garment mesh、picking blocker、leg radial collider 與 skirt `dressHull`。明確記載 257 個 height rows、每 row 129 個 radial samples；`dressHull` 則是 145×129 的 polar field layout，內含 base radii、briefs/hosiery liners、dynamic contact 與 hanging field。
- **§3.10 briefs 限制：** 明確指出原始 hosiery drag solver 的 own/peer projection 針對腿部 radial colliders，沒有逐粒子 modalBriefs triangle projection。Briefs 是 opaque picking blocker、褲襪 overBrief 幾何參考與 skirt-hull liner 輸入；rise 的 slide/shear 是來源近似支撐模型，不能描述成已存在的 briefs friction/collision solver。
- **§3.11 未來擴充：** 只加入註解形式的 foot skin、hosiery foot、upper body/head 與上身衣物責任預留。沒有加入 active function declaration、mesh、resource、collider 或 render pass。
- **§4.10–4.11 interaction：** 補上 nearest-hit 阻擋與 solver collider 的差異，並串接 picking、普通 leg patch/rise patch、bounded no-tear target、fixed-step spring/coupling/damping、own/peer/face collision、canonical rise copies、strain、pose/reflex、release settling/rebound 的操作順序。
- **§7.11.7–7.11.9 GPU 候選：** 補上幾何區域到 GPU resource 的對應，ordinary patch、rise canonical node、node projection、face correction、derived attributes 與 skirt contact 的 dispatch 邊界；另定義 CPU baseline 與完整 GPU ownership 兩種一致方案，避免 CPU/GPU 同時改寫同一 dynamic state。
- **§12.1 source anchors：** 增加此次分區所對應的 `silk.html`、本 branch `SILK_REF.md` 與 foundation 參考文件索引。

### `docs/IMPLEMENT_PLAN.md`

只調整 Plan 最後的逐函式索引範圍：將新增的 §3.9–3.11、§4.10–4.11、§7.11.7–7.11.9 對應到現有 Plan 主題。原有章節、排序與表格列數不變，沒有新增重複的技術規格。

### `docs/WORK_STATUS.md`

追加本次工作紀錄、來源分支界線、修改範圍與未執行測試的聲明。

## 3. 維持的技術界線

1. `silk.html` 是目前 branch 的行為基準；foundation branch 的 C/HLSL 只能作 native 資料布局、拓樸及 compute 排程參考，不代表 `native-d3d11-dev` 已有該實作。
2. 左右 skin charts 與 hosiery charts 分開；UV vertex copies、canonical rise stitch identities、normal sharing 與 collision proxies 分開。
3. Pelvic saddle、hosiery rise、briefs 與 skirt hull 是相依但不同的幾何／資料層，不能合併成一個泛用 pelvis collider。
4. GPU solver 仍是 candidate。普通 leg patch 的舊狀態 gather、face correction 順序、rise canonical updates、skirt contact dependency、pose/collider/picking invalidation 都須先有 CPU reference 對照。
5. No-tear bounded target 是 project override；未宣稱為原始 HTML 在 tear threshold 以上已有的行為。

## 4. 驗證與未完成事項

- 已確認 `WORK_PROMPT.txt`、兩個分支的目標規格文件及本 branch `silk.html` 的存在與實際內容。
- 已核對本 branch Detail 原有 §§3、4、7、12 的章節位置後插入新段落；最終回讀時修正新增 §3 與 §7.11 heading 層級，使其分別與既有同層編號一致；Plan 僅更新既有索引列。
- 已檢查新增標題的 H2/H3/H4 階層、Markdown code fence 配對及 `\operatorname` 禁用規則；新增的 display math 為零，沒有引入多行公式格式問題。
- 本次僅修改文件；沒有修改 C/HLSL、shader ABI、建置腳本或 runtime code。
- 沒有執行 `scripts/build.sh`、WARP、真實 GPU、visual screenshot、CPU/GPU fixed-step comparison、UCRT import audit 或效能 benchmark。因此不能宣稱任何程式功能、GPU dispatch 或視覺結果已通過。

## 5. 本次提交

| 檔案 | Commit |
|---|---|
| `docs/IMPLEMENT_DETAIL.md`（含最終 heading hierarchy 修正） | `420c0862582109769e9145d5cc2efd1cc9e30cfa` |
| `docs/IMPLEMENT_PLAN.md` | `ba10981dbe485a0f65ba13b105ab8a59da75e860` |
| `docs/WORK_STATUS.md`（含最終結構覆核紀錄） | `ca7b69cd969a283016abb173067ef301386a98ea` |

## 6. 來源

- [WORK_PROMPT.txt — native-d3d11-dev](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
- [silk.html — pelvis/thigh/tights/rise source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L39886)
- [silk.html — saddle/briefs/dressHull source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39887-L40920)
- [silk.html — leg collision and stocking physics](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43033-L43324)
- [silk.html — pose/reflex/strain](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43325-L43895)
- [SILK_REF.md — geometry, rise, briefs and stocking solver](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md#L821-L1302)
- [HOSIERY_DENIER_AND_RENDERING.md — project hosiery parameters and calibration limits](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md)
- [foundation branch HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)
- [foundation branch IMPLEMENT_DETAIL.md — native geometry/stitch/compute reference](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md#L116-L442)
- [foundation branch C geometry](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c)
- [foundation branch stitch topology](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c)
- [foundation branch cloth compute shader](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl)

