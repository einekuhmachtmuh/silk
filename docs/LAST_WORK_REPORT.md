# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 任務與基準

排查 .cso 重複編譯及建置流程無法結束問題；修正 Makefile 依賴、release build 流程，加入 incremental compilation regression check，並更新實作文件。

- 工作開始 branch HEAD：ca2a75ee41855d05d873a740b7bb17f3acd1e1e0。
- 工作開始讀取的舊報告 blob：6832ee6b3a79ba62cd3f4996afa881b46cd76381。
- 本次覆寫前再次讀取的報告 blob：1b6f8bb5e96ce3bf80844d78032369ecb0329fcc。
- 本次重新取得完整 silk.html：43,937 lines；blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec。
- 原始碼／建置 commits：
  - d32c662fe5f771c1595d8773e1a47ee3856f5a12：Makefile grouped shader outputs、移除 recursive verify、release make invocation。
  - 2aec4f95218daa93f310d1e38fc01cf2009ca11d：縮小 shadercheck executable 的 header prerequisites。
  - e2466484f3ae0372ec7afe9ed00d0316bf4fc924：CI formatter 對 shadercheck 的 Allman formatting，只有格式變動。
  - 2d0221fb2cb682b556aeb7497f60e471219122df：加入 incremental shader compilation CI regression。
- 文件更新 commits：
  - 263f18577284b2c085abe8d2336a0e00ea24d40e：更新 IMPLEMENT_DETAIL 與初版本工作報告。
  - 2ba05375558fa19eff6bdddf1b80655276c1a0af：更正 IMPLEMENT_DETAIL 的 source/build baseline。
- 本次最終報告覆寫前 branch HEAD：2ba05375558fa19eff6bdddf1b80655276c1a0af。

## 2. 閱讀與核對

- 重新取得完整 silk.html（43,937 lines；blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec）。本次修正沒有更改 HTML reference semantics、native render pipeline 或任何畫面／物理算法。
- 開始工作前及本次覆寫前讀取 docs/LAST_WORK_REPORT.md。
- 讀取 docs/IMPLEMENT_DETAIL.md 的 Makefile、shader compile/deployment、renderer runtime loading 與 error paths。
- 讀取 docs/NAMING_CONVENTIONS.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt、根目錄 Makefile、scripts/build.sh、.github/workflows/windows-ucrt.yml、tools/shadercheck.c。
- 核對全部 11 個 shader entry cases 與輸出名稱；四個 HLSL source 均沒有 #include，renderer.h 使用 silk_types.h。因此 shadercheck executable 的相關 header prerequisite 精確列為這兩個 header，無須監看全部 src/*.h。
- 本次變動屬 build dependency correction，不改 HLSL 與 native runtime shader load contract，故無需修改 docs/SILK_REF.md。

## 3. 根因

原 Makefile 有實際無限遞迴：

1. check-shaders 被列為 .PHONY，而 $(BUILD_DIR)/$(TARGET) 將它列為 prerequisite。故每次 Make 都認定 executable target 過期並重新 link。
2. executable link recipe 內呼叫 $(MAKE) verify；verify 又依賴 executable target。
3. 子 Make 再度判定 executable 因 phony check-shaders 而過期，重新 link，並再次進入 verify。這形成 executable → verify → executable 的遞迴。
4. 同時 check-shaders 每次執行 shadercheck.exe，所以 11 個 HLSL entry points 亦每次被重編譯。

這可解釋 shader 一直重編譯且 make 無法結束；不是 D3DCompiler 自身的 infinite compile loop。

## 4. 實際修正

### Makefile

- 新增固定的 11 個 SHADER_ENTRIES 與 SHADER_BINARIES 清單，讓 executable/package 明確依賴及複製已知輸出。
- 改以逐檔 target staging HLSL：build/shader/%.hlsl 依賴對應 shaders/%.hlsl；來源未改變就不重複 copy。
- 以 GNU Make grouped target $(SHADER_BINARIES) &: 管理 11 個 output。HLSL staging 或 shadercheck tool/header 過期，或任一預期輸出缺失時，才執行一次 compiler 並整組重產；產出後逐一驗證 11 個檔案存在且非空。
- check-shaders 保留為 phony aggregate，但只依賴輸出，不再直接執行 compiler；executable target 直接依賴 11 個 .cso，不依賴 phony check-shaders。
- 移除 executable link recipe 內的 $(MAKE) verify；改由 all 獨立執行 verify，解除循環。
- shadercheck.exe prerequisites 精確列為 tools/shadercheck.c、src/renderer.h、src/silk_types.h；不相關 header 變動不會使 shader compiler 過期。
- Grouped target &: 要求 GNU Make 4.3 或更新版本；本次 Windows UCRT64 CI 的 Make 版本支援該語法且 build 成功。

