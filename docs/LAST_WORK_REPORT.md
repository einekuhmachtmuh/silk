# Latest Work Report — 2026-12-19

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev  
工作範圍：先記錄使用者回報的 skirt triangle-clearance／Debug／Release 結果，再依 IMPLEMENT_PLAN Stage 3B、IMPLEMENT_DETAIL §4.3、SILK_REF §14.7.3 實作 canonical cross-chart rise-patch topology builder，加入 regression source 並更新相應文件。

## 0. 結論

- **本輪新增 rise-patch topology builder source。**\`silk_stocking_build_rise_patch\` 以 hit triangle 最大 barycentric vertex 對應 canonical rise ID，依來源 ellipsoid support 與 adjacency 做 BFS；建立代表 node、兩張 hosiery chart 的 copy descriptors、patch-local neighbors、weights、anchor chart／component offset 與 owner mask。Builder 有 input validation、transactional allocation／failure 與 idempotent destroy。
- **rise patch 尚不是可互動的拖拉功能。**它只使用 rest positions 建立 topology；尚未連接 Win32／app interaction owner，沒有 deformed-position picking、drag plane／target、solver、particle update，也不會把動態代表位置同步回 chart copies。這些工作不能由 topology builder 代替。
- **裙腰／褲襪交界沒有因本輪實作而修復。**使用者回報的 triangle-ray 診斷在 1,153 個指定 rest-pose samples 全部 hit，minimum clearance 為正，max penetration 與 hull underestimate 均為 0；但使用者也回報畫面現象仍存在。這不構成 continuous surface collision 或 GPU rasterization 無縫隙的證明，故沒有改 skirt／hull geometry。
- **本輪新增的 rise-patch regression 尚未編譯或執行。**使用者提供的 2,707,463 assertions、Debug／Release build 與 PE 結果發生在 rise-patch builder 加入前，不能當作目前 HEAD 的驗收結果。沒有新增 log／截圖上傳；remote 的 tests/compile.log 與 tests/debug.log 仍是舊紀錄。

## 1. 使用者回報的前一版驗證結果

使用者提供的 \`math_test\` 輸出：

\`\`\`text
skirt/triangle-clearance samples=1153 hits=1153 misses=0 candidate_triangles=1012294 min_clearance=0.00614155315 column=261 t=0.50 mesh=stocking_right triangle=33624 max_penetration=0 max_hull_underestimate=0 column=0 t=0.00 mesh=none triangle=18446744073709551615
math/profile/geometry/skirt tests passed: 2707463 assertions
\`\`\`

同時回報 Debug／Release 均編譯成功，PE 結構／匯入檢查符合預期；畫面上原有的裙襬／褲襪可見現象仍存在。使用者未上傳新 log 或實機截圖，因此 remote branch 的 \`tests/compile.log\`、\`tests/debug.log\` 未被本輪輸出取代。

解讀範圍：

- 1,153 個取樣點全部有直接 triangle hit，未出現 ray miss。
- 取樣點的 minimum radial clearance 為正值 \`0.00614155315\`，位置為 column 261、segment fraction 0.50、\`stocking_right\` triangle 33624。
- 該組取樣的 maximum penetration 與 maximum hull underestimate 皆為 0。這表示該組 sample 沒有量到 skirt seam radial support 被來源 triangles 穿出，也沒有量到 polar hull 在該 sample 低估 triangle support。
- 這仍只涵蓋指定的 seam vertices／segment midpoints、八組靜態 meshes、水平 radial rest-pose query；不涵蓋連續 seam segment、整片裙面、動態 pose、waistband 其他 rows、GPU rasterization、transparent blending 或 draw-order／depth interaction。不能因此宣稱畫面細縫已解決。

## 2. 本輪原始碼實作

### 2.1 \`src/stocking.h\`

新增：

- \`SilkStockingRisePatchNode\`：canonical stitch ID、representative chart／vertex／row、local-neighbor range、chart-copy range、node/load weights、rest normal、displacement 與 velocity。
- \`SilkStockingRisePatch\`：owned nodes、neighbors、\`SilkRiseStitchCopy\` descriptors、counts、anchor xyz-component offset、anchor chart index 與兩張 chart 的 owner bitmask。
- \`silk_stocking_build_rise_patch\`／\`silk_stocking_destroy_rise_patch\` API。

Copy descriptors 直接沿用 \`SilkRiseStitchCopy\`，避免重複定義與 graph copy 格式漂移。Chart index 0 對應 side=-1，1 對應 side=+1；mask bit 0／1 分別代表左右 chart。Anchor offset 是三倍 vertex index 的 xyz-component offset，不是 vertex index 或 byte offset。

### 2.2 \`src/stocking.c\`

Builder 的輸入檢查包括：

- graph arrays／counts、兩個 mesh 的 side／vertex counts／rest arrays。
- pick disposition、left／right surface、triangle index、triangle vertex IDs、barycentric range／sum、UV 與 barycentric position 一致性。
- dominant barycentric vertex 的 rise ID 必須有效；最大值相等時保留原始 triangle corner 的第一個 maximum，符合 HTML ternary selection。

BFS／node construction：

1. 從 selected chart 的 dominant-barycentric vertex 取 canonical rise ID。
2. 每個 stitch 使用第一個 graph copy 對應的 mesh rest position／normal 作 representative，metric 為 \`sqrt(((x-cx)/.68)^2 + ((y-cy)/.73)^2 + ((z-cz)/.68)^2)\`。
3. 若 \`d >= 1\`，不加入 patch，亦不展開該 stitch 的 adjacency；若 \`d < 1\`，先 enqueue adjacency，再執行 source height exclusion。這個順序保留了 HTML 在 tights top 以上仍可穿越 graph adjacency 的行為。
4. HTML 常數為 \`navelHeight=4.187\`、\`skirtFrontWaist=navelHeight-.149\`、\`tightsTop=skirtFrontWaist-.023=4.015\`；\`y >= tightsTop-.012=4.003\` 的 stitch 不加入 nodes。
5. Included nodes 保存 \`(1-d)^2.35\` node weight、\`(1-d)^1.35\` load weight、zero displacement／velocity、representative rest normal、全部 chart copies；neighbors 轉為 patch-local node indices。
6. Patch 記錄所有已包含 copy 的 chart mask，並保留 hit anchor 所屬 chart 與 \`3 * vertex_index\` offset。

記憶體所有權採 temporary aggregate：nodes／neighbors／copies 均由 patch 持有；任一 validation／allocation／graph range failure 都清除暫存且不改 destination。Destroy 可重複呼叫。Builder 不改 scene graph 或 mesh owner。

### 2.3 \`tests/math_test.c\`

新增真實 scene graph regression：

- 尋找 y 範圍內、同時具有 side=-1／side=+1 copies 的 joined stitch，建立 indexed triangle vertex pick。
- 驗證 anchor chart／xyz offset、兩張 chart 的 owner mask、node representative、row、rest normal、weights、zero displacement／velocity。
- 比較 patch copy descriptors 與原始 canonical graph copies。
- 驗證每個 patch-local neighbor 都對應 graph 上的 adjacency edge，並確認 patch nodes 遵守 \`y < 4.003\` cutoff。
- 覆蓋 invalid barycentric input、occupied destination、不修改失敗目的物及 idempotent destroy。

本 regression 尚未由目標 UCRT64 編譯／執行，assertion 結果未知。使用者提供的 2,707,463 assertions 早於此 test source。

## 3. 影響面與未修改項目

- \`Makefile\` 原本已把 \`src/stocking.c\` 納入 production app 與 math test；新增 API／test 不需增加 translation unit 或改 build graph。
- \`src/win32_app.c\`、\`src/app.h\`、\`src/main.c\` 未修改。沒有把 patch allocation／BFS／solver 工作放進 WndProc；兩種 patch builder 仍未由 Win32/app 呼叫。
- \`src/renderer_pick.c\` 仍是 static rest-mesh picker；尚無 deformed-position query、BVH/refit 或 current-pose surface correspondence。
- 未修改 camera、pointer capture cleanup、renderer、HLSL、\`silk.html\`、skirt／waistband／hull geometry、build scripts、\`tests/compile.log\` 或 \`tests/debug.log\`。
- 沒有執行 D3D11 app、沒有新實機畫面，也沒有 GPU／CPU performance benchmark。白色 diagnostic clear color 與既有 camera acceptance invariants 保持不變。

## 4. 文件同步

- \`docs/IMPLEMENT_DETAIL.md\` §4.3：記錄 builder 的輸入契約、BFS／height cutoff、copies／neighbors、ownership 與尚未整合的界線。
- \`docs/IMPLEMENT_PLAN.md\`：更新 Stage 2 使用者回報的 triangle diagnostic 結果，以及 Stage 3B rise-patch source／未驗收狀態；Stage 4 仍等待互動／solver prerequisites。
- \`docs/SILK_REF.md\` §14.15：更新 stocking module 與 regression quick index。
- \`docs/WORK_STATUS.md\`：分別記錄 user-reported skirt test 與本輪新增尚未執行的 rise regression，更新目前已落地／尚未完成項目。
- 本文件完整取代前一份 \`LAST_WORK_REPORT.md\`。

## 5. 變更提交

以下為各檔目前最後一次更新的 commit：

- \`src/stocking.h\` — \`69c884d6c463be768cbe9115ee8ab3fe458d0a76\`
- \`src/stocking.c\` — \`5aa1267dc17446f2eed8fff59fc02f7d0b0580a7\`
- \`tests/math_test.c\` — \`9989b4fa2de3be05e5bab59baafd9bea55239ed9\`
- \`docs/IMPLEMENT_DETAIL.md\` — \`fb20b5128f8857324c4a8ebfb8f9a74d6f7562dc\`
- \`docs/IMPLEMENT_PLAN.md\` — \`9b423c0bd00984f2087f40abedf606900d164667\`
- \`docs/SILK_REF.md\` — \`b11176841096a2b9eb671a3dd63129d4e017767c\`
- \`docs/WORK_STATUS.md\` — \`71c15005a51f8df1ee516ea6bfbb865479be20a2\`

## 6. 驗證狀態

| 項目 | 狀態 |
|---|---|
| WORK_PROMPT → LAST_WORK_REPORT → WORK_STATUS → debug.log → compile.log 順序閱讀 | 已完成 |
| IMPLEMENT_PLAN／IMPLEMENT_DETAIL／SILK_REF 與相關 HTML／C source 閱讀 | 已完成 |
| Rise-patch builder／header API | 已提交 |
| Cross-chart rise-patch regression source | 已提交，未編譯／未執行 |
| 使用者回報的 skirt triangle diagnostic／2,707,463 assertions | 使用者已回報 PASS；發生於 rise-patch source 加入前 |
| 使用者回報的 Debug／Release／PE 檢查 | 使用者已回報成功；未上傳新 log |
| 本輪 HEAD 的 UCRT64 Debug／Release build | 未執行 |
| 本輪 HEAD 的 math_test | 未執行；新 assertion 結果未知 |
| D3D11 runtime／新截圖／visual acceptance | 未執行／未收到 |
| skirt／waistband／hull production geometry fix | 未修改；畫面現象仍未解決 |

本工作環境無法解析 \`github.com\` DNS，嘗試 clone working tree 失敗；亦沒有目標 Windows UCRT64／D3D11 toolchain。因此可以由 GitHub connector 確認 source／docs 已提交，但不能宣稱本輪程式已 build、test 或 runtime PASS。Remote \`tests/compile.log\`／\`tests/debug.log\` 仍是較早紀錄，不應將其當成目前 HEAD 的驗收。

## 7. 下一步

1. 在目標 UCRT64 主機執行 \`./scripts/build.sh debug\`、\`./scripts/build.sh release\`，並執行完整 \`math_test\`；先確認新增 rise-patch regression 編譯／通過，再更新並提交對應的人工 \`tests/compile.log\`。不要沿用前一版 2,707,463 assertions 作為新 source 的結果。
2. 若 topology regression PASS，進入 Stage 3B app/input owner：定義 patch type／patch lifetime、owner mesh mask、pointer down／capture／up／cancel／lost-capture／focus-loss 的 state transition，且維持已驗收 camera controls。避免在 WndProc 內建 patch 或執行 solver。
3. 接續建立 deformed-position picking、固定 drag plane／target、bounded no-tear input 與 CPU stocking solver；在每個 fixed-step 中更新 canonical representative 並同步所有 rise chart copies。
4. 之後再接 release settling、pose/reflex、stocking contact producer 與同 substep skirt coupling。裙襬目前的正 clearance 結果不支持任意擴大 hull；若視覺縫隙仍在，後續需轉向 raster coverage／depth／opaque pass 的獨立證據，而非把 sample result 當成完整 surface proof。

**最終狀態：rise-patch topology builder 與 regression source 已提交，文件已同步；新程式尚未 build／test，互動／solver 未接通，裙腰／褲襪畫面現象仍未解決。**
