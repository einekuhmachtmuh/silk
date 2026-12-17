# 工作報告：深化 D3D11 Detail 的數學、資源讀取與多執行緒規格

日期：2026-12-17
Repository：einekuhmachtmuh/silk
Branch：native-d3d11-dev
本次工作起點 commit：188b8e020ecf7c3db3b1bc7b5097e43b85bb58af

## 1. 執行範圍與來源確認

依序讀取本 branch 的 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、docs/WORK_STATUS.md、docs/NAMING_CONVENTIONS.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt，並核對本 branch 的 IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md、silk.html；再比對 native-d3d11-foundation 的 docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/HOSIERY_DENIER_AND_RENDERING.md，以及其 jobs.c、scene.c、resources.c、wool.c、skirt.c 參考實作。

本次只修改文件，不移植 foundation 的 C/HLSL source。foundation source code 的連結均明確標成參考 branch；不代表 native-d3d11-dev 目前已有這些程式。

## 2. IMPLEMENT_DETAIL.md 變更

保留既有 §§0–12 與原分段順序，新增／深化：

- §2.5：scene initialization DAG。明確定義 arch precompute、body／hosiery 雙 job、barrier、同步 fallback、briefs/skirt/collider/stitch/attributes 的相依順序及 buffer ownership。
- §2.6：CPU task 的半開區間 partition、snapshot／disjoint output、contact max reduction、skirt flush、normal reduction、WIC thread COM ownership 與 immediate-context owner。
- §2.7：worker budget、queue full／thread creation failure、callback lock scope、job context lifetime、nested wait deadlock、shutdown/join。
- §3.8：shape-preserving Hermite slope、cubic Hermite interpolation、arch offsets、body/leg correction order、surface finite differences、mesh index/winding、normal、section iteration 與 collider fallback。
- §7.1.1–7.1.3：將 image file、Data URI、CPU procedural texture、dynamic DataTexture 與 GPU render target 分類；規格化 WIC decode、absolute path、pixel overflow、vertical orientation、mip support、color-space 與 sampler constraints。
- §7.2.1：brushed wool 512² tile 的 LCG、warped weave、mottle、Bezier fibres、periodic boundary、RNG/compositing determinism。
- §7.5.1：分清 C translation units 靜態 link 與 runtime CSO 載入，補充 shader binary read、D3D shader creation、build-time D3DReflect、C/HLSL ABI 驗證。
- §7.10.1：補足 HTML black hosiery coverage、stretch retention、rib/knit mix、yarn relief derivative 方程及 no-tear 常數路徑。
- §8.1：逐 substep 的 job/barrier 順序、contact transaction、fixed-step 後 flush 與 render owner。

公式遵守 GITHUB_MARKDOWN_LATEX_RULES.txt：display math 每個公式在單一實體行，前後留空行，無 operatorname。

## 3. 資產讀取核對

dev branch silk.html 的原始資產情況：

- photo、grain 是 PNG Data URI；dermis 是 JPEG Data URI。runtime package 名稱規格為 textures/skin_photo.png、textures/skin_grain.png、textures/skin_dermis.jpg；這些是未來需抽出原始 payload 的目標，不宣稱目前已存在。
- grain 使用 RepeatWrapping、anisotropy cap 4；dermis 使用 RepeatWrapping、anisotropy cap 8；photo 沒有額外覆寫該兩項屬性。
- brushedWool 是 512×512 程序式 Canvas tile，LCG seed 13259、17,500 fibres，末段約 1,250 為 raised fibre。
- edgeTexture 是 192×1 RGBA DataTexture；integrity mask 是全白 1024×1536 CanvasTexture，no-tear 可移除 damage-only mask path。
- yarn shadows 每腿各有 1024×1024 color/depth render target，nearest filter、no mipmaps；不是磁碟 image asset。
- fishnet、lace、tartan wardrobe variants、glove knit、tear stamps、audio Data URI 不納入固定移植範圍。

此資產分類依 dev branch silk.html 對應程式段落；foundation resources.c 的 WIC 程式僅作流程參考。Foundation 的 50D temporary runtime override 只適用於該 branch 歷史比較測試，本 branch 仍依專案規格固定 120D。

## 4. IMPLEMENT_PLAN.md 變更

Plan 仍只負責系統架構與索引：補充 C modules build-time static link、runtime 不載入 plugin DLL、CSO／textures asset boundary；更新 Plan-to-Detail matrix，指向新增的 Detail subsections。沒有把 WIC decode 細節、貼圖公式或 job callback 規格複製到 Plan；重複的 module boundary 敘述已收斂到 §5 與既有 §6 runtime 路徑規則。

## 5. 影響範圍與靜態檢查

修改檔案：
- docs/IMPLEMENT_DETAIL.md
- docs/IMPLEMENT_PLAN.md
- docs/WORK_STATUS.md（append-only）
- docs/LAST_WORK_REPORT.md（依 WORK_PROMPT 完整覆寫）

檢查項目：
- 原 Detail 與 Plan 既有 heading 集合及順序保持不變；新增 anchor 均存在。
- Plan-to-Detail index 指向的 §2.5–2.7、§3.8、§7.1.1–7.1.3、§7.2.1、§7.5.1、§7.10.1、§8.1 均存在。
- display math 均為單一實體行；沒有 operatorname。
- 原始 HTML 的 source links 指向本 branch silk.html；foundation C source links 明確標示為 reference-only。
- Data URI payload 只確認 mime/type 與來源位置，未將長 base64 資料抄入文件，也未創建／轉換 image files。
- WIC 與 shader load 失敗路徑、partial cleanup、thread lifetime 與同步依賴已寫入 Detail。
- yarn relief 方程把 raw gradient 與 magnitude limiting 分成兩個量，避免公式自我引用；resource partial cleanup 依建立順序逆向 release。
- shader reflection 定位在 build-time／獨立驗證工具，避免未經決策將 D3DCompiler runtime dependency 帶入正式 executable。

完成 GitHub Contents API 寫入後，已重新讀回四份文件及 branch ref；確認文件存在於 native-d3d11-dev、取得最新 blob SHA、確認新增 section anchors／Plan 索引存在，並檢查原主章節保留、display math 單行格式及 source link branch。

## 6. 未執行／不可宣稱事項

本次未新增或修改 C/HLSL、build script、CSO、texture binary 或 tests；未抽取 Data URI 至 textures/；未執行 MinGW UCRT build、PE import audit、shader compile、D3D11 FL11_1 runtime、WARP、COM/WIC runtime、GPU timestamp、visual screenshot 或 benchmark。因此不宣稱 loader、renderer、worker pool 或物理 solver 已實作或通過測試。

## 7. 核對來源

- [WORK_PROMPT.txt — native-d3d11-dev](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
- [silk.html — native-d3d11-dev](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html)
- [SILK_REF.md — native-d3d11-dev](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)
- [IMPLEMENT_DETAIL.md — native-d3d11-foundation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)
- [SILK_REF.md — native-d3d11-foundation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)
- [HOSIERY_DENIER_AND_RENDERING.md — native-d3d11-foundation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)
- [jobs.c — native-d3d11-foundation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/jobs.c)
- [scene.c — native-d3d11-foundation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/scene.c)
- [resources.c — native-d3d11-foundation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/resources.c)
- [wool.c — native-d3d11-foundation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/wool.c)
- [skirt.c — native-d3d11-foundation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/skirt.c)
- [GITHUB_MARKDOWN_LATEX_RULES.txt — native-d3d11-dev](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/GITHUB_MARKDOWN_LATEX_RULES.txt)
