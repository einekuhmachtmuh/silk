# 本輪工作報告：stocking radial／face regression source（2026-12-19）

## 1. 工作狀態與範圍

- Repository：`einekuhmachtmuh/silk`；branch：`native-d3d11-dev`。
- 本輪開始 HEAD：`36f7a1b6b8d0cc454110efbb964f62888984af78`。
- 已先閱讀 `docs/WORK_PROMPT.txt`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md)、前次工作報告／狀態，以及 `tests/compile.log`、`tests/debug.log`。
- 本輪依 Stage 3B／§13 的下一個驗收缺口，補充 radial／face collision 的數值 regression source。這是測試覆蓋切片，不是新增 solver production behavior，也不是 main-loop／renderer integration。
- 直接以本分支 `silk.html` 與 `SILK_REF.md` 的 source order、collider sampler、face samples 和現有 CPU solver 作依據；本輪沒有複製 `native-d3d11-foundation` 的 native implementation。

## 2. 程式修改

僅修改 `tests/math_test.c`，新增並接入 `silk_test_stocking_cpu_collision_regressions`：

1. **測試隔離與資源生命週期。**複製左右 stocking mesh descriptor，但為 current `positions` 各自配置 private buffers；左右 collider rows 另配置 private copies；contact hull 使用 shallow view，借用 scene 的 immutable／read-only hanging pointer，但使用測試自有的 zeroed radii／contact arrays。Patch 與所有 private allocations 均在 cleanup 路徑釋放。Fixture 不把合成資料寫回 scene-owned mesh、collider 或 hull storage。
2. **Own／peer radial padding。**Own collider 的固定半徑 fixture 檢查 +0.005；peer fixture 透過 +0.010 的輸出位置檢查 peer padding。
3. **Previous-direction re-sampling。**建立非均勻 angular profile：current -X 查詢 bin 32、previous +X 查詢 bin 96；當 current direction 已反轉時，預期重新依 previous direction 取樣，位置到達 +10.010，而不是使用 current-direction radius。
4. **退化方向。**分別測試 current radial distance 接近零但 previous direction 有效，以及 current／previous direction 都退化時的 deterministic -peer-side position fallback；該退化路徑的 radius lookup 仍使用 zero-vector bin 64，與 HTML 的先取樣、後套用 fallback direction 順序一致。
5. **五種 face sample。**分別隔離 AB、AC、AD、ABD、ACD 五個 source samples，檢查 sample correction 是否只施加到參與頂點，且四角的預期 x/z 均有 assertion。樣本座標經 source review 調整，避免其他 sample 同時進入碰撞半徑；參與頂點亦保持在 node projection 半徑之外，避免把 common face correction 與回合末 node projection 混為一談。
6. **順序、輪數與 early exit。**另設 AB 修正會改變同一輪後續 AC sample 的 fixture；固定結果檢查 source-order in-place semantics 及三輪上限。No-contact fixture 檢查未觸碰樣本時 corner positions 不變。
7. 將該測試呼叫加入 `silk_test_scene_geometry_owner`。既有 `silk_test_geometry_leg_colliders` 已覆核 height-row／angular interpolation，本輪沒有重複建立第二套 sampler 測試。

## 3. 遞迴影響檢查

- **Production scope：**沒有修改 `src/`、public headers、solver function signature、struct layout、ABI、build scripts、Makefile、main frame loop、Win32 input、renderer 或 HLSL。
- **Test call graph：**新增一個 helper，並由既有 `silk_test_scene_geometry_owner` 呼叫；沒有更改其他 test entry points。Fixture 只依賴已存在的 scene geometry、patch builder、collider owner、CPU reference step 與 skirt contact API。
- **Ownership：**current positions、collider row copies、contact radii／contact values 均由 fixture 配置及釋放；scene rest arrays 與 source topology 僅作讀取。Local hull 不呼叫 destroy，避免釋放借用的 scene hanging storage。
- **Failure cleanup：**assertion 失敗會跳至共同 cleanup；patch destroy 與 private allocations free 均執行。場景未初始化時，owner descriptors 先清零再走 cleanup。
- **Formatting：**新增 test helper 無超過 120 columns 的行，遵守本分支 tab／Allman formatting。
- **Foundation branch：**沒有將 foundation 的 solver／GPU implementation 移植進 dev；本輪只以 dev 自身現有 source contract 建立測試。

## 4. 文件同步

已更新：

- `docs/IMPLEMENT_PLAN.md`：Stage 3B／Stage 4 與 §13 regression coverage、未驗證狀態。
- `docs/IMPLEMENT_DETAIL.md`：§4.6／§4.7 的 CPU collision/contact coverage 與新 fixtures 說明。
- `docs/SILK_REF.md`：§12.2 native source quick index。
- `docs/WORK_STATUS.md`：目前完成／未完成項目、baseline log 校正、下一步與本輪恢復點。
- 本文件：完整取代前次 report，記錄本輪修改與限制。

沒有修改 `tests/compile.log` 或 `tests/debug.log`；兩者仍是使用者人工維護的既有 log。

## 5. 驗證結果與限制

**本輪沒有 build 或執行 math_test。**目前執行環境沒有目標 Windows／MSYS2 UCRT64 toolchain 與 D3D11.1 runtime，不能在此執行專案指定的 `./scripts/build.sh debug`、`./scripts/build.sh release`、shader build 或實機 runtime。查詢本輪 commit 的 GitHub push workflow runs 亦未取得任何 run。因此：

- 新增 assertions 目前只能標示為 **source implemented／not yet verified**。
- 不宣稱新增 test PASS，不宣稱本輪 Debug／Release build PASS，也不宣稱 runtime／visible deformation PASS。
- 原有人工 `tests/compile.log` 是較早的 baseline：Debug／Release math_test 各為 **2,818,258 assertions**，skirt diagnostic 35,719／35,719 hit、0 miss；這不包含本輪新 fixtures。
- 原有人工 `tests/debug.log` 記錄 **D3D11 Feature Level 11_1、306 frames、正常 shutdown**。CPU scopes 為 app.message_pump avg 1.0484 ms、renderer.static_geometry avg 15.7405 ms；這些是局部 CPU scope，並非 GPU time、完整 frame time 或 FPS，也不包含本輪 solver regression。
- 沒有索取或分析實機圖片；本輪工作是 CPU regression source，沒有視覺驗收依賴。

## 6. 後續順序

1. 在目標 MSYS2 UCRT64 先執行 `./scripts/build.sh debug`、`./scripts/build.sh release`，並確認兩種 build 的 `math_test` 實際結果。若 fixture 失敗，依失敗 assertion 回查 source sampler、projection 與 face correction 次序；不可沿用舊 log 的 PASS。
2. 通過 numerical regression 後，再實作 ordinary／rise strain、current normals／normal seams／joined rise normals 與 bounds refresh，並補對應 regression。
3. 其後才將 display clock／1/90 accumulator 接入 main loop，依每 substep `clear → stocking solver/contact deposit → skirt solver` 順序整合，全部 substeps 後再做 dynamic skirt render flush／hem-facing regeneration。
4. 再接 pose/reflex、dynamic stocking／skirt upload、current-state picking／bounds lifecycle；完成後才可進行可見形變及實機驗收。

**目前恢復點：**`native-d3d11-dev` 的本輪測試與文件已提交；最新測試 source 包含上述 fixtures，但尚待目標 UCRT64 編譯及執行。