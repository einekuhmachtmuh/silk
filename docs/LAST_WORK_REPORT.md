# 本輪工作報告（2026-12-23：stable device-result performance optimization）

## 結論

已在獨立分支 `perf/device-result-optimization-2026-12-23-rebased` 實作第一批 CPU／HLSL source-level 優化，目標是保留使用者指定的目前實機效果，不再以 `silk.html` 作為視覺或行為基準。未修改 `native-d3d11-stable-0.0` 原分支。

## Source changes

- **HLSL：**hosiery 重用既有 facing dot 作 `NoV`，兩個 anisotropic GGX light lobes 共用 view-side Smith `lambda`，並將 softbox／edge light dot 傳入 lobe 與 light-side `lambda`，避免重複 dot／sqrt 計算。另外將 view/key/edge directions 及 frame-uniform softbox direction 移至 CPU 每 frame 正規化，利用既有 cbuffer 的 `phase.yzw` 傳入；HLSL 移除這些 per-pixel normalize/sin。cbuffer layout、VS/PS signatures、resource bindings、derivative placement 及 render states 不變。
- **Skirt CPU：**為 `SilkSkirtSimulation` 增加持久 normal scratch；動態 outer／hem normals 改用固定四個 disjoint triangle partitions 累積，並以固定順序 reduction。此設計避免 shared-vertex write race，且 partition boundaries 不受 worker count 影響。Fixed-step 將 zero-mobility nodes 與 zero-constraint edges 提前 skip，避免無效記憶體存取及 edge length sqrt。
- **Stocking CPU：**每個 `SilkStockingMesh` 持有 derived-normal output、triangle-normal accumulation、stretch 三種 scratch arrays；`SilkRiseStitchGraph` 持有 joined-normal sum/output scratch。首次需要時由 owner 配置並跨 frame 重用，整個 stocking derived-data transaction 後續不再配置 heap arrays；保留 output staging、finite validation、rise-stitch merge 與 atomic commit。
- 更新 `WORK_PROMPT.txt`、`IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`D3D_11_1_OPT_GUIDE`、`WORK_STATUS.md`、`WORK_LOG.md`，明確把目前實機結果定為 acceptance baseline。

## 影響檢查

- HLSL 的 cbuffer、entrypoint、VS/PS signatures、vertex input layout、SRV/sampler slots、blend/depth/cull states 及 pixel derivatives未更動。
- Skirt scratch 由 simulation owner 建立與釋放；normal accumulation 的四個 partitions 各自寫入獨立記憶體，partition 完成後才執行 seam、bounds、hem-facing 與 edge-shadow consumers。Rest geometry build 仍使用原 serial normal builder。
- Stocking scratch 由每個 `SilkStockingMesh` owner 釋放；每次使用前 stretch scratch 從目前 mesh 複製，normal scratch 全量重建，failure 不會提交到 authoritative mesh outputs。
- `tests/compile.log`、`tests/debug.log` 未修改；沒有將起始基線當成本輪測試結果。

## 驗證限制

沒有目標 Windows/UCRT 編譯器、Windows SDK/D3DCompiler、D3D11 runtime 或使用者 GPU 的實機執行，因此本輪未執行 Debug／Release build、完整 regression、SM5 compile、DXBC inspection、GPU timestamp 或固定條件 image comparison。**目前不能宣稱修改已編譯、測試通過、視覺等價或性能提升。**需由目標機執行完整 build/test，並在相同場景／相機／光照／解析度／操作序列下更新人工 logs 與 GPU image comparison。

