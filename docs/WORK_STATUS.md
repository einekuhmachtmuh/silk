# Native D3D11 專案工作狀態

更新日期：2026-12-18  
目標 branch：native-d3d11-dev  
行為基準：本 branch 的 silk.html；函式／數學索引：docs/SILK_REF.md。本檔保留目前實作與驗證狀態；完整規格及研究分別維護於 IMPLEMENT_PLAN、IMPLEMENT_DETAIL 與 HOSIERY_DENIER_AND_RENDERING。

## 目前已落地

- **CPU geometry／scene owners：**profile／lookup、cropped torso yoke／abdomen、左右 leg skin／hosiery rest charts、canonical rise stitch graph、pelvic saddle、briefs、skirt collision hull／rest geometry／CPU simulation、waistband／hem-facing rest meshes、雙腿 radial colliders。由 caller-thread serial SilkSceneGeometry aggregate 管理、validation 及 reverse destruction。
- **Static diagnostic renderer：**11 組 immutable rest-mesh VB／IB，使用 build-time D3DCompile 產生的 solid.hlsl VS／PS CSO，opaque/no-blend、depth-write enabled、white diagnostic background。這不是正式透明 hosiery/material renderer。
- **Camera subsystem（本輪新增）：**src/camera.h、src/camera.c 提供 SilkCamera、unit quaternion orientation、world-up yaw、camera-local-right pitch、right/up/forward basis、orthographic MVP 與 right/up pan。pitch 不 clamp。Renderer 每 frame 使用同一份 camera state。Win32 已接診斷模式左鍵拖曳 rotate、右鍵拖曳 pan、mouse-capture／capture-loss／cancel／focus-loss／application-deactivation cleanup、context-menu suppression 與 Escape close。
- **Camera regression source：**tests/math_test.c 新增初始化、basis 正交／單位長度、穿越 pole、多圈 yaw、invalid input transactional behavior、pan sign／scale、MVP baseline 及 invalid parameter output preservation checks。Makefile 已將 camera.c 加入 app 與 test source list。
- **最新人工 build baseline：**tests/compile.log 記錄 2,644,057 assertions PASS、UCRT64 Debug／Release build、D3DCompile VS／PS SM5.0 CSO、package 與 PE import audit；正式 app 無 D3DCompiler／MSYS2／MinGW runtime imports，checker 不進 package。這份紀錄涵蓋先前 stocking validator regression，但**早於本輪 camera source 與 camera tests**。
- **最新人工 hardware baseline：**tests/debug.log 記錄 D3D11 Feature Level 11_1、1,299 frames 與正常 renderer／CPU scene shutdown。renderer.static_geometry mean 16.3443 ms 包含 draw submission／Present，是局部 CPU scope，不是 GPU time、完整 frame time 或 FPS。
- **最新實機圖：**tests/test_scene_debug6.png／tests/test_scene_release6.png 是 camera implementation 前的白色背景、opaque rest-mesh、固定近正面 diagnostic view；11 組幾何可辨且 Debug／Release 接近。它們不能證明 camera controls、透明材質、coverage 或 shadow。

## 目前尚未完成

- **相機互動仍是切片：**尚無 silk_renderer_pick_surface、nearest-hit blocker、orthographic ray/pick、hosiery ordinary/rise patch、drag plane、stocking dynamic patch／release settling。現在左鍵按在 mesh 或背景都會旋轉；只有 picker 完成後，才能改成「絲襪 hit 拉布、其他前景 hit BLOCKED、no-hit 才 orbit」。
- 尚非完整 full-body skin；pose/reflex runtime、display/fixed-step loop、stocking contact producer、同 substep skirt coupling、dynamic skirt render flush／hem-facing regeneration 未接通。
- Renderer 未上傳 UV／rest wale／stretch／dynamic positions；尚無 HTML-faithful skin／hosiery／skirt shaders、textures、正式 C/HLSL material ABI／reflection manifest、transparent hosiery blend、far/near leg ordering、per-leg back/front passes、intact-yarn shadow、hem／waistband material passes。
- **Camera source／tests 尚未經 build 或實機執行。**本工作執行環境沒有目標 Windows UCRT64 toolchain／D3D11 device；嘗試 clone 時 DNS 無法解析 github.com。此 branch 沒有 .github/workflows／可用 GitHub Actions run。因此尚無新 camera C tests、Debug／Release build、PE audit、package、hardware runtime 或相機實機操作結果。不可沿用舊 compile.log 當成本輪 camera test PASS。

