# 本輪工作報告：pose regression 修正與 HOSIERY 外觀輸出整合（2026-12-20）

## 1. 基線與目前狀態

依 docs/WORK_PROMPT.txt 順序讀取工作提示、上一輪報告、工作狀態、兩份歷史 log、IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md、命名規範及 D3D11.1 optimization guide。以 native-d3d11-dev 的 CPU-authoritative geometry／renderer ownership 為準；foundation branch 僅作局部 API pattern 參考，不複製其 GPU particle／StructuredBuffer／compute renderer。

本輪沒有修改舊 log，亦未要求或製作實機截圖。

目前 HOSIERY appearance source 已包含：
- 固定 black 120D、patterned=0 的 hosiery.hlsl 透明雙面 pass，保留 stretch、knit／wale／rise reflection、far-to-near per-leg ordering。
- 每腿獨立 1024×1024 intact-yarn coverage／depth caster 與 renderer-owned target。
- 三張獨立 skin maps：skin_photo.png（256×512）、skin_grain.png（192×192）、skin_dermis.jpg（768×768），由 src/resources.c 以 WIC 載入。
- skin.hlsl skin response 與 matching per-leg weighted 3×3 yarn-shadow PCF receiver；skin draw 在 hosiery alpha pass 前。
- 本輪新增 backbuffer sRGB RTV source integration，細節見第 3 節。

## 2. 測試錯誤根因與 source 修正

回報：
    FAIL tests/math_test.c:7350: scene->stockings[0].positions[test_vertex].x == scene->stockings[0].rest_positions[test_vertex].x
    FAIL tests/math_test.c:7467: silk_test_body_pose(&scene)

src/body_pose.c 原先寫作 new_rest.x + old_current.x - old_rest.x，依 C 左結合順序實際計算 (new_rest.x + old_current.x) - old_rest.x。當 old_current.x == old_rest.x，先加後減仍可能經過不同 rounding，造成一個 ULP 的非零差。silk_test_body_pose 內層 exact equality 因而失敗；第 7467 行是該測試返回失敗後的 aggregate assertion，沒有獨立第二根因證據。

修正為 new_rest.x + (old_current.x - old_rest.x)，y／z 同樣先求 displacement。零 displacement 會先得到精確的 0，再與新 rest 相加；非零 active-patch displacement 仍保留。

tests/math_test.c 的 regression 現在：
- 對零位移 vertex 檢查 x／y／z current position 與 rest position exact equality。
- 額外放入一個非零 current displacement，驗證 pose transaction 後仍保留該 displacement（以明確容差比較）。

這是 source-level 根因修正；因無目標 Windows toolchain，未能執行實際測試，不能宣稱 PASS。

## 3. HOSIERY appearance implementation review

### 已有 source integration
- Skin photo、dermis packed fields、grain 三張圖各自保留獨立檔案、Texture2D、SRV 及 sampler。沒有把它們合併成 atlas，也沒有新增固定 plain-black 120D 不使用的 pattern tile。
- WIC loader 由 executable-adjacent textures/ 載入並執行維度／byte-count validation；COM init／uninit ownership 依呼叫結果平衡。
- Skin shader 取樣三張圖，另讀取該腿的 yarn depth／coverage；skin weighted 3×3 PCF consumer 已接入。
- 每腿 yarn caster 讀取 current hosiery geometry，產生 intact coverage 與 depth；fray channel 固定 0。
- HOSIERY transparent pass 保留 source alpha、double-sided front/back passes、HTML far／near leg predicate；沒有搬用 foundation GPU particle owner。

