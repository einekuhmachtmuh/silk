# Silk Native D3D11 — 最新工作報告（2026-12-20）

## 1. 本輪摘要

- Repository／branch：`einekuhmachtmuh/silk`／`native-d3d11-dev`。
- 本輪依 `docs/WORK_PROMPT.txt`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md` 與既有測試紀錄核對 source 狀態。
- 修正使用者回報的四個 math API implicit-declaration diagnostics：`src/renderer.c` 增加直接 include `src/silk_math.h`。
- 更新 IMPLEMENT_DETAIL、IMPLEMENT_PLAN、SILK_REF、WORK_STATUS 與本報告，使目前 body transform、picker／drag、skin／hosiery／yarn-shadow 與 GPU profiling 的真實狀態一致。
- 沒有修改任何 HLSL；沒有複製 native-d3d11-foundation 的 renderer／shader 實作。

## 2. 四個 C 編譯診斷

使用者提供的 diagnostics 分別在 `silk_renderer_update_yarn_shadow` 與 `silk_renderer_draw_frame` 中呼叫：

- `silk_math_body_transform_vector_to_local`
- `silk_math_normalize_vec3`
- `silk_math_body_transform_build_matrix`
- `silk_math_body_transform_compose_mvp`

Source audit 結果：

1. 四個函式均已有 `src/silk_math.h` prototypes，實作位於 `src/math.c`。
2. `src/renderer.c` 原本只直接 include `renderer.h`，沒有直接 include 提供上述宣告的 `silk_math.h`；renderer header 的 include chain 不保證暴露該 math API。
3. 修正是在 `#include "renderer.h"` 後加入 `#include "silk_math.h"`。沒有複製 prototype、額外宣告 extern、改動函式定義、數學公式、矩陣布局、constant-buffer ABI 或 resource ownership。
4. 靜態檢查確認 renderer.c 使用的 `silk_math_*` 名稱均可在 `silk_math.h` 找到宣告。

Source fix commit：`243886b7ac7f52057e401a3f9b63a6514c8efb7a`。  
目前 `src/renderer.c` blob：`af726bbe2ac47e40fbc11df890aa02fdc4b842ee`。

**驗證限制：**本輪環境沒有可用的 MSYS2 UCRT64／Windows SDK／D3D11.1 runtime／FXC 目標工具鏈，亦無法把 repository checkout 到可執行目標 build 的本機環境。因此沒有執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、shader checker、PE audit 或 D3D11 runtime。這項 source-level 修正尚未由目標 compiler 證明四個 diagnostics 已消失。使用者貼出的錯誤不是新的 compile.log；本輪沒有偽造或更新 `tests/compile.log`／`tests/debug.log`。

## 3. 目前 body transform 與 renderer source 狀態

§29 的 body-group rigid transform 已 source-integrated：

- `SilkBodyTransform` 是 Z rotation + world-X translation 的 rigid transform，沒有 scale／shear。
- `silk_main_update_body_transform` 在 fixed-step batch、post-substep derived data 與 dynamic VB upload 後、renderer draw 前更新 transform；公式結合 pull-swing offset、reflex balance 與 elapsed breathing term。
- CPU geometry／solver／collider／patch topology 持續由 body-local coordinates 擁有，不把 authoritative simulation state 搬到 world space。
- Pointer ray 先在 world space 建立，再 inverse-transform 成 body-local ray 與 CPU geometry 相交；pick position 保留 body-local。
- Drag anchor／camera-facing plane 保持 world space；drag target inverse-transform 回 body-local solver space。
- Body-owned meshes 共用 body-composed MVP；Solid／Skin shading normals 轉成 world-lighting frame；HOSIERY view／light directions inverse-transform 到 local。
- Yarn-shadow caster／receiver／projection 保持 body-local；world light direction inverse-transform 後以 HTML squared-direction threshold 0.000018 與 stocking geometry version 決定 dirty refresh。Body translation 不改變 local shadow projection。
- C/HLSL constant-buffer contract：Solid 144 bytes、Skin 224 bytes，C assertions／HLSL row_major source 已整合；新 body-transform regression 仍待目標平台執行。

Renderer source 已包含 opaque depth-owner／skin draw、skin WIC photo／dermis／grain map、per-leg 1024×1024 intact-yarn coverage/depth caster 與 skin-side weighted 3×3 PCF；hosiery 使用 far／near leg order、Cull Front／Cull Back 兩 passes、alpha blend、LESS_EQUAL、depth-write disabled。白色 diagnostic clear 仍保留。Body／inner garment／briefs／skirt／waistband 等非 skin／hosiery material 尚使用 `solid.hlsl` diagnostic shading；skirt wool／pile material 未移植。

以上是 source status，不是 target runtime PASS。Stage 3A／3B／4 尚未完成驗收。

## 4. HLSL 侵略性優化決策

**本輪不進行侵略性 HLSL 優化。**

