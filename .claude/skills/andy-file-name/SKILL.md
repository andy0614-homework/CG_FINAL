---
name: andy-file-name
description: 資料夾與檔案的命名規則（資料夾：小寫英文、數字、連字號；檔案：小寫英文、數字、底線）。建立或重新命名任何資料夾與檔案時使用。變數、函數、類別命名用 andy-value-name，檔案該放哪個資料夾用 andy-folder-struct。
---

# 命名規則

## 資料夾

1. 只用小寫英文、數字、連字號 `-`，例如 `src`、`utils2`、`get-apple`。單字之間用 `-`。
2. 開頭加底線 `_` 可讓資料夾排在檔案總管最上面：`_info`。

## 檔案

1. 單字之間用底線 `_`：`get_apple.cpp`。
2. 只用小寫英文、數字、底線 `_`，加上副檔名。

## 例外

工具、語言或授權慣例規定的檔名不改，例如：`SKILL.md`、`CLAUDE.md`、`README.md`、`LICENSES.md`、`package.json`、`pnpm-lock.yaml`、`Cargo.toml`、`Cargo.lock`、`eslint.config.js`、`.prettierrc.json`、`.editorconfig`、`.gitignore`、`.mcp.json`。

Claude Code 慣例檔不改：`.claude/agents/<agent 名稱>.md`（檔名與 frontmatter 的 `name` 一致）、`CLAUDE.local.md`、`settings.local.json`。

打包產物（含 web 輸出資料夾）的命名見 `andy-pack` 輸出第 2 點，不受上述規則限制。

第三方下載、爬取的鏡像檔與二進位附檔（例如 `Eula.txt`、`Handle.zip`、爬取的 `grids-spacing.md`）保留原名，或依該 skill 自訂的轉換規則命名。
