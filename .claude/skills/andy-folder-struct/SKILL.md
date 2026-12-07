---
name: andy-folder-struct
description: 決定檔案放哪個資料夾。建立新專案、新程式檔、新資料夾時使用：根目錄 src/專案名/ 放專案，專案程式碼在 src/專案名/src/。建立臨時檔案（測試腳本、實驗輸出、暫存資料）時也使用，一律放進 .claude/temp/。檔案命名用 andy-file-name。
disable-model-invocation: false
---

# 資料夾結構

## 臨時檔案放 `.claude/temp/`

與專案本身無關、只為了測試或實驗而產生的檔案，一律放在 `.claude/temp/`，不要放在專案根目錄或 `src` 等專案資料夾。

屬於臨時檔案的例子：

1. 為了驗證某段邏輯而寫的測試腳本。
2. 實驗用的輸出檔、log、暫存資料。
3. 下載或產生後只用一次的檔案。

不屬於臨時檔案（照正常位置放）：

1. 專案正式的程式碼與測試。
2. 使用者要求產生的檔案。

## 規則

1. `.claude/temp/` 不存在時直接建立，並確認專案 `.gitignore` 已有 `.claude/temp/`，沒有就加（不加整個 `.claude/`）。
2. 檔名依 `andy-file-name`：小寫英文數字，單字用底線，例如 `test_parse.py`。
3. 任務結束後，主動告知使用者 `.claude/temp/` 裡有哪些檔案，由使用者決定是否刪除。不要自行刪除。
4. 不要在 `.gitignore` 加入 `.claude/`，那只有 `andy-remove-ai-file` 能做。其他規則照所屬 skill 的指示加，例如 `andy-package` 要求的 `.venv/`。`.claude/temp/` 必須寫進專案 `.gitignore`，版控細節見 `andy-commit` 規則 7、9。

## 專案放根目錄 `src/<專案名>/`

1. 根目錄的 `src/` 放所有專案，一個專案一個資料夾：`src/<專案名>/`。專案自己的程式碼與資源放在 `src/<專案名>/src/`，設定檔（`Cargo.toml`、`pyproject.toml`、`package.json`、`design.md`）放 `src/<專案名>/`。
2. `src/` 不存在時直接建立。
3. 資料夾與檔名依 `andy-file-name`。
4. 範例：

   ```text
   .claude/
   src/
      |_ calc-rust/
         |_ src/
      |_ pomodoro/
         |_ src/
      |_ side-scroller/
         |_ src/
   ```
