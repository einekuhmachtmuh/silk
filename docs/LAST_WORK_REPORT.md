# 本輪工作報告（2026-12-23：hosiery shader 視覺響應第一階段）

## 結論

已把使用者指定的參考 PNG 與兩張實機截圖作直接比較，並對既有 shaders/hosiery.hlsl 做局部視覺響應調整。這是第一階段、未校準的外觀擬合，不是新物理材質模型，也不是已通過實機驗收的改善結論。

Branch：native-d3d11-stable-0.0

## 比較依據

- 目標圖：ref/FZKcu4DaMAg3ag6_M.png，2143×2325 RGBA8、sRGB；blob 59becd12219ee701c7e3c5fbe5c44be24b554676。
- 近距實機圖：tests/test_general_debug1.png；blob cd4a30142c4fc15362d5f50a1e6eddd4849c472c。
- 遠距實機圖：tests/test_general_debug2.png；blob d48aeea400dfb99bbf5db56d06d86b8695236489。

目標圖呈深藍黑／冷炭灰、柔和低光澤與低對比細節。近距實機圖的規律 knit 紋理過於明顯；遠距實機圖的整體絲襪則較灰、較中性。由於來源照片與實機截圖未固定相機響應、曝光、光源幾何、姿勢與背景 radiance，這些判斷只用來確定調整方向，不作 pixel-level calibration。

## 實際修改

僅修改 shaders/hosiery.hlsl：

1. 將現有未校準黑色 dye response 從 (0.092,0.091,0.098) 改為較冷的藍黑 (0.028,0.033,0.050)。
2. 新增 silkDetailCoverageGain=0.60 與 silkDetailColorGain=0.48，縮放現有 knit／filament／slub／wale 紋理對 coverage／顏色的輸出貢獻，以及 stretched-knit 的相應項，以降低近距紋理對比。

保留原始 lane 生成、UV frequency、fwidth 與 footprint thresholds；不將紋理改為 mip texture，也沒有新增 resource 或 shader entrypoint。

## 未修改項目與原因

- baseDensity=0.966、view-angle coverage 與 stretch retention：仍是 legacy visual heuristic；照片不足以推出物理 opacity／porosity。
- F0、wale/course roughness、GGX／Smith／Schlick、方向光近似：截圖沒有受控 BRDF／光源資料，故不以視覺印象擬合物理參數。
- alpha output、SRC_ALPHA／INV_SRC_ALPHA blend、LESS_EQUAL、depth-write disabled、far/near leg ordering、兩面 pass、intact-yarn shadow 與 skin receiver：目前 renderer 已有完整管線，沒有證據要求重寫。
- 上部深色帶、膝部局部透出：照片無法判定 panel／reinforcement／double layer，也無法量化孔隙或透射，因此未新增 zone mask、panel model 或 knee transmission。
- 未修改 docs/DEEPPSEEK_ADV.md；該文件的現有內容只作為既有模型設計背景，這一輪不是逐條比較 DeepSeek 建議。

## 遞迴影響檢查

已檢查 active hosiery PS entrypoint、四個 detail lanes、PS derivatives、alpha／coverage 輸出、C/HLSL constant-buffer 與 vertex input ABI、renderer 的 blend／depth／cull state、遠近腿繪製順序、yarn-shadow caster／skin receiver，以及 silk.html 的 legacy hosiery shader 段落。

本次 HLSL 修改只新增三個 shader-local static constants，並調整既有 coverage／color 輸出項。沒有更動 C source、cbuffer fields、vertex layout、shader resource slots、samplers、textures、CSO packaging、renderer state、pass order、資源生命週期或 pointer/camera／simulation code。

同步更新：
- docs/IMPLEMENT_DETAIL.md：記錄現行 dye／detail gains 與不變的 rendering contract。
- docs/HOSIERY_DENIER_AND_RENDERING.md：新增本次圖像對照、未校準視覺調整及驗收限制。
- docs/D3D_11_1_OPT_GUIDE：補充此類 PS response gain 不應與物理參數或效能優化混淆。
- docs/WORK_STATUS.md、docs/WORK_LOG.md、本報告：記錄 source slice 與驗收界線。

## 驗證狀態

完成 GitHub source update、字串 replacement guard、source-level scope 檢查與更新後 read-back。尚未完成：

- UCRT64 scripts/build.sh debug／release；
- SM5.0／D3DCompile shader compilation；
- Windows D3D11.1 FL 11_1 runtime；
- post-change near/far screenshot comparison、GPU profiling 或 physical sample calibration。

目前 tests/compile.log 記載的 3,388,966 assertions 與 19 個 shader entries，以及 tests/debug.log 的 FL 11_1 runtime，都是這次 HLSL 修改前的人工測試結果；沒有修改兩份 log，也沒有把它們當成本次修改的 PASS。

## 下一個實機驗收

在目標 Windows/UCRT64 重新執行 Debug／Release build。若 build 成功，沿用與原圖相同的 viewport、相機、腿部姿勢及距離，輸出：

- tests/test_general_debug3.png：近距離大腿／絲襪紋理，與原 debug1 相同視角。
- tests/test_general_debug4.png：遠距離雙腿整體光澤與色調，與原 debug2 相同視角。

新圖回來前，只能稱這次改動為 visually guided source candidate，不能宣稱實機畫面已改善或驗收完成。
