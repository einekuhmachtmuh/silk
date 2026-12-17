# 工作報告：人工測試紀錄與 Stage 2 profile/geometry 切片

日期：2026-12-17
目標分支：native-d3d11-dev
目前已提交功能：math/vector、Hermite curve、leg/torso/thighArch immutable profiles、torso/leg/pelvis scalar evaluators、adductorWidth。

## 1. 工作提示與文件基線

已閱讀目標 branch 的 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、docs/WORK_STATUS.md、tests/debug.log、tests/compile.log，以及 docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、命名／數學排版規範和 D3D 11.1 optimization guide。實際計畫檔為 docs/IMPLEMENT_PLAN.md；沒有副檔名的 docs/IMPLEMENT_PLAN 路徑不存在。

WORK_PROMPT.txt 現在已強制每次工作開始前先讀取兩份人工 log，並要求核對其完整 session、branch/source provenance；缺檔、截斷或沒有來源對應資訊時必須揭露，不能把舊 log 當成最新 source 的 build evidence。故本次沒有重複修改 WORK_PROMPT。

## 2. 人工測試紀錄能證明的範圍

### tests/debug.log

目前保存的 session 顯示：
- D3D11 device 成功取得 Feature Level 11_1，R8G8B8A8_UNORM render-target support 為 0x33fef3f3。
- Driver caps 為 DriverConcurrentCreates=1、DriverCommandLists=0。
- 正常關閉依序發生 close request、main loop shutdown、renderer cleanup begin/complete、window destroyed，最後有 shutdown summary 與 session-ended marker；該次記錄 758 frames。
- 只有 app.message_pump 與 renderer.clear_present 兩個 CPU timing scopes；後者平均 16.4657 ms 不是 GPU timing、完整 frame time 或 FPS。

程式保留 inherited stderr redirect；log 中亦明確記錄 fallback tests/debug.log 沒有被重新開啟。因此 repo 內的檔案只能視為保存下來的人工測試紀錄，不能假設是該次程式唯一或實際寫入的 stderr destination。它只支持一輪 D3D11 initialization/frame loop/normal close smoke evidence，不涵蓋 minimize、resize、device-removed、畫面比對或 GPU benchmark。

### tests/compile.log

最新保存的 transcript 包含 250 assertions、math.c／geometry.c 與原 platform translation units 的 MinGW/UCRT compile/link、static link/package 及 PE import audit；結果文字為 No MSYS2/MinGW runtime DLL imports detected.。它沒有可核對的 commit SHA/source hash，且未包含 profile.c 或後續 pelvis／leg/adductor geometry。因此只能作為較早 math/curve source 的人工 build 記錄，不代表目前 HEAD 的完整 source 已編譯，也不能證明 release/minimize 等完整 Stage 1 gates。

## 3. 已落地的 Stage 2 code

### Math 與 curve

- src/math.c／src/silk_math.h：finite validation、clamp、smoothstep、Gaussian weight、Vec3 normalize／cross／dot。
- src/geometry.c／src/geometry.h：row-major multi-column slope builder 及 SilkCurveView cubic Hermite sampler。端點用 adjacent secant；內點在相鄰 secants 變號或一側為零時 tangent=0，否則採 weighted harmonic mean；domain 外 clamp 到 endpoint，不 extrapolate。
- slope builder 先寫 temporary storage，完整成功才更新 output；curve view 是 non-owning，borrowed arrays 必須在呼叫期間保持有效。

### Immutable profiles

src/profile.c 的 static const tables 直接取自本 branch silk.html，不是複製 foundation branch 原始碼：
- Leg profile：20 個高度 landmarks，每點 half-width／front／horizontal-center／back 四欄。
- Torso sections：14 個高度 landmarks，每點 width／front／back 三欄。最後 torsoMeshTop=4.395 由 navelHeight=4.187、torsoFrameTop offset 0.170、torsoMeshTop offset 0.038 推得，並非獨立測量值。
- Thigh arch：12 個高度 landmarks，每點 gap／positive-cosine rail／negative-cosine rail 三欄。

三組 source tables 均為 immutable；SilkProfileSet 持有 per-instance slope arrays。初始化先在 temporary owner 建立全部 slopes，全部成功才提交。getter 建立 non-owning SilkCurveView；owner 必須在 view 使用期間存活且不可重新初始化。owner 可複製，但複製後須重新呼叫 getter，避免 view 指向原 owner 的 slope storage。

