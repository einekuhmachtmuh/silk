# Latest Work Report — 2026-12-18

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev  
工作範圍：分析 debug9／release9 的 skirt／hosiery 細縫、修正 fitted-pleat foldDepth、加入 regression，並記錄相機實機驗收。

## 0. 結果摘要

- 已檢視最新兩張實機圖：Debug 紅圈與 Release 對應位置有相同黑色細縫；問題不是 Debug-only 畫面差異。
- 已比對 silk.html 原始 foldDepth()／fittedPleat() 與 native C 實作，找到直接的數學差異：C 曾把第三欄 fold landmark raw sample 直接當成正規化深度。
- 已修改 src/skirt.c，改用既有 silk_skirt_fold_depth()，同時修正 skirt y 與 radial position；加入兩個 landmark 的獨立公式 regression 到 tests/math_test.c。
- **程式碼修正已提交，但裙面問題尚不能標記為已解決：**新 regression 尚未執行，亦未取得修正後 Debug／Release 實機圖。依使用者要求，未在畫面確認前繼續下一階段專案功能。
- 相機六項操作依使用者指示記錄為 **實機驗收 PASS**，並寫成後續不可回歸條件；本輪沒有修改 camera source。
- 已更新 WORK_PROMPT、WORK_STATUS、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF 與本報告；未修改人工 logs 或舊 screenshots。

## 1. 讀取與證據

依 WORK_PROMPT 指定順序重新讀取工作提示、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log、tests/compile.log，再檢查 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、相關 C／header／test source 及 silk.html 對應函式。

### 最新圖片

- tests/test_scene_debug9.png，blob SHA：c6480662fecb0b56abc173a9f0ef779535769c0e。
- tests/test_scene_release9.png，blob SHA：3c9fa998b1922c122f581dc82dfbe9283a7a0dd6。
- 兩張是 close-up opaque rest-mesh diagnostic output。Debug 紅圈與 Release 對應處都有相同黑色短縫／細片。這與裙面未充分維持 hosiery 支撐間距的現象相符，但 opaque diagnostic pass 不能當作正式 transparent material 的排序或光學證明。

### 修正前最後人工 build／hardware baseline

- tests/compile.log：UCRT64 Debug 與 Release 各記錄 2,705,132 assertions PASS；包含 D3DCompile VS／PS CSO、package 與 PE import audit。該次 source 已包含 camera zoom、static picker 與 ordinary leg-patch builder；**早於本輪 foldDepth 修正及新 regression**。
- tests/debug.log：D3D11 Feature Level 11_1、8,888 frames、正常 renderer／CPU scene shutdown，另記錄一次 static stocking surface hit。renderer.static_geometry mean 16.2395 ms 包含 draw submission／Present，是局部 CPU scope，不是 GPU time、完整 frame time 或 FPS。
- 上述 logs 保持原樣；不把修正前 PASS 延伸到本輪新 source／test。

## 2. 根因：raw fold sample 被誤當成 normalized foldDepth

原始 HTML 定義：

foldDepth(phase) = (sampleCurve(folds, foldSlopes, phase, 2) + 0.109) / 0.144

第三欄 landmarks 的原始值包含 −0.109、−0.045、−0.012 到 +0.035；正規化後的 fold depth 才落在 0–1 範圍。HTML 的 fittedPleat() 使用這個 normalized value 同時影響：

- height：0.012 * (1 - layer)；
- radial position：valley + separation * layer。

C 版本原先直接將 silk_skirt_fold_sample(f, 1u, &layer) 的原始第三欄寫入兩個表達式。特別是 raw sample 為負數的 fold trough，會把 skirt surface 往內移，亦改變其高度。這是可直接從兩個 source 對照確認的實作差異，並與 debug9／release9 的可見細縫相符。

已回查的原始來源：
- silk.html foldDepth／fittedPleat：<https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40453>
- Native fitted-pleat implementation：<https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/skirt.c>
- Source index／數學契約：<https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md#L232>

## 3. 程式碼修正與 regression

### src/skirt.c

在 silk_skirt_sample_fitted_pleat_internal()：

1. 移除直接讀取 raw layer sample 的路徑。
2. 改用既有 silk_skirt_fold_depth(f)，也就是 (sample + 0.109) / 0.144。
3. 僅驗證 fold_depth 為 finite；不另行 clamp 或拒絕 spline 區間外插值，以保持 HTML foldDepth() 的線性正規化語意。
4. 同一份 normalized fold_depth 同時供 skirt height 與 radius 使用，避免兩處採用不同尺度。

