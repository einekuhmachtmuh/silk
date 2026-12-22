# 本輪完整工作報告：hosiery rise-bridge UV singularity

日期：2026-12-22
分支：native-d3d11-dev

## 結論

已從使用者提供的最新 bake output 定位並修正根因：**rise bridge 第一個 triangle 的 material UV parameterization 在端點退化**。這不是 profile／mesh／rise graph construction 失敗，也不是 metric threshold 太嚴。

同時發現使用者 log 中該失敗 triangle 的非零 body/rest metric、rest area 及 centroid 是前一個成功 triangle 的殘留診斷值；這個診斷錯誤亦已修正。

本輪沒有跳過 triangle、放寬 metric 門檻、改動幾何位置或更改 asset schema。已提交 source、diagnostic regression 與文件，但**尚未在 Windows／MSYS2 UCRT64 執行 C build 或 regression**，因此不能宣稱 production bake 已通過。

## 根因重建

使用者輸出顯示：

- Left chart、element index 34176，vertex indices (15947, 15818, 14916)。
- UV determinant 為 0；其餘輸出的非零 metric 值並非該 triangle 的資料，詳見下節。

對照 production builder：

1. Leg grid 使用 128 columns、140 rows，stride 為 129；saddle mask 排除部分 base-grid cells。
2. Base grid 正好先輸出 34,176 triangles。因此 element 34176（zero-based）就是隨後第一個 appended rise-bridge triangle。
3. 將 vertex indices 以 stride 129 解碼：
   - 15947 → row 123、column 80。
   - 15818 → row 122、column 80。
   - 14916 → row 115、column 81。
4. Rise station builder 將最初一組 boundary stations round 到相同 grid column。Left chart 的前兩個 edge vertices 因此都有 U=80/128=0.625。
5. 舊 seam interpolation 在 station index 0 仍取 stations[0].u；第一個 bridge band 的第三個 vertex 也因此得到 U=0.625。三個 UV 的 U 完全相同，triangle 在 material UV chart 中共線，determinant 精確為 0。

所以錯誤是 rise bridge 的 UV endpoint mapping 缺少第一個 face 所需的橫向 material-coordinate separation。右側 chart 有對稱的端點配置問題，即使當時左側先被遍歷到，右側同樣需要修正。

## Geometry 修正

在 src/geometry.c 的 bridge UV interpolation 中，只有 station_index == 0 時，將 seam target 從原 endpoint 移至第一個 seam interval 的 midpoint：

- 其他 station 的 seam interpolation 不變。
- 每側只改 rise bridge 的首 station、八個 band vertices 的 UV。
- 不改 support positions、normals、vertex/index counts、triangle indices、winding、rise stitch graph 或 solver topology。
- 不刪除 faces，也不修改 1.0e-12 UV determinant guard 或其他 metric acceptance rules。

此修正讓第一個 face 有非零、方向一致的 UV area，而不是略過該 face 或用任意 fallback metric 掩蓋 singularity。

## Source-formula numerical verification

我按 production builder 的 grid mask、station angle、rounding、51 stations、8 bands、bridge vertex assignment、UV interpolation 及兩側 index winding，獨立枚舉了兩側完整 charts：

| 指標 | Left | Right |
|---|---:|---:|
| Indexed triangles | 34,976 | 34,976 |
| Negative signed UV determinants | 0 | 0 |
| abs(det_uv) <= 1.0e-12 | 0 | 0 |
| Minimum abs(det_uv) | 約 2.23214e-6 | 約 2.23214e-6 |
| Maximum abs(det_uv) | 約 1.81362e-4 | 約 1.81362e-4 |

這項枚舉同時涵蓋 34,176 個 base-grid triangles 與每側 800 個 bridge triangles。這是依 source formulas 作出的獨立 numerical check，不是執行 production C、UCRT64 bake 或完整 regression 的結果。

## Diagnostic correctness 修正

原 log 中 item=34176 同時出現 uv_det=0 與非零 body/rest metric、rest area、centroid。回查 build_element 執行順序可知：

- item=34175 成功建立時，會寫入 diagnostic 的 body/rest metric、area 與 centroid。
- item=34176 在 UV determinant guard 便失敗，當時根本尚未計算 body metric 或 rest metric。
- 原本只在整個 build 開始時 reset diagnostic，因此失敗元素沿用了前一個成功元素的數值。

這些非零數值不能當成失敗 triangle 的 metric 證據。

