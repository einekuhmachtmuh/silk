程式碼核對顯示，mesh finalization 本身沒有做會改變幾何的操作；它只是檢查 builder.failed。因此目前的錯誤訊息把真正出錯的子流程藏掉了。原始 JavaScript 與 C 的網格結構、頂點路徑和綁邊方式大致一致，但 C builder 在綁邊階段可能因頂點／索引容量或閉合路徑檢查而標記失敗。我會把失敗原因和當下容量計數納入診斷，再根據 Actions 的實際結果修正根因。

已修復，完整場景幾何測試及最新 Windows UCRT64 Actions 均已通過。
1. 錯誤根因
問題不在網格容量，也不在法線平均，而是 C 版對索引的檢查時機與原始 JavaScript 不等價。

原始 silk.html 建構包邊時，會先為目前環點寫入頂點，再寫入連接下一環點的 quad 索引；但下一環點的頂點此時尚未加入。JavaScript 的 BufferGeometry 允許這種 forward reference，因為真正繪製前，全部頂點都會完成建立。

C 版卻在每次加入 quad 時，就要求索引小於當下的 mesh->vertex_count，因此錯誤地拒絕合法索引。
2. 修復方式
修改 src/geometry.c：
- 建構期間，檢查 quad 索引是否超出已配置的 vertex_capacity，允許指向稍後才建立的頂點。
- 所有頂點建立完成後，再逐一檢查索引是否小於最終 vertex_count。
- 保留索引容量檢查，並補上失敗階段、原因及實際頂點／索引計數的診斷資訊。
這沒有改變幾何座標、UV、法線、包邊截面或索引排列，只修正了建構期間的驗證時機。
3. 完整場景與前次工作
幾何測試通過
最新 geometry_test.exe 輸出：
native scene geometry tests passed:
body=58201 briefs=43937 skirt=21349
測試也逐一驗證 body、briefs、skirt、hem facing、waistband 的頂點資料、UV、法線有限性與長度，以及所有索引均在頂點範圍內。

前次尚待完成的 briefs 整合已完成，包含：
- 將 pelvicSaddle 皮膚幾何併入 body mesh。
- 建立獨立、不透明的 modalBriefs 靜態網格，包含左右髖部、中央接縫、襠部及腰部／腿口包邊。
- 移植半徑 0.054 的區域面積加權法線平均。
- 移植 192-bin 動態 edgeTexture／hemLight 陰影。
- 將 briefs 納入裙襬碰撞包絡線，並納入拾取遮擋。
- 建立及釋放對應的靜態 D3D11 vertex/index buffers，不另外增加 briefs 動態模擬。
對應原始實作：silk.html 的 modalBriefs、裙襬碰撞範圍。
4. Actions 驗證與交付
Windows UCRT64 CI 全部成功
GitHub Actions Run #49283406550

同一輪工作流程通過：
- Allman／格式檢查。
- MinGW UCRT64 Release 編譯及連結。
- PE 匯入檢查：沒有 MinGW／MSYS2 runtime DLL 依賴。
- 全部 HLSL shader 編譯及 input layout 檢查。
- Stitch、wool、WIC resource 測試。
- 完整場景 geometry 測試。
- Portable package 建置及上傳。
Windows UCRT64 建置產物
下載 silk-native-windows-ucrt64.zip

目前分支最新 HEAD 為 a0a872cc5d70323aebbbf543b08a862741a501f5；幾何修正提交是 fdb3a15c09c93ddc9f6f252734ab2dc165a3376b。Actions 隨後自動提交的 a0a872c 只有格式調整。
5. 尚未完成的驗證
目前不能宣稱已完成實際 GPU 畫面等價性驗證。 Actions 證實了 UCRT64 建置、shader 編譯及 CPU 幾何建置正確，但沒有在實體 Feature Level 11_1 GPU 上，對照瀏覽器版畫面、裙襬動態接觸及拉絲襪互動。

此外，docs/PORTING.md 已記錄較大範圍仍存在的差異，例如完整絲襪接觸／碰撞流程、部分 rise UV 與法線處理，以及原始皮膚材質堆疊。它們不能因這次 briefs 測試通過就視為已完成。

另作一項過程說明：中途診斷提交曾因我漏掉一個迴圈結束括號而造成編譯失敗，已修正；目前分支的最終版本及上述 Actions 均已通過。

本次 briefs／pelvic saddle 整合工作已完成程式建置與幾何驗證；下一個必要工作是實際 D3D11 畫面與互動效果的對照，而不是再調整這次已通過的幾何索引檢查。
