# 本輪工作報告（2026-12-22）

## 1. 工作結論

已根據使用者提供的 ordinary／rise 比較結果確認 V2 同 scenario repeatability，並依 IMPLEMENT_PLAN §8.1 補上 V3 每一步完整 render-derived output capture。V3 使用 JSON Lines（JSONL）逐步串流寫檔及逐步串流比較，保留 V1／V2 舊格式 reader。

本輪只修改 test harness、repeatability comparator 與文件。沒有修改 authoritative silk.html、native C／HLSL／CSO／ABI、build/package scripts 或 native tests。V3 尚未在目標 Chrome 實際執行；因此本輪不是 Stage 5 acceptance，也沒有開始 Stage 6 optimization。

## 2. 使用者提供的 V2 比較結果

- [ordinary_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/ordinary_diff.txt)：5,879 numeric fields、11,657,016 numeric values；11,657,016 個 numeric values 完全相同；typed-array bitwise-equal 為 11,599,955 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- [rise_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/rise_diff.txt)：5,878 numeric fields、14,951,040 numeric values；14,951,040 個 numeric values 完全相同；typed-array bitwise-equal 為 14,842,266 elements；0 個 differing fields、0 個 structural／non-numeric differences。

Numeric exact equality 與 typed-array byte equality 是不同統計，不能混稱。這兩份結果支持各自 scenario 的 initial state + 150 frames 可重複；不代表 ordinary 與 rise 彼此相等，也不代表 native equivalence、容許誤差已核定或 Stage 5 已 freeze。

## 3. V3 reference capture

### 3.1 V2 尚未覆蓋的要求

IMPLEMENT_PLAN §8.1 要求每一步保存 solver state、contact、stretch、skirt nodes 及 render vertices。V2 已逐步保存 stocking／contact／drape dynamic state，但 hosiery patch derived outputs、skirt／hem／edge-shadow arrays 只存在九個 checkpoints，不能據此視為已滿足 every-step render-output coverage。

### 3.2 V3 exporter 變更

修改 [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html)：

- schemaVersion 升為 3；輸出一行 header 及 150 行 fixed-step frames。metadata 記錄 captureFormat、captureLayout、derivedFrameCount=150 及 derivedCheckpointIndices 0–149。
- 每步除保留 V2 dynamic state 外，新增兩側 hosiery cloth position／normal／stretch、skin position／normal；stocking patch node／canonical-copy derived outputs；skirt render position／normal；hem-facing position／normal；edge-shadow pixels。
- Initial header 保存兩腿 cloth／skin static topology、indices、rest／calm pose、restWale／riseWeave、stretch、colliders 及 render baseline arrays，另保存 skirt／hem render mesh static index buffers。
- 使用 File System Access API 寫入使用者選定的 tests/html_test 目錄。支援 CompressionStream 時逐行輸出 .jsonl.gz，否則輸出 .jsonl；不建立整份 150-frame JSON／Blob aggregate。每個 frame 在原始 animate() callback 返回後、下一 fixed step 前序列化及寫入，不插入 physics()、drape.step()、drape.flush() 或 render pass 內部。
- 檔案寫入錯誤會 abort 未完成檔案並將 capture 標示失敗，不將部分資料標示為成功。

### 3.3 V3 comparator 變更

修改 [tests/html_test/reference_repeatability.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/reference_repeatability.html)：

- V3 新增 JSONL／gzip streaming reader：先驗證 header／initial state，再逐對讀取 A／B 的 150 個 frames；檢查 fixed-step clock、input phase、dynamic／derived layouts、typed-array type／length、腿部 render arrays 及 skirt／hem／edge outputs，最後確認恰有 150 frames 且沒有多餘資料。
- 比較器逐欄比較 initial state 與各 frame 的 numeric／typed arrays；只保留當前兩個 frame 與累積 metrics，不把整份 V3 JSONL 載入記憶體。
- V1／V2 single-JSON reader 保留。V1／V2／V3 必須同 schema 配對，不允許跨版本混比。
- V3 仍標示 comparisonReady=false、tolerances=null；comparator 不自行推導 tolerance、不比較 native state，也不把 capture 升格成 accepted golden。

## 4. 遞迴影響檢查

新增輸出只讀取現有 geometry attributes 與 solver state。沒有改動 hosiery／skin／stocking patch／skirt 的資料 owner、公式、迴圈次序、碰撞、contact deposit、Verlet/PBD、wind、derived-data rebuild、hem-facing 或 edge-shadow algorithms。