- `tests/shader_checker.c` 已使用 `D3DCOMPILE_OPTIMIZATION_LEVEL3`（/O3）。Microsoft Learn《D3DCOMPILE Constants》說明這是 compiler 最高優化等級；該設定不等於特定 GPU 上 DXBC 已最優，也不證明 runtime shader cost 已下降。
- `skin.hlsl` 有多張 skin texture samples、derivative-based slopes 與 weighted 3×3 yarn-shadow PCF；`hosiery.hlsl` 有 knit/noise、`ddx`／`ddy`／`fwidth` footprint filtering、tangent-frame 與 anisotropic reflection。它們可以列為 profiling 候選，不能在沒有 GPU timing 前當成瓶頸。
- 現有 renderer／debug source 尚無 D3D11 timestamp/disjoint query ring。人工 log 是 CPU QPC scopes，不能區分 skin／hosiery／shadow GPU pass cost。
- Microsoft Learn《D3D11_QUERY enumeration》指出 timestamp 差值應位於 timestamp-disjoint query 範圍內，disjoint result 提供 timestamp 可靠性與換算頻率；因此後續應先加入非阻塞 query ring，避免同步 readback／flush。
- 直接減少 PCF taps、材質取樣、把 derivative filtering 移出 pixel shader 或合併 material paths，可能改變 minification、yarn silhouette、shadow contact、normal footprint 與透明結果。這些是 semantic change，除非有像素／畫面回歸測試，不能視為無損優化。
- 早期優化會把目前未驗證的 C include／body transform／constant-buffer ABI／shader output 差異混入一個 slice，增加回歸定位成本。先完成 target build／tests／runtime acceptance，再做 GPU per-pass measurement；一次只選一個小範圍候選，以 pixel output、CPU submission、GPU time、memory 與 end-to-end frame pacing 決定採納或回退。

Microsoft references:
- Microsoft Learn, “D3DCOMPILE Constants”: https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcompile-constants （頁面標示 last updated 2022-02-13）。
- Microsoft Learn, “D3D11_QUERY enumeration (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_query （頁面標示 last updated 2022-07-27）。

## 5. 舊測試紀錄的適用範圍

最新人工紀錄仍是 source snapshot `71882b2c2cc5d6fa6cd7e4402852aabb32e870bd`：

- `tests/compile.log`：Debug／Release builds；math/profile/geometry/skirt tests 各有 3,258,511 assertions；jobs tests pass；solid／hosiery／hosiery-shadow／skin 的 SM5.0 VS／PS shader compile；package／PE audit pass。這個 snapshot 早於 body transform integration 與本輪 include fix。
- `tests/debug.log`：887 frames、3 background workers plus caller、D3D Feature Level 11_1。CPU scope averages 包含 `simulation.fixed_step_batch` 50.2063 ms、`skirt.render_flush` 20.9772 ms、`skirt.fixed_step` 6.9133 ms、`skirt.fixed.collision_projection` 0.4576 ms、`stocking.derived_data` 10.0797 ms、`renderer.diagnostic_pass` 0.4558 ms。
- Scopes 有巢狀關係，不可相加；這些是 CPU QPC timings，不是 GPU time、完整 frame time 或 dropped-frame counter。該 log 沒有 Release timing。
- 這些紀錄可作為歷史 baseline，不能證明本輪 include fix、body transform／CB ABI 或新增 regression 已通過。使用者本輪沒有提供新 log；本輪不新增虛構結果。

## 6. 文件已同步

本輪已更新：

- `docs/IMPLEMENT_DETAIL.md`：§4.1／§8.2.3 的 settling re-grab 與 world/body-local mapping；§7.9 yarn-shadow local-light／dirty condition；§8.2.6 body transform、skin／hosiery／shadow pass；§8.2.7 移除不存在的 query-profiler shutdown 描述。
- `docs/IMPLEMENT_PLAN.md`：§10 interaction／stage status；§12.1 runtime flow 和 post-upload body-transform execution order；GPU timestamp/disjoint query 未實作狀態；新增 §30 optimization gate。
- `docs/SILK_REF.md`：§14.9 更新現行 region routing、captured-hit re-grab、body transform、skin／transparent hosiery source status。
- `docs/WORK_STATUS.md`：新增 §30，紀錄 compiler root cause、source change、測試限制與 HLSL decision。
- 本檔 `docs/LAST_WORK_REPORT.md`：整份以本輪狀態覆寫。

## 7. 下一個必要工作與 gate

1. 在目標 MSYS2 UCRT64 環境執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`；保留真實 compiler output 與新 compile.log。
2. 確認 `silk_math.h` direct dependency 修正及 body-transform Solid／Skin cbuffer offsets／sizes；若出現新 diagnostics，逐一依實際 prototypes／headers 修正，不用複製宣告掩蓋錯誤。
3. 重新執行 SM5.0 shader checker、package／PE audit；再於 FL 11_1 runtime 驗證 transform-aware picking／drag、camera non-regression、兩腿 lighting、yarn-shadow threshold refresh、透明 blend／depth state、sRGB output 與 D3D11 debug layer。
4. 完成上述驗收後，凍結相同 scene／camera／resolution／操作軌跡 baseline，加入非阻塞 D3D11 timestamp/disjoint ring；先量測各 draw/shadow pass，再決定是否做局部 HLSL optimization。
5. 目前不開始 skirt wool material、更多 solver parallelization、GPU solver migration 或 shader rewrite，避免在 current source 未 build/test/runtime verified 前擴大變更面。

