# Silk Native D3D11 — 最新工作報告（2026-12-20）

## 1. 本輪結果

- Repository／branch：`einekuhmachtmuh/silk`／`native-d3d11-dev`。
- 修正使用者回報的六個 D3D11 GPU profiler compiler diagnostics；source commit：`3284cde0b156bb571c3e3c5eff51914bb77fc02c`。
- 已更新 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/WORK_STATUS.md`。本報告依工作規範完全覆寫，不延續上版的結論。
- 本輪只修正 COM interface pointer type 並同步文件；沒有更改 GPU profiler 演算法、量測範圍、renderer draw、HLSL 或場景功能。

## 2. 編譯錯誤根因

使用者提供的錯誤分別發生於：
- `silk_renderer_gpu_profiler_begin_frame`：1 個 `ID3D11DeviceContext1_Begin`。
- `silk_renderer_gpu_profiler_mark_shadow_begin`、`mark_shadow_end`、`mark_scene_begin`、`mark_scene_end` 與 `silk_renderer_gpu_profiler_end_frame`：5 個 `ID3D11DeviceContext1_End`。

根因是 C wrapper 的函式參數要求 `ID3D11Asynchronous *`，但呼叫處直接傳入 `ID3D11Query *`。Microsoft Learn 的 `ID3D11Query` 介面文件明確列出其繼承自 `ID3D11Asynchronous`；`ID3D11DeviceContext::Begin` 與 `End` 的 `pAsync` 參數型別則明確是 `ID3D11Asynchronous *`。此處是 derived-to-base COM interface pointer conversion，C 原始碼呼叫點需明確指定型別。

## 3. Source 修正

在 `src/renderer.c` 的六個呼叫處加入：
```c
(ID3D11Asynchronous *)slot-><query_member>
```

具體涵蓋 disjoint query 的 Begin／End，以及 shadow／scene timestamp 的四個 End。已回讀 branch source，確認六個 Begin／End call sites 全部有明確轉型。

刻意保留：
- `src/renderer.h` 中五個 slot 成員仍以 `ID3D11Query *` 持有。
- `CreateQuery` 仍使用 `ID3D11Query **` output。
- `ID3D11Query_Release` 仍透過 query interface 釋放。
- 原有 `GetData` 的 `ID3D11Asynchronous *` cast 維持不變。

因此沒有改變 COM reference ownership／reference count、query slot state、建立／釋放路徑、Begin／End／GetData 排程、ring indexing 或時間戳換算。這是呼叫邊界的靜態型別修正，不是重新設計 query resource type。

## 4. 遞迴影響檢查

- 逐一檢查六個 Begin／End call sites、slot 宣告、CreateQuery output、GetData casts 及 Release calls；修正只落在六個 API 引數。
- 8-slot ring、每 frame 最多一個 disjoint query、至少延後 3 frames poll oldest、每 frame 最多 poll 一次、`D3D11_ASYNC_GETDATA_DONOTFLUSH`、dropped／error accounting 及 shutdown cleanup 均未改。
- 沒有修改 HLSL／CSO／shader compiler flags、constant-buffer ABI、shader resource slots、透明 blend／depth state、draw order、white diagnostic clear、camera／input、body transform、CPU solver／fixed-step／jobs 或 renderer resource ownership。
- 沒有修改 `silk.html`；沒有從 `native-d3d11-foundation` 複製程式碼。
- 不涉及視覺輸出或新材質，無須實機截圖。

## 5. 文件更新

- `docs/IMPLEMENT_PLAN.md`：修正 runtime flow 中「GPU query ring 尚未實作」的過期狀態，並記錄本次 source fix；仍標示 target validation pending。
- `docs/IMPLEMENT_DETAIL.md`：補上 query owner 的 `ID3D11Query *` 與 D3D11 Begin／End／GetData 基底參數 `ID3D11Asynchronous *` 的區別，記錄六處修正及驗證限制。
- `docs/SILK_REF.md`：將 profiler detail cross-reference 從錯誤的 §14.33 改為 `IMPLEMENT_DETAIL.md` §14.34，並連結本次工作狀態。
- `docs/WORK_STATUS.md`：追加 §32，記錄根因、修改範圍、影響檢查與下一驗收閘門。
- `tests/compile.log` 與 `tests/debug.log` 未修改，避免把舊版人工結果偽裝成本輪測試。

## 6. 驗證狀態與限制

### 本輪已完成
- GitHub branch source update 成功。
- Source read-back 確認六個 Begin／End 呼叫都有 `(ID3D11Asynchronous *)`。
- Read-back 確認 query slot storage／CreateQuery／Release 保留 `ID3D11Query *`。
- 相關文件已更新並回讀核對。

### 尚未完成
此執行環境無法 clone repository（`github.com` DNS 無法解析），且沒有目標 MSYS2 UCRT64／MinGW-w64 Windows toolchain、Windows SDK／D3D11 headers/runtime。因此本輪沒有執行：
- `scripts/build.sh debug`
- `scripts/build.sh release`
- `make test`
- SM5.0 shader checker、package／PE import audit
- D3D11.1 hardware query initialization／GetData／GPU timing／shutdown test

**結論只能是 source-level compiler fix 已提交；不能宣稱六個 diagnostics 已由目標 compiler 實際驗證消失。** 本次也沒有新增 GPU timing 數據，不能據此分析 shader bottleneck 或聲稱效能改善。

### 既有人工測試基線（非本輪 PASS）

目前 repository 的 `tests/compile.log`／`tests/debug.log` 對應人工測試 snapshot `585e5a2c22442108e96ad1c873659382199862d6`，早於 GPU profiler source commits 與本次 type-fix：
- `compile.log` 記錄 Debug／Release build 成功、各 3,258,546 math/profile/geometry/skirt assertions、jobs test pass、Solid／Hosiery／Hosiery-shadow／Skin SM5.0 VS／PS compile、package／PE audit pass。正式 app 沒有 D3DCompiler 或 MSYS2／MinGW runtime DLL imports，build-time shader checker 未打包。
- `debug.log` 記錄 1,541 frames、D3D Feature Level 11_1、3 background workers plus caller、正常 renderer／scene cleanup 與 shutdown。該 log 沒有 GPU metrics；所列 timings 是 CPU QPC scopes，不能當作 GPU pass time、完整 frame time 或 FPS。

上述結果依專案測試紀錄規則，視為其實際 snapshot 的人工測試結果；但不能延伸到 profiler source 或本輪修正。

## 7. 下一步

在目標 UCRT64 機先執行 Debug／Release build 與 `make test`，再檢查 SM5.0 shader compilation、package／PE imports。若編譯成功，Debug 實機確認 profiler initialization、`renderer.scene_draw_gpu`、dirty `renderer.yarn_shadow_gpu`、dropped／error counters 及正常 shutdown；更新人工 logs 後才分析 GPU pass cost。沒有新的 GPU 數據前，不改寫 shader。
  
## 8. Microsoft API references

以下頁面標題與 URL 已核對；Microsoft Learn 頁面未列個人作者，發布者為 Microsoft Learn。

- “ID3D11Query interface (d3d11.h)” — 說明 `ID3D11Query` 繼承自 `ID3D11Asynchronous`：
  https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nn-d3d11-id3d11query
- “ID3D11DeviceContext::Begin method (d3d11.h)” — `pAsync` 參數為 `ID3D11Asynchronous *`：
  https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-begin
- “ID3D11DeviceContext::End method (d3d11.h)” — `pAsync` 參數為 `ID3D11Asynchronous *`：
  https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-end
