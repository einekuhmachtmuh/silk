# LAST WORK REPORT

日期：2026-12-19
分支：native-d3d11-dev
本輪起始 HEAD：10ed9e1e7994c1cfcf9084f880beeb341fea735a

## 1. 任務與現有證據

本輪依 `docs/WORK_PROMPT.txt`，重新閱讀工作狀態、上次報告、人工 `tests/compile.log`／`tests/debug.log`，並依 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、命名與 Markdown 規則進行修改。以本分支 C source／silk.html contract 為依據；沒有從 `native-d3d11-foundation` 大段複製 native source。

使用者回報的修改前實機狀況：Debug 與 Release 均已能看見絲襪拉扯推擠 skirt solver；絲襪拉起時兩者的 frame rate 均明顯下降。這項觀察只用來定位工作目標，並非本輪 binary 的效能數據。

本輪前最新人工 logs：
- `tests/compile.log`：UCRT64 Debug／Release build 均完成；math_test 各 3,090,544 assertions；skirt rows 30–36 共 35,719 samples、35,719 hits、0 misses、min clearance 0.00567703593、max penetration 0、max hull underestimate 0。正式 app PE import audit 無 D3DCompiler runtime dependency、無 MSYS2／MinGW runtime DLL imports。
- `tests/debug.log`：D3D11 Feature Level 11_1，四輪 stocking drag/release settling，shutdown frames=633；`app.message_pump` avg 1.9021 ms，`renderer.diagnostic_pass` avg 0.5754 ms。Renderer scope 含 draw submission／Present，不是 GPU time 或 FPS；該 log 只有兩個 CPU metrics，未量測 stocking/skirt solver phases。
- 上述 logs SHA：compile `2692674faa136b33a675a7b61e9e16a4bfc1e6f2`；debug `9fc66e6bd0e5489cd8aebccb068f9ec238b9764c`。它們均早於本輪 source 修改。

## 2. CPU source optimization candidates

### Collider broadphase

- `src/geometry.h` 新增 `SilkLegColliderBroadphase`；`src/geometry.c` 新增 `silk_geometry_sample_leg_collider_broadphase`。
- 抽出共用 height-row interpolation helper。完整 angular sampler 與 height-only API 使用同一 stance-height subtraction、row clamp、row pair／fraction。
- `src/stocking.c` 的 radial projection 先取得 interpolated center／conservative row bound。距離大於 bound 時直接 no-op，省略 angular `atan2` 及 radial interpolation；只有可能接觸的 candidate 才走原本 exact sample。
- Own／peer padding、previous-direction fallback、degenerate fallback、projection、face correction 的 sample order、三輪上限及 U seam sync 未改。

### Skirt collision broadphase

- `SilkSkirtCollisionHull` 新增每 row 的 `base_row_max_radius` 與 `row_max_radius`。
- Build 時由該 row 的 base collision radii 建立 maxima；contact stencil max deposit 擴張 target row current maximum；clear contact 同時將 current maximum 恢復 base，destroy／failed build／empty／usable owner checks 均涵蓋新欄位。
- `silk_skirt_simulation_collide_node` 使用兩個相鄰 y rows 的最大 support radius 加相同 effective padding，先作 squared-radius conservative rejection。Bilinear angular／height interpolation 是 convex combination，故不會超過相鄰兩列的最大值；potential hit 仍走原始 exact angular sampling 與 radial projection。
- `src/scene.c` 對 row maxima 做 finite 與重算一致性檢查，並對空 owner、初始化與 destroy paths 做遞迴更新。

### PBD immutable edge factors

- `SilkSkirtSimulation` 新增 owner-owned `double *edge_constraint_factors`。
- 每條 link 建立時預先計算 stiffness／mobility sum；兩端 mobility 同為零時 factor 為零。原始 edge stiffness 保留。
- Runtime 三輪 PBD 直接讀 immutable factor，避免每輪重複載入 mobility pair、addition 和 division。
- 保留 link insertion order、even-forward／odd-reverse traversal、serial in-place endpoint updates、三輪後 node collision 與 substep ordering。只有 division 移至 initialization，浮點 grouping 略有變化，故仍需目標平台逐步數值比較。
- Scene validation 與 tests 均檢查 factor finite、non-negative、與 source stiffness/mobility 計算一致；failed/destroy owner check 亦更新。

### CPU profiling scopes

