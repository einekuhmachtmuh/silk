# Native D3D11 本輪工作報告

日期：2026-12-21  
分支：native-d3d11-dev

## 結論

本輪完成：
1. 讀取工作提示、上一輪報告、目前狀態、人工 compile/debug logs、實作計畫／細節與 SILK_REF 索引。
2. 分析使用者指定的 ordinary／rise 兩份 30 秒 HTML profiler JSON。
3. 在 test-only tests/html_test/silk_M.html 加入 interaction-conditioned CPU stage summary，讓後續 profiler reports 可依 callback-entry interaction snapshot 分組。
4. 更新 docs/IMPLEMENT_DETAIL.md §10.3、docs/WORK_LOG.md §64、docs/WORK_STATUS.md 與本報告。

本輪沒有改動 authoritative silk.html、native C／HLSL／CSO／ABI、build scripts 或 native tests；未採用 native-d3d11-foundation source。

## 指定 profiler 數據

| 指標 | ordinary | rise |
|---|---:|---:|
| Capture | 30 s | 30 s |
| Rendered frames | 268 | 223 |
| Effective RAF | 8.89 Hz | 7.39 Hz |
| Mean callback CPU | 87.488 ms | 101.330 ms |
| Fixed steps | 1,319 | 1,099 |
| Mean physics | 10.379 ms | 8.391 ms |
| Mean skirtStep | 24.876 ms | 28.510 ms |
| Mean skirtConstraints（step child） | 22.451 ms | 25.794 ms |
| Mean skirtFlush | 28.186 ms | 34.835 ms |
| Mean skirtFlushHemFacing（flush child） | 13.596 ms | 16.936 ms |
| Mean stockingDerivedData | 7.335 ms | 10.922 ms |
| Mean CPU rendererSubmit | 2.220 ms | 2.730 ms |
| Mean GPU sceneRender | 29.983 ms | 30.835 ms |
| Mean GPU yarnShadow | 3.788 ms | 4.031 ms |

ordinary GPU queries：sceneRender n=266、yarnShadow n=267；rise：sceneRender n=221、yarnShadow n=222。兩份 GPU dropped／disjoint／errors／skipped 均為 0。GPU timer 非同步且不等待 query；rendererSubmit 只是 CPU-side submission。

兩份 capture 並非 controlled A/B：ordinary／rise 的 stocking-held frames 為 54／21、settling 114／55、skirt-pinched 25／45、camera-orbit 15／8。按 callback-entry skirtPinched=false 分組後，ordinary／rise 的 skirtStep mean 為 24.663／28.547 ms、skirtFlush 28.166／35.401 ms、hem-facing 13.611／17.237 ms；其他輸入軌跡／姿勢仍未固定，故只能作後續 profiling 線索，不能斷言是 rise solver 導致。

CPU timing scope 有巢狀關係：reflex sub-stages 在 reflexPose 內、skirtConstraints 在 skirtStep 內、flush children 在 skirtFlush 內；fixedStepTransaction 包含 fixed-step 工作。禁止將 parent 與 child 相加。Raycaster 是 pointerdown event samples，不是 per-frame workload。Raw draw/API timelines 有 bounded overflow，但相應 pass／method summaries 由完整 duration accumulators 計算。

來源：
- ordinary JSON：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797858383783.json
- rise JSON：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797858484049.json
- HTML original source：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html
- source quick index：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md

## 程式修改

tests/html_test/silk_M.html：
- finishReport() 新增 summary.stageByInteraction。
- 針對 stockingHeld、stockingSettling、skirtActive、skirtPinched、skirtPinned、cameraOrbit、pointerCaptured、keyboard 的 true／false callback-entry snapshot groups，輸出 rendered frame count、callback CPU、fixed-step 數與各 CPU stage distribution；同時記錄 unclassifiedFrameCount。
- 新增摘要只在 30 秒 capture 結束時計算，使用已存在的 frame/stage data，不在 RAF 內增加 timer，也不改變 HTML solver、input、render 或 GPU instrumentation。
- profilerVersion 更新為 2026-12-21-substage-interaction-v1。使用者提供的兩份 JSON 仍是原本 2026-12-21-substage-v1，沒有重寫或假稱為新版。

更新後 GitHub blob：
- tests/html_test/silk_M.html：26bbfff098b8cbd2e8dd393f5ee7757150e94af9
- docs/IMPLEMENT_DETAIL.md：cbcf793da4738b9e9abfa2f9c43d193e6c3ea761
- docs/WORK_LOG.md：8e99670059b70260f964d6672f69cecf371d77ec
- docs/WORK_STATUS.md：9ff4b16fa2af8d98e630cb30724bb07e8f931e76

Commits：
- silk_M.html：9e0cb899f00ac0c61e3b2a1c2e6f1818d266c269
- IMPLEMENT_DETAIL.md：42383b021fa2f5f500ee7ac073ce0e7c2534ba27
- WORK_LOG.md：17f6fadadd7abe9875746af6eb3a48ac7d61e5b4
- WORK_STATUS.md：140e193bf2044e41d16d3db97e291f32e04ceaea

## 遞迴影響與驗證

修改前讀取工作提示、上一輪報告、狀態紀錄、人工 debug／compile logs，以及 plan／detail／reference index 和相關原始碼。

影響範圍限於 test-only profiler report finalization 和文件。固定步長 reference capture harness、reference_repeatability.html、authoritative silk.html、native simulation／renderer、shader ABI、build/package 與人工 logs 都未改動。

驗證：
- 修改後 profiler inline script 通過 V8 Function syntax parsing。
- Synthetic fixtures 驗證 boolean true／false grouping、只納入 rendered frames、frame counts、callback／fixed-step summaries 與 stage mean。
- GitHub read-back 確認修改後 test-page blob 及文件更新。

未執行：
- 目標 Chrome／WebGL 新版 profiler runtime capture。
- Windows／MSYS2 UCRT64 Debug／Release build、native regression 或 D3D11 runtime。
- 視覺比較與 clean-machine package acceptance。

既有 tests/compile.log、tests/debug.log 的 PASS 是人工記錄的先前 source revision 證據，沒有被本輪重新執行或更新；本輪不能據此宣稱新 source 已完成實機驗收。

## 專案 gate

silk.html 原始 skirt solver 的三輪 sequential in-place PBD，以及 flush 的 render mapping → panel separation → normals/seam/bounds → hem-facing → edge-shadow 順序仍是 authoritative。Stage 5 correctness freeze 未完成之前，不修改這些 solver／derived-data dependency，也不開始 HLSL optimization。

Stage 5 下一步：
1. 在固定 Chrome／GPU／viewport／DPR／camera／lighting 條件下，ordinary 與 rise 各擷取至少兩份 150-step JSON／JSON.GZ。
2. 用 tests/html_test/reference_repeatability.html 檢查相同 scenario 的初始 pick、clock、trajectory 及全程 state repeatability。
3. 根據實測差異建立 per-field tolerances，實作 native decoder／comparator 並接入 native regression。

兩份 30 秒 profiler JSON 不包含 150-step oracle state，不能代替上述工作。
