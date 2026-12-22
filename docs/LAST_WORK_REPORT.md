# 本輪工作報告（2026-12-22）

## 結論

本輪在 native-d3d11-dev 新增獨立的可見外裙面拖拉路徑，並把 hosiery 手工 Gaussian strip highlight 換成未校準的 anisotropic GGX dielectric candidate。沒有把 HTML solver 數值當成材料規格，也沒有宣稱已完成物理校準或 Windows／GPU acceptance。

## 實際修改

1. **裙料互動／solver**（commit 86f63a77889e0f95651869a4539ae6b33d13e6a8）
   - SilkSkirtDrag 為獨立短生命週期 owner；新增 begin/update/end 及 extended fixed-step API。舊 silk_skirt_step_cpu_reference 保持相容 wrapper。
   - 只接受 picker 的 BLOCKED＋SKIRT hit；核對 live triangle／indices／barycentric，再以 render-to-simulation 四節點權重映射至 simulation lattice。pin cluster 半徑 0.11 m，權重 0.62·exp(−d²/0.0048)，無候選時 nearest fallback 0.70。這些是互動抓取語意，不是布料材料係數。
   - 使用 camera-facing drag plane、0.78 m displacement clamp 與 bounded depth offset；fixed PBD iteration 於 edge sweep 後、radial body collision 前套用 pin。release 釋放 allocation 並延長既有 settling。
   - Win32 增加 SKIRT_DRAG left owner。絲襪 patch、裙面 pin、camera orbit／pan 各自保有獨立狀態；waistband／hem-facing 仍 blocked。共用取消路徑涵蓋 button-up、capture/focus loss、resize、close 與 main shutdown。
   - tests/math_test.c 新增 synthetic triangle hit、invalid barycentric、pin mapping、solver movement 與 release cleanup regression；更新 pointer-state transitions。

2. **Hosiery shader**（commits ce61164e4d26e4ac433b045644116b3c48159599、7d2f9bc798ac25d696dbc828b0536c1f2ab825dd）
   - 以 anisotropic GGX NDF、Smith masking-shadowing lambda form、Schlick Fresnel 取代舊 strip lobes；不改 constant-buffer ABI。
   - 修正 normalization：原 silkTau=2π，GGX NDF denominator 使用 0.5*silkTau=π。
   - knit／filament／slub／wale 四個訊號都經 pixel-footprint filtering。
   - F0=0.04 與 wale/course roughness=0.34/0.48 僅為 provisional defaults。legacy baseDensity=0.966 與 view-angle coverage heuristic 保留，尚未從實物量測 fit。

3. **文件同步**
   - 更新 WORK_PROMPT.txt、IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md、HOSIERY_DENIER_AND_RENDERING.md、D3D_11_1_OPT_GUIDE、WORK_STATUS.md 與 WORK_LOG.md。
   - 移除「裙面抓取尚未支援」與「skirt grabbing 一律排除」等過時規格；明確限定外裙面、排除腰頭／hem-facing，並記錄新 API、PBD 順序、pointer owner、光學未校準狀態與驗證限制。

## 影響檢查

- 舊 skirt CPU step API 保留；舊絲襪拖曳資料型別與路徑未合併至裙料 pin owner。
- pointer dispatcher 的新 SKIRT_DRAG move action 已更新 Win32 production call site 與 math regression call sites；camera gestures enum／camera API 未更動。
- WM_SIZE 透過 left owner 判定活動狀態；capture/focus cancel、WM_CLOSE、WM_DESTROY 及 main shutdown 共用 cancel path，釋放 skirt pin allocation。
- Picker 仍採 nearest-hit，不穿透前景；只有 surface=SKIRT 會建立 direct pin；waistband／hem-facing 不會被 promotion。
- HLSL cbuffer／C ABI、shader entrypoint、legacy alpha coverage 與 shadow pipeline 未修改。GGX normalization 已依 silkTau 的實際定義修正為 π。
- tests/win32_input_test.c 本身只包裝 Win32 integration-test runner；本輪沒有把它誤當成獨立純狀態測試。Win32 message replay 仍待 Windows 執行。

## 驗證界線

已完成 GitHub branch-head readback 與跨檔案 source/call-site 檢查。新增 regression 只是已寫入 repository，**沒有執行，不能標示 PASS**。本環境 Linux x86_64 缺少 MinGW UCRT compiler、Windows SDK／D3DCompiler、D3D11 runtime、dxc 與 glslangValidator，故未執行 Debug／Release build、make test、SM5 shader compile／CSO、FL 11_1 runtime、GPU pixel comparison 或實機互動驗收。既有 tests/compile.log 與 tests/debug.log 未修改；它們只代表先前 revision 的歷史測試範圍。

## 下一個工作 gate

1. 在目標 Windows／UCRT 環境執行完整 Debug regression 及 Release shader checker，先修正實際編譯／測試問題。
2. 以 Win32 實機驗證外裙抓取、裙面釋放回復、腰頭／hem-facing 消費、絲襪拖曳與 camera controls 非回歸，特別覆蓋 capture loss／resize／close。
3. 固定光源、曝光、白色診斷背景及相機，檢查 GGX 高光形態、aliasing、透明度及效能；取得實物 hosiery directional reflectance／transmission data 後再校準參數。
