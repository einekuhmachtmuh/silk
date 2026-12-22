# Native D3D11 — 2026-12-22 工作報告

## 1. 本輪結論

本輪依 `docs/WORK_PROMPT.txt`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md` 與 `docs/SILK_REF.md`，聚焦處理兩個最高優先項目：外裙 direct drag 的 render flush failure，以及黑色 120D hosiery 的近距紋理／光澤。專案主要目標仍是以可量測材料資料逐步建立更接近真實 hosiery 的 mechanical／optical model；`silk.html` 僅作 legacy scene／geometry／interaction source audit，不把舊 solver 或 shader heuristic 升格為物理規範。

本輪已提交 source 與文件修改，但**沒有在 Windows/UCRT 主機執行 build、regression、SM5 compilation 或 GPU runtime**。因此本報告只能說明 source-level diagnosis／changes，不能宣稱問題已經由實機驗證解決。

## 2. 本輪使用的實機證據

Branch 開始時為 `native-d3d11-dev`，HEAD `6f8339eaaa7458c1cfdf225e910f603195d78b19`。

- `tests/test_tightsReflex_release1.png`，blob `0c52b389b97fb023e9a288fb91c1e781e8f32c80`：已讀取原圖。近距 surface 有密集且方向一致的 knit-like fine detail，並可見規律的明暗起伏。這不代表所有紋理都應移除；更可能需要降低 diffuse pattern 的振幅與頻率能量，同時保留可辨識的 yarn／loop structure。
- `tests/test_tightsReflex_release2.png`，blob `5ed230dd20b0e42805b909e34821281554197ced`：已讀取原圖。使用者標記區域有局部 tone／coverage 差異，但沒有本輪新 capture，不能判斷上一輪 shader 移除 microstructure 後是否真正修正，亦不能將視覺變乾淨直接當成 topology／alpha 問題已解決。
- Branch tree 中實際 log blobs：`tests/compile.log=a8194da424e09fd4e489a88644a003080a760be8`；`tests/debug.log=8ac9f9cc82b433ec524547b0122c473bdf350eb6`。它們與舊 `WORK_STATUS.md` 曾記載的 blob 不同，故本輪以實際 branch tree 為準。
- Compile log 記錄 Debug build、math suite 3,272,347 assertions、jobs／wool／Win32 input tests、19 個 SM5.0 shader outputs、package／PE audit；未找到 Release build invocation，因此**Release 未驗證**。
- Debug runtime log 記錄 D3D11 Feature Level 11_1、1,123 frames、多次成功 skirt／stocking interaction；最後於 `silk_skirt_flush_render_mesh(post-substep)` 發生 `HRESULT=0x80004005 (E_FAIL)`，main 隨即 fail-fast shutdown。Log 沒有 flush 內部 stage attribution，故不能僅憑這個 HRESULT 證明唯一根因。

## 3. 裙子拖拉失敗：source diagnosis 與修改

### 已定位的 failure path

Runtime call path：

1. `silk_skirt_step_cpu_reference_with_drag()` 對 drag pins 做 fixed-step PBD projection。
2. substep 完成後，`main.c` 呼叫 `silk_skirt_flush_render_mesh()`。
3. flush 先將 simulation displacement 映射至 21,349 個 render vertices，再呼叫 `silk_skirt_separate_panels()`，其後更新 normals、normal seam、bounds、hem-facing mesh 與 192-bin edge profile。
4. 任一 flush stage 回傳 false，main 目前都會 fail-fast，不會 draw 半更新 mesh。

### 最強 source-level failure candidate

`silk_skirt_separate_panels()` 在六輪鄰接 hem-angle separation 後，原本以單向逐點 clamp 建立 angular ordering。若局部拖拉造成較大範圍的 hem-angle inversion，先前樣本被推進後，後續樣本可能出現 `lower > upper`；C implementation 會直接回傳 failure。

這與 HTML `separatePanels()` 有一項重要差異：HTML 對同一組 bounds 直接呼叫 `THREE.MathUtils.clamp`，沒有把 inverted interval 明確升格為 fatal mesh error。Native 舊實作額外加入的 failure gate 因而可能把可恢復的局部角度倒置變成整個 frame 的 fatal error。這是具體且可重現設計條件的候選根因，但舊 runtime log 沒有記錄是哪個 flush stage 失敗，不能宣稱已證實為唯一根因。

### 已提交的修正

- `src/skirt.c`：將 transformed hem angles 投影為帶有固定週期端點與最小 angular gap 的 monotone sequence，使用 pool-adjacent-violators（PAVA）整段投影，取代可能因前面樣本位移而令後面 bounds 不可滿足的單向 clamp。
- `src/skirt.c`：render vertex radial length 小於等於 1e-6 時，使用相同 render vertex 的 immutable rest radial length 作 fallback；不改 simulation node collision 或 hull。
- `src/skirt.c`：加入 flush precondition、render-to-simulation mapping、panel separation、outer normals、normal seam、bounds、hem-facing 與 edge profile 的分項 Debug diagnostics。下一次若仍失敗，log 可區分是哪一階段，不再只有 main 的 generic E_FAIL。
- `tests/math_test.c::silk_test_skirt_direct_drag`：增加 near-limit target 的 repeated pull（8 fixed steps），接著執行 render flush，逐一驗證 outer render positions／normals finite，並驗證 hem row 的 unwrapped angular gaps 不小於 0.00065 rad。

這些變更未改 simulation topology、PBD edge order、drag pin API、pointer owner、camera、rest geometry、renderer VB／IB ABI 或 skirt material。Main 對任何未解決 flush failure 仍維持 fail-fast，避免上傳部分更新的 mesh。

## 4. 褲襪紋理／光澤：source diagnosis 與修改

### 根因判斷

上一輪將 knit／filament／slub／wale／rib 全部移除，確實會降低週期色帶，但也把紗線／線圈的可見結構一併抹掉。這是過度修正。

舊 native shader 的多組週期訊號以較高振幅直接加入 diffuse color；不同頻率投影到曲面後會產生 beat／moire，UV parameterization 的非均勻尺度又會使同一 UV frequency 對應不同 world-space yarn density。pixel-footprint attenuation 主要在 minification 時降低頻率能量，近距時訊號可被解析出來便重新顯現；slub noise 與獨立 rib lane 會再增加局部變化。單純「使用 fwidth」不保證近距 pattern 不規律，也不代表應刪除所有紋理。

其他需要與 diffuse microstructure 分離的候選包括：rise chart transition 附近的 UV/tangent frame 不連續、provisional anisotropic GGX 對 normal／wale tangent variation 的放大、舊 stretch-to-alpha 對 active／release-settling patch 造成的局部透明矩形，以及 seatContact／hemLight／skin occlusion／yarn-shadow／transparent draw order。release2 的 apparent improvement 不能歸因於 texture removal，因前一輪同時移除了 stretch-to-alpha；現行 shader 保留 view-angle alpha baseline 並且 alpha 不讀 stretch。

本輪採取分層方案：

- 恢復低振幅 procedural knit／filament／wale diffuse microstructure。
- Knit basis 暫沿用 HTML-derived U×242／V×660，wale basis 暫沿用 U×157；diffuse modulation 分別限制為 1.0%、0.6%、0.4%。
- 用 pixel-stage `fwidth` 估計 footprint，unresolved frequencies 衰減。
- Rise chart UV 先 blend 成單一 microUv 再計算一次 microstructure，避免將 derivative call 放入 non-uniform branch。
- 不恢復舊 slub noise 與額外 U×189／V×82 rib lane。
- Microstructure 只調制 diffuse dye；不影響 alpha／coverage、solver stretch、normal 或 GGX distribution。
- Alpha 仍只使用 view-angle empirical baseline；stretch 仍只用於 rest-wale／UV tangent frame blend。
- 保留 provisional anisotropic GGX sheen。

以上頻率與振幅仍是 uncalibrated appearance parameters，不能宣稱是實際 120D yarn geometry、透射率或 BRDF 量測。這次沒有更改 C-side vertex input、constant-buffer ABI、resource slots、VS／PS entrypoints、blend/depth/cull states 或 renderer。

## 5. Source commits

- `5c6a22de06b620609f07cd911bc9701e76dc5a4b` — PAVA hem ordering、rest radial fallback、flush stage diagnostics。
- `8e1a6ae91df3d7a26b0c7742e83efd7ddfde1392` — repeated strong skirt drag flush regression。
- `98ef1fac5a513b2971c8928379166570970c86bb` — hem angular-order assertion after repeated strong drag.
- `29f8a039ca8288391bc1c2b9d56ba0531e2d91a8` — low-contrast hosiery microstructure recovery。
- `44655e44f7e2333830e23de6ee0a8de0ce38577f`、`c724e935ce7411d25edba08106d406f8e555285a`、`caa1a014f8a7f45a939bc3ca7b3a62a27f626af4` — flush diagnostic formatting／precondition／mapping attribution。
- `bf0e3d85a1a661cfd8b4d03a8aabce666ffb85af` — derivative-safe rise chart blending。
- `5a56d4278ecccaaacc3dc91cb5e6b2dfcb82bfea` — blend ordinary／rise UVs first, then evaluate one microstructure field.
- `9f63442018e1d38851f81ec7605e2cf1e41ada2c`、`af8509e96f84a3b7fd32ce27c15e7032f5a9c4d6` — D3D_11_1_OPT_GUIDE derivative／flow-control rules and single blended `microUv` usage.
- `970c0b4dff54b27482328e6f9e7677a5c2046038`、`ccdea1be15b02dcc22f73b6954f9f70cd8c197fb`、`98663f54165079e19fa2c270e9b20aed550c2e60`、`3e6ba013c7d4d112afbea708879cffafc81950a0`、`846b82b5c4af0735c59280ce7594835fdec73946` — IMPLEMENT_DETAIL／SILK_REF／HOSIERY_DENIER_AND_RENDERING／WORK_LOG 等文件同步。
- Latest source / guide commits are listed above; subsequent documentation-only commits update this report and current status.

## 6. Recursive impact review

- Skirt：只改 render flush 的 angular projection／degenerate radial handling／diagnostics；simulation node/link topology、constraint traversal、drag state ownership、pointer lifecycle、camera、rest geometry、collision hull 與 renderer resource ABI 不變。新增 regression 只延伸既有 direct-drag fixture。
- Hosiery：只新增 HLSL pixel-shader helper／local values；C/HLSL vertex ABI、constant buffer、texture slots、entrypoints、renderer state、coverage formula 與 GGX function 不變。所有 derivatives 仍留在 PS，rise chart UV 先與 ordinary UV blend 成單一 `microUv`，再計算一次 microstructure。
- `silk.html` 未修改；`SILK_REF.md` 仍只描述 legacy source，不把 HTML shader formula 當作新物理模型規範。`D3D_11_1_OPT_GUIDE` 已同步更新 fwidth／varying-flow-control 限制及 current shader helper。未複製 foundation branch source。
- 沒有改 build scripts、CSO binary、test logs 或實機測試圖片。

## 7. 驗證界線與下一個 gate

本工作環境沒有 Windows/UCRT64 compiler／SDK、D3DCompiler、D3D11.1 runtime 或使用者 GPU。**以下均未執行：**

- source commits 後的 Debug build／math suite／jobs／Win32 tests；
- Release build／Release shader checker；
- SM5 HLSL compilation／CSO regeneration；
- Debug runtime repeated skirt drag；
- Release hosiery pixel comparison／新實機 capture；
- GPU performance 或 visual material calibration。

GitHub read-back 與 source inspection 已完成；另以獨立 synthetic numeric sequence sanity check 確認 PAVA 投影可產生符合最小角間隔的單調序列，但這不是 C regression 或 runtime test。

下一個目標端驗收：

1. 先執行 Debug build + full math suite，特別確認新增 repeated strong skirt drag test。之後執行 Debug runtime，重複抓取裙子不同區域、反覆快速拖拉及 release／re-grab；若仍失敗，保留更新後的 `tests/debug.log`，分項 diagnostics 可定位 stage。
2. 執行 Release build／shader checker，確認 HLSL SM5 compile 與 CSO 更新。
3. 用新 Release 在與 release1 相同 camera／zoom／lighting／background 下輸出 `tests/test_tightsReflex_release3.png`；另拍一張中距離，確認近距 yarn detail 可見但不產生強烈週期色帶，且 GGX sheen 未被削弱。若仍有局部色塊，再分別輸出 microstructure-only、GGX-only、normal/tangent、alpha-only 與 shadow/contact isolation captures，避免混合訊號互相掩蓋。
4. release2 的標記區域若仍出現局部 coverage／tone 差異，再用 skin-only／hosiery-only／depth diagnostics 分離 geometry coverage 與 depth occlusion；不能再以移除紋理或任意 alpha 修改掩蓋。

**目前狀態：source changes 已提交；裙子崩潰的主要候選根因已針對性修正並新增 regression，但尚未驗證；褲襪紋理已恢復為低振幅 filtered microstructure，仍待 Release 實機視覺驗收。物理材料校準與更完整的 constitutive model 仍未完成。**
