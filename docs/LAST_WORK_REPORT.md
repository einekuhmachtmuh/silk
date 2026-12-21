# 本輪工作報告（2026-12-21）

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev

## 1. 工作目標與依據

將 tests/html_test/silk_M.html 兩種 JSON 輸出（30 秒 performance profiler，以及 ordinary／rise fixed-step reference capture）改為直接寫入 HTML 所在的 tests/html_test/ 資料夾。依 docs/WORK_PROMPT.txt 先讀取工作提示、上輪報告、工作狀態與人工 build/debug logs，再核對 HTML 匯出程式、silk_M_chrome.bat 及相關 §10.3 文件。

## 2. 實作

- 新增共用 window.__silkTestOutputDirectory，使用 Chrome File System Access API。第一次從任一 capture 按鈕啟動時呼叫 showDirectoryPicker({mode:'readwrite'})，請選擇 tests/html_test；之後同一頁面工作階段共用目錄 handle。重新載入頁面後須再次選取。
- 透過 getFileHandle()、createWritable()、write()、close() 寫入資料。效能報表在 30 秒錄製結束後寫入；reference capture 在 150 個 fixed substeps 完成並完成 JSON／gzip 編碼後寫入。檔案 I/O 不進入 RAF／solver loop。
- Reference capture 檔名加入 timestamp，避免重複 ordinary／rise capture 覆寫先前資料。寫入失敗會顯示錯誤並提供重新選擇目錄及重試；performance report 保留待存 Blob，reference capture 在待存資料重試成功前會鎖住下一次 capture，不會誤報成功或覆蓋待存檔。
- 移除兩條輸出路徑的 URL.createObjectURL()／<a download>。不改 silk_M_chrome.bat 的 GPU 啟動參數。

Source commit：6266e06717d6206c44a29951c28b3afb45cf5370  
Source blob：50714c4d80bf895b2d02de2c7a409566fc1f4060

## 3. 遞迴影響檢查

修改僅限 test page 的輸出 helper、兩個 capture 的啟動／完成儲存流程及提示文字。原有 fixed-step timestamps、150-step input trajectory、solver state snapshot、capture metadata、profiler timing scopes、GPU timer query pool、renderer、pointer handlers 與 animate() update order 均未更改。目錄權限只在使用者啟動 capture 時取得；檔案寫入只在 capture 完成後進行，不會在每個 frame 寫檔。

未修改 authoritative silk.html、C／HLSL／CSO／ABI、build scripts、native regression source、人工 tests/compile.log／tests/debug.log 或 native-d3d11-foundation 分支內容。同步更新 docs/IMPLEMENT_DETAIL.md §10.3、docs/WORK_LOG.md、docs/WORK_STATUS.md；本檔依工作提示完整覆寫。

## 4. 驗證

- GitHub read-back 後，6 個 inline JavaScript script blocks 全部通過 V8 Function syntax parsing。
- 結構檢查確認共用 writer 唯一、兩個輸出流程均使用它，舊有 object URL／anchor download 路徑已移除。
- Mock File System Access 測試確認第一次 picker 要求 readwrite、同一頁面工作階段重用 handle，並完成 getFileHandle → createWritable → write → close。此 mock 不等於真實 Chrome 檔案系統整合測試。
- 未能在本環境啟動目標 Windows Chrome --app、Intel HD 4400 或實際 folder picker；因此**尚未實機確認目標環境確實將 JSON 寫入磁碟**。首次使用請在資料夾選擇器選取 tests/html_test。若 Chrome 不提供 secure-context File System Access API，頁面會回報錯誤，不會退回原下載流程。
- 未重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。既有人工 logs 未修改，僅代表其原先測試版本。Stage 5 correctness freeze 仍未完成。

## 5. 同步文件版本

- docs/IMPLEMENT_DETAIL.md：commit acc8d7a6db2e4914a521bfccaecf2487b6b1635e；blob 2d4cd4ae74700470e2b801128b4a4cd0ebd9576a。
- docs/WORK_LOG.md：commit 67568598cf4e3ed67cf9afffab848a43f6b0ae0f；blob a3a0948c222a9ee34e39e6e761b6681ea8160eb2。
- docs/WORK_STATUS.md：commit f66d53fb6f8a0eb871f5132c6d634da3fb24c477；blob def3868f416cb54ad64f120071a7ac5e8458ddce.

Official API reference: Chrome Developers — The File System Access API: simplifying access to local files (Pete LePage and Thomas Steiner, 2024-08-19). https://developer.chrome.com/docs/capabilities/web-apis/file-system-access?hl=en
