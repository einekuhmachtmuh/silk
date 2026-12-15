# 最後工作報告

日期：2026-12-15

## 本次基準與選定項目

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 本次工作起始 HEAD：`6ad0315c2f2e28e994ce1deb95da4a237af38283`
- 本次功能 commit：`4736fdf216cd65eadc060684a3942acea202d100`
- CI Allman formatting commit：`bf66d8950de9ae7e92b63920c6ef788af626533b`（只調整 `win32_app.c` 的函式呼叫換行）
- 原始參考頁面：`silk.html`，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`（完整 43,937 行）
- 依 `docs/IMPLEMENT_DETAIL.md` 第 12 章選定 **14.9 orthographic camera**：原生程式原本的 pitch clamp ±0.58 rad 明顯限制專案要求的自由垂直檢視，而且可在不更動布料／絲襪 solver 的情況下單獨修正。

## 原始流程與數值判斷

`silk.html` 的 `positionCamera()` 將相機放在 yaw/pitch 球面位置，再 lookAt cameraFocus；原頁面的 orbit pitch 另受窄範圍限制，但本專案明確要求更自由的 pitch。native 的 `silk_renderer_build_look_at_matrix_lh()` 使用固定 world-up=(0,1,0)，其 right axis 由 world-up 與 forward 的叉積取得；視線精確垂直時該叉積退化。因此不採用 ±90°，而採 ±89.9°，保留 0.1° 的數值間隔。

原頁面在固定 camera orientation 的 orthographic projection 下，pointer ray 與 camera-facing plane 的交點位移等於 camera right/up basis 乘以每 pixel 的 orthographic world scale。native `silk_renderer_calculate_drag_target()` 已採這個解析式，並保留相同的 camera-depth offset；因此本次不為形式相似而改寫拖曳數學，也不更動 GPU solver。

## 實際修改

- `src/renderer.h`：定義 `SILK_RENDERER_MAX_PITCH_RADIANS`（1.5690509975 rad）並公開共用 pitch clamp。
- `src/renderer_pick.c`：實作 `silk_renderer_clamp_camera_pitch()`；有限值限制於 ±89.9°，NaN／Infinity 回到 0。pick、skirt drag 與 stocking drag basis 都使用相同 clamp。
- `src/renderer.c`：camera transform 與 camera pan 使用同一限制，並在 camera transform 寫回正規化後的 renderer pitch。
- `src/win32_app.c`：左鍵 orbit 不再限制於 ±0.58 rad；wheel distance 仍維持原有 [1,15]。
- `tests/renderer_pick_test.c`、`Makefile`：新增 pitch 邊界、非有限輸入、遠大 yaw 與 pick／drag camera vector 有限性測試，納入 `all`。
- `docs/IMPLEMENT_DETAIL.md`：更新相機控制、pick／drag 數學說明及第 12 章缺口判定。
- `docs/SILK_REF.md`：同步記錄 native pitch 極限與數值理由。
- 本文件依要求完整覆寫，不沿用或追加上一份報告內容。

## 驗證結果

GitHub Actions [Windows UCRT64 Make build #693](https://github.com/einekuhmachtmuh/silk/actions/runs/49582374924)（功能 commit `4736fdf216cd65eadc060684a3942acea202d100`）結論為 **success**：

1. pinned formatter 安裝成功。
2. Format and verify source style 成功，包含 `format_html.py --check`、clang-format dry-run、`bash -n scripts/build.sh` 與 `git diff --check`。
3. Build and package 成功，執行 workflow 指定的 `bash scripts/build.sh release`；`all` 因而建置並執行 `check-renderer-pick` 及既有測試。
4. Incremental shader compilation regression 成功。
5. Portable artifact upload 成功。

CI 的 formatting commit 僅把 `win32_app.c` 的 clamp function call 改成符合 formatter 的換行，沒有改變運算或控制邏輯。該 commit 為目前已核對的 branch head。

本工作容器沒有可用的 MinGW UCRT64 toolchain，且無法解析 GitHub 網域，因此未在本機執行 `scripts/build.sh`。本次亦未做實際 GPU adapter 上的 ±89.9° 畫面／操作驗收；CI 成功證明建置、測試與 package 流程通過，不等於已完成實機視覺驗收。

## 尚未完成與限制

- 精確 ±90° 視線刻意不支援；固定 world-up 的 look-at basis 在該點有數學奇異性。
- 第 12 章的 `14.7 reflex pose / body balance` 仍未實作。其變更會跨及 body mesh、CPU/GPU stocking particle state、collider rows、normals 與 buffer 同步；本次未將它與相機限制修正混成一個未經 state-transition 驗證的大型變更。
- 本次未改動 yaw 累積、camera pan 位移公式、drag depth offset、physics、shader ABI 或 render pass。
