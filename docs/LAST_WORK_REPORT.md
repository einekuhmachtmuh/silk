# 本輪工作報告：編譯錯誤修正與 HOSIERY appearance source slice

更新日期：2026-12-20  
工作分支：`native-d3d11-dev`  
本輪起始 HEAD：`5d93615ef743b58195f46d01959715be555d2977`  
報告更新前 source HEAD：`2881225a81da6b5266dd47ba89e518d11b71acfd`  
本報告記錄 source 修改與靜態檢查；不代表已通過 Windows build、HLSL compiler 或 D3D11 runtime。

## 1. 本輪修改

### 1.1 編譯錯誤修正

- `src/geometry.c` 的 pose-travel helper／public sampler 改用 `SilkVec3 *`，與 `src/geometry.h` 既有 API 完全一致；collider builder 的區域變數亦改為 `SilkVec3`。
- pose-travel 暫存值以 `{0.0f, 0.0f, 0.0f}` 初始化，只計算 X/Z 位移，明確保證 Y 為零。
- `tests/math_test.c` 改用 `SilkVec3`；有效取樣增加 Y=0 檢查，無效取樣則以 X/Y/Z 三個 sentinel 檢查輸出保持不變。
- `src/body_pose.c` 第二個 chart-application 迴圈，在當前 scope 重新讀取 `state->target_pose_amount[chart_index]`，修正原本第一個迴圈內區域變數無法在第二個迴圈使用的問題。

相關 source：
- [geometry.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c)
- [geometry.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.h)
- [body_pose.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/body_pose.c)
- [math_test.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/math_test.c)

### 1.2 HOSIERY appearance：softbox phase

- 原始 HTML 的 phase source 是 `silk.html:43884`：`silkLightPhase.value = reduced ? 0 : (ms * 0.00068) % TAU`。
- `silk_renderer_draw_frame` 接收明確命名的 `elapsed_display_seconds`，main loop 以獨立的 `display_clock_seconds` 累加完整 frame delta，並以 `0.68 rad/s` 換算後寫入 HOSIERY constant buffer 的 `phase[0]`。
- 獨立 display clock 不受 physics `wind_clock_seconds` 的 55 ms frame-delta clamp 影響；原有 `wind_clock_seconds` 留給 skirt／physics，沒有改變物理時鐘。
- 此變更只驅動既有 HLSL softbox 方向；不改 denier、dye、coverage、stretch retention 或 CPU cloth state。
- HTML 的 `reduced` 分支會停用 phase；native 尚未接入等價的 reduced-motion preference，因此目前 app 活躍時會持續推進 phase。這是已知行為差異。

相關 source：
- [renderer.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/renderer.h)
- [renderer.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/renderer.c)
- [main.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/main.c)
- [HTML phase source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43884)

## 2. 靜態一致性檢查

- 掃描 Makefile 列出的 14 個 production C source 與兩個 test source，共 16 個檔案：沒有殘留 `SilkLegPoseTravel`。
- `silk_renderer_draw_frame` 的定義在 `renderer.c`，唯一呼叫點在 `main.c`；宣告、定義與呼叫已同步新增 `elapsed_display_seconds`。
- `body_pose.c` 的 `target_amount` 分別在兩個迴圈的 scope 內宣告；第二個迴圈的 travel 縮放讀取該 chart 的 target amount。
- 手動檢視 geometry sampler 的 failure path：只有所有輸入與插值成功後才寫入 result；無效輸入不會改寫呼叫者輸出。
- 上述均為 source-level review／文字掃描，不等於 C compiler、unit test 或 runtime test。

## 3. Hosiery 外觀完成度

目前分支已有的第一版 hosiery source slice仍包含：黑色 120D material heuristic、view-angle coverage、stretch retention、procedural knit／loop／slub／wale、rest-wale tangent、softbox／silk／rim reflection、hem／seat contact、alpha blending、LESS_EQUAL depth test、depth-write disabled、每腿 back/front 兩面 pass，以及按 HTML predicate 的 far/near leg order。

獨立貼圖資產已存在並由 Makefile stage：
- `textures/skin_photo.png`（256×512）
- `textures/skin_grain.png`（192×192）
- `textures/skin_dermis.jpg`（768×768）

這三個是 skin material maps，不是 hosiery pattern tile。固定黑色 hosiery 的 `patterned=0`，因此 pattern-only yarn tile 不應為了形式而新增。當前 192×1 edge texture 是 skirt hem／hosiery contact 的 edge map，**不是** HTML 使用的 per-leg yarn-shadow map。

仍未完成、且應繼續優先處理的 appearance dependencies：
1. 每腿 1024×1024 yarn-shadow coverage／depth targets、softbox caster pass、更新條件及 light matrix。
2. Skin shader 對 yarn depth／coverage 的 3×3 PCF consumer。
3. WIC runtime texture loader，實際載入並取樣上述 photo／grain／dermis 獨立資產。
4. Skin material／透射下 skin appearance，以及 backbuffer sRGB／output color-space contract。
5. reduced-motion preference 對 phase animation 的對應。
6. 120D 實機 calibration 與完整 HOSIERY visual acceptance。

因此本輪只完成第一版 shader 上的 phase 接線，不宣稱 HOSIERY 外觀或 Stage 3A 已完成。

## 4. Build／test／runtime 驗證限制

本輪工作容器為 Linux；可見到 `gcc` 與 `clang`，但沒有：
- MinGW UCRT64 cross-compiler（`x86_64-w64-mingw32-gcc`）
- Windows SDK／D3D11 runtime
- D3DCompiler／FXC／DXC
- Wine

專案 Makefile 是 Windows UCRT64／D3D11 專用建置；因此本輪沒有執行 `scripts/build.sh`、Debug／Release build、`tests/math_test.c`、`tests/jobs_test.c`、shader checker、PE import audit 或實機畫面測試。**你提供的編譯錯誤已按 source 根因修正，但尚未有本輪 compiler output 證明 build 已通過。**

既有 `tests/compile.log` 與 `tests/debug.log` 是前一版本 diagnostic renderer 的人工 log：前者未涵蓋本輪的 body-pose／hosiery source，shader checker 僅編譯舊 diagnostic shader；後者亦不是本輪 material pass 的 runtime evidence。不得把它們延伸當作本輪 PASS。

## 5. 文件同步

本輪已更新：
- `docs/WORK_STATUS.md`：追加編譯修正、phase 接線、驗證狀態及剩餘依賴。
- `docs/IMPLEMENT_DETAIL.md`：更新 HOSIERY phase 狀態及 reduced-motion 差異。
- `docs/SILK_REF.md`：加入 HTML phase 的快速 source anchor。

`docs/IMPLEMENT_PLAN.md` 保留原有階段順序；yarn-shadow／skin PCF／WIC／sRGB 仍是未完成工作，未將它們標成完成。

## 6. 建議恢復順序

1. 在 Windows UCRT64 環境先跑 `scripts/build.sh debug`，確認本輪編譯修正；再跑 Release 與完整 test target。
2. 編譯並檢查 HOSIERY shader，完成 PE import audit。
3. 以單獨 shader／renderer slice 實作每腿 yarn-shadow target 與 caster，再接 skin-side PCF；不要把 hem edge map 混作 yarn shadow。
4. 實作 WIC loader 並載入獨立 skin maps，接上 skin shader；最後核對 sRGB。
5. 對應 reduced-motion preference，再做 120D 實機 calibration。
6. 在 D3D11.1 實機檢查 leg ordering、alpha back/front pass、cloth drag／release 期間 shadow 更新、skin contact 及 camera yaw；完成前不宣稱 Stage 3A acceptance。