### scripts/build.sh

- release mode 從 make clean all package 改為 make clean package。因 package 本身依賴 all，避免重複指定 all 造成不必要的 make traversal。
- clean/verify modes 未改變。

### CI workflow

新增 Verify incremental shader compilation：
1. 完整 build/package 後，執行 make check-shaders 必須沒有任何 HLSL OK: 訊息。
2. 刪除一個 .cso，再執行 check 必須產生恰好 11 個 HLSL compilation。
3. 再執行一次必須回到零次 HLSL compilation。

該 check 驗證無變更增量狀態、單一輸出缺失時 grouped rebuild 一次，以及重建後再次保持 up-to-date。

## 5. 未改動的執行期契約

- 沒有修改 11 個 shader entrypoint、HLSL source、src/renderer.c 的 DXBC load path、D3D shader creation、input layout、C/HLSL ABI、材質、physics、camera 或 UI。
- 仍在 build time 產生 11 個 DXBC .cso；runtime 仍從執行檔旁 shader/ 載入；package 仍包含 executable、shader binaries 與 textures。
- 未修改 silk.html，也未增加使用者可見功能。

## 6. 驗證

- 獨立 GNU Make 4.4.1 dependency fixture：首次 build compile 一次；第二次 build 不重新 compile/link；刪除單一 .cso 觸發一次 grouped rebuild。此為 Make graph 模擬測試，不冒充原生 Windows application build。
- GitHub Actions run 49574782472（commit d32c662...）成功：style、UCRT64 build/package、artifact upload。
- GitHub Actions run 49575057376（commit 2aec4f9...）成功：style、UCRT64 build/package、artifact upload。
- GitHub Actions run 49575502086（commit 2d0221f...）成功：style、UCRT64 build/package、incremental shader regression、artifact upload 全部通過。
- 下載並檢查 run 49575502086 的 artifact ZIP：包含 silk_native.exe、11 個 shader/*.cso、3 個 textures；沒有部署 HLSL source。
- 本機沒有 MinGW UCRT64 toolchain，未於本機執行 Windows native build。
- 未執行實際 GPU adapter/runtime 測試、shader driver compilation profiling 或 frame-time benchmark；本次結果只證明 build pipeline 與其 CI checks，不證明 GPU-specific driver cache 或效能改善數值。

## 7. 修改文件

- docs/IMPLEMENT_DETAIL.md：更正 §11 的 Makefile graph、grouped output、shadercheck prerequisites、release/package 流程及 incremental behavior；更新 source/build baseline 與 CI status。
- docs/LAST_WORK_REPORT.md：本次完整覆寫，不 append 前次報告。
- docs/SILK_REF.md 未改：reference execution semantics 未變。

## 8. 來源與連結

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- Makefile/build correction：https://github.com/einekuhmachtmuh/silk/commit/d32c662fe5f771c1595d8773e1a47ee3856f5a12
- Precise shadercheck header dependencies：https://github.com/einekuhmachtmuh/silk/commit/2aec4f95218daa93f310d1e38fc01cf2009ca11d
- CI formatting commit：https://github.com/einekuhmachtmuh/silk/commit/e2466484f3ae0372ec7afe9ed00d0316bf4fc924
- Incremental compilation regression workflow：https://github.com/einekuhmachtmuh/silk/commit/2d0221fb2cb682b556aeb7497f60e471219122df
- IMPLEMENT_DETAIL baseline correction：https://github.com/einekuhmachtmuh/silk/commit/2ba05375558fa19eff6bdddf1b80655276c1a0af
- UCRT64 CI with incremental regression：https://github.com/einekuhmachtmuh/silk/actions/runs/49575502086
- Verified portable artifact run：https://github.com/einekuhmachtmuh/silk/actions/runs/49575502086
- docs/IMPLEMENT_DETAIL.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md
- docs/LAST_WORK_REPORT.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
