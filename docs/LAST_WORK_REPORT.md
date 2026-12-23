# 本輪工作報告（2026-12-23）

## 結論

已在 native-d3d11-stable-0.0 完成一個 profile-guided stocking derived-data optimization，並提交 source 與 regression test：

- Source／test commit：[ac398bfe7cfae4475d32bc4042436884a66c2cd5](https://github.com/einekuhmachtmuh/silk/commit/ac398bfe7cfae4475d32bc4042436884a66c2cd5)
- 變更檔：src/geometry.c、src/geometry.h、src/stocking.c、src/debug.c、tests/math_test.c。
- 文件同步至 IMPLEMENT_DETAIL.md §4.8、SILK_REF.md §14.18、WORK_LOG.md §41、WORK_STATUS.md；本報告記錄本輪驗證界線。

**Source／test 已 GitHub read-back，並完成靜態遞迴影響檢查；本 commit 的目標 Windows/UCRT64 build、regression、D3D11 runtime、畫面與 timing 尚未執行。不得把修改前 log 或使用者先前提供的正常畫面當成本 commit 的驗收。**

## 選擇依據

修改前最新人工 tests/debug.log 的 stocking.derived_data parent scope 為 n=577、平均 5.4824 ms。沿著 silk_stocking_update_derived_data → silk_stocking_rebuild_chart_range → geometry helper 追蹤後，發現呼叫端已分配每個 chart 的 normal scratch，但既有 silk_geometry_rebuild_stocking_derived_data 又額外 calloc 同尺寸 temporary normals，完成後再 memcpy 回呼叫端 scratch。這是能在不改數值運算與 transaction order 下消除的額外 allocation/copy。

## Source／regression 修改

1. src/geometry.c 將原 helper 抽成 silk_geometry_rebuild_stocking_derived_data_internal，新增 silk_geometry_rebuild_stocking_derived_data_staged。
   - 既有 public silk_geometry_rebuild_stocking_derived_data 仍採 private temporary normals，並只在成功時計算完成後複製至 output；其 failure-atomic semantics 保留。
   - Staged helper 直接寫入呼叫端 transaction-owned normal scratch，省去每 chart 一份 inner temporary allocation 與完整 normals memcpy。Scratch 仍須 zero-initialize；本次未移除必要的清零。
   - Staged helper 失敗時允許 scratch 部分內容未定義，但 bounds outputs 未成功前不寫入。上層 transaction 在所有階段成功前不發布 mesh normals、stretch 或 bounds，失敗時丟棄全部 scratch。
2. src/stocking.c 只把 chart rebuild callback 改用 staged helper。Triangle iteration、double cross-product、area-weighted accumulation order、U seam／saddle-boundary normal policy、bounds、strain、rise stitch normals、finite checks 與跨兩 chart atomic commit 均保留。
3. 新增四個 Debug CPU child scopes：stocking.derived_data.chart_rebuild、.strain、.stitch_normals、.validate_commit。保留 main-loop 的 stocking.derived_data parent metric，CPU metric capacity 從 32 增至 40。Parent 與 child 為巢狀時間，不可相加。
4. tests/math_test.c 將既有 silk_test_stocking_derived_data_failure_is_atomic 擴充為兩個 chart 都比較 public／staged normals 的完整 byte array，並精確比較 bounds center／radius；原有 NaN failure injection 與兩 chart outputs unchanged checks 保留。

## 遞迴影響檢查

- Production staged helper 唯一呼叫點是 silk_stocking_rebuild_chart_range；兩個 chart 各自寫入獨立的 caller-owned scratch，且由 synchronous silk_jobs_parallel_for 完成 join 後才開始 strain／rise stitch／validation。
- Existing public helper signature 與 failure output contract 保留；只新增 staged symbol，未更動既有 struct layout。
- Triangle traversal、index order、double arithmetic、每頂點 normal accumulation order、seam/saddle policy、bounds formula、solver/fixed-step、material constants、collision/contact、renderer/GPU ownership 都未修改。
- Staged failure 可污染 caller scratch，但它只屬於上層 transaction；cleanup 會丟棄 scratch，未到最後 commit 不改正式 mesh outputs。Public helper 仍寫 private temporary，外部呼叫者不受 staged failure semantics 影響。
- silk.html、IMPLEMENT_PLAN.md、HLSL／CSO、build scripts、camera/input 與人工 logs 均未修改。HTML 原始語意仍以 silk.html 中的 setLegPose（line 43325）與 updateMeshStrain（line 43452）為 reference；native source index 已更新。

## 修改前基線（不是本 commit 的驗收）

- [tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/compile.log)，blob 7a8db47654a66b6e0edb28a3efa9f53471bb95ab：3,388,958 math/profile/geometry/skirt assertions；113 fixed-step trajectory matched；jobs／wool PASS；Win32 input 17/17；Debug／Release build；19 個 SM5.0 entrypoints；package／PE audit PASS。Release 按專案政策不執行 standalone regression executables。
- [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/debug.log)，blob c934512aec4a3b1f29d78ff0452343b28d7f4af1：D3D11 FL 11_1、1,291 frames、29 CPU metrics、11 GPU metrics、4 dropped GPU samples、0 query errors、正常 shutdown；stocking.derived_data n=577、avg 5.4824 ms。
- 使用者回報的最新 Debug／Release 正常畫面是修改前版本的 visual baseline。上述 logs/screenshots 都不涵蓋 ac398bfe。

## 尚未完成的驗收

此執行環境沒有目標 MSYS2 UCRT64 build toolchain、D3DCompiler 與 D3D11 runtime；因此尚未實際執行：

1. scripts/build.sh debug：新增 public/staged output equivalence regression 與原有 math/jobs/wool/Win32 tests。
2. scripts/build.sh release：app build、19 個 SM5.0 entrypoints、package／PE audit。
3. D3D11 FL 11_1 Debug／Release runtime、stocking pull／release-settling 畫面與正常 shutdown。
4. 修改後四個 child CPU scopes 的 timing；需與相同 workload 比較，且不得將巢狀 parent／child 相加。

以上均為 pending，目前不宣稱 compile/regression/runtime PASS 或 measurable speedup。

## 下一個 gate

在目標 Windows/UCRT64 先跑 Debug regression，再跑 Release package／PE audit；然後以與修改前相同的 scene、camera、stocking pull／release-settling workload 重新取得 Debug profile 和 Debug／Release 畫面。確認 staged/public normals 與 bounds 完全相同、原 atomicity regression 通過，再按四個 child metrics 繼續選擇下一個熱點。
