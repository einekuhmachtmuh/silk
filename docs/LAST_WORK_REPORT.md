# 本輪工作報告（2026-12-22）

## 結論

本輪已將專案規格從「以 silk.html 的可觀察行為重建為主」修正為「以真實褲襪 mechanical／optical realism 為主，silk.html 作場景、互動與 legacy baseline」。固定產品範圍、相機／滑鼠契約、純 C／UCRT／D3D11.1 平台限制均保留。

新方向已寫入 repository 文件並新增 `docs/HOSIERY_PHYSICS_ROADMAP.md`。本輪沒有修改 native source 或 shader，也沒有聲稱已選定、實作或校準最終物理模型。

## 實際核對

- `docs/WORK_PROMPT.txt`：原先將 silk.html source behavior 放在材料研究之前；逐 fixed-step 比較與 HTML semantic fidelity 很容易變成所有實作的隱含 gate。
- `docs/IMPLEMENT_PLAN.md`：原 §2 將 HTML behavior 列為材料研究之前的權威來源；舊 Stage 5 要求完整 HTML golden／tolerances freeze，並明定之前不改 authoritative solver／HLSL。
- `docs/IMPLEMENT_DETAIL.md`：現有 `silk_stocking_step_cpu_reference` 已直接沿用 HTML-derived spring／coupling／damping 與 collision sequence；V1／V2／V3 capture 工具與 Stage 5 legacy comparator 需要重新定位。
- `docs/SILK_REF.md`：保存的是 HTML 真實 source formula 與執行次序，適合做 source audit，但不應成為 constitutive model 規範。
- `docs/HOSIERY_DENIER_AND_RENDERING.md`：已有紡織材料與 rendering calibration 研究框架，指出 denier 不足以唯一推導布面質量、孔隙、透明度或光學常數；本輪保留此文件，不重複改寫其研究內容。
- `src/stocking.c`：現有 step path 使用 held spring=760、release spring=245（elastic 65 時）、coupling 70／110、held damping 34，並結合 displacement／velocity、rest-normal constraint、radial／face correction 與 release settling。這是 HTML-derived patch model，而非經量測校準的材料本構模型。
- `shaders/hosiery.hlsl`：現有 shader 明確保留 legacy `baseDensity=0.966`，並使用 view-angle coverage、knit／loop／slub／wale heuristic 與手工 strip reflection；這些不是已校準的 physical opacity、porosity 或 BRDF。

## 新的專案方向

1. **silk.html 的角色：**作為預設 scene、身體／服裝幾何、互動起點與 legacy A/B baseline。保留明確指定的可見行為；不要求新 solver／shader 逐式或逐步重現 HTML 內部 state。
2. **物理模型：**目標包含 wale／course anisotropy、tensile／biaxial／shear／bending response、hysteresis／recovery、body contact／friction／slip、rise／seam continuity 與皺褶。候選包括 discrete cloth、anisotropic shell／continuum FEM，以及 yarn／loop offline 或 hybrid methods；需用同一材料資料和 prototype 比較後選型。
3. **材料參數：**120D 只直接換算 yarn linear density，`lambda = 120 / 9,000,000 = 1.333333... × 10^-5 kg/m`。Shell areal mass 仍需 yarn length per fabric area。Elastic 65 保留為 UI／project setting；沒有證據可把它當成 elastane percentage 或 constitutive coefficient。
4. **互動：**pointer drag 是 kinematic handle／target；其位移 mapping 與 solver 的 force／stress／contact pressure 分開。既有 camera yaw／pitch、右鍵 camera-basis pan、wheel zoom anchor、nearest-hit picking 與 pointer lifecycle 是不可回歸契約。
5. **外觀：**fiber／yarn reflection、knit／pore coverage、transmission、skin contact shadow 分別定義；實物量測未完成前所有相關未知常數標示 uncalibrated。
6. **驗收：**拆成 scene／interaction、mechanical、contact、optical、numerical、performance、legacy compatibility 等軌道。HTML V3 ordinary／rise 150-step repeatability 不代表 native equivalence 或 physical validation，也不再是新模型研發前置 gate。

## 修改檔案

- 新增 [HOSIERY_PHYSICS_ROADMAP.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_PHYSICS_ROADMAP.md)：物理目標、材料 metadata／SI、模型候選、drag/contact、實作階段與測試矩陣。
- 修改 [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)：重新設定目標與權威優先序、驗證原則及 legacy capture 地位。
- 修改 [IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)：重寫目的、權威來源、CPU reference、材質原則、實作 phases 與 acceptance matrix。
- 修改 [IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)：新增 §0.5 legacy solver 界線、更新 phase mapping，重新定位 HTML capture utility。
- 修改 [SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)：明確定位為描述性 source audit。
- 修改 [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md) 與 [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)：記錄新目標、差異、遞迴影響與下一 gate。
- 本文件以本報告完整覆寫。

## 遞迴影響檢查

- WORK_PROMPT → IMPLEMENT_PLAN → IMPLEMENT_DETAIL 的規格權威關係已改為：固定 scope／interaction invariants + physical roadmap + material research 優先；HTML source 僅供實際行為追溯。
- SILK_REF 保留原公式與 source mapping，不刪除歷史依據；新增標記避免被誤讀成物理規格。
- 現有 stocking CPU function 保持原樣，但其文件角色降為 legacy baseline；新模型須另立 target-model state、material schema、CPU reference、tests，不可把新模型和舊 HTML solver 混為一談。
- 現有 hosiery HLSL 保持原樣；0.966 heuristic 等 legacy formula 不需立刻移除，但新 optical model 不必以它為上限。
- HTML V3 capture／comparator 保持原樣；既有 ordinary／rise exact numeric repeatability 結果仍有效，只能證明同場景 repeatability。Stage 5 歷史計畫保留於歷史記錄，但不再阻止物理模型／材質模型研發。
- HOSIERY_DENIER_AND_RENDERING.md、silk.html、src/*.c、shaders/*.hlsl、tests/html_test、ABI、CSO、Makefile／build scripts 與 test logs 均未修改。

## 驗證與限制

- 以 GitHub connector 讀取各規格、source 與 logs，並回寫新規格；本輪使用 GitHub read-back 檢查文件內容與 commit history。
- 沒有本地 repository checkout，沒有執行 Windows/UCRT64 Debug／Release build、math/jobs/wool regression、Win32 replay、D3D11 runtime、real-GPU pixel acceptance 或實物 hosiery measurement。
- `tests/compile.log` blob `719fb9f278359bffe9006a879761d7eaa61cffe0` 與 `tests/debug.log` blob `293005da7893718b6d3e8a5f89fb5bc36c4f1bcd` 未改動。其既有 PASS 只適用其記錄的 source revision／測試範圍，不是本輪文件的 build/test 證據，也不是物理真實度證據。
- 本輪尚未取得真實樣本數據，沒有 fit constitutive coefficients，也沒有最後選定 discrete cloth、FEM 或 hybrid。當前 roadmap 定義的是下一步應採用的決策與驗收程序，不是已完成的 physics implementation。

## 下一步

先建立可追溯 hosiery material metadata 與 measurement protocol，優先整理可取得樣本的 yarn construction、course／wale、stitch length、areal mass、directional tensile／biaxial／shear／bending／cyclic recovery、friction 及 optical conditions。資料不足可先做帶有 provisional／uncalibrated 標籤的 prototype 與 sensitivity study；再比較候選 model，選定後另建 target-model CPU reference，最後整合 contact／drag／rise／skirt 與 material renderer。這些工作不以提交數百 MB 的 HTML capture pairs 為前置條件。
