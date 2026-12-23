# 本輪工作報告（2026-12-23：uploaded hosiery target image analysis）

## 結論

已依照使用者上傳的目標照片，更新並再次完整整理 docs/DEEPPSEEK_ADV.md。本次不是 shader implementation，而是將照片可觀察的視覺特徵併入 DeepSeek 建議與專案既有規格的設計判斷。

- Branch：native-d3d11-stable-0.0
- 文件 blob：556712f402d11202df4f1e539acdd519ba48e870
- 文件長度：387 lines
- 完整內容：[DEEPPSEEK_ADV.md](DEEPPSEEK_ADV.md)

## 圖片來源與可檢視版本

使用者指定原圖網址：

https://pbs.twimg.com/media/FZKcu4DaMAg3ag6?format=png&name=4096x4096

使用者在對話中直接上傳圖片。本輪實際可檢視附件副本為 1887×2048、RGB、WebP、sRGB ICC，沒有可用的相機／曝光 EXIF。故本報告與文件所記錄的是這個附件副本的定性觀察；不宣稱已取得原 URL 所指原始 4096 尺寸 PNG 的位元資料，也未進行 pixel-level material inversion。

## 直接觀察

1. 整體色調為深藍黑／冷炭灰，不是各處均勻的中性純黑。
2. 表面低光澤，亮度以寬幅柔和漸層變化，沒有清楚的窄長、高強度鏡面高光。
3. 可見細密、規律、低對比的 knit／縱向紋理；此解析度下沒有清楚可辨的大型針織孔或粗大 loop，也沒有明顯 fuzzy fibre pile。
4. 臀部／大腿上部有較透區域，旁邊可見邊界清楚的弧形深色寬帶與其他局部分界。其成因可能包含 panel、reinforcement、double layer、seam、fold 或 shadow，單張照片不能確定。
5. 凸起膝部有局部較亮、偏膚色／紫灰的透出感；小腿與足部大部分維持深色與較高覆蓋感。
6. 雙腿交疊，交界及彎曲處可見接觸陰影、摺皺與多層覆蓋。

## 綜合後的設計修正

- 不再沿用 DeepSeek 對膝部「厚實不透」及明顯「絨感」的簡化描述：目標照片中的膝部反而有局部透出，且無足夠 fuzzy pile 證據。
- 除 fiber/yarn reflection、fiber aggregate scattering、knit geometry、pore/fiber transmission、intact-yarn shadow、footprint aggregation 外，將 garment construction／zone identity 與 layer count／overlap 獨立處理。
- 上部深色帶不得直接當作 strain-only porosity；先把 panel／reinforcement／雙層／摺疊等保留為待驗證假說。
- 膝部局部透出可作為視覺驗收目標，但不能據此推算實際 porosity 或 BTDF。
- 交疊腿的變暗需分別檢查 far/near ordering、skin shadow、接觸與多層有效透射；目前沒有證據要求改成 OIT。
- 不因照片或 DeepSeek 的「絨感」描述而加入強 velvet/LTC sheen；保留現有 anisotropic GGX 作 baseline。

## 無法從照片推定的量

單張、非受控照片不能確定目標產品的 denier、DPF、yarn diameter、實際 knit construction、porosity、IOR、F0、roughness、光譜 transmission、BTDF、染料吸收係數或實際 panel 製程。文件已明確把這些保留為 unknown／需實物規格或受控量測，不用視覺印象填入參數。

## 文件與影響範圍

- 完全重寫更新 docs/DEEPPSEEK_ADV.md，新增證據範圍、照片直接觀察表、觀察／假說界線，並更新模型 layer table、材料 metadata gate、A/B baseline、局部區域驗收與最終採納矩陣。
- 同步 append docs/WORK_STATUS.md、docs/WORK_LOG.md，並完全覆寫本報告。
- 沒有修改 HLSL、C renderer、material constants、shader ABI、render pass、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、D3D_11_1_OPT_GUIDE、source code 或人工 tests/compile.log／tests/debug.log。
- 本輪未執行 shader build、D3D11 runtime、GPU profile、pixel matching 或實物材料量測；沒有宣稱 rendering acceptance 或物理校準完成。
- 本次狀態 addendum 取代前一份工作紀錄中「PNG 無法讀取」的 current-state 判斷；舊句保留為當時歷史紀錄，不再代表目前狀態。

## 下一個驗收 gate

固定相機、光源、曝光、背景、腿部姿勢與輸出尺寸，建立近／中／遠距 baseline，另保留上部帶狀區、膝部局部透出與交疊區的 crops。取得可追溯產品結構或受控樣本前，不把深色帶斷言成特定 panel，也不從照片反推出數值 porosity／transmission。任何 HLSL 修改或優化仍須遵守 WORK_PROMPT 與 IMPLEMENT_PLAN §8.4。