## 材料研究決策

- 固定需求仍是黑色 120D、elastic 65、HTML 預設短裙。HTML 的 0.246 + 0.0060 × 120 = 0.966 是 source shader visual heuristic，不是實測 coverage／opacity／transmission。
- Denier 是 yarn linear density；120D = 13.333 tex = 133.333 dtex = **1.333333×10⁻⁵ kg/m**。保留 declared_yarn_denier=120 作產品／供應鏈標籤；yarn-level physics 使用 yarn_linear_density_kg_per_m，shell／patch physics 另需 kg/m² 面密度及針織幾何，不能由 120D 單獨推算。
- Morooka et al. (1998) 的褲襪腿部圓筒線圈幾何模型指出 loop geometry 依腿部半徑、yarn diameter、course／wale、covered height 與 course yarn length 等量變化；Cherradi et al. (2022) 示範以實驗紗線力學與 loop geometry 建立 nonlinear 3D beam knit model，並以 tensile test 驗證。Ishizawa et al. (2004) 則直接研究 pantyhose single-covered yarn，發現 covering level 會影響 sheerness，並以 knee-to-ankle lightness-difference mean／standard deviation 評估視覺印象。以上研究支持應保留 yarn construction／covering level、針織幾何及獨立光學量測，不提供本專案黑色 120D 的 IOR、F0、roughness 或 transmission 常數。ISO 1144:2016 是 Tex System 官方線密度換算標準，ISO 公開頁面記載 2021 review 後確認仍為 current。
- Laplanche et al. (2014) 是五款黑色 class II compression stockings 的反射色度方法；T_v=L_b*/L_w* 不是 spectral transmittance／BTDF／porosity／shader alpha。Lozo et al. (2022) 的 120 dtex=108D，不能誤當本專案 120D=133.333dtex。文獻外推限制、期刊審查資訊及引用 URL 已列入 HOSIERY_DENIER_AND_RENDERING.md §§6.10–6.13、Phase 1 與 References [22]–[27]。
- 目前仍無可支持黑色 120D 褲襪精確 IOR、DPF、fibre diameter、roughness、孔隙率或 transmission 的直接量測；不得把醫療壓力襪、一般 knitted textile 或其他 denier 數值直接外插。

## 後續工作順序

1. 在目標 UCRT64 主機執行 scripts/build.sh debug、scripts/build.sh release，先取得 camera regression、app compile、D3DCompile、package 與 PE audit 的實際結果；之後以實機確認 free pitch 穿越垂直、多圈 yaw、right pan 方向及 capture-loss 清理。
2. 完成 orthographic nearest-hit picker：以同一 camera basis 計算 ray，測試所有前景 blocker 與 hosiery triangles，依 nearest hit 分流 BLOCKED／ordinary patch／rise patch／no-hit orbit。
3. 建立 stocking patch／drag plane／release-settling CPU reference，再整合 pose/reflex、fixed-step stocking contact → skirt transaction 與 dynamic skirt render flush。
4. 依 silk.html baseline 建立正式 hosiery vertex/resource ABI、transparent blend／depth-write、far/near per-leg order、back/front passes、intact-yarn shadow 及 skin/skirt materials；以實物紗線 COA、幾何、力學與光學量測校準物理／渲染值。
5. 任何 shader optimization 先遵守 docs/D3D_11_1_OPT_GUIDE；沒有 pass/state 等價性與效能證據前，不將候選近似標為已採納。

## 不可變更的工作限制

- 黑色 120D、elastic 65、default skirt；no hand/glove、no tears/holes/repair；保留完整 hosiery coverage 與 garment/skin contact。
- 白色 diagnostic clear color 暫時保留，移除時機由使用者決定；它不能作透明材質校準背景。
- Build 唯一入口 scripts/build.sh；UCRT64／D3D11.1 FL 11_1；runtime 不讀 HLSL source，正式 app 不連結 D3DCompiler，不匯入 MSYS2 runtime。
- 人工 logs 的結果只適用於其實際涵蓋的 source／tests；後續 source/test 變更不可沿用舊 PASS。
- 既有程式修改須遞迴檢查 consumer、ownership、ABI、cleanup、build graph 與文件。foundation branch 僅供比較，先按本專案 scope、HTML 語意與本分支規格過濾，禁止大段照抄。
