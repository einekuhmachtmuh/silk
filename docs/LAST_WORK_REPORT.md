# 本輪工作報告（2026-12-23）

## 結論

已依 `IMPLEMENT_PLAN.md` §§8.2–8.5 的 profiling-first CPU optimization 原則，將裙面 render-column collision helper 的 `sqrt` 延後至可能發生 radial projection 的候選點。保留 exact collision-hull sampling 與原 projection 條件；沒有修改 solver、HLSL 或 D3D11 resource ownership。

- Source commit：[`11ffd6e46176cf155b2cf5b050afcafdefa13ecf`](https://github.com/einekuhmachtmuh/silk/commit/11ffd6e46176cf155b2cf5b050afcafdefa13ecf)
- Source：[`src/skirt.c`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/skirt.c#L2412-L2494)
- 詳細契約：[`IMPLEMENT_DETAIL.md` §5.5](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/IMPLEMENT_DETAIL.md#L718-L724)
- Source 索引：[`SILK_REF.md` §14.17](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/SILK_REF.md#L1536-L1558)
- Current status：[`WORK_STATUS.md`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/WORK_STATUS.md)
- 遞迴影響紀錄：[`WORK_LOG.md` §38](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/WORK_LOG.md#plan-38)

**本 source 已完成 GitHub read-back 與靜態影響檢查；本切片後的目標 Windows/UCRT build、regression、Release package audit、D3D11 runtime、畫面與效能驗證尚未執行。** 不標示 PASS，也不宣稱量測到效能改善。

## 工作狀態與起始基線

- 起始 source commit：`204361c73c6f9f9d3861c166791e98734eea678c`。其後至起始 branch HEAD `10b50b000927e488a00ca12f1a0d00cc99daa0f5` 的 commits 只改文件與人工 logs，沒有其他 source 修改。
- `tests/compile.log` blob `037618b96fa80a2b3aeed15975ad95be3e8babed`：Debug regression 記錄 math/profile/geometry/skirt 共 3,388,956 assertions；113 fixed-step serial／parallel stocking-to-skirt trajectory matched；jobs、wool tests PASS；Win32 input integration 17/17；Debug／Release native build、19 個 SM5.0 shader entries、package／PE audit 均有成功紀錄。Release build policy 不跑獨立 regression executables。該檔沒有獨立 `make test` command，不稱為 `make test` 已執行。
- `tests/debug.log` blob `81e92783b8c6dc5b8f186ad6ecb1869c3cca5803`：D3D11 Feature Level 11_1、510 frames、29 CPU metrics、11 GPU metrics、4 dropped query samples、0 GPU query errors，正常 shutdown。
- 起始 profile 的 `skirt.panel_separation.columns` n=507、平均 2.4964 ms；parent `skirt.render_flush.panel_separation` 平均 2.5843 ms。Columns scope 是 CPU Debug QPC，包含 jobs dispatch／join；parent 包含 children，不能相加。此為新修改前基線，不是本切片後數據。
- 使用者回報最新 Debug／Release 實機畫面正常；這是本切片之前的視覺 smoke baseline，不可當成此 source 的新驗收。

## Source 修改

`silk_skirt_collide_render_vertex` 原先在 broadphase 通過後立即計算 `sqrt(radius_squared)`，再執行 exact `silk_skirt_sample_collision_hull`、取得 support radius 並判斷是否投影。

現在仍然對每個 broadphase 候選執行同一 exact sampler。取得 `target_radius` 後，先計算 squared target threshold 與 32·DBL_EPSILON 相對邊界 guard；只有 squared distance 位於 target radius 內或落入近界 guard 時才執行 `sqrt`。之後仍使用原本 `radial < target_radius && radial > 1.0e-6`、相同 scale 與 position update。這只省略明確在 exact target radius 外的候選點之平方根，不減少 `atan2`／bilinear interpolation；是否帶來可測 wall-clock gain 尚未知。

## 遞迴影響檢查

- **數學／碰撞：** row-maximum broadphase、contact-expanded maxima、y／azimuth row mapping、exact bilinear hull sample、effective padding、strict projection predicate、radial scale 與 degeneracy threshold 保留。邊界附近仍計算 sqrt，以保留原始 sqrt-based decision path。新增 target-squared／slack finite checks。
- **失敗語意：** exact sampler 失敗仍 fail-fast；square／slack／sqrt 非有限仍回傳失敗；最終 xyz finite check 保留。沒有宣稱 bitwise identity。
- **併行／記憶體：** 僅修改 private static collision helper；沒有新增 public API、struct member、heap／stack owner、persistent cache、worker range、queue、grain、synchronization 或 allocation。
- **下游順序：** column transform 仍在 panel separation 中；mapping → panel separation → normals → normal seam → bounds → hem-facing → edge shadow 的 flush order 不變；dirty flag 仍只在所有 derivations 成功後清除。
- **未觸及範圍：** skirt PBD／solver、stocking solver、contact deposit／row-max cache ownership、fixed-step、camera／input、renderer／GPU resource、HLSL／CSO／ABI、Makefile／build scripts、tests/math_test.c 與 authoritative `silk.html` 均未修改。
- **既有 regression：** `silk_test_skirt_direct_drag` 的八步 near-limit flush fixture 已覆蓋 outer／hem-facing finite geometry、zero-or-unit normals、bounds containment、UV row consistency、cyclic hem ordering；但新 source revision 尚未執行該測試。

## 文件同步

已更新：
- `IMPLEMENT_DETAIL.md` §5.5：新增 conditional-sqrt collision hot-path 契約及驗證界線。
- `SILK_REF.md` §14.17：更新 source line links，新增 collision sqrt-gating 索引。
- `WORK_STATUS.md`：更新 current source、latest pre-change log blobs、起始 baseline、pending gate。
- `WORK_LOG.md` §38：記錄 profile、source 切片、遞迴影響與驗收界線。

沒有修改 `IMPLEMENT_PLAN.md`，因其 §§8.2–8.5 已完整規範這類量測導向 CPU arithmetic optimization；不需要重複政策文字。沒有覆寫 `tests/compile.log` 或 `tests/debug.log`，因尚無本切片後的 target-machine results。

## 未完成驗證與下一 gate

目前執行環境沒有目標 Windows/UCRT64／Direct3D 11 runtime，故本切片後沒有執行：
1. `scripts/build.sh debug` 及其 regression targets；
2. Win32 input integration replay；
3. `scripts/build.sh release`、19 個 SM5.0 shader entries、package／PE audit；
4. D3D11 Feature Level 11_1 runtime、畫面與 shutdown；
5. 相同 drag／release-settling workload 下 `skirt.panel_separation.columns` before／after timing distribution。

必須先完成上述 target-machine gates，才能判斷幾何 regression 與實際效能。使用者提供的畫面正常只代表本切片修改前狀態；不把它延伸為本輪 source 已視覺驗收。