目前每個 element 開始處都會重設該元素數值；尚未計算的欄位標記為 NaN。UV determinant guard 前會填入當前三個 vertices 的 position、UV、UV edge vectors、support triangle area 及 centroid。CLI 對尚未進入 metric 計算的失敗明確輸出 metrics not evaluated before failure，不再把 stale values 當成本元素結果。

## Regression changes

tests/hosiery_intrinsic_test.c 現有與本輪新增的檢查包括：

- Production geometry build 必須成功建立兩側 intrinsic data；每一個 indexed triangle 的 signed UV determinant 均須大於 1.0e-12，因此既檢查退化，也檢查反向 UV orientation。
- Synthetic degenerate-UV fixture 確認 failure code、chart、element、vertex triplet、UV values 及 determinant 都屬於當前失敗 triangle；尚未計算的 body/rest metric 必須為 NaN。
- Final-validation fixture 暫時破壞 test rest element field，檢查分類回報；還原後再確認 validator 成功。
- 既有 deterministic rebuild、asset write/read-back、hash／CRC corruption 與舊 API wrapper tests 保留。

以上是已加入的 regression source，尚未在目標環境執行。

## Source commits

本輪主要 source/test commits：

- Geometry rise-bridge UV correction：e433f1ac47cd44b733013058cbf6a2d74b32d470
- Diagnostic structure extension：233d536dd2a39bc6c9a5e54dfb26b1a996ae0775
- Per-element diagnostic reset and data capture：05de7338205f22ae3bfad030c733fd8e765eea25、1de6f1086f3af6766ad6aa3ff5563c6dc0206267、fb7676a3cb3d30115a1b4087ec341aee8446df9b
- CLI triangle geometry diagnostics：895c90e5b0a02ca78bd7f3ede7e16686bfc4a231
- Stale-diagnostic regression：4518362bc10e797788960415a5ddf048049ada31
- Signed UV orientation regression：ba85b80ebaf189e321f17bd7f161ee3259d1c461

先前已加入的 staged bake diagnostics、build/validation diagnostic APIs 與相容 wrappers 亦保留。

## Recursive impact review

- Support positions、render positions、normals、rest wale、vertex/index counts、triangle indices／winding、rise stitch nodes/copies/adjacency/faces 與 solver input topology 均未改。
- 唯一 geometry data change 是兩側 rise bridge station-0 的 UV pairs；這會改變 bridge 局部 material-coordinate sampling，且 intrinsic geometry hash 會按新 UV 重新計算。此效果是移除退化 parameterization，不代表 hosiery optical/material prior 已校準。
- SilkHosieryIntrinsicDiagnostic 是 transient build/test data，不寫入 SilkHosieryIntrinsicRest payload。SILKIM1\0 schema v1、92-byte header、payload field order、hash／CRC algorithm、temporary write/read-back 與 atomic rename semantics 均未改。
- Metric differential equations、zone priors、UV／rest-metric thresholds、rest-area guard 與 triangle acceptance policy 均未改。
- 舊 silk_hosiery_intrinsic_build()／silk_hosiery_intrinsic_validate() wrappers 保留。
- Regression 的 synthetic UV/rest mutations 只作用於複製的 test data。
- 未修改 silk.html、legacy SILK_REF.md、HLSL、renderer、D3D resources、Makefile source sets 或 app package graph。

## 驗證界線

- 已完成指定 branch 的 source read-back、geometry／index mapping reconstruction、diagnostic execution-order review，以及兩側完整 chart 的 source-formula numerical enumeration。
- 本環境沒有 Windows／MSYS2 UCRT64 compiler/runtime；無法執行 C compilation、production bake、make test 或 scripts/build.sh debug。新增 C regression 尚未取得 target-side PASS。
- 本輪未以使用者指出過時的 tests/compile.log／tests/debug.log 作為驗證依據。
- 因此，本輪已修正 source 中可由輸出與程式碼唯一定位的 UV singularity，但**production C bake 是否成功仍待目標端確認**。

## 下一步

請在 MSYS2 UCRT64 terminal、更新到 native-d3d11-dev 最新 branch head 後，執行專案規範的完整 Debug gate：

    bash scripts/build.sh debug

這個入口會執行完整 make test、package 與 verify；不需要另外手動執行舊 bake executable。請回傳這次新的完整 console output，尤其是 intrinsic bake、signed-UV regression、最終 regression summary 與 package／verify 結果。這是純 build／numerical test，不需要實機圖片。
