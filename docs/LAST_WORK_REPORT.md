# 本輪工作報告（2026-12-22：intrinsic target linker dependency fix）

## 結論

已修正使用者回報的 linker error：hosiery_intrinsic_test.exe 無法解析 silk_jobs_parallel_for。根因是新增的獨立 target 連結了 src/geometry.c，卻漏連結該 translation unit 所依賴的 src/jobs.c。

## 原因

src/geometry.c include jobs.h；silk_geometry_build_leg_colliders 會直接呼叫 silk_jobs_parallel_for。即使 intrinsic bake/test 目前不呼叫 collider builder，兩個 target 仍把完整 geometry.c 編入 executable，linker 必須解析該 object 的外部 symbol。一般 app、math_test 與 win32_input_test 原本都已包含 src/jobs.c；只有上一輪新增的 HOSE_INTRINSIC_SOURCES 遺漏它。

## 修正

- Makefile 的 HOSE_INTRINSIC_SOURCES 加入 src/jobs.c。
- HOSE_INTRINSIC_HEADERS 加入 src/jobs.h。
- hosiery_intrinsic_bake.exe 與 hosiery_intrinsic_test.exe 共用上述變數，故兩者均補齊 job-pool implementation。
- 保留 -lkernel32 -lm；既有 jobs_test.exe 使用相同 src/jobs.c／-lkernel32 link pattern。
- 不呼叫 silk_jobs_init；本輪只補 link dependency，不啟動 worker pool，也不改變 intrinsic target 的排程／runtime 行為。

## 文件更新

更新 docs/IMPLEMENT_DETAIL.md 的 Stage 2 target dependency 說明，並 append docs/WORK_STATUS.md、docs/WORK_LOG.md。未修改 src/geometry.c、src/jobs.c、src/jobs.h、intrinsic algorithm/test source、app/runtime、renderer、HLSL、shader、asset schema 或人工 logs。依工作規則完整覆寫本報告。

## Recursive impact review

- 兩個 intrinsic recipes 都引用同一 HOSE_INTRINSIC_SOURCES，避免只修 test 而留下 bake target 相同問題。
- app SOURCES、TEST_SOURCES、WIN32_INPUT_TEST_SOURCES 原本即包含 src/jobs.c，沒有變更。
- src/jobs.c 未初始化時，silk_jobs_parallel_for 依既有 API contract 使用 caller-thread fallback；本輪沒有新增任何 worker lifecycle。
- ordinary all/package 不依賴 intrinsic targets；Release package graph 不受影響。
- tests/compile.log 與 tests/debug.log 未修改。

## 驗證界線

- 已逐一核對 geometry.c 的 jobs API external reference、jobs.c 定義及 jobs.h 宣告。
- 已核對兩個 intrinsic build recipes 都會取得 src/jobs.c，且 Makefile header prerequisites 包含 src/jobs.h。
- 既有人工 compile.log 顯示 jobs_test.exe 以 src/jobs.c -lkernel32 編譯並通過；該紀錄不涵蓋本輪新 target。
- 本工作環境沒有 MSYS2 UCRT64／MinGW-w64 cross-compiler（只有 host /usr/bin/gcc），因此無法在此重跑 Windows linker。**修正已提交 source，但尚未取得目標機 Debug build／make test PASS。**
- 本問題是純 compile/link failure，不需要實機截圖；下一次人工驗收以 scripts/build.sh debug 確認 link error 消失，並讓完整 regression suite 執行到底。
