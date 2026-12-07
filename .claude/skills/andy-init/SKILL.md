---
name: andy-init
description: 專案初始化：建立 GitHub private repo、git init、設定 remote 與第一個 commit。只能由使用者輸入 /andy-init 觸發，Claude 不自行載入。日常提交用 andy-commit，全域 gitignore 忽略 .claude/ 的處理見 andy-commit。
disable-model-invocation: true
---

# 專案初始化

## 流程

1. 決定名稱。使用者有指定就用指定值，沒指定就用目前資料夾名稱。
2. 資料夾名稱無意義時（例如「新增資料夾」、`New folder`、`untitled`），repo 名稱改用日期 `{yyyymmdd}`，例如 `20261206`。提醒使用者把資料夾改名、重開 VS Code。
3. 確認 MCP 工具 `create_repository`（server `andy-github`）可用。不可用就停止並告知。
4. 呼叫 `create_repository`，`private: true`。
5. 不要在專案 `.gitignore` 加入 `.claude/`，只有使用者執行 `andy-remove-ai-file` 時才加。使用者全域 gitignore 的處理見 `andy-commit` 規則 7。語言需要的項目（`.venv/`、`node_modules/`、`target/`）加入專案 `.gitignore`，各項由 `andy-package` 說明。專案 `.gitignore` 必須加入 `.claude/temp/`，有複製 skill 時再加 `.claude/skills/andy-commit/last_time.json` 與 `.claude/skills/andy-kill-folder/bin/`。
6. 依序執行（`<user>`、`<repo>` 換成實際值）：

   ```sh
   git init
   git remote add origin https://github.com/<user>/<repo>.git
   git branch -M main
   ```

7. 先載入 `andy-security`「一、提交前掃描」，確認 repo 是 private，再依 `andy-commit` 規則 6、7 逐檔 `git add`，不使用 `git add .`：

   ```sh
   git add <檔案>   # 來源是全域 gitignore 的檔案才加 -f，判斷見 andy-commit 規則 7
   git commit -m "init(yyyymmdd00): 初始化專案"
   git push -u origin main
   ```

   初始化 commit 的序號固定為 `00`，例如 `init(2026120700): 初始化專案`；之後的 commit 序號依 `andy-commit` 遞增。push 的前提依 `andy-commit` 規則 4。

8. 提醒使用者：確定專案程式語言與方向後，記得安裝 lint 與 format。

## 限制

- push 規則依 `andy-commit`：可自動 push，禁止 force push。
- 不加任何 Claude 署名或標籤。
- MCP 只能新增 repo。
- commit 格式依 `andy-commit`。

## 安全檢查

建立 repo、設定 remote 與第一次 commit 前，先載入 `andy-security`「一、提交前掃描」，並確認 repo 是 private。第一次 commit 之前就要擋掉 `.env`、金鑰與大檔。
