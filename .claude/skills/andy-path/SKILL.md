---
name: andy-path
description: 掃描這台電腦的作業系統版本與所有相關程式環境（語言、套件管理器、建置工具、資料庫、容器、雲端與 AI CLI、PATH），回報每個工具的版本與絕對路徑。開始新專案、指令找不到、版本衝突、PATH 問題，或使用者說「偵測環境」「掃描環境」「裝了什麼」時使用。安裝套件用 andy-package。
disable-model-invocation: false
---

# 掃描電腦環境

目標：用實際掃描結果取代猜測。回報作業系統版本，以及每個相關工具的版本與絕對路徑。

## 流程

1. 執行內附腳本（PowerShell 7 或 Windows PowerShell 皆可）：

   ```powershell
   pwsh -NoProfile -File .claude\skills\andy-path\scan_env.ps1
   ```

   - 沒有 `pwsh` 時改用 `powershell -NoProfile -File ...`。
   - 腳本只讀取資訊，不安裝、不修改任何設定。
2. 腳本輸出 Markdown 到標準輸出。需要留存時，存到 `.claude/temp/env_report.md`（依 `andy-folder-struct`，檔名依 `andy-file-name`）。
3. 腳本沒涵蓋、但任務會用到的工具，手動補查：`Get-Command <名稱>` 找路徑，`<名稱> --version` 找版本。
4. 彙整給使用者：只列與任務有關的項目，並點出會影響計畫的發現。

## 掃描內容

| 分類 | 項目 |
| --- | --- |
| 系統 | 作業系統名稱、版本、build 號、架構、PowerShell 版本、CPU 核心數、RAM、工作磁碟剩餘空間、GPU |
| 語言與執行環境 | node、python、py、go、rustc、java、javac、dotnet、ruby、php、deno、bun |
| 套件管理器 | npm、pnpm、yarn、pip、uv、cargo、gem、composer、winget、choco、scoop |
| 建置與版本控制 | git（含 `commit.gpgsign`）、make、cmake、cl、gcc、clang |
| 資料庫 | sqlite3、psql、mysql、redis-cli |
| 容器與雲端 | docker、podman、wsl、kubectl、terraform、gh、aws、gcloud、az |
| AI CLI | claude、codex、gemini |
| Lint 與格式化 | ruff、mypy、pyright、eslint、prettier、tsc、biome |
| PATH | 每個項目、是否存在、是否重複 |

## 規則

1. 找不到的工具標「未安裝」，這是正常結果，不是錯誤。
2. 版本一律來自 `--version` 實際輸出，不靠記憶。
3. 同一工具出現在多個 PATH 位置時，列出全部，標出實際生效的第一個。
4. `python` 指到 Microsoft Store 的別名（`WindowsApps`）時，標註「商店別名，非實際安裝」。
5. 不輸出環境變數的值（可能含 token、密碼）。PATH 只列目錄。
6. 不自動安裝缺少的工具。要安裝先列出安裝方式與完整指令問使用者；使用者在看到指令前說的「直接裝」不算同意。安裝方式依 `andy-package`。
7. 取得環境版本後，若與 `andy-check-tech` 已選的技術版本不符，回到 `andy-check-tech` 重新確認。
