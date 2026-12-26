# 工作報告：修正 GLSL preflight whitespace normalization

日期：2026-12-26  
分支：native-armv8-dev  
修正 commit：aa14df60faa584cfc3505726b4a22ad509785620  
基礎 commit：98752d01f6756e51ae4d63db5518cf66acd563c3

## 結論

再次發現前一輪修正仍有缺陷。AWK 逐行 collapse whitespace 後，另外在每行尾端 printf 一個空格；跨行 statement 的下一行又帶有縮排空白，兩者合併成雙空格，造成 grep -Fq 繼續 false-negative。

本輪改為先將整份 GLSL records 串接，再於 AWK END 階段對整個 source buffer collapse whitespace，並以 index() 比對 expression。Checker schema 升為 3，啟動訊息及 failure message 都會顯示 schema，便於辨認實際執行版本。

## Build graph 審查

- scripts/build.sh：確認 preflight 位於 line 62、shader compilation 位於 line 272；順序正確，無需修改。
- scripts/check_android_env.sh：修正 whitespace normalizer，新增 checker schema=3 診斷。
- scripts/build_vulkan_shaders.sh：確認 pinned NDK glslc、Vulkan 1.1 target、spirv-val 及 ABI reflection 流程未變。
- scripts/check_vulkan_shader_abi.py：只負責 SPIR-V binary ABI reflection／manifest；本次 stage interface／ABI 未變，無需修改。
- APK runtime shader assets：仍由 build-generated SPIR-V 封裝；未修改 packaging flow。

## 文件

更新 docs/WORK_PROMPT.txt、docs/android/IMPLEMENT_DETAIL.md §9.6、docs/android/IMPLEMENT_PLAN.md、docs/android/VULKAN_GL_OPT_GUIDE、docs/android/WORK_STATUS.md §65 與 docs/LAST_WORK_REPORT.md。規則明定全檔 normalization 順序及 newline/tab/blank-line/CRLF regression fixtures。

## 驗證與限制

已在本機 Linux Bash/AWK fixture 重現舊算法錯誤並驗證新算法對跨行 assignment 能正確比對。GitHub read-back 確認新 checker 和文件提交內容。未能在 MSYS2 CLANG64 執行完整 preflight；也未執行 glslc、spirv-val、SPIR-V reflection、APK rebuild/install 或手機測試。因此只能標記為 source-reviewed／Linux fixture-tested，不能標記 preflight/build/device PASS。

tests/compile.log 與 tests/debug.log 已完整讀取並保持不變。依使用者明確說明，兩份 log 是同一版 APK；它們不能驗證此次 checker 變更。

請在下一次 MSYS2 build output 確認出現 checker schema=3。若仍是前一版原錯誤訊息且沒有 schema=3，應先確認本機 checkout 已更新至本輪 commit，而不是再改 shader。
