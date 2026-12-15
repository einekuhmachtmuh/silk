# 最後工作報告

日期：2026-12-16

## 本次基準

- Repository：`einekuhmachtmuh/silk`
- 工作分支：`native-d3d11-foundation`
- 本次起始 HEAD：`adddb294af3cea8e2487b7d4ca42520bc9c31475`
- 對照舊分支：`native-d3d11-stable-0.0`，起始 commit `673b89d2fa4fc949cc494d3d58eac1e1246e25ab`。
- 兩個分支的 `silk.html` 完全相同，blob 為 `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`。差別在 Native port，不是 reference HTML 版本不同。
- 既有問題截圖：`tests/result/test11_1.png`（blob `ee78f277b9b1556e53799b3237df8c2697a6710f`）、`tests/result/test11_2.png`（blob `1c88c3a40721a6721ace39210735676cb1c1c7b6`）；它們是此次分析基準，並非本次修改造成。

## 舊分支比較與根因

`native-d3d11-stable-0.0` 的舊 `cloth_cs.hlsl` 具有一般 patch／stitch solver，但沒有目前 branch 新增的 own/peer radial collision 與 face-interior correction。故不應直接把舊 solver 整體搬回來，否則會撤銷 Chapter 12 已完成的功能。

目前 branch 的 `silk_leg_collider_radius()` 有一個可直接由程式證明的索引錯誤：

1. `atan2(dx,dz)` 經映射後得到 azimuth sample coordinate，範圍是 0–128。
2. 原程式卻對這個「sample index 單位」使用 HLSL `saturate()`，將它壓縮到 0–1。
3. 後續 `floor()` 與 array lookup 因而幾乎只會讀取 `radial[0]` 或 `radial[1]`，未依碰撞方向選取 129 個 radial samples。

HTML 的 `clearLegSurface()` 使用 0–128 的同一角度索引邏輯。這不是單純參數不同，而是 Native radial field lookup 明確不符合其角度座標定義。對非圓形腿部截面，錯誤半徑會讓 own/peer collision projection 沿錯誤的表面位置推回粒子，足以造成截圖中的局部輪廓／折面異常。這是目前最有直接程式證據的根因；但未經實機畫面重測，仍不能宣稱它是所有畫面異常的唯一原因。

## 本次程式修改

- `shaders/cloth_cs.hlsl`
  - 將 radial sample coordinate 改為 `clamp(angle, 0.0, 128.0)`。
  - 保留 `sample_index=min(127,floor(angle))` 與相鄰 entries 線性插值；角度恰為 128 時由 index 127、blend 1 取到最後一個 sample。
  - 不改動 collider rows、padding、previous-position fallback、face correction、stitch solver、buffer layout 或 shader binding。
- `tools/shadercheck.c`
  - 新增非均勻 radial profile 的 WARP regression：每個 row 的半徑定義為 `0.20 + 0.001*j`，分別驗證 azimuth bins 64 與 96 的投影半徑，並檢查 patch 外及 peer leg 不變。
  - 保留上一輪 face-interior edge-midpoint regression，以及 held integration／release recovery regression。新測試會在 face-interior 測試前執行，並重用既有 WARP buffers。
- 不回退 Chapter 12 已實作的 face-interior correction、stitch topology、雙面 stocking draw、yaw ordering、camera pan、預編譯 shader 與裙布功能。

## 文件同步

- `docs/IMPLEMENT_DETAIL.md`：更新 §8.2 radial lookup 實作說明、§11 WARP regression 描述、§12 根因分析與 radial collision 狀態、§13 驗證限制；Source index 固定至本次程式 commit，移除未重新核實的舊行號錨點並補上 `shadercheck.c` regression link。
- `docs/SILK_REF.md`：更新 §5.4 的 0–128 angular sample coordinate 語意，以及 §14.7.5 的 Native mapping note；保留 HTML 原始行為說明。
- `docs/LAST_WORK_REPORT.md`：依要求完整覆寫本報告，不 append 前次報告。

## 驗證狀態

- 本次新修改尚未在本地 Windows UCRT64／目標 DirectX GPU 執行。
- 上一輪對原始碼基準的 GitHub Actions workflow #707、#708 已成功；它們早於本次 radial lookup 修改，不能當成本次修改的 build 或 WARP 通過證據。
- 本次原始碼 commit `96bf511a732e6687b05341603c309923092b5564` 已觸發 GitHub Actions workflow #709（run `49677053223`）；本報告更新時狀態為 in progress。該 workflow 會執行 source formatting、`bash scripts/build.sh release`、shader compilation、所有 WARP regression、incremental shader compilation 及 packaging；在該 run 完成前不宣稱通過。
- 即使新的 WARP radial regression 通過，也只證明測試 profile 的兩個 angular bins 讀取正確，不能代替實際非均勻腿部幾何的全角度驗收，也不能證明兩張既有截圖已修復。

## 尚未證明的事項

1. 尚未在目標 GPU 以相同 camera yaw/pitch 與 pointer trajectory 重拍既有異常區域。
2. 尚未逐一比較 129 個 radial bins、257 個高度 rows 在所有角度／高度的 Native 與 HTML collider output。
3. HTML face correction 仍是 serial in-place；Native 仍是 source-snapshot gather-sum 與 sample-level taper，並非逐步數值等價。
4. 尚無 GPU timestamp、CPU profiler、frame-time 或 bandwidth benchmark；不能宣稱效能提升。
5. 尚未建立完整 reference/native 每個 1/90 s 的 position、velocity、contact field、normal 與 render vertex numerical diff。

## 下一步

先以新 WARP regression 與 UCRT64 release build 驗證索引修正；CI 通過後，仍須在實機重拍兩個既有視角，並比較多個方位與高度的 collider projection。若局部折面仍存在，再以同一輸入狀態逐項追蹤 particle integration、face-contact projection、normal reconstruction 與 render vertex 資料，不應回退已實作的 Chapter 12 功能。
