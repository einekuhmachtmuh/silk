# Native D3D11 專案工作狀態

更新日期：2026-12-19  
目標 branch：native-d3d11-dev  
行為基準：本 branch 的 silk.html；函式／數學索引：docs/SILK_REF.md。本檔保留目前實作與驗證狀態；完整規格及研究分別維護於 IMPLEMENT_PLAN、IMPLEMENT_DETAIL 與 HOSIERY_DENIER_AND_RENDERING。

## 目前已落地

- **CPU geometry／scene owners：**profile／lookup、cropped torso yoke／abdomen、左右 leg skin／hosiery rest charts、canonical rise stitch graph、pelvic saddle、briefs、skirt collision hull／rest geometry／CPU simulation、waistband／hem-facing rest meshes、雙腿 radial colliders。由 caller-thread serial SilkSceneGeometry aggregate 管理、validation 及 reverse destruction。
- **Static diagnostic renderer：**11 組 immutable rest-mesh VB／IB，使用 build-time D3DCompile 產生的 solid.hlsl VS／PS CSO，opaque/no-blend、depth-write enabled、white diagnostic background。這不是正式透明 hosiery/material renderer。
- **Camera rotation／pan：**src/camera.h、src/camera.c 提供 SilkCamera、unit quaternion orientation、world-up yaw、camera-local-right pitch、right/up/forward basis、orthographic MVP 與 right/up pan。Renderer 每 frame 使用同一份 camera state。Win32 已接左鍵 nearest-hit gate（只有 NONE 才 orbit）、右鍵拖曳 pan、mouse-capture／capture-loss／cancel／focus-loss／application-deactivation cleanup、context-menu suppression 與 Escape close。
- **Camera wheel zoom：**`overview_height`、`zoom_factor`（1–8）及 `silk_camera_zoom_at` 已接入 `WM_MOUSEWHEEL`；以游標下、穿過 camera focus 的 view-plane point 作 anchor，zoom 不改變 orientation 或 eye-focus distance=7，pan 的 H/P 與 MVP 使用 zoom 後的 view height。這是 WORK_PROMPT 對 HTML scene-hit zoom anchor 的明確專案覆寫；static picker 不參與 zoom anchor。**實機驗收 PASS（依使用者 2026-12-18 確認）：**wheel up/down、倍率 1–8、游標 anchor、zoom 後 pan、viewport resize、pointer 在非 client 區域時的處理；後續工作只需維持此行為，不重做驗收。
- **Static nearest-hit picker：**`src/renderer_pick.h`／`.c` 以相同 orthographic camera／zoom span 建立 ray，逐 triangle 掃描 renderer 繪製的 11 組 rest meshes，回傳 nearest `NONE`／`BLOCKED`／`STOCKING` 與 triangle、barycentric、UV、position、normal。左鍵只有 no-hit 才 orbit；前景 surface 阻擋；hosiery hit 暫不拖拉。這是 unaccelerated rest-pose reference，不支援 deformed positions。
- **Skirt fitted-pleat correction（數學修正已由最新人工 regression 覆蓋，但視覺問題仍在）：**`silk_skirt_sample_fitted_pleat_internal` 使用 HTML 相同的 `(sample + 0.109) / 0.144` 正規化。`tests/compile.log` 的 2,705,143 assertions 已涵蓋這項前一輪修正；但其效果在 `v=1` 時為零（`pleating(1)=0`、`drop=0`），所以不能解釋或修復 waistband cut edge 的兩處穿出。該修正保留，不回退。
- **Ordinary leg-patch topology builder（本輪新增 source）：**`src/stocking.h`／`src/stocking.c` 提供 `silk_stocking_build_leg_patch`，驗證 picker triangle/barycentric/UV/position 後，依 SILK_REF §14.7.2 建立 static ordinary patch 的 node weights、seam-wrapped neighbors、saddle-cut exclusion、contact-face offsets 與 anchor float offset。patch arrays 自有、transactional build／destroy；僅接受 `0.02 <= y <= 2.72`；低端 ankle hit 忽略，高端 rise hit 被拒絕。此 builder 尚未由 Win32/app 呼叫，也不含 deformed positions、rise patch、drag plane 或 solver。
- **最新人工 build log（本輪 renderer／seam regression 修改前）：**`tests/compile.log` 記錄 Debug／Release 各 2,705,143 assertions PASS、UCRT64 build、D3DCompile VS／PS SM5.0 CSO、package 與 PE import audit；正式 app 無 D3DCompiler／MSYS2／MinGW runtime imports，checker 不進 package。此 log 已包含 `foldDepth` normalization regression，但早於本輪 renderer draw-order 修正及新 seam tests，不能替目前 source 背書。
- **最新人工 hardware log（本輪 renderer 修改前）：**`tests/debug.log` 記錄 D3D11 Feature Level 11_1、4,774 frames、兩項 CPU metrics 與正常 renderer／CPU scene shutdown。`renderer.static_geometry` mean 16.4862 ms 包含 draw submission／Present，是局部 CPU scope，不是 GPU time、完整 frame time 或 FPS。該 log 早於本輪 renderer draw-order 修改。
- **裙腰／褲襪交界問題（2026-12-19，仍未解決）：**實際接口是 `SilkSkirtRestGeometry.render_mesh` row 36 與 `waistband_mesh` row 0。HTML 與 C 均直接以 skirt 最後一列建立 waistband row 0，因此逐點相等只是共享邊的 construction invariant；foldDepth normalization 在 `v=1` 時 `pleating=0`、`drop=0`，對 cut edge 沒有作用；renderer 順序 skirt → hem-facing → waistband 雖符合 HTML opaque order，使用者回報畫面未變。前次 clearance 只查離散 polar collision hull，未直接查來源 triangles。**本輪已在 `tests/math_test.c` 加入獨立 radial triangle 診斷**：對 577 個 skirt seam vertices 及 576 個 seam segment midpoints（共 1,153 samples），沿水平徑向射線直接檢查 torso yoke／abdomen、左右 leg skin、pelvic saddle、briefs 與左右 hosiery 八組原始 indexed triangles；包含 two-sided Möller–Trumbore 及水平共面 triangle 的 x/z edge fallback。輸出 hits／misses、候選 triangles、最小 clearance、最大 penetration、hull underestimate、mesh／triangle index 與 seam column／segment fraction。另加入 ray hit／miss／parallel／coplanar fixtures。**這些 source changes 尚未在目標 UCRT64 build／run；沒有新數值或 assertion PASS，現有人工 logs 不覆蓋本輪修改。**使用者回報本輪畫面與前次相同；新截圖／log 未提交。未修改 skirt／hull geometry，狀態維持未修復。

