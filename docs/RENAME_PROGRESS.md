# 原始碼命名遷移進度（暫存）

- 分支：`native-d3d11-foundation`
- 本批次基準：`8121d9ba699515f1f1d9063a9c56bcd5d405d548`
- 範圍：只依命名規範遷移識別字；不改演算法、資料布局、資源綁定或執行效果。
- 本批次選定兩個實作檔：`src/win32_app.c`、`src/main.c`。
- 相依檔案：`src/app.h`（函式宣告）、`docs/SYMBOL_CATALOG.md`（清冊同步）、`docs/NAMING_CONVENTIONS.md`（修正已完成遷移後的現況描述）。

## 本批次改名項目

| 原名稱 | 新名稱 | 位置／用途 | 狀態 |
|---|---|---|---|
| `silk_clampf` | `silk_win32_clamp_float` | `src/win32_app.c`，Win32 模組內部工具函式與呼叫點 | 已完成 |
| `silk_window_proc` | `silk_win32_window_proc` | `src/win32_app.c`，Win32 callback 及註冊點 | 已完成 |
| `silk_create_window` | `silk_win32_create_window` | `src/win32_app.c` 定義、`src/app.h` 宣告、`src/main.c` 呼叫點 | 已完成 |
| `silk_set_executable_directory` | `silk_win32_set_executable_directory` | `src/win32_app.c` 定義、`src/app.h` 宣告、`src/main.c` 呼叫點 | 已完成 |
| `g_app` | `silk_main_app` | `src/main.c` 檔案範圍狀態及全部使用點 | 已完成 |

## 第八章遷移與驗收

- [x] 閱讀符號清冊及命名規範第八章。
- [x] 重新讀取 `silk.html`，確認原頁面流程與本次命名修改無功能關聯。
- [x] 掃描 C、標頭、測試、工具與目前文件中的舊名稱引用。
- [x] 更新 C 宣告、定義、callback 指標指定、呼叫點及相依標頭。
- [x] 全 repository 搜尋程式碼舊名稱：src／tests／tools／HLSL、README、Makefile、scripts、workflow 與其餘 docs 均已掃描；活動程式碼沒有舊識別字殘留，進度表及規範反例保留歷史名稱。
- [x] 同步更新符號清冊。
- [x] 執行 Windows UCRT64 build、shader validation 及既有測試；CI run `49233976289` 全部成功。
- [x] 檢查最終 diff、錯誤處理與資源釋放路徑。

## 記錄

本批次只處理上述兩個 C 實作檔；檔案路徑本身已符合 `lower_snake_case`，因此不更名檔案。相依標頭及清冊的更新不計入兩個選定實作檔。


目前狀態：本批次改名、全 repository 搜尋、清冊校正及 Windows UCRT64 CI 驗收均已完成。

格式化補充：CI 自動套用既有 clang-format 後，只有 `src/main.c` 與 `src/win32_app.c` 的四處長行換行調整；符號清冊行號已按最終原始碼更新。CI run `49233749590`（改名程式碼提交）已成功；run `49233976289`（同步後分支）仍在驗收中。