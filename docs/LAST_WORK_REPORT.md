# 本輪完整工作報告：hosiery intrinsic bake failure diagnostics

日期：2026-12-22
分支：native-d3d11-dev

## 結論

原始錯誤目前**尚不能判定根因**。舊 CLI 將 profile、geometry、rise graph、intrinsic metric、asset write 與 file validation 串在同一個短路 OR chain；不同失敗最後都只顯示同一行 metric bake failed。intrinsic build 和 final validator 內部亦有多個 failure path，原先沒有提供位置或原因。

本輪依照「可能原因太多時先細化錯誤回報，不先改演算法」處理：已把 bake 流程拆成獨立 stages，並讓 intrinsic build 與 final validation 回報明確 failure code、chart、item index 和相關數值。**沒有放寬任何 metric guard、跳過 triangle、改 geometry 或改 asset schema。**

## 已確認的候選失敗範圍

- Triangle metric build 會拒絕 UV determinant 絕對值不大於 1.0e-12、non-finite tangent、無效 body metric、無法取樣 zone、rest-metric determinant 不大於 1.0e-18、無效 rest area 或 non-finite rest tangent。
- Intrinsic build 另會檢查 input／destination、mesh／rise graph metadata、count overflow、allocation、vertex／UV／index 與 rise node/copy/adjacency/face records。
- Final validation 亦可能因 rest metadata、zone、chart metadata、vertex、index、element vertex mapping、element fields／metric consistency 或 rise records 失敗。
- Production stocking mesh builder 有 saddle／masked-region 與 rise-bridge topology；既有文件已將 production 129×141 charts 是否含退化 indexed triangles 列為未驗證項目。故 degenerate UV triangle 是應優先觀察的候選，**但不是已證實 root cause**。
- Geometry／rise graph construction、asset write/publish 與 published-file validation 也可能是失敗點；新 CLI 會將它們彼此區分。

## 本輪 source changes

1. src/hosiery_intrinsic.h、src/hosiery_intrinsic.c
   - 新增 SilkHosieryIntrinsicFailureCode、SilkHosieryIntrinsicDiagnostic。
   - 新增 silk_hosiery_intrinsic_build_ex()，使 build failure 可定位至 argument/destination、mesh／rise metadata、overflow／allocation、vertex／UV／index、element metric、rise records 等。
   - 新增 silk_hosiery_intrinsic_validate_ex()，使最終 validator 可定位至 rest metadata、zone、chart、vertex、index、element mapping／field／metric 及 rise node/copy/adjacency/face。
   - Element failure 保存 chart、element、vertex triplet、UV determinant、body/rest metric、rest-metric determinant、rest area 與 centroid y。
   - 舊 silk_hosiery_intrinsic_build() 與 silk_hosiery_intrinsic_validate() 均保留為相容 wrappers。

2. tools/hosiery_intrinsic_bake.c
   - 將 profile initialization、arch-offset preparation、course-map preparation、left/right stocking mesh、rise graph、intrinsic metric build、asset write/publish、published-asset validation 各自輸出 begin／ok／failed。
   - Mesh／rise graph 成功後輸出 counts；intrinsic 或 final validation failure 會輸出 failure name、chart、item、vertices 與相關 metric intermediates。
   - 修正舊訊息一律聲稱「before asset publication」的不精確說法。Writer 的 atomic rename 發生在 CLI 額外的 published-file validation 之前，因此兩種失敗現在會清楚分開。

3. tests/hosiery_intrinsic_test.c
   - 加入獨立 copied-UV fixture，令首個 triangle 的三個 UV 重合，檢查 build_ex 回報 UV-degenerate、chart 0、element 0 及原始 vertex triplet。
   - 加入 final validator fixture：暫時將 copied rest element 的 metric_uu 設為 0，檢查 validator 回報 element-field-invalid；恢復原值後再確認 validate_ex 成功。
   - 兩項 mutation 都只作用於測試資料，不寫回 production mesh；既有 repeat-build regression 繼續使用舊 API wrapper。