## 目前尚未完成

- **相機左鍵仍是診斷切片：**static rest-mesh nearest-hit 與 ordinary leg-patch topology builder 已實作，但 builder 尚未接至 Win32/app。仍無 deformed-position picking、BVH/refit、rise patch、drag plane／target、stocking dynamic solver、contact producer 或 release settling。
- Wheel zoom 暫以通過 camera focus 的 view plane 錨定，這是 WORK_PROMPT 的專案覆寫，不是 HTML scene-hit anchor。相機六項實機操作已由使用者驗收 PASS，未來只維持相容；picker 仍是逐 triangle static rest-pose scan，尚無 benchmark。最新人工 `compile.log`／`debug.log` 早於本輪 triangle-ray 診斷，不能視為本輪測試結果。
- 尚非完整 full-body skin；pose/reflex runtime、display/fixed-step loop、stocking contact producer、同 substep skirt coupling、dynamic skirt render flush／hem-facing regeneration 未接通。
- Renderer 未上傳 UV／rest wale／stretch／dynamic positions；尚無 HTML-faithful skin／hosiery／skirt shaders、textures、正式 C/HLSL material ABI／reflection manifest、transparent hosiery blend、far/near leg ordering、per-leg back/front passes、intact-yarn shadow、hem／waistband material passes。
- 尚無可支持黑色 120D 褲襪精確 IOR、DPF、fibre diameter、roughness、孔隙率或 transmission 的直接量測；不得把醫療壓力襪、一般 knitted textile 或其他 denier 數值直接外插。

## 材料研究決策

