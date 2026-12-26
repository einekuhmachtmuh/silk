# 工作報告：修正 HOSIERY shader preflight assertion

日期：2026-12-26  
分支：native-armv8-dev  
修正 commit：720eb9427631c3862b20cec8e891dd3cf43d5faa  
基礎 source commit：4ef69eb649b5bf56558d34721c49d8b33e9c290f

## 結論

已定位並修正建置前檢查 false negative。shader 的 normalization assignment 合法地跨兩行書寫，但 scripts/check_android_env.sh 以單行 grep -Fq 搜尋完整 assignment，造成誤報。修正後由 POSIX awk 將 GLSL source 的空白／換行正規化，再比對完整 expression；不需改動 shader 本身。

## Build graph 檢查

- scripts/build.sh：確認 line 62 preflight 先於 line 272 shader compilation；流程正確，未修改。
- scripts/check_android_env.sh：修正跨行 expression assertion；其餘 scene.frag checks 已逐條核對。唯一其他未命中是刻意禁止舊錯誤 back-face form 的 negative assertion。
- scripts/build_vulkan_shaders.sh：已檢查 NDK-pinned glslc --target-env=vulkan1.1、兩個 stage 的 spirv-val 與 ABI reflection 呼叫；此次 toolchain／stage／binary ABI 沒有變更，未修改。
- scripts/check_vulkan_shader_abi.py：確認只負責 SPIR-V ABI reflection／manifest，與此次 source whitespace false negative 無關，未修改。
- APK shader asset staging：確認封裝 build-generated SPIR-V，路徑與輸出不變。

## 文件

已將「修改 shader 時必須同步檢查建置 scripts」加入：
- docs/WORK_PROMPT.txt（核心工作規則）
- docs/android/IMPLEMENT_DETAIL.md §9.6（build graph 與檢查契約）
- docs/android/IMPLEMENT_PLAN.md（硬性 gate）
- docs/android/VULKAN_GL_OPT_GUIDE（shader workflow 索引）
- docs/android/WORK_STATUS.md §64（根因與驗證紀錄）

## 驗證限制

已由 GitHub read-back 對照 shader source、checker 與 build scripts。45 條 scene.frag grep checks 中，43 條正向 assertion 命中；跨行 normalization assertion 是唯一正向 mismatch；另一條未命中是預期的 negative regression check。新 whitespace-normalization 的 source logic 與 shader 實際多行 assignment 相符。

目前環境無 repository worktree、Bash execution、NDK、glslc、spirv-val 或 adb。未執行 bash -n、preflight、GLSL compilation、SPIR-V validation/reflection、APK rebuild/install 或手機測試。因此本次僅能標記為 source-reviewed，不能標記 preflight/build/device PASS。原有 tests/compile.log、tests/debug.log 保持未修改；依使用者澄清，兩者是同一 APK 的既有紀錄，不以 revision 欄位差異推定 APK 不同，但也不構成本次修正的測試證據。
