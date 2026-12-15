# 最後工作報告

日期：2026-12-16

## 本次基準

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 本次起始 HEAD：`a2b6526702669c07aa34b4edcce3906cddc66495`
- `silk.html`：重新取得完整檔案，並追蹤應用程式內的 `legPatch()`、`beginGrab()`、`clearLegSurface()`、`clearPatchFaces()`、`physics()`、`animate()`。
- 既有實機錯誤圖：`tests/result/test11_1.png`（blob `ee78f277b9b1556e53799b3237df8c2697a6710f`）、`tests/result/test11_2.png`（blob `1c88c3a40721a6721ace39210735676cb1c1c7b6`）。這兩圖是本次分析的既有問題基準，不是本次工作造成。

## 優先項目與根因假說

依 `docs/IMPLEMENT_DETAIL.md` 第 12 章，選定 `SILK_REF.md §14.7 face-interior correction`。截圖顯示受拉與未受拉交界有局部輪廓／折面異常；相較材質或 lighting，face-interior correction 更直接參與受拉 quad 的 peer-leg contact 幾何修正。

原始 HTML `clearPatchFaces()` 對單一 contact sample 求出一個投影位移，並把相同 x/z 位移加到該 sample 的全部來源頂點。舊 Native 則對每粒子 gather，先依該頂點碰撞 sample 數取平均，再乘該粒子自己的 `patch_weight`。因此同一 sample 的共享邊兩端因權重不同可能收到不同位移；不同頂點的 sample 數不同也會再改變貢獻。這直接改變共享邊幾何，是與截圖相符、可從程式推導的具體缺口，但仍是待實機驗證的根因假說，不能當作已證實的視覺修復。

## 本次程式修改

- `shaders/cloth_cs.hlsl`
  - 每個 edge midpoint 的共同 sample weight 取該 sample 兩個參與頂點 `patch_weight` 的算術平均；triangle centroid 則取三個參與頂點的算術平均。
  - 將 sample projection correction 乘上共同 sample weight，再讓該 sample 的所有來源頂點收集同一修正向量。
  - per-particle gather 改為累加所有 incident contact sample correction；不再除以每個粒子的 `correction_count`，也不再作第二次 per-particle `patch_weight` 縮放。
  - 保留粒子 patch membership gate、own／peer radial projection、每粒子唯一 destination writer、source SRV／destination UAV ping-pong 及最多三輪 face-correction dispatch。沒有新增 atomics、shared UAV write race 或 CPU readback。
- `tools/shadercheck.c`
  - 保留 held-cloth integration 與 release recovery WARP tests。
  - face-contact 測試改成單一 edge-midpoint 穿透 fixture；兩端權重不同，逐項驗證兩端輸出位移相等、符合共同平均權重的預期值、patch 外與 peer leg 不變。
  - 此 fixture 是 solver 單元回歸，不等同於完整真實 pose 的畫面驗收。

## 文件同步

- `docs/IMPLEMENT_DETAIL.md`：同步 §8.2 HLSL 函式與行號、§8.3 GPU/reference 差異、§11 WARP regression 說明、§12 優先缺口分析及表格、§13 驗證限制。
- `docs/SILK_REF.md`：保留 HTML 的原始 serial in-place 契約；同步 §5.5、§9.12.2 與 §14.7.2 的 Native mapping／parallelization 說明，避免把舊 per-particle average 描述當作現行實作。
- `docs/LAST_WORK_REPORT.md`：依要求完整覆寫，不 append 舊報告。

## 驗證狀態

- 本次修改未在本地 MinGW UCRT64 執行 `bash scripts/build.sh release`。GitHub Actions workflow #707（run `49674765032`）已由 commit `520277c99c8e334aa41f97d8c3a5d3fe71545881` 觸發；最後檢查時仍在執行，尚無 shader compilation、WARP regression、build/package 的最終結論。
- 本執行環境沒有目標 Windows UCRT64／DirectX GPU，無法直接執行實機程式或比較 test11 同路徑畫面。
- WARP 通過只代表隔離 fixture 的共同位移／權重行為及測試執行路徑通過，不代表 `test11_1.png`／`test11_2.png` 的實機視覺問題已解決。

## 尚未證明的事項

1. Native 仍以同一 source snapshot gather 本輪 samples；HTML 則依 face/sample 順序 serial in-place，後續 sample 會讀到較早 sample 的變更。兩者仍非逐步數值等價。
2. Sample-level average taper 是保留 Native 平滑邊界的 GPU 適配，不是 HTML 原始規則；其對整體布面輪廓的效果必須實機核對。
3. 未在目標 GPU 重現同一 camera view 與 pointer trajectory；不能宣稱截圖中的異常已消失。
4. 尚無 GPU timestamp、CPU profiling 或 frame-time benchmark；不能宣稱效能提升。
5. 尚未建立整個 native solver 每個 1/90 s 的 position／velocity／normal／contact field reference 對照。

## 下一步

CI 通過後，仍須在目標 GPU 以相同視角與 pointer trajectory 比較既有異常區域；若仍有折角，再以相同 input snapshot 比較 HTML serial sample mutation 與 Native gather-sum 的逐輪輸出，不應先改動材質或 skirt。
