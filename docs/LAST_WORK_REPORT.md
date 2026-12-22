# Native D3D11 工作報告（2026-12-22）

## 1. 本輪結論

本輪處理使用者回報的 direct skirt drag regression failure。Source audit 顯示，原測試把 PAVA 的 hem control-angle minimum gap 錯誤套用到後續 height-dependent twist 完成的 render row，且原 cyclic unwrap 會把任意角度倒退當作 seam。本輪已修正測試判定、增加可定位的 failure diagnostics，並同步實作規格與 source index。

**尚未取得目標端重新執行結果。** 因此只可稱為 regression expectation 的 source-level correction，不能稱為 Debug math suite PASS，也不能宣稱裙子 mesh inversion 已排除。

## 2. 測試基線與本次錯誤

使用者本次回報：

```text
./build/math_test.exe
FAIL tests/math_test.c:3774: angle - previous_angle >= 0.00065
FAIL tests/math_test.c:4664: silk_test_skirt_direct_drag(&simulation, &hull)
make: *** [Makefile:145: test] Error 1
```

本 branch 當前人工 logs 仍為：

- `tests/compile.log` blob `a8194da424e09fd4e489a88644a003080a760be8`：記錄之前 Debug build、3,272,347 assertions、jobs／wool／Win32 input tests、19 個 SM5.0 entries、package／PE audit PASS。
- `tests/debug.log` blob `8ac9f9cc82b433ec524547b0122c473bdf350eb6`：記錄之前 D3D11 FL 11_1 runtime，多次成功的 stocking／skirt interaction，最後一次 skirt flush E_FAIL。
- 這兩份人工 log 尚未包含使用者本次 standalone math-test failure，也未覆蓋本輪 source changes；本輪沒有修改或覆寫它們。

## 3. Root cause analysis

### 3.1 0.0007 rad 的適用範圍

`silk_skirt_separate_panels()` 先對 transformed hem-angle control sequence 做六輪 pairwise separation，再用 PAVA 投影成有週期端點與最小 0.0007 rad gap 的單調 control sequence。

但之後 `silk_skirt_separate_panels_column_range()` 會對每個 render vertex 依自己的 y 計算 height-dependent twist weight，再把 hem angle 混合至該欄 waist angle。相鄰欄的 y／weight 不同，因此最終 render row 的相鄰角差可以小於 0.0007 rad，甚至小於測試原先要求的 0.00065 rad；這本身不表示角度順序已倒置。

同 branch `silk.html` 的 `separatePanels()` 也採取相同順序：先對 hem angles separation／clamp，再逐欄逐列做 height-dependent hem-to-waist interpolation，最後 radial collision。這項查核用來核對既有 render 行為，不把 HTML solver 當成物理模型規範。

### 3.2 舊 regression 的第二個缺陷

舊測試使用：

```c
while (angle <= previous_angle)
	angle += TAU;
```

這會把任何局部角度倒退都當成週期 branch cut，可能掩蓋真正的 local inversion。原 assertion 也沒有輸出實際 angle gap，因此僅憑使用者提供的 failure line，無法判斷該 pair 是「正但小於 0.00065」還是「真正負向倒退」。本輪沒有足夠數值證據替這兩種情形作追認。

## 4. Source changes

### 4.1 Regression

`tests/math_test.c::silk_test_skirt_direct_drag` 現在：

- 只檢查 576 個唯一 hem-row vertices，不把 duplicated seam endpoint 當作另一個獨立欄位。
- 計算相鄰 atan2 差值；只有跨越 ±π branch cut 時才加／減一整圈。
- 要求每個 signed cyclic angular step 嚴格大於 0。
- 另外檢查最後一個唯一頂點到第一個頂點加 TAU 的 seam closure gap 嚴格大於 0。
- 若發生 local inversion，輸出 column、signed step、前後角度；若 seam closure 反向，輸出 seam gap。

因此合法但小於 0.00065 rad 的正間距不再誤報；真正負向角差仍會令 regression 失敗。

### 4.2 Runtime source

`src/skirt.c` 只增加註解，說明 PAVA 的 0.0007 rad 下界屬於 pre-twist hem control sequence，並不是 final render row 的固定 gap。PAVA、height-dependent twist、collision、render position、normal、bounds、hem-facing、edge-profile 的 runtime 行為均未改。