固定 150-step trajectory、1/90 s dt、45-step release boundary、explicit wind time、普通 RAF、camera/picking/input 及 render pass 順序均未修改。序列化與寫檔在每個 animate() callback 返回後、下一 fixed step 前執行；會增加 reference capture 的 wall-clock duration，但不改 simulation clock 或 solver ordering。

本輪未使用 native-d3d11-foundation source；因這次範圍是 HTML oracle serialization／validation，沒有需要移植 native source 的部分。IMPLEMENT_PLAN.md 與 SILK_REF.md 未修改：既有 acceptance 要求及 authoritative HTML semantics 沒有改變；IMPLEMENT_DETAIL.md §10.3、WORK_STATUS.md、WORK_LOG.md 與本報告已同步。

## 5. Commits

- [V3 exporter 初始實作](https://github.com/einekuhmachtmuh/silk/commit/b988a86ca47bdc6e90afa45cd711274ef737f4c7)
- [stream writer setup hardening](https://github.com/einekuhmachtmuh/silk/commit/44beaabd9d2117c743da3f6ccc0f54c0bf7e2205)
- [static skirt／hem index buffers](https://github.com/einekuhmachtmuh/silk/commit/b954f66174c75e4a248a44d416ac0af0e2f9d5d5)
- [capture hook／writer indentation correction](https://github.com/einekuhmachtmuh/silk/commit/49509c23c04af66304655b3e011e27446d75b995)（silk_M.html 最終 blob：4df806c5fdf1e7bdae74519f7c0c418915a53eb6）
- [V3 comparator 初始實作](https://github.com/einekuhmachtmuh/silk/commit/dcd492d02123fd1eebf762dafd554e97a3ee5eb8)
- [comparator validation hardening](https://github.com/einekuhmachtmuh/silk/commit/7a5e1611cf390bb682c46328561e2ada380daa68)
- [static skirt／hem topology validation](https://github.com/einekuhmachtmuh/silk/commit/c3297656f30d4fb7fc5558b43b940a443c054713)（reference_repeatability.html 最終 blob：b41ea99d473a0985e381e3514daec8b35c59bc88）
- [IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/commit/9eda549e5ff296af5c28ace7baee6c6d19b46afe)
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/commit/4d3381b7c106f261a5ad59d5934596d49323e9bf)
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/commit/11476aa65da7a8fc418866cd1ffae8b83b7a8524)

## 6. 驗證結果與界線

Source／synthetic checks：
- 修改後 silk_M.html 的 file-output IIFE 與 reference-capture IIFE 通過 V8 syntax parsing；reference_repeatability.html comparator script 通過。
- V3 header valid fixture 有 0 errors；將 derivedFrameCount 改為 149 或移除 skirt index 的 negative fixtures 均被拒絕。
- V3 frame valid fixture 有 0 errors；不正確的 stocking nodeState length 被拒絕。
- V1／V2 舊格式 synthetic compatibility fixtures 均有 0 errors。
- JSONL reader 的 mock stream 將 newline 分割在不同 chunks，仍正確讀取兩行 JSON。另以兩份各含 header + 150 frames 的 mock JSONL 執行 compareJsonLinesFiles 完整控制流程，通過 header／frame validation、逐對讀取與 EOF；該測試以 compareNode 計數 stub 取代真正數值比較，故不代表 typed-array numeric diff 或 Chrome integration。

**未執行的驗證：**本執行環境沒有目標 Chrome DOM／File System Access／browser stream runtime，故未實際執行 V3 ordinary／rise capture、gzip 檔案輸出或真實 JSONL streaming comparison；也未取得實際 V3 檔案大小。沒有執行 Windows/UCRT64 Debug／Release build、native regression、D3D11 runtime、GPU profiling 或 visual acceptance。tests/compile.log 與 tests/debug.log 未修改；其中既有 PASS 僅適用其所記錄的 source revision，不能視為 V3 browser integration evidence。

## 7. 尚未完成的 gate

Stage 5 correctness baseline 尚未 freeze。下一步必須在目標 Chrome 固定 browser／GPU／driver／viewport／DPR／camera／lighting，ordinary 與 rise 各至少產生兩份新的 V3 150-step capture，再由 V3 comparator 確認 repeatability。通過後才可決定有來源依據的 per-field tolerances、建立 native decoder／comparator 並接入 native regression。V3 serializer、synthetic tests 或目前 V2 diff 均不能取代這些工作。

Stage 5 完成前，不修改 authoritative stocking／skirt solver 或 HLSL，不依 unscripted profiler 數字宣稱 optimization acceptance。