### 本輪新增 sRGB output path
src/renderer.c：
- Swap chain 維持 DXGI_FORMAT_R8G8B8A8_UNORM 與既有 flip-sequential。
- Backbuffer RTV 明確以 DXGI_FORMAT_R8G8B8A8_UNORM_SRGB 建立；device initialization 對 sRGB view 檢查 D3D11_FORMAT_SUPPORT_RENDER_TARGET 與 D3D11_FORMAT_SUPPORT_BLENDABLE。
- sRGB RTV 在 render-target write 執行唯一一次 linear-to-sRGB conversion；HLSL 沒有另加 manual gamma encoding。
- Feature Level 11_1 的 sRGB render-target alpha blending 在 linear space。Photo／dermis／grain 與 depth／coverage／edge data resources 不因輸出 view 而改成 sRGB SRV。
- 使用既有 render_target_view owner；clear、skin draw、hosiery draw 與 yarn-shadow pass restore 均沿用同一 RTV；未增加 GPU object 或 cleanup path。

API 依據：
- Microsoft Learn, “Converting data for the color space”：https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/converting-data-color-space
- Microsoft Learn, “D3D11_BLEND_DESC structure”：https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_blend_desc

這只是 source integration。目標 GPU／driver 是否建立該 RTV 並產生符合 HTML 的色調／透明混合，仍須 D3D11.1 runtime 驗收。

## 4. Recursive impact review

- Pose transaction 只改變 displacement 的浮點運算結合順序；沒有改 rest-position generation、pose travel、collider travel、patch anchor、skin position、normals、bounds、rise-stitch ownership、solver 或 skirt state。
- 測試新增位移 preservation 檢查，避免只修 exact equality 卻意外丟掉 active patch displacement。
- sRGB 只更改既有 backbuffer RTV view format；swap-chain resource format仍是 UNORM，renderer 的 RTV-before-swap-chain release order 不變。
- silk_renderer_update_yarn_shadow 在 offscreen pass 後恢復同一 scene RTV；skin pass 後原本 SRV unbind 保留，因此不增加 SRV/RTV hazards。
- 白色 diagnostic clear 保留原值；不變更 alpha blend state、depth state、rasterizer、transparent leg ordering 或各 skin texture sampler。
- Photo、dermis、grain、hem edge、yarn depth／coverage 保持不同用途和獨立 sampling semantics。
- tests/debug.log／tests/compile.log 完全未修改，僅代表更早 source 的歷史人工紀錄。

## 5. 文件更新

已更新：
- docs/IMPLEMENT_DETAIL.md：更新 skin/PCF/WIC 完成 source integration 的狀態、7.10.2 sRGB RTV 契約、7.10.5 remaining acceptance，並新增 §14.29。
- docs/IMPLEMENT_PLAN.md：修正 Stage 3A 現況與 render flow；新增 §25。Stage 3A 仍 incomplete。
- docs/SILK_REF.md：新增 §14.29 source quick index 及 Microsoft API references。
- docs/WORK_STATUS.md：新增 §25 根因、source changes、impact review、validation limitation。
- docs/LAST_WORK_REPORT.md：以本輪工作完整重寫。

## 6. 驗證與未完成事項

本次執行環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK、WIC、D3DCompiler 或 D3D11.1 runtime，因此未執行：
- make test、math_test.exe 或 jobs tests；
- Debug／Release build；
- skin.hlsl、hosiery.hlsl、hosiery_shadow.hlsl 的 SM5.0 compile；
- package／PE import audit；
- D3D11 debug-layer／GPU capture／實機畫面。

所以不能宣稱兩個測試已在目標環境 PASS；目前只完成 source 修正及測試程式更新。原本 tests/debug.log、tests/compile.log 並未修改，不能拿來驗證本輪。

下一個必要步驟是目標 UCRT64 執行 make test、Debug／Release build 及所有 shader checker；之後確認 sRGB RTV 建立、透明混合、skin texture orientation／packed channels、每腿 PCF depth／coverage，並以實物 120D 樣本及受控量測校準。Body transform／light dirty-key integration 與完整 skirt wool material 亦尚未完成。未完成這些驗收前，Stage 3A 不得標記 complete。