最後的語意修正 commit：0197d9e4fb738ee921578b77318043ec626d0977（只保留 finite check，不額外限制 [0,1]）。

沒有改變函式公開介面、資料 owner、struct layout、renderer、D3D resources、shader 或 build graph。

### tests/math_test.c

新增 silk_test_skirt_fold_depth_normalization()，取兩個原始 landmark：

- f=0.30：phase sample 0.196、raw depth sample −0.109，normalized depth = 0。
- f=0.50：phase sample 0.400、raw depth sample −0.012，normalized depth = 0.097/0.144。

測試獨立依 source 公式重建 v=0 的 fitted-pleat expected position，呼叫 collision-hull hanging support，再比對 native sample 的 x/y/z。測試不只是檢查輸出 finite，也會分別抓到 height 與 radius 使用 raw sample 的錯誤。新 regression **尚未執行**。

## 4. 遞迴影響檢查

修正入口是共用 fitted-pleat sampler，因此影響範圍不是單一 debug mesh：

1. silk_skirt_sample_fitted_pleat() 與 silk_skirt_build_rest_geometry() 共用該 evaluator；render rest skirt positions 隨之改變。
2. simulation rest positions／render-to-simulation mapping 以同一 fitted rest surface 建立，必須在重建 scene 時一起重新生成。
3. waistband 與 hem-facing rest meshes 由 skirt outer rest mesh 衍生，會隨新位置重新計算。
4. silk_skirt_initialize() 使用修正後的 rest geometry 建立 simulation initial state／208-step gravity calm pose；後續 constraints 與 drape 會以新 rest state 為基準。
5. Collision-hull builder、stocking mesh、camera、picker、Win32 input、renderer VB／IB ownership 與 HLSL 均未修改；沒有改動其 ABI 或 cleanup contract。

因此，回歸測試應覆蓋新 sampler，之後在完整 scene build 中再驗證 derived rest meshes／calm pose；不能只更新一張局部網格便宣稱整個裙 solver 已驗證。

## 5. 相機實機驗收

依使用者指定，以下項目直接記錄為 **PASS**：

- wheel up/down；
- zoom 倍率 1–8；
- 游標 anchor；
- zoom 後 pan；
- viewport resize；
- pointer 位於非 client 區域時的處理。

本輪只更新工作規格與狀態文件，未修改 camera source。WORK_PROMPT 已加入不可回歸要求；之後新增功能須保留既有 camera input 行為，不再把以上六項列為待驗收工作。

## 6. 文件同步

- docs/WORK_PROMPT.txt：記錄六項 camera PASS 與不可回歸約束。
- docs/WORK_STATUS.md：更新人工 build／hardware baseline、debug9／release9 問題、foldDepth 修正待驗證狀態與下一工作順序。
- docs/IMPLEMENT_PLAN.md：修正 Stage 2／3A／3B／4 的現況；標示相機已 PASS，skirt 修正仍待 build／實機驗收。
- docs/IMPLEMENT_DETAIL.md：更新 camera acceptance、picker 現況、診斷畫面與人工 log 時效。
- docs/SILK_REF.md：修正 native source index、fitted-pleat contract 與目前驗證狀態。
- 本檔覆寫為目前完整工作報告。
- 未修改 tests/compile.log、tests/debug.log、debug9／release9 screenshots、silk.html、HLSL 或 build scripts；本輪沒有從 native-d3d11-foundation 複製程式。

## 7. 執行限制與下一步

目前工作環境沒有本地 repository clone，也沒有 MinGW UCRT64、Windows、Wine 或 D3D11 runtime；可用的 Linux GCC／Clang 不能替代目標 UCRT64 build 與實機 D3D11 驗收。因此本輪沒有聲稱新 source／regression 已編譯或通過；GitHub 上的人工 logs 仍保留修正前結果。

下一步必須先在目標主機執行：
1. scripts/build.sh debug，執行完整 tests 並啟動 Debug。
2. scripts/build.sh release，執行完整 tests 並啟動 Release。
3. 使用與 debug9／release9 相同的 close-up 視角檢查 skirt／hosiery 交界；保存為 tests/test_scene_debug10.png、tests/test_scene_release10.png。

只有兩個 build 的 regression 通過，且修正後 Debug／Release 畫面都確認細縫消失，才將裙面問題標為 PASS。完成此前，不開始 Stage 3B／4 後續功能；相機六項操作則持續維持既有 PASS 狀態。