### 4.3 Commits

- [6b35a45](https://github.com/einekuhmachtmuh/silk/commit/6b35a45554bbfc3086999b6e4aa9b99d35821678)：cyclic hem-order regression。
- [082c08b](https://github.com/einekuhmachtmuh/silk/commit/082c08b4ea7c924bad0b06a4d43dc0b1cf489f42)：修正 regression diagnostic newline。
- [b250897](https://github.com/einekuhmachtmuh/silk/commit/b2508976bfcf7a28db9698cccce8ba5067c83c6b)：PAVA minimum-gap scope comment。
- [dca096c](https://github.com/einekuhmachtmuh/silk/commit/dca096ca9f483e0e3dfca0285c3a7a8c1f995ee4)：更新 `IMPLEMENT_DETAIL.md` §5.5–5.6。
- [540d6ef](https://github.com/einekuhmachtmuh/silk/commit/540d6ef30ac9b3c59add3afb3002535123c7eae4)：更新 `SILK_REF.md` source／test locators。
- [d2ac4c0](https://github.com/einekuhmachtmuh/silk/commit/d2ac4c01e8c5e364a5ef3b26f244e3502d02c1c5) 與 [8d88f3e](https://github.com/einekuhmachtmuh/silk/commit/8d88f3ec3dbc55812ca57c5413c81155c4a5a56f)：更新 `WORK_LOG.md`。
- [d422e27](https://github.com/einekuhmachtmuh/silk/commit/d422e27a0b0cddd74b27ccd1973e59505c4e2622)：更新 `WORK_STATUS.md)。

## 5. Recursive impact review

- 沒有改 skirt PBD node／link topology、constraint traversal、drag pin state、fixed-step transaction、collision hull、render mapping、height-dependent twist 或 renderer vertex／index ABI。
- Regression 仍在相同的 near-limit target、8 fixed steps、render flush 後執行；只把錯誤的 final-row fixed-gap requirement 改成 cyclic non-crossing invariant。
- 沒有修改 `silk.html`、hosiery／其他 HLSL、CSO、build scripts、camera／Win32 input 或 foundation branch source。
- 白色 diagnostic background、固定相機／pointer 互動契約與其他專案 scope 均未變。

## 6. Validation boundary

- GitHub read-back 已確認修改後的 C source、測試與文件。
- 另以獨立 synthetic numeric check 驗證測試 predicate：576 點、正向且小於 0.00065 rad 的相鄰間距可通過；注入 -0.0001 rad 的 local reversal 會被拒絕。這只驗證判定邏輯，不是 C executable 或目標 GPU 測試。
- 本工作環境沒有 Windows／UCRT64 compiler／runtime；未執行 `scripts/build.sh debug`、`math_test.exe`、jobs／wool／Win32 regression、SM5 compilation、Release build 或 D3D11 runtime。新測試尚未取得 target-side PASS。
- 本輪沒有新實機畫面；純數值 regression 不需要截圖。

## 7. Next gate

在目標 Windows/UCRT 主機執行 `scripts/build.sh debug`。依專案規定，此命令會自動執行完整 regression suite。

- 若新的 cyclic-order test PASS，表示本次失敗是舊測試對 final row gap 的錯誤假設；再繼續 IMPLEMENT_PLAN 的 contact／garment integration 工作。
- 若測試仍失敗，新的 diagnostic 會輸出實際 column 與 signed angle step。若為負值，代表 height-dependent twist／collision 後仍存在真實 local inversion，屆時才針對該幾何路徑修正 production algorithm；不可再放寬測試或只降低 gap threshold。
- 目前 WORK_STATUS 已標示 Stage 5 correctness freeze 尚未完成。未取得這個 deterministic regression 的目標端結果前，本輪不再改 authoritative skirt／hosiery solver，避免在尚未分清 test-contract failure 與真實 geometry inversion 時擴大變更。

**本輪狀態：regression 判定已修正並提交；目標端測試待執行；裙子實際是否仍有局部 hem inversion 尚待新 diagnostic 確認。**
