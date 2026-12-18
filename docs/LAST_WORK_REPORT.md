# LAST WORK REPORT — 2026-12-18

## 工作範圍

本輪只處理實機測試截圖的文件規則，branch 為 native-d3d11-dev。開工前讀取 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、docs/WORK_STATUS.md、tests/debug.log、tests/compile.log，再檢查其餘規格文件及 docs/ 目錄的所有現有文件。

## 原有規範檢查

目前文件已有以下分散要求：

- IMPLEMENT_PLAN.md Stage 3A 要求固定相機／光源／姿勢的 renderer baseline screenshot。
- Stage 5 要求 correctness baseline freeze 保存 reference screenshots、硬體／driver／scene metadata。
- IMPLEMENT_DETAIL.md 要求部分 winding／材質／renderer 行為以 runtime screenshot 或 GPU capture 確認，並在未有實際畫面時不得宣稱 visual screenshot 已完成。
- SILK_REF.md 明確指出最終截圖不足以證明 GPU solver 的逐 fixed-step state equivalence。

但 docs/ 原先沒有統一的「何時向使用者索取、要求時要列出什麼、檔名、儲存位置、圖片完整性與證據效力」規則。因此本輪補的是流程與命名缺口，不是新增所有階段一律必須截圖的要求。

## 文件變更

1. docs/IMPLEMENT_DETAIL.md：在既有 §10 Build／test／debug 交付條件下新增 §10.1「實機測試截圖與視覺證據」，作為唯一完整規則。定義只在真實 D3D11 畫面屬必要驗收證據且其他檢查不足時才索取；索取時須提供 acceptance question、測試狀態／操作／相機條件、張數及確切檔名；圖片置於 repository root 的 tests/，以 test_測試目標簡寫_圖片編號.png 命名；簡寫使用小寫 ASCII snake_case，編號使用兩位流水號。另要求原始 PNG、禁止事後合成／美化，並說明截圖不能取代數值、GPU 或效能證據。
2. docs/WORK_PROMPT.txt：新增簡短強制流程指引，要求助理只在真正需要實機視覺證據時提出一次性、具體的截圖要求，並引用 Detail §10.1。
3. docs/IMPLEMENT_PLAN.md：Stage 3A Renderer baseline 與 Stage 5 Correctness baseline freeze 加入 §10.1 交叉引用；沒有複製詳細規則。
4. docs/WORK_STATUS.md：追加本次歷史紀錄，沒有刪改舊工作紀錄。
5. docs/LAST_WORK_REPORT.md：依工作提示完整覆寫為本報告。

SILK_REF.md、source、tests、Makefile、build scripts、assets、tests/debug.log 與 tests/compile.log 均未修改。

## 使用流程

目前不需要使用者先提交截圖。後續只有在某個視覺驗收問題確實無法由 source、regression、debug log 或可取得的數值／GPU diagnostics 判定時，才會在回覆中提出要求，並列出目的、必要畫面狀態／操作／視角及唯一檔名。例：tests/test_skirt_calm_01.png、tests/test_hosiery_front_01.png。

收到並能開啟 repository 中的原始 PNG 後，才將該圖片視為已檢視的視覺證據。截圖不會被當作 solver 數值等價、race-free、GPU precision 或效能提升的證明。

## 驗證與限制

本輪是文件變更，未執行 build、regression、D3D11 runtime 或畫面測試。開工時人工 tests/compile.log 記錄 2,121,423 assertions PASS、Debug／Release build、package 與 PE import audit；檔尾有 scripts/build.sh clean 命令但沒有其後結果。人工 tests/debug.log 記錄 D3D11 Feature Level 11_1、149 frames 與正常 shutdown。兩份 log 均未修改，亦不構成本次文件變更的程式驗收。
