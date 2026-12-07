---
name: andy-remove-ai-file
description: 讓 git 忽略 AI 設定檔：把 .claude/ 加入 .gitignore。只能由使用者輸入 /andy-remove-ai-file 觸發，Claude 不自行載入。一般提交用 andy-commit。
disable-model-invocation: true
---

# 移除 AI 檔案

把 `.claude/` 加入 `.gitignore`，讓 AI 設定檔不進版控。專案 `.gitignore` 預設不加 `.claude/`，只有使用者執行本 skill 才加。使用者全域 gitignore 的處理見 `andy-commit` 規則 7。

## 流程

1. 讀取 `.gitignore`。已含 `.claude/` 就停止並告知。
2. 沒有 `.gitignore` 就建立。
3. 在 `.gitignore` 結尾加入一行 `.claude/`。
4. 用 `git ls-files .claude` 檢查 `.claude/` 是否已被追蹤。
   - 沒有已追蹤檔案：完成。
   - 有已追蹤檔案：`.gitignore` 對已追蹤檔案無效。告知使用者，詢問是否執行 `git rm -r --cached .claude`，同意後才執行。
5. 告知使用者變更了什麼。

## 限制

- 不刪除 `.claude/` 內任何檔案，只動 git 追蹤狀態。
- commit 與 push 規則依 `andy-commit`。
