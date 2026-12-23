# 本輪工作報告（2026-12-23）

## 結論

已在本專案分支 `native-d3d11-stable-0.0` 將 hosiery main-surface alpha 與局部 solver stretch 解耦，針對母分支 `native-d3d11-dev/tests/test_tightsReflex_release2.png` 所示的矩形露膚／細縫修正一項有力候選根因。這是 source-integrated 修正，尚未經目標 Windows build、SM5 compile 或 GPU screenshot 驗收；不能宣稱實機問題已解決。

## 診斷依據

舊 `hosiery_ps_main` 以 `R(e)=1/(1+2.65*clamp(stretch,0,5))` 轉換局部 solver stretch，再用 `thinSheet` 改變 alpha，並將 stretched-knit contribution 加入 alpha。Stretch 只在活動 patch 的 nodes/copies 更新，因此透明度可能呈現 patch 的矩形邊界。以 baseDensity=.966、正視角、忽略其他 detail term 計算，e=.5／1.0 時舊 sheet coverage 約為 .766／.604。

這是由 source formula 推導的 conditional hypothesis，不是 screenshot pixel alpha 證據。已檢查 geometry／rise bridge／pose／renderer transparency path，但目前沒有足夠證據支持任意修改 topology 或 depth state。

## 實際修改

- `shaders/hosiery.hlsl`（commit `f868e416963e984ff4cd23c488f6ac0413808552`）：移除 `thinSheet` alpha transform 與 stretched-knit alpha contribution。Main alpha 現由 view-angle density 與靜態 knit／slub／loop detail terms 計算並 clamp 至 0…0.98。
- 保留 stretch 對 diffuse stretch-color cue、rest-wale tangent relaxation 的用途。獨立 `hosiery_shadow.hlsl` 仍以 stretch 建立 intact-yarn shadow coverage；沒有混改 skin-side shadow path。
- 未修改 geometry／rise bridge／body pose／solver／renderer blend-depth-cull states／camera／pointer／C-HLSL ABI／input layout／CB／resource slots／shader entrypoints／CSO／build scripts。
- 同步 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`HOSIERY_DENIER_AND_RENDERING.md`、`D3D_11_1_OPT_GUIDE`、`WORK_STATUS.md`、`WORK_LOG.md`。人工 `tests/compile.log`／`tests/debug.log` 未修改。

## 遞迴影響檢查

Read-back 確認 HOSIERY PS 不再使用 stretch-derived alpha retention／thin-sheet term；`retained` 僅保留於 diffuse color cue。VS／PS signatures、C/HLSL ABI、input layout、CB、resource slots、blend/depth/cull states 未改。Pixel derivatives 仍留在 PS。本輪是材質語意修正，不是 optimization，沒有提出效能改善主張。

## 驗證限制與下一步

- 已完成 GitHub source read-back 與文件同步；沒有執行 Windows/UCRT64 Debug／Release build、D3DCompile SM5.0、math regression、D3D11.1 runtime 或 GPU pixel comparison。現有人工 logs 不涵蓋本輪修改。
- 需在目標機重建 Release，於與 release2 相同 scene／camera／zoom／lighting／pose／input sequence 下擷取 `tests/test_tights_reflex_01.png`（重現原問題狀態），並於同一互動釋放後完全 park／settle 時擷取 `tests/test_tights_reflex_02.png`。
- 若相同位置仍露膚，下一輪先提供 hosiery-only、skin-only、depth／coverage diagnostics，再區分 mesh topology、depth occlusion、shadow coverage 與 rasterization；不以任意 mesh offset 或 alpha 補丁掩蓋。
