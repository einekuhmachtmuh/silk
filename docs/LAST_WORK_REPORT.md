# 本輪完整工作報告：hosiery intrinsic bake failure diagnostics

日期：2026-12-22
分支：native-d3d11-dev

## 結論

原始錯誤目前**尚不能判定根因**。舊 CLI 將 profile、geometry、rise graph、intrinsic metric、asset write 與 file validation 串在同一個短路 OR chain；不同失敗最後都只印出 metric bake failed。intrinsic build 內部也有多個無診斷的 early return／cleanup，因此僅憑原訊息不能判斷是哪個檢查失敗。

本輪依照「候選原因太多時先加強錯誤回報，不先改計算」處理：已把 bake 流程拆成 stage，並讓 intrinsic metric builder 回報具體 failure code 與 triangle／rise record 位置。**沒有放寬任何 metric guard、跳過 triangle、改 geometry 或改 asset schema。**

## 已確認的可能失敗範圍

- silk_hosiery_intrinsic_build_element() 會拒絕 UV determinant 絕對值不大於 1.0e-12、non-finite tangent、無效 body metric、無法取樣 zone、rest-metric determinant 不大於 1.0e-18、無效 rest area 或 non-finite rest tangent。
- silk_hosiery_intrinsic_build() 還會拒絕 mesh／rise graph metadata、vertex、index、allocation、rise mapping，以及最後的完整 rest validation。
- production stocking mesh builder 有 saddle／masked-region 與 rise-bridge topology；專案文件本來就把 production 129×141 charts 是否含退化 indexed triangles 列為尚未驗證。這令 degenerate triangle 成為優先觀察候選，**但不是已證實 root cause**。
- geometry／rise graph builder、asset writer 與 published-file validation 也可能是失敗點。新 CLI 會將它們與 intrinsic metric build 區分。

## 本輪 source changes

1. src/hosiery_intrinsic.h、src/hosiery_intrinsic.c
   - 新增 SilkHosieryIntrinsicFailureCode、SilkHosieryIntrinsicDiagnostic。
   - 新增 silk_hosiery_intrinsic_build_ex()；失敗時記錄類別、chart、item index。element failure 另記錄三個 vertex indices、UV determinant、body/rest metric、rest-metric determinant、rest area、centroid y。
   - 保留 silk_hosiery_intrinsic_build()，以 wrapper 委派至新 API，避免既有 caller 必須修改。
2. tools/hosiery_intrinsic_bake.c
   - 將 profile、arch offsets、course map、left/right mesh、rise graph、intrinsic build、asset write/publish、published-asset validation 各自輸出 begin／ok／failed。
   - Mesh／rise graph 成功後輸出 counts；intrinsic build 失敗時輸出詳細 diagnostic。
   - 修正原本一律聲稱「before asset publication」的誤導訊息。writer 的 atomic rename 發生在 CLI 的最後一次 published-file validation 之前，兩者現在分開標示。
3. tests/hosiery_intrinsic_test.c
   - 新增 isolated copied-UV fixture，令首個 triangle 的三個 UV 重合，檢查新 API 回報 UV-degenerate、chart 0、element 0 及原始 vertex triplet。
   - Fixture 只改獨立配置的 UV copy，不會修改 production mesh。既有 repeat-build regression 仍透過舊 wrapper 執行。
4. 文件已同步：docs/IMPLEMENT_DETAIL.md、docs/WORK_STATUS.md、docs/WORK_LOG.md。

Source commit sequence：
- Header diagnostics API：4b5aa8a3d5b87236c996627591c3fecc179bf7f5
- Intrinsic builder diagnostics：52a04ab68b13543817b535d2d05b84a7fc301da9
- Bake stage logging：fe1225c05363c2eccea4c01efb2f48ebb4950adc
- C escape correction：f45e4b0423fcd174b2a218577b9071967162980c
- Diagnostic regression：ab2cea7dded68bc01ef6c57da7978603f7670a45

## 遞迴影響檢查

- Metric differential equations、zone priors、UV determinant guard、rest-metric determinant guard、rest-area／finite checks 均未改。
- SILKIM1\0 schema v1、92-byte header、payload ordering、hash、CRC、write/read-back 與 atomic rename 行為均未改。
- geometry.c profile／mesh／rise builders、mesh／graph data layout、runtime scene、solver、renderer、D3D resources、HLSL、Makefile source set 與 app package graph 均未改。
- 舊 API 仍存在；新增 diagnostic 是 optional output。Regression 的 synthetic mutation 僅觸及 cloned UV buffer。
- 最後 read-back 確認上述 source/test/document changes 已在指定 branch。沒有把本輪修改擴大到根因尚未明確的 geometry 或 metric 演算法。

## 驗證界線

- 已完成 GitHub branch source read-back 與變更範圍檢查。
- 本環境沒有 Windows／MSYS2 UCRT64 target compiler/runtime，未編譯 source、未執行 bake、未執行 make test、未啟動 Debug runtime。新 regression 尚未實際執行，不能宣稱 PASS。
- 本輪沒有讀取或依據舊的 compile.log／debug.log，亦未更新它們。
- 因此本輪完成的是**診斷機制 source integration**，不是已確認或修復原始 baking 根因。

## 下一步

請在 Windows／MSYS2 UCRT64 專案環境執行：

    make build/hosiery/intrinsic_rest_v1.bin

請把這次執行的完整 console output（從第一個 stage=... 到最終錯誤）貼回來。若停在 intrinsic-metric-build，會有具體 failure code、chart、element／record index；若停在 geometry／rise 或 asset stage，下一輪再針對該階段拆細，不先猜測或修改其演算法。

## 相關檔案

- [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
- [IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)
- [hosiery_intrinsic.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/hosiery_intrinsic.h)
- [hosiery_intrinsic.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/hosiery_intrinsic.c)
- [hosiery_intrinsic_bake.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tools/hosiery_intrinsic_bake.c)
- [hosiery_intrinsic_test.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/hosiery_intrinsic_test.c)
