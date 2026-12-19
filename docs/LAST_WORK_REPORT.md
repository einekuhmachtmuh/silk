# LAST WORK REPORT

日期：2026-12-20
分支：`native-d3d11-dev`
起始 HEAD：`471bc559c5fdc469f8b7a7e22c75f9a914a33ac2`
Source commit：`073b02c955667510131d9ae9efd6dfe87c78b46c`

## 1. 工作目的

將左鍵的 camera orbit 與 hosiery／skirt hit region routing 拆開。使用者指定每次 `WM_LBUTTONDOWN` 先進入 CONSUMED，再判斷指標是否命中絲襪／裙子區域；絲襪命中啟動絲襪拖拉，裙子日後需獨立拖拉狀態，區域之外啟動 camera orbit；`WM_LBUTTONUP` 或失焦後不得再有 camera／garment drag input。

## 2. Source changes

1. `src/renderer_pick.h` 新增 `SilkRendererPickRegion`：INVALID、BACKGROUND、STOCKING、SKIRT、OTHER。
2. `src/renderer_pick.c` 新增 `silk_renderer_pick_classify_region()`，根據 picker 的 disposition＋surface 做嚴格配對：
   - NONE + NONE → BACKGROUND。
   - STOCKING + STOCKING_LEFT／RIGHT → STOCKING。
   - BLOCKED + SKIRT／WAISTBAND／HEM_FACING → SKIRT。
   - BLOCKED + TORSO_YOKE／TORSO_ABDOMEN／LEG_SKIN_LEFT／RIGHT／PELVIC_SADDLE／BRIEFS → OTHER。
   - Null、未知或不一致的組合 → INVALID。
3. `src/win32_app.c`：左鍵按下先設 CONSUMED 並 capture。BACKGROUND／OTHER 轉 CAMERA_ORBIT；STOCKING 在 ordinary／rise patch 與 drag initialization 都成功後轉 STOCKING_DRAG；SKIRT 暫時保持 CONSUMED，因 native 尚未建立 skirt drag state／target／solver lifecycle；settling 中 hosiery、viewport／picker／classification／setup failure 也保持 CONSUMED。`WM_MOUSEMOVE` 的 dispatch 邏輯沒有改寫。共同 cancellation cleanup 在 owner-specific release 後明確把 left state 與 camera gesture 清為 NONE。
4. `tests/math_test.c` 新增分類 regression，並在 nearest-hit fixture 中加入實際 hit → region 對應斷言。

## 3. 語意決策與限制

原始 HTML 將 skirt hit 交給獨立 drape interaction，hosiery hit 則建立 hosiery patch。Native 尚無 skirt dragging，所以不把 skirt surface 當 STOCKING_DRAG（避免錯誤啟動 hosiery physics），也不把裙子命中當 camera orbit；暫時 CONSUMED 至 release。未來應新增獨立 skirt drag owner 與 solver lifecycle。

OTHER 是最近命中的 torso／skin／saddle／briefs 等場景 surface。依使用者「不在絲襪／裙子區域就 orbit」的控制規則，OTHER 會啟動 orbit。這是明確 mapping，不代表 picker 穿透該物件：ray 仍只採 nearest surface。

既有 press-scoped owner、mouse capture、stocking release settling、right-button PAN、wheel gating、camera quaternion／pan／zoom 與 solver data ownership 均保留。

## 4. 遞迴影響檢查

- Picker geometry owner、11-slot scan、ray／triangle intersection、distance ordering 與 blocker tie policy 未改。
- Camera math、WM_MOUSEMOVE yaw/pitch／pan mapping、wheel zoom、MVP／renderer 與 GPU resource 未改。
- Stocking patch builders、rise stitch graph、drag plane／target、fixed-step solver、release settling、skirt contact transaction、skirt solver 與 CPU jobs scheduling 未改。
- `WM_LBUTTONUP` 保持 owner-specific release；left owner NONE 時不影響 right PAN。Focus／capture／cancel cleanup 結束 left/right owner 後釋放共用 capture，並強制使 camera gesture 為 NONE。
- `silk.html` 未修改；dev 與 `native-d3d11-foundation` 版本 blob SHA 相同（`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`）。
- 更新文件：`docs/IMPLEMENT_DETAIL.md`、`docs/IMPLEMENT_PLAN.md`、`docs/SILK_REF.md`、`docs/WORK_STATUS.md`。

## 5. Tests and verification

已新增 `tests/math_test.c` regression source；沒有在本輪目標 MSYS2 UCRT64 執行 Debug／Release build、`make test`、package／PE audit，也沒有執行 Windows D3D11.1 實機測試。`tests/compile.log` 與 `tests/debug.log` 未修改，因其現有紀錄不覆蓋 source commit `073b02c9`。因此本報告不宣稱 compile、unit test、runtime 或 manual acceptance PASS。

需在目標環境執行 Debug／Release build 與 `make test`，之後依 WORK_STATUS 的 manual regression matrix 驗證實機。