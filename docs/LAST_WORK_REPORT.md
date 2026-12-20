# 本輪工作報告：重新評估人工 logs 並整合 body-group transform（2026-12-20）

## 工作基線

- Repository：einekuhmachtmuh/silk；branch：native-d3d11-dev。
- 使用者補上的人工測試 snapshot commit：71882b2c2cc5d6fa6cd7e4402852aabb32e870bd。
- 已完整讀取 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、docs/WORK_STATUS.md、tests/debug.log、tests/compile.log，再依本輪工作讀取 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、NAMING_CONVENTIONS、GITHUB_MARKDOWN_LATEX_RULES 與 D3D_11_1_OPT_GUIDE；並核對 silk.html 的 body group、beginGrab、targetFromVector、animate、yarnShadows source。
- 依 WORK_PROMPT 的證據優先序及 HTML 實際行為進行整合；沒有直接複製 native-d3d11-foundation 的 GPU compute／StructuredBuffer solver。

## 一、重新評估補上的人工 logs

### tests/debug.log

SHA：1a22473b3ac01cc33bd772baac96478dc89b4c88；197 lines。

- 887 frames；3 background workers plus caller thread；D3D Feature Level 11_1；shutdown summary 正常。
- CPU scope averages：
  - simulation.fixed_step_batch：50.2063 ms（n=887）
  - skirt.render_flush：20.9772 ms（n=884）
  - skirt.fixed_step：6.9133 ms（n=4,359）
  - skirt.fixed.collision_projection：0.4576 ms（n=13,659；每次同步 parallel_for dispatch 的整體 CPU scope，含 ranges 與 join barrier）
  - skirt.render_upload：1.4626 ms（n=884）
  - stocking.fixed_step：4.0527 ms（n=3,542）
  - stocking.derived_data：10.0797 ms（n=709）
  - stocking.render_upload：2.5375 ms（n=726）
  - renderer.diagnostic_pass：0.4558 ms（n=887）
- collision projection 累積 6,251.0133 ms；skirt.fixed_step 累積 30,135.0038 ms。collision projection 約佔同一份 log 的 skirt.fixed_step 累積 scope 20.7%，但它是巢狀 scope，不能把子項加回父項。simulation.fixed_step_batch 亦包含其內部 solver work，不可與之相加。
- 這些是 CPU QPC timings，不是 GPU timestamp、完整 frame time、FPS 或 dropped-frame counter。log 沒有 Release runtime timing，不能量化 Debug／Release 差距。

### tests/compile.log

SHA：7edb5fa0df0a1040e4e680176f33558bc46c13b3；176 lines。

- scripts/build.sh debug 與 scripts/build.sh release 均有執行記錄。
- 兩種模式 math/profile/geometry/skirt tests 均通過，各 3,258,511 assertions。
- jobs tests 通過；紀錄涵蓋 parallel range、serial fallback 與 failure barrier。
- solid、hosiery、hosiery_shadow、skin 的 VS／PS entrypoints 均由 shader_checker／D3DCompile 以 SM5.0 編譯。
- Debug／Release application package 與 PE import audit 均完成；沒有 MSYS2／MinGW runtime DLL import，正式 app 沒有 D3DCompiler dependency，shader_checker 不被打包。
- 依 WORK_PROMPT 的測試紀錄信任原則，這些是該 snapshot 的有效人工 PASS，不因缺少 source hash 而降格。

### 更新後的優化判斷

上一輪「缺少 skirt.fixed.collision_projection 實測」的限制已解除。保留目前 disjoint-node collision range：此 snapshot 的 exact-state regression 位於 math_test，兩種 build／tests 已通過；新 Debug log 亦有該 scope 的實機數據。

但沒有相同 trajectory 的前後 A/B，不能把兩份 log 的數值差額直接歸因於 collision partition。render_flush 約 20.98 ms、stocking.derived_data 約 10.08 ms 仍是重要 CPU cost；fixed_step_batch 約 50.21 ms 表示單一 solver scope 不是全部原因。沒有 Release frame-time 資料，所以不進一步擴大 in-place PBD／shared-data reduction 平行化或 GPU migration。先完成本輪 body transform，經目標機驗收後再決定下一個 profiling slice。

## 二、near 編譯問題