- 固定需求仍是黑色 120D、elastic 65、HTML 預設短裙。HTML 的 0.246 + 0.0060 × 120 = 0.966 是 source shader visual heuristic，不是實測 coverage／opacity／transmission。
- Denier 是 yarn linear density；120D = 13.333 tex = 133.333 dtex = **1.333333×10⁻⁵ kg/m**。保留 declared_yarn_denier=120 作產品／供應鏈標籤；yarn-level physics 使用 yarn_linear_density_kg_per_m，shell／patch physics 另需 kg/m² 面密度及針織幾何，不能由 120D 單獨推算。
- Morooka et al. (1998) 的褲襪腿部圓筒線圈幾何模型指出 loop geometry 依腿部半徑、yarn diameter、course／wale、covered height 與 course yarn length 等量變化；Cherradi et al. (2022) 示範以實驗紗線力學與 loop geometry 建立 nonlinear 3D beam knit model，並以 tensile test 驗證。Ishizawa et al. (2004) 研究 pantyhose single-covered yarn，指出 covering level 會影響 sheerness，並以 knee-to-ankle lightness-difference mean／standard deviation 評估視覺印象。以上研究支持保留 yarn construction／covering level、針織幾何及獨立光學量測，不提供本專案黑色 120D 的 IOR、F0、roughness 或 transmission 常數。
- ISO 1144:2016 是 Tex System 官方線密度換算標準，ISO 公開頁面記載 2021 review 後確認仍為 current。
- Laplanche et al. (2014) 是五款黑色 class II compression stockings 的反射色度方法；T_v=L_b*/L_w* 不是 spectral transmittance／BTDF／porosity／shader alpha。Lozo et al. (2022) 的 120 dtex=108D，不能誤當本專案 120D=133.333dtex。文獻外推限制、期刊審查資訊及引用 URL 已列入 HOSIERY_DENIER_AND_RENDERING.md §§6.10–6.13、Phase 1 與 References [22]–[27]。
- **HOSIERY_DENIER_AND_RENDERING.md 完整性覆核：**本次重新讀取該檔，檔案存在且結尾、章節與 References [22]–[27] 均連貫，未見截斷或未完成段落；本次不需重寫該文件。Denier／紡織參數與渲染光學量的限制仍依該檔。

## 後續工作順序

1. 在目標 UCRT64 主機執行 `./scripts/build.sh debug` 與 `./scripts/build.sh release`，先取得新 triangle-ray regression 的輸出：確認 1,153 samples、misses、minimum clearance、maximum penetration、hull underestimate 及 mesh／triangle 定位；記錄新的 `tests/compile.log`。若數值顯示幾何無穿透而畫面仍有縫隙，再檢查 opaque draw／raster coverage；若數值確認局部穿透或 hull 低估，再依具體 triangle／column 修正 source geometry 或 collision hull。只有在數值診斷仍不能決定實際顯示問題時，才依 IMPLEMENT_DETAIL §10.1 索取對應實機截圖。
2. 問題實機確認 PASS 後，才恢復 Stage 3B／4 工作：將普通 leg-patch builder 接入 app/input owner，建立固定 drag plane／target 與 release state；繼而按 canonical rise graph 實作獨立 rise patch。維持已驗收 camera controls。
3. 建立 deformed-position picking，與逐 triangle rest/reference path 比較 hit distance、surface、triangle、barycentric；再評估 BVH/refit。
4. 接入 CPU stocking solver、pose/reflex、fixed-step stocking contact → skirt transaction 與 dynamic skirt render flush。
5. 依 silk.html baseline 建立正式 hosiery vertex/resource ABI、transparent blend／depth-write、far/near per-leg order、back/front passes、intact-yarn shadow 及 skin/skirt materials；以實物紗線 COA、幾何、力學與光學量測校準物理／渲染值。
6. 任何 shader optimization 先遵守 docs/D3D_11_1_OPT_GUIDE；沒有 pass/state 等價性與效能證據前，不將候選近似標為已採納。

## 不可變更的工作限制

- 黑色 120D、elastic 65、default skirt；no hand/glove、no tears/holes/repair；保留完整 hosiery coverage 與 garment/skin contact。
- 白色 diagnostic clear color 暫時保留，移除時機由使用者決定；它不能作透明材質校準背景。
- Build 唯一入口 scripts/build.sh；UCRT64／D3D11.1 FL 11_1；runtime 不讀 HLSL source，正式 app 不連結 D3DCompiler，不匯入 MSYS2 runtime。
- 人工 logs 的結果只適用於其實際涵蓋的 source／tests；後續 source/test 變更不可沿用舊 PASS。
- 既有程式修改須遞迴檢查 consumer、ownership、ABI、cleanup、build graph 與文件。foundation branch 僅供比較，先按本專案 scope、HTML 語意與本分支規格過濾，禁止大段照抄。
