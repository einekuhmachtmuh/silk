# LAST WORK REPORT

日期：2026-12-22
分支：native-d3d11-dev
工作：回讀褲襪目標照片與 candidate_01/run01 產物，評估實際腿筒比例，補強 recovery report 的比例摘要，並同步更新設計／狀態文件。

## 結論

**保留 candidate_01 的六區 lambda，不再盲目增加腿筒拉伸。** Repository 內既存的 run01 輸出顯示，左右腿筒的 idealized flat-width／axial-length proxy 分別為 0.174867 與 0.173994，落在先前依照片人工估計的 0.16–0.18 範圍內。

這只驗證普通腿筒的平均寬長 proxy；不是整件褲襪平放輪廓已匹配。目標圖包含腰頭、臀片、襠部及兩腿連接區，而目前 POM／atlas 僅涵蓋 saddle start row 以下的普通腿筒。

## 既存 run01 產物回讀

資料目錄：

`tests/regarment/target_8447658270157-1_candidate_01_run01/`

| 指標 | 左側 | 右側 |
|---|---:|---:|
| Mean relaxed circumference | 1.048282179 | 1.050187083 |
| Mean relaxed axial length | 2.997364167 | 3.017884641 |
| Idealized half-circumference／axial-length proxy | 0.174867 | 0.173994 |
| Valid metric elements | 34,960 | 34,960 |
| Invalid metric elements | 16 | 16 |
| Atlas triangles | 28,928 | 28,928 |
| Inverted atlas triangles | 1 | 0 |

比例定義：`r_leg = (0.5 * mean relaxed circumference) / mean relaxed axial length`。0.5 是圓筒平放時前後兩層重合的理想化寬度近似；這個 dimensionless proxy 只涵蓋普通腿筒。兩側 mean relaxed length 都以 model units 記錄，model-unit-to-metre scale 仍未知。

Atlas 有 43,633 unique edges。Mean/RMS/max relative edge residual：
- Left：1.567%／2.757%／26.604%。
- Right：1.421%／2.650%／26.767%。

因此即使平均 residual 不大，局部最大誤差仍約 26%–27%；左側另有 1 個 inverted triangle。每側 16 個 invalid metric elements 均位於 rise bridge；報告分類為 6 個 body/support failures 與 10 個 rest/other failures。這些 invalid element 沒有被放寬 guard、刪面或改拓樸處理。

逐高度 POM 顯示兩側曲線相近。candidate_01 相較 baseline 將普通腿筒 relaxed circumference 大幅縮小，而 axial length 改變較小；目前整體比例已符合粗略視覺區間。由於上部 seat/rise/panty 尚無完整 panel POM，不能由這批數值推論 waistband、臀片或襠部尺寸正確。

## 本輪程式與文件修改

1. 修改 `tests/regarment.c` 的 report writer：在每側 mean relaxed circumference 與 mean relaxed axial length 後，增加 idealized ordinary-leg flat-width／axial-length proxy。輸入必須 finite 且 positive；否則輸出 unavailable，不做除零。
2. 此欄位只讀取既有 POM summary fields，不回饋 lambda，不改 metric、atlas、preset hash 或 CLI 參數；不修改 production geometry、UV、indices、rise graph、P2 intrinsic asset、P3 dressing、solver、HLSL／CSO、renderer、camera／pointer 或 runtime。
3. 新欄位只會在新 source 編譯並重新執行 recover CLI 後，出現在下一次產生的 report。既有 run01 report 未被手動改寫，以免偽裝成新版程式輸出。
4. 同步更新 `docs/GARMENT_RECOVER.md`、`docs/HOSIERY_PHYSICS_ROADMAP.md`、`docs/WORK_STATUS.md`、`docs/WORK_LOG.md`。candidate_01 preset、baseline artifacts、`tests/compile.log` 與 `tests/debug.log` 均未修改。

## 參數決策

- 保留 candidate_01 的 `lambda_course`：ankle/calf/knee/upper_thigh/seat_rise/waistband = 1.28／1.78／1.72／1.75／1.88／1.84。
- 保留 candidate_01 的 `lambda_wale`：1.045／1.055／1.065／1.080／1.120／1.075。
- 不再為了把整體 proxy 壓得更小而加大 lambda。當前普通腿筒平均比例已在目標粗估區間；下一輪的主要誤差來源應由逐高度 POM、atlas residual 及完整 panty/rise panel mapping 判斷。
- 120D 仍只代表 yarn linear density；legacy `elastic=65` 仍不是 constitutive coefficient。沒有修改任何材料常數，也沒有把 lambda 稱為實測伸長曲線。

## 驗證狀態與限制

- 已讀取目標 PNG 及 run01 的 report、preset、POM、axial POM；比對 geometry hash、preset values 與輸出目錄。上述比例由 report 的 mean values 重新計算。
- GitHub source read-back 確認新增 report expression、finite/positive guards 與 C newline escapes；文件已回讀。
- **本輪沒有編譯或執行修改後的 C source。** 目前工作環境無 MSYS2 UCRT64／MinGW-w64 compiler、Windows runtime 或 D3D11 GPU。
- `tests/compile.log` 仍是舊有 238-line Debug／Release build/regression 記錄，沒有本次 recover source；`tests/debug.log` 是 0 bytes。兩者皆未修改，也不作為本輪 source PASS 證據。
- run01 是 repository 中已存在的輸出產物，可用來判讀 candidate_01，但不驗證本輪新增的 report line。沒有聲稱新 source 已通過編譯、CLI、Debug／Release regression 或實機視覺驗收。
- 未做 PNG pixel segmentation、透視校正或真實尺寸標定；0.16–0.18 仍是人工視覺粗估。

## 下一步

1. 在目標 MSYS2 UCRT64 執行 recover build，使用 candidate_01 和獨立輸出目錄重新生成 run02；確認新 report 中的 proxy 與既有計算一致，並完成 preset round-trip／CLI check。
2. 實際檢視新生成的左右 rest-atlas SVG，定位最大 edge residual 與左側 inverted triangle；不要只憑 mean/RMS 判定 atlas。
3. 優先補齊 rise／panty／seat topology 對應與 panel atlas，保留 16 個 invalid rise-bridge elements 作診斷，不放寬 determinant guard、不刪 triangle、不擅改 source mesh。
4. 完成完整 panel 後再做目標圖片的 silhouette segmentation／輪廓誤差比較；在此之前不對 seat_rise／waistband lambda 作無依據的進一步調整。

## Repository references

- [Target image](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/ref/8447658270157-1.png)
- [Candidate preset](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/regarment/target_8447658270157-1_candidate_01.csv)
- [Existing run01 report](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/regarment/target_8447658270157-1_candidate_01_run01/report.txt)
- [Garment recovery specification](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/GARMENT_RECOVER.md)
- [Hosiery physics roadmap](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_PHYSICS_ROADMAP.md)