- 使用者補上先前漏傳的 near 修正後，目前 src/skirt.c 的 silk_skirt_separate_panels 已使用 column_reference_angle；目前 source 不再有該裸 near identifier。
- 新 tests/compile.log 的 Debug／Release build 證明該 rename 已在人工測試 snapshot 成功編譯。
- 成因是 Windows legacy compatibility headers 可能將 near／far 定義為空 macro；它們不是現代 C 標準保留字。docs/NAMING_CONVENTIONS.md §2.3.1 已加入自有 identifier 避用規則，不使用 #undef 或 include-order workaround。
- 外部核對來源及標題／作者已列於 docs/IMPLEMENT_DETAIL.md §14.32。

## 三、body-group transform source integration

### HTML source 語意

silk.html 的 body 是共同 group，包含 skin、hosiery 與 garment meshes；Hemisphere／Directional lights 位於 scene root。animate(ms) 在 physics／drape.flush 後、render 前設定 body.rotation.z、body.position.x 並更新 world matrix。Native 保留同一 Z rotation + world-X translation 行為，CPU simulation mesh 仍使用 body-local coordinates。

HTML 拖曳語意亦已核對：beginGrab 以 body.worldToLocal(worldHit) 建立 patch contact，但保留 worldAnchor 與 camera-facing dragPlane；targetFromVector 將 world delta 加入 plane-depth correction 後，以 body quaternion inverse 轉回 local solver target。Native 維持相同座標責任分離。

### Native 修改

- src/silk_types.h：新增 SilkBodyTransform（Z rotation、world-X translation）。
- src/silk_math.h／src/math.c：新增 point／vector local↔world、row-vector body matrix、body*MVP composition，具 finite validation 與 failure-atomic output。
- src/body_pose.h／src/body_pose.c：新增 read-only reflex balance accessor；不暴露或複製 private state。
- src/app.h／src/main.c：SilkApp 持有 transform；silk_main_update_body_transform 由 pull-swing offset、reflex balance、clamped elapsed clock 計算 rotation／translation，於 fixed-step、derived-data 與動態 upload 後、renderer draw 前更新。
- src/renderer_pick.h／src/renderer_pick.c：world pointer ray inverse-transform 成 body-local ray；CPU picking mesh／回傳 pick.position 仍是 local。
- src/stocking.h／src/stocking.c／src/win32_app.c：hit anchor 轉 world；drag plane 維持 world；pointer delta／depth correction inverse-transform 成 body-local target。Win32 picker、begin drag、mouse move 使用同一 transform。
- src/renderer.h／src/renderer.c：所有 body-owned meshes 使用 body-composed MVP；Solid／Skin normal 轉 world lighting space；HOSIERY 保留 local geometry／normals，view／key／edge light directions inverse-transform 至 local。
- Yarn shadow：caster／receiver／light matrix 留在 body-local；world light direction inverse-transform 至 local；沿用 HTML squared-direction threshold 0.000018 與 stocking geometry version dirty refresh。body translation 不觸發 local shadow map refresh。新增 Debug CPU scope renderer.yarn_shadow_update。
- shaders/solid.hlsl／shaders/skin.hlsl：新增 row_major body_rotation。Solid C/HLSL cbuffer 為 144 bytes；Skin 為 224 bytes。C offsetof／sizeof assertions 已更新，D3D11 CreateBuffer 使用 sizeof。HOSIERY 與 hosiery_shadow shader 的 local-space buffer layout 未改。
- tests/math_test.c：新增 point/vector round-trip、body matrix／MVP composition、inverse-ray picker、world drag anchor／local target 與 failure atomicity regressions。

### 遞迴影響檢查

- CPU geometry、collision hull、stocking／skirt solver、patch／rest chart、fixed-step order、PBD traversal、collision jobs、derived-data ownership 沒有改成 world-space，也沒有改 solver 數值。
- Camera orbit／pan／zoom functions、mouse gesture state、viewport resize／pointer capture 契約未改；只有 picker ray／drag coordinate mapping 使用 body transform。
- 沒有新增 D3D resource／COM owner、worker owner 或 cleanup route；D3D11 immediate context 仍由 renderer thread 操作。
- Body transform 是 rigid Z rotation + X translation，沒有 scale／shear；對 normals 的 inverse-transpose 等同同一 rotation。Skin local contact/material functions仍用 local positions／normals；world lighting 用轉換後的 shading normals。
- Yarn shadow 不能再把 body matrix同時乘入 local caster／receiver projection；目前採 HTML 的 local light direction inverse transform 與 threshold refresh。
- docs/D3D_11_1_OPT_GUIDE 已增加 cbuffer layout／row-vector ABI 註記。