這些皆是 source model-space coordinates，不是 SI 人體測量數據，亦非經人體測量校準的尺寸。

### Profile-derived geometry

目前 branch 已有下列 scalar evaluators，來源對照 SILK_REF §14.3.3：
- silk_geometry_sample_torso_section：取樣 torso width/front/back。
- silk_geometry_sample_leg_center：保留左右 side 與 stance/bend correction；center.z 依 source 使用 profile front/back 平均，而不是 horizontal-center 欄位。
- silk_geometry_sample_half_depth：取 front/back half-depth。
- silk_geometry_sample_pelvic_surface：保留 anterior／posterior relief 權重和高度相關的 backArc exponent。
- silk_geometry_sample_half_pelvis：保留左右 chart 的 angular mapping 及超出角域時 anterior/posterior closure branch。
- silk_geometry_sample_adductor_width：從 12-point thighArch 取 gap 與依 cosine sign 選取的 rail，再套用原始 medial blend。

adductorWidth 使用 q=(1-medial)/(1-sqrt(1/2))，回傳 gap+(rail-gap)*q+0.075*max(0,q-1)^2；不額外 clamp medial/q。這個 scalar curve 不等同於 §14.3.4 的 archOffsets lookup。archOffsets 仍需 thighSurface 與 saddleFloor contour 作為輸入，必須完成其前置幾何後才可依來源流程產生 257-entry lookup。

目前沒有 mesh builder、vertex/index buffers、normals、bounds、colliders 或 scene DAG。

## 4. Tests 與驗證邊界

### 已實際執行的隔離 snapshot

本機 /tmp/silk-current 是 math/profile/curve/thighArch/adductor 的隔離 snapshot，尚未包含後續 branch 新增的 pelvis／leg surface extension。對該 snapshot 實際執行：
- GCC C11 make clean test：307 assertions PASS。
- Clang C11：307 assertions PASS。
- GCC AddressSanitizer + UndefinedBehaviorSanitizer：307 assertions PASS。
- GCC -fanalyzer 對該 snapshot 的 geometry/profile source：無診斷。

這些結果只適用於隔離 snapshot，不能視為目前 GitHub HEAD 的完整整合測試。

### 尚未執行

目前 GitHub HEAD 加入的 pelvis／leg fixtures 與最後整合的 adductor helper 尚未在本機整體編譯／測試；亦未執行目前 HEAD 的 MSYS2 UCRT64 debug/release/clean、PE import audit 或 Windows runtime。舊 tests/compile.log 不能代替這些驗證，因為缺少 source hash 且未含全部目前 translation units。

## 5. 文件與 build graph

- WORK_PROMPT.txt 已具備 startup log gate；本次未重複修改。
- Makefile application/test source lists 已包含 math.c、geometry.c、profile.c，profile.h 亦列為 test dependency；debug/release 流程已接入 math/profile tests。
- 本次更新 IMPLEMENT_PLAN.md Stage 2／acceptance matrix，加入 thighArch 與 adductorWidth；更新 IMPLEMENT_DETAIL.md §3.1 的 API／owner contract、thighArch 欄位與 adductor formula，並清楚區分 archOffsets；WORK_STATUS.md 記錄本次驗證界線；本文件為完整最新報告。
- 沒有修改 HLSL，因此沒有觸發 shader optimization implementation。

## 6. 下一步與未完成工作

1. 在可用的 MSYS2 UCRT64 環境，對最新 commit 執行 make clean test、scripts/build.sh debug、release、clean，重新產生有 branch commit/source hash 的 tests/compile.log 並核對 PE imports。
2. 依 SILK_REF 的 source order 實作 thighSurface 與 saddleFloor，再按 §14.3.4 建立 257-entry archOffsets。
3. 實作 legPoint correction pipeline（inner arch、anterior/inguinal、posterior seat/fold、garment gap），再建 body/leg/hosiery meshes、normals、bounds、colliders、scene builder。
4. 最後才進入 HLSL/textures、renderer scene passes、WARP/visual comparison 與 CPU/GPU profiling。

Stage 1 尚有 UCRT debug/release/clean、目前 source 的 PE import、minimize/resize/device-removed 等驗收缺口；Stage 2 則仍未完成 mesh、scene、renderer 與 hosiery solver。