`src/main.c` 新增 Debug-only CPU timings：
`simulation.fixed_step_batch`、`stocking.fixed_step`、`skirt.fixed_step`、`skirt.contact_clear`、`stocking.derived_data`、`skirt.render_flush`、`skirt.render_upload`、`stocking.render_upload`。Release macros 為 no-op。Batch 與 nested scopes 不應相加；下一次相同 lift trajectory 的 Debug log 用來辨認 CPU phase。這是新增量測工具，不是量測結果。

## 3. Material／未實作功能隔離

本輪僅修改 CPU geometry、stocking collision、skirt collision/PBD、scene validation、main loop timing 與 regression tests。未修改任何 HLSL／CSO、shader ABI、renderer material input、texture／alpha／transparency state、stocking render attributes、未實作的 hosiery material CPU bindings、camera/input、white diagnostic clear 或 build scripts。

Row maxima 與 edge factors 是 private simulation caches；不得在後續材質實作中把它們當成 yarn／stretch／coverage／transparency data source，也不應為了本輪優化把 material CPU setup 接到這些 caches。未來 material／shader data owner 應依其自身規格建立，且不得改變本輪 fixed-step physics ownership。

## 4. 遞迴影響檢查

已核對：
- Geometry height-row extraction、collider exact sampler、broadphase invalid-input preservation。
- Stocking radial projection 的 own／peer 路徑、previous-direction fallback 與 face correction caller。
- Skirt hull build／contact deposit／clear／sample／usable／empty／destroy／failed-allocation path。
- Skirt PBD initialization、edge allocation overflow guard、link construction、三輪 hot loop、simulation valid／empty／destroy。
- Scene empty-owner、hull maximum re-computation、simulation factor integrity、scene destruction order。
- Main fixed substep contact clear → stocking step/deposit → skirt step 次序、substep accumulator、post-substep derived-data、render flush／upload 位置；只加入 scopes，沒有移動工作順序。
- Regression source 對 height-only broadphase、hull maxima lifecycle、edge factor、failure/destroy fields 的覆核。
- Plan／Detail／SILK_REF quick index／WORK_STATUS 均已補上 candidate、驗收門檻及 feature boundary。

沒有修改人工 `tests/compile.log`／`tests/debug.log`；沒有修改 renderer、HLSL、CSO、shader checker、Makefile、scripts/build.sh。

## 5. 驗證與限制

**本輪新增 source 尚未執行目標 build／test／runtime。**本環境只能建立 GitHub source objects；無法在使用者的 MSYS2 UCRT64／Windows D3D11.1 實機執行 `scripts/build.sh`、math_test 或取得新 binary 的 timing／視覺結果。Repository 沒有可用 workflow 可代替目標環境驗證。因此：
- 新 source 是否可編譯：未驗證。
- 新 regression 是否 PASS：未驗證。
- Conservative broadphase／PBD factor 對目標場景的實際數值差異：未驗證。
- 新版 Debug／Release 視覺是否與既有相同：未驗證。
- Lift frame-time 是否改善以及改善幅度：未驗證。

既有 compile/debug log 只能當修改前 reference，不可沿用為本輪 PASS。新增 Debug timing scopes 要由本輪 build 的 binary 重跑同一 lift trajectory 才有資料；renderer.diagnostic_pass 不能當成 GPU time 或完整 FPS。

## 6. 文件更新

- `docs/IMPLEMENT_PLAN.md`：列入 CPU pull-path candidates、measurement requirement 與 material/shader isolation。
- `docs/IMPLEMENT_DETAIL.md`：更新 height-only collider API、stocking broadphase、hull row maxima lifecycle／保守性、PBD factor owner／rounding、Debug timing scopes。
- `docs/SILK_REF.md`：增加 §14.17 source quick index 與驗收限制。
- `docs/WORK_STATUS.md`：更新實機回報、code changes、baseline logs、未驗證狀態與恢復點。
- 本報告完整覆寫。

## 7. 下一步

先在目標 UCRT64 執行 Debug／Release build 與 math_test；修正所有 warnings/errors/regression failures。其後以相同 lift trajectory 取得 Debug phase timing，並做 Debug／Release 實機視覺與效能比較。只有 profiling 證明 CPU phase bottleneck 及 regression 通過後才採納效能結論；此 gate 完成前不進入 HLSL／shader optimization 或 material／alpha／transparency CPU plumbing。
