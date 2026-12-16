# 本次工作報告：test10_1／test10_2 皮膚與內褲穿出問題的幾何核對

## 基準與工作範圍

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 本次核對起始 HEAD：`141198cb34ffaeb3cd0581119c57120c71e805e1`
- 參考：`silk.html`、`docs/SILK_REF.md`、`docs/IMPLEMENT_DETAIL.md`、`tests/debug-run.log`、`tests/result/test10_1.png`、`tests/result/test10_2.png`
- 本次更新：`docs/IMPLEMENT_DETAIL.md`、本報告。

## 已執行

1. 先讀取本分支原有 `docs/LAST_WORK_REPORT.md`，再確認 branch 最新 HEAD；最新 commit 是 debug log 更新，不是先前報告記錄的 8b57ff...。
2. 核對 `silk.html` 的 `grid()`、`legPoint()`、`tightsGeometry()`、`tightsSupport()`、`createLeg()`、`modalBriefs`。
3. 核對 native `src/geometry.c` 的 skin、stocking、brief mesh 建構與 fitted-triangle sampling。
4. 對照兩邊的 vertex chart、quad triangulation、medial face exclusion、course/rise mapping、surface offsets、brief panel/saddle/binding 與法線處理。
5. 更新 `docs/IMPLEMENT_DETAIL.md`，記錄本次 source-level 比較、差異與尚未證明的事項。

## 靜態比較結果

- Skin chart 兩邊均為每腿 128×140 cells、129×141 vertices，quad 對角線與 medial face exclusion 判斷相同。
- 大腿 skin 的 course-height、arch correction、anterior fairing、inguinal recess、posterior seat/fold、stance height 及 slice sampling 均找到 native 對應。C 多了 arch radius 的除零 guard。
- Stocking 的 course/rise mapping、低位 0.004 radial gap、高位 tights support、finite-difference normal、seam blend、anterior normal blend 及 over-brief offset 均找到 native 對應。
- Brief 的 fittedTriangle 與 native mesh-triangle sampler 使用相同 triangle selection、barycentric weights、normal interpolation、welded centerline attenuation 及 ease displacement；brief panels、saddle joins、gusset、bindings 與局部 normal averaging 亦有對應。
- 發現 HTML 將 saddle 外側未使用的 stocking chart vertices 設為零向量；native 仍計算這些 vertices 的 tights support。相同 medial face exclusion 使該區域不進入可見 triangle index list，故目前不能把它認定為可見穿出根因。

## 尚未完成及明確限制

**本次沒有完成問題修復。** 有兩項工具／環境限制：

1. GitHub file connector 可確認兩張 PNG 存在並讀到檔案 metadata，但拒絕 PNG binary bytes（Git blob／contents API 回傳非 UTF-8 binary）。因此無法實際檢視 test10_1／test10_2 像素，也沒有從截圖量測穿出區域。
2. 本次沒有可用的 MSYS2 UCRT64 執行環境，沒有執行 `bash scripts/build.sh`，亦未取得同姿態 runtime 截圖。

此外，source-level 對應尚未等於逐頂點／逐三角形的數值比較；尚未建立兩邊 mesh snapshot、局部 signed-distance、triangle intersection 或 skin/brief/stocking 的 pairwise proximity report。

因為目前沒有可證明的可見幾何錯誤，本次沒有修改 C/HLSL mesh 生成公式；沒有任意加厚絲襪、擴大偏移或移動內褲頂點。避免將症狀掩蓋成另一個幾何錯誤。

## 驗證

- 已確認 branch 起始 HEAD 與檔案路徑。
- 已完成指定 HTML 與 native 幾何函式的 source-level 靜態核對。
- 已更新 `docs/IMPLEMENT_DETAIL.md`。
- 未執行 build、WARP/C tests、實機 render 或 test10 圖片視覺驗證；不得宣稱修復成功。

## 下一步必要資料與方法

需取得 `test10_1.png`、`test10_2.png` 可讀取的 binary（例如直接作為對話附件提供），並在相同 camera/presentation state 下輸出 HTML/native 的 skin、stocking、brief vertex positions 與 triangle indices。先對大腿內側與 posterior brief 區域作局部 triangle proximity/intersection 與 signed separation 比較，定位第一個幾何差異，再只修改該差異的來源。修改後遞迴檢查 body normals、stocking rest particles、stock attributes、stitch graph、leg colliders、brief fitted surface、skirt collision hull、picking，最後執行 UCRT64 build/tests 並重拍相同姿態。