4. 文件同步
   - docs/IMPLEMENT_DETAIL.md：更新 Stage 2 diagnostics 與 acceptance pending 狀態。
   - docs/WORK_STATUS.md：更新目前狀態、source commits 與 final-validation checkpoint。
   - docs/WORK_LOG.md：記錄根因分析、修改與遞迴影響檢查。
   - 本文件覆寫為本輪完整報告。

Source commit sequence：
- Header build diagnostics API：4b5aa8a3d5b87236c996627591c3fecc179bf7f5
- Intrinsic build diagnostics：52a04ab68b13543817b535d2d05b84a7fc301da9
- Bake stage logging：fe1225c05363c2eccea4c01efb2f48ebb4950adc
- C escape correction：f45e4b0423fcd174b2a218577b9071967162980c
- Initial diagnostic regression：ab2cea7dded68bc01ef6c57da7978603f7670a45
- Header validation diagnostics API：953a1beda02dbb4ebb8d912eaf97a9ccb0ecae22
- Intrinsic validation diagnostics：d3234b155d7ca4b6fcb2b2f25c1f5873e1b36e3a
- Final validator numeric context：a0a7b883e14a4850f19db6dfa03a821d3985d1e0
- CLI final-validation numeric output：c316d2e5da057a64570e0326b8d0717de7e0e5ac
- Validation diagnostic regression：5c8f926e279072e246a27a6f42d981403f4291cb

## 遞迴影響檢查

- Metric differential equations、zone priors、UV determinant guard、rest-metric determinant guard、rest-area／finite checks 與 element acceptance/rejection policy 均未改。
- Final validator 原有 predicates、tolerances、iteration order 與 success/failure semantics 均保留；只將原本的失敗回傳分類並填入診斷資訊。
- SILKIM1\0 schema v1、92-byte header、payload ordering、hash、CRC、write/read-back 與 atomic rename 行為均未改。
- geometry.c profile／mesh／rise builders、mesh／graph data layouts、runtime scene、solver、renderer、D3D resources、HLSL、Makefile source set 與 app package graph 均未改。
- 舊 build／validate API 仍存在；新增 diagnostic 為 optional output。Regression 的 synthetic mutation 僅觸及 cloned UV buffer 或 test rest object。
- 已從 branch read-back 核對 source/test/docs 內容；未把根因尚未明確的問題擴大成 geometry 或 metric 演算法修改。

## 驗證界線

- 已完成 GitHub branch source read-back，以及 build／validation predicates 與原始公式的 source-level comparison。
- 本環境沒有 Windows／MSYS2 UCRT64 target compiler/runtime，未編譯 source、未執行 bake、未執行 make test、未啟動 Debug runtime。新增 regression 尚未實際執行，不能宣稱 PASS。
- 本輪沒有讀取或依據舊的 compile.log／debug.log，亦未更新它們。
- 因此本輪完成的是**診斷機制 source integration**，不是已確認或修復原始 baking 根因。

## 下一步

請在 Windows／MSYS2 UCRT64 專案環境執行：

    make build/hosiery/intrinsic_rest_v1.bin

請貼回這次執行的完整 console output，從第一行 stage begin 到最後的 failure diagnostic／make error 都要保留。

若停在 intrinsic-metric-build，會有 failure code、chart、element／record index、vertex triplet 與相關數值；若停在 geometry／rise 或 asset stage，則會先明確指出失敗 stage。取得輸出後才能針對實際失敗點判斷根因，不需要先提供實機圖。

## 相關檔案

- [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
- [IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)
- [hosiery_intrinsic.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/hosiery_intrinsic.h)
- [hosiery_intrinsic.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/hosiery_intrinsic.c)
- [hosiery_intrinsic_bake.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tools/hosiery_intrinsic_bake.c)
- [hosiery_intrinsic_test.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/hosiery_intrinsic_test.c)
