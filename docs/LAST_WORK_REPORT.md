# 本輪工作報告：pose-travel regression 與 HOSIERY yarn-shadow caster（2026-12-20）

## 1. 測試問題與修正
- 遠端 source 原先已檢查 pose-travel y 是否落在 leg curve 首末 landmark 之內；此次新增明確 fixed chart domain [0,3.92] guard，landmark guard 保留作第二層驗證。
- `SILK_TEST_CHECK` 失敗會提前返回，所以 `silk_test_body_pose`／外層 scene-owner FAIL 是第一個 invalid-height assertion 的 cascade，未證明存在第二個 body-pose transaction defect。
- 既有 negative／upper-bound invalid query 與 output sentinel 測試保留；新增 exact maximum-height 合法取樣。`make test` 現在每次呼叫都重編 math/jobs test executables，降低舊 binary 造成誤判的可能。

## 2. HOSIERY 外觀進度
- 已存在的部分：黑色 120D source-derived hosiery shader、knit／loop／slub／wale、rest-wale tangent、rise chart、strip reflection、hem／seat contact shading、透明 alpha、雙面 draw 與 far/near ordering。
- 本輪新增獨立 `shaders/hosiery_shadow.hlsl`、shadow VS/PS build rules，以及每腿獨立 1024×1024 RGBA8 intact-yarn coverage RT、R32 depth SRV/DSV、nearest point sampler、fixed softbox caster 與 geometry-version dirty refresh。
- Caster 讀取 current dynamic hosiery vertex streams 的 stretch，輸出 stretch-retained R coverage、G/fray 固定 0 及 D3D depth；未新增 integrity／tear／hole／fray 功能。
- `skin_photo.png`、`skin_grain.png`、`skin_dermis.jpg` 已是從 HTML Data URI 原樣抽出的獨立 skin assets，並由 Makefile stage；不是 hosiery yarn tile。

## 3. 尚未完成（不可宣稱 Stage 3A 完成）
- skin-side depth＋coverage weighted 3×3 PCF 與 HTML `shadowTap` contact attenuation 尚未接線；目前新 target/caster 只建立並更新資料，不會讓 skin 可見地接收 yarn shadow。
- WIC image loading／skin shader sampling、sRGB/backbuffer output verification、目標 120D 實物量測、材質校準、Debug／Release runtime screenshots 尚未完成。
- 現有 192×1 `edgeTexture` 仍是 skirt hem/contact map，不能代替 per-leg yarn shadow。

## 4. 影響檢查
- pose-travel domain guard 僅限制 API 可定義範圍；合法範圍內的 pose formula、generic curve endpoint clamping、body pose transaction、collider／solver／patch／stitch／skirt 未改。
- Test `FORCE` 改善 test executable rebuild determinism，不改 application build／link。
- Shadow caster 只消費 renderer 已有 current hosiery VB streams，不改 CPU authoritative geometry、picker、solver、existing material VB ABI、透明 draw order 或 camera/input。
- Shader blob loader 改用 executable-adjacent path；skin asset loading 尚未實作。Renderer 新增 COM resources 由共同 destroy 釋放；offscreen pass unbind PS resources 並恢復 scene targets／viewport。仍須以 Windows debug layer/GPU capture 核對 resource hazard、matrix handedness、depth/coverage rasterization 與 GPU output。
- 固定 light 與目前沒有 body rotation 的 source scope 下，以 stocking geometry version 做 dirty key；接入 body/light/material 動態後須增補 dirty versions。

## 5. 驗證限制
- 本執行環境無 MSYS2 UCRT64／MinGW-w64、Windows SDK headers、D3D11.1 runtime 或 D3DCompiler／FXC／DXC；沒有執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、shader compilation、PE import audit 或實機測試，不宣稱 PASS。
- `tests/compile.log` 與 `tests/debug.log` 未修改，仍為歷史紀錄，不能驗證本輪。
- 本輪沒有要求或產生實機圖片。

## 6. 目標環境驗證順序
先於 MSYS2 UCRT64 執行 `make test`，確認明確 domain guard、sentinel preservation 及兩個 test executable 的重新編譯；再執行 `scripts/build.sh debug`、`scripts/build.sh release` 及既定 verify/package checks。其後以 D3D11 debug layer／GPU capture 核對 shadow RT/DSV/SRV 無 hazard、matrix UV/depth 方向、coverage 與 far/near material passes；通過後再接 skin PCF 與 WIC skin maps。