## 四、驗證狀態與下一步

本輪新增的 body transform C／HLSL／tests commits 發生在使用者提供的 71882b2 test-log snapshot 之後。因此，最新人工 logs 的 build/test/shader PASS **不涵蓋**本輪 144-byte／224-byte constant buffers、body-composed MVP、transform-aware picker／drag、world normals 或 yarn-shadow cache。這個執行環境沒有目標 MSYS2 UCRT64／Windows SDK／D3D11.1 runtime；本輪沒有執行新 source 的 scripts/build.sh debug、scripts/build.sh release、make test、shader checker、PE audit 或硬體 runtime。這是 source-level integration，不是本輪 build/test/runtime PASS。

下一次目標機驗收：
1. 執行 scripts/build.sh debug、scripts/build.sh release、make test；確認 C warnings-as-errors、兩種 cbuffer ABI、全部 math／jobs regressions。
2. 確認 shader_checker 能編譯新版 solid.hlsl／skin.hlsl，PE audit 仍符合正式 app 無 D3DCompiler、無 MSYS2 runtime DLL 的規則。
3. Windows D3D11.1 runtime 驗證 body pose／drag、左右普通 patch 與 rise patch、picker hit、camera zoom/pan/orbit non-regression、skin／hosiery lighting normals、yarn-shadow movement／cache threshold。
4. 新 Debug log 檢查 renderer.yarn_shadow_update、fixed-step、render flush／upload；另收同操作軌跡的 Release frame pacing，才可重新評估剩餘掉幀。
5. 若 runtime 視覺正常，請將 body transform held-pull／release 兩個狀態的原始 PNG 分別提交為 tests/test_BodyTransform_debug1.png、tests/test_BodyTransform_debug2.png。靜態圖只驗證幾何／光影，不代表 temporal smoothness 或效能 PASS。

Stage 3A／3B／4 仍未完成；本輪沒有新實機圖片，也不宣稱 body transform 的畫面或性能已通過。

## 變更 commit 索引

- Body transform type／math：9c598cc47a964dc042bf8f2725dc0a6fd34e20de、0319cda0a2d93327a3585d87e67bfa696fda6f2b
- Reflex accessor／frame update：f9c9989aa21fdcdee1ba455ce6596eccc4c5a332、f4f061e16766fd2ba416df5bdf949e544b3660fd
- Picker／drag／Win32 mapping：4adfac4ccb576e29adf536c19ccf3918f811c748、51f608ffa6b523f865f57b97ce6cd4d668a309c1、d5babc625b7297bd9c5e17fec540505769f61fc3
- Renderer／C-HLSL ABI／normals／lighting：2a85b3b3b5f1c52e114090d3f2787338dfeac316、207d72377fa3261340e79c28bcccb48fb7d38a52、304acc53786e8b7857223f687ed3523e2e343431、2c69e904deef1516134bdb9017d5bcb512aa3cef、b061f87295882163f2844d2709575f5720f8b099
- Yarn-shadow source-threshold cache／timing：758c396ebc7b9f48d110adeb332211b975ebe47b、37646a582025afe4bf7d3af729d33948c9f1fbc2
- Regression source：62924b6a3361f722156214226184fefd7486478f、20cd5bdf752048f318f274573d3fdf5fea747585
- Documentation：IMPLEMENT_DETAIL 8e80045ce6314f42f49b7253988d75a7ae6d6c55；IMPLEMENT_PLAN 6cbd6fced8d0de8d083dcc0fa05f1a476adb52bb；SILK_REF 4150ede695713068e5a8e9c3b459c92c17392396；D3D guide 93b91133bbf8e5c38c4f87e4b442ddaa35aca9b7；WORK_STATUS d87e3e40e60df686756363d5b954743b8925b7fa。
