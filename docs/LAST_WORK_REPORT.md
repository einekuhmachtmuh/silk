# 本輪工作報告（2026-12-22）

## 工作範圍

- Repository：einekuhmachtmuh/silk
- Branch：native-d3d11-dev
- 起始 HEAD：ade8b3c36d01426f32a9d19b784e96f2d00d32c0
- 先閱讀 WORK_PROMPT.txt、LAST_WORK_REPORT.md、WORK_STATUS.md、tests/debug.log、tests/compile.log，再核對 IMPLEMENT_PLAN.md §7–8、IMPLEMENT_DETAIL.md §10.3、SILK_REF.md §14.8 及測試頁／comparator source。

## 根因

V3 comparator 要求 header.initial 含有 skirtRenderIndex 與 hemFacingIndex，但 silk_M.html 原本將兩組 static index arrays 放在每個 frame 的 derivedCheckpoint，initial header 缺少欄位。ordinary／rise 因相同 header schema mismatch 而被拒。由於 derivedCheckpointIndices 為 0–149，兩組 immutable index buffers 也被不必要地重複序列化 150 次。

rawBytes 是未壓縮 UTF-8 JSONL bytes；storedBytes 是 CompressionStream 輸出的實際寫入 bytes。gzip 下兩者不同是預期的壓縮結果，不足以證明資料遺失或檔案截斷。仍須實際寫檔後讀回才能驗證完整性。

## 修改

1. tests/html_test/silk_M.html
   - Commit 2430c2c23a18c46933608c0ddc7a3470be8e732b；blob 31db9445387dd697cc5efb058cd6bb610987cd73。
   - 將 skirtRenderIndex／hemFacingIndex 移入 initial header，frame 只保存每步變化的 positions、normals、hosiery／skin derived arrays 與 edge-shadow pixels。
   - 新增 staticIndexBufferLayout='initial-header-only'；capture status 清楚區分未壓縮 JSONL 與實際寫入檔案大小。

2. tests/html_test/reference_repeatability.html
   - Commit 7f939a4ec53c7e1e39cc300706acc1bac11ef2b1；blob dc08de9f7358ad144d29779ce7b4f4302eef35a9。
   - 將 staticIndexBufferLayout 納入 compatibility validation。
   - 驗證 index array 為 Uint16Array／Uint32Array、長度是非零 triangle list、position array 是 xyz tuples，且所有 index 都在 vertex range 內；拒絕 frame 重複攜帶 static index buffers。

3. docs/IMPLEMENT_DETAIL.md §10.3
   - Commit 7fd509fa7e64b5d54127d650e90f461362c2516c；blob b4f65ac719b501d763ed79c6c3b893a7bf2e707b。
   - 記錄 static index ownership、comparator 檢查及 raw／stored bytes 定義。

4. docs/WORK_LOG.md §69
   - Commit 6b118615f72a34b7ae9d1997b4a3a6ae6747fe74；blob bda0bddded3b57f88455d22fbbb7cab55fdc006e。

5. docs/WORK_STATUS.md
   - 最新 commit 4336fb385c7728bd151c8cc089064cbdd827fc33；blob bb11564f31e1df4c18b1e54ff94db187fa9c1a1e。

IMPLEMENT_PLAN.md 與 SILK_REF.md 未修改：§8.1 acceptance 與 authoritative silk.html semantics 未改變。

## 影響檢查

變更只涉及 test-only reference serialization、comparator 與文件。Static indices 移入 initial header 不改變任何 per-step render vertices；150 個 1/90 s steps、wind clock、input trajectory、step 45 release、solver／flush order 均保留。未修改 silk.html、native C／HLSL／CSO／ABI、build scripts、native tests、silk_M_chrome.bat 或人工 compile/debug logs。未使用 native-d3d11-foundation source，因故障僅在 HTML V3 schema ownership。

## 驗證

- V8 syntax parse：silk_M.html 主 app script、profiler script、reference_repeatability.html comparator 均 PASS。
- Source assertions：static indices 位於 initial header 且不再出現在 frame source；metadata 與 size labels 均存在。
- 使用 comparator 的實際 validateCapture()／validateJsonLinesFrame() 和 typed-array helpers 建 synthetic fixtures：合法 header／frame 各為 0 errors；缺少 hem index、越界 index、錯誤 static layout、frame 重複 static index 均遭拒絕。Index helper 也拒絕 missing、非 triangle 長度與錯誤 typed-array type。
- 這些是 source／synthetic tests，不是 Chrome integration。

## 限制與下一個 gate

本環境沒有目標 Windows Chrome／WebGL／File System Access runtime；未產生 ordinary／rise V3 JSONL(.gz)，未驗證 gzip footer、FileSystemWritableFileStream close 後的 read-back bytes，也未測量修正後新檔案大小。未執行 Windows/UCRT64 build、native regression 或 D3D11 runtime。

下一步須在目標 Chrome 對 ordinary 與 rise 各至少產生兩份 V3 capture，以更新 comparator 檢查 150 frames、header topology、完整 EOF 與 repeatability；之後才能建立 per-field tolerances、native decoder／comparator 並接入 native regression。Stage 5 未 freeze 前，不修改 authoritative solver／HLSL，也不開始侵略性最佳化。

tests/compile.log（blob 719fb9f278359bffe9006a879761d7eaa61cffe0）及 tests/debug.log（blob 293005da7893718b6d3e8a5f89fb5bc36c4f1bcd）保持原樣；其 PASS 不涵蓋本輪 HTML capture integration。
