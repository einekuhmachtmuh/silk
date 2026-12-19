# 本輪工作報告：CPU stocking contact producer（2026-12-19）

## 1. 工作狀態

本輪從 native-d3d11-dev 的 fa015a1ed3cbed222e92b8a142a27efaa04dee8c 開始。先讀取 docs/WORK_PROMPT.txt、工作報告／狀態、tests/debug.log、tests/compile.log，再依 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF 及 silk.html 對照來源順序。

本輪完成的是 **CPU stocking-to-skirt contact producer**，不是 runtime fixed-step integration，也不是可見布料形變。

## 2. 程式修改

### 2.1 src/stocking.h

silk_stocking_step_cpu_reference 新增 struct SilkSkirtCollisionHull *contact_hull 參數。這是 caller-owned mutable input；使用 forward declaration，避免 public stocking header 依賴 skirt implementation header。API contract 明定 caller 每個 fixed substep 先清除 contact field，solver 不清除、不擁有 hull。

### 2.2 src/stocking.c

- 新增 contact-hull validation：檢查 owner initialized、radii／hanging／contact pointers、sample count 及 finite center_z；在 solver 修改 patch state 前拒絕無效 hull。
- ordinary patch 完成 integration、own／peer radial projection、face correction、collision reconciliation 及 U-seam synchronization 後，對 current patch nodes 中 y>2.54 的位置呼叫 silk_skirt_deposit_collision_contact。
- rise patch 完成 canonical representative integration、lower-rise collision、velocity reconciliation、exact chart-copy fan-out 後，僅從每個 canonical representative deposit 一次，避免 copies 重複貢獻。
- Deposit 位於 release age 更新及 >0.98 s park 之前；最後一個 settling substep 仍會留下 contact field。沿用 skirt API 的 max accumulation，不改成 additive force。
- solver 不新增 heap allocation、不改 mesh／patch owner 結構；skirt.h 僅由 implementation include。

### 2.3 tests/math_test.c

- 更新六個 silk_stocking_step_cpu_reference call sites，新增 contact-hull argument。
- 使用 shallow hull view：借用 scene hull 的 hanging array，並以測試本地 zero-radius／contact arrays 確保 ordinary／rise patch 中 y>2.54 節點可確定觸發 deposit；沒有改寫 scene-owned hull。
- ordinary／rise 各有 deposit-nonempty assertion；每次 1/90 s step 前先 clear contact field，並新增 null contact hull prevalidation assertion。
- 這些測試是新／更新的 regression source，尚未在本輪執行。

## 3. 來源語意與順序

依 silk.html 的 physics(dt) 及 SILK_REF 對應段落：碰撞修正及普通 U seam／rise stitch copies 同步完成後，對 y>2.54 的活動 patch nodes 作 contact deposit；contact 使用 max accumulation；release patch 在 deposit 後才遞增 age，超過約 0.98 s 才 park。本輪保留此順序，未複製 foundation branch 的大段 solver code。

Caller 仍需在每個 fixed substep 排列：
silk_skirt_clear_collision_contact → silk_stocking_step_cpu_reference（其中 deposit）→ silk_skirt_step_cpu_reference。
此序列尚未在 main frame loop 實作。

## 4. 文件

更新：
- docs/IMPLEMENT_DETAIL.md：§§4.6、4.11、5.4。
- docs/IMPLEMENT_PLAN.md：Stage 3B／Stage 4。
- docs/SILK_REF.md：§12.2 native code quick index。
- docs/WORK_STATUS.md：最新 baseline、未完成項目、恢復點與本輪狀態。
- docs/LAST_WORK_REPORT.md：本文件。

未修改 tests/compile.log、tests/debug.log，因其為使用者人工維護的 log；也未修改 HLSL、Makefile、build scripts、scene builder、main loop 或 renderer。

## 5. 遞迴影響檢查

- **Call sites：**已核對六個 solver consumers，均在 tests/math_test.c 並全部更新。src/main.c 尚未呼叫此 solver；沒有遺漏的 runtime caller。
- **Header／dependency：**forward-declared tagged SilkSkirtCollisionHull；implementation include skirt.h。沒有形成 header include cycle。
- **Ownership／lifetime：**contact hull 為 borrowed mutable object；caller／scene 必須確保其 arrays 至少存活至 solver 返回。solver 不 free、不 shallow-copy、不 clear hull。
- **Mutation order：**ordinary contact 讀取 face/radial corrections 與 U seam 後的 current node positions；rise contact 讀 canonical representative positions，chart copies 不重複 deposit。所有 deposits 在 release park 前發生。
- **Failure behavior：**invalid hull 於 solver state 修改前拒絕。若 deposit 在運算中途因資料異常失敗，先前完成的 mesh／contact writes 不 rollback；此 solver 原有 non-transaction semantics 未改變。
- **Build graph／ABI：**沒有改 struct layout、source list、shader ABI 或 package。C function signature 改變；已知所有 consumers 更新。仍需目標 UCRT64 全量 rebuild。
- **Scope：**沒有改 HLSL、GPU resources、camera、picker、pointer lifecycle 或 renderer；沒有需要實機圖片判斷的工作。

## 6. 驗證狀態與限制

本輪開始前，使用者最新人工 tests/compile.log 記錄 Debug／Release 各通過 2,818,066 assertions；tests/debug.log 記錄 D3D11 Feature Level 11_1、455 frames 與正常 shutdown。這些 log 都早於本輪修改，**不代表本輪新增 contact producer／regression 已通過**。

本輪沒有 MSYS2 UCRT64／Windows D3D11.1 執行環境，故未執行 ./scripts/build.sh debug、./scripts/build.sh release、math_test 或 runtime。沒有更新人工 logs，也沒有索取／分析實機圖片。不得將本輪標示為 build PASS、test PASS 或 visible deformation PASS。

## 7. 下一步

1. 在目標 UCRT64 執行 Debug／Release build，修正編譯或 regression failure。
2. 補 radial／face collision numerical fixtures（own／peer padding、previous-direction fallback、height／angular interpolation、五個 face samples、三輪收斂與 early exit）。
3. 實作 strain、current normals／seams／joined rise normals 與 bounds。
4. 接 main display clock／1/90 accumulator，按 clear → stocking solver/contact deposit → skirt solver → post-substep flush 的順序完成 runtime integration，再進行 visual acceptance。
