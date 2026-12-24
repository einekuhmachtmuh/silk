# Android branch 文件遷移索引

目標：`native-armv8-dev`（Android 12／API 31／arm64-v8a／AArch64／Vulkan 1.1／GLSL／SPIR-V）。

本索引區分 Android target 規格、平台無關材料研究、legacy source audit 與不得修改的核心工作紀錄。文件位於本目錄不代表已實作或通過測試。

## 已遷移／更新

- `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`：Android 專用計畫與逐函式規格；舊 D3D11 版本已由 Android 版本取代。
- `HOSIERY_PHYSICS_ROADMAP.md`：物理目標與驗收保留，平台階段改為 Android／Vulkan。
- `HOSIERY_DENIER_AND_RENDERING.md`：材料／紡織研究保留；舊 D3D11/HLSL source audit 明確降為歷史證據，Android renderer 以 Vulkan／GLSL／SPIR-V 為目標。
- `FEET_RECONSTR.md`：足部幾何研究改為 Android branch context；仍屬未納入固定 scope 的未來研究，不代表批准擴張產品功能。
- `NAMING_CONVENTIONS.md`：C／GLSL 命名與 C/GLSL/SPIR-V ABI 規則。
- `VULKAN_GL_OPT_GUIDE`：Android branch Vulkan／GLSL 快速優化索引。
- `legacy/SILK_REF.md`：保留舊 Windows/D3D11 source snapshot，僅供 legacy semantics／source audit；不是 Android implementation。
- 舊 `DEEPPSEEK_ADV.md`／DeepSeek HLSL proposal：不再作獨立文件保留；可用的材料／光學研究線索已整合至 `HOSIERY_DENIER_AND_RENDERING.md`，HLSL-specific implementation advice 不移植。

## 留在 docs/ 根目錄

- `GITHUB_MARKDOWN_LATEX_RULES.txt`：通用 Markdown／數學排版規則，與平台無關，不需複製或改寫。
- `WORK_PROMPT.txt`、`WORK_STATUS.md`、`WORK_LOG.md`、`LAST_WORK_REPORT.md`，以及 `android/WORK_STATUS.md`：核心工作提示、歷史狀態與工作紀錄；依使用者要求本輪不修改、不搬移。
- 其他根目錄文件若未列入遷移，不代表其內容已被證明適用 Android；本索引記錄本輪已審查範圍與處置。

## 路徑相容性

為避免未修改的核心工作文件內既有相對路徑失效，已遷移文件的舊根目錄路徑改成短 relocation notice，指向唯一 Android 版本。這些 notice 不保留舊 D3D11 文件正文。

## 驗證界線

本輪是文件盤點／遷移，不是 source port。未執行 Android NDK／CMake／Gradle build、GLSL compile、SPIR-V validation、APK audit、Vulkan runtime 或 Android 12 實機測試。