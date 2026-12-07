---
name: andy-commit
description: git commit 與 push 規則：訊息格式、一個 commit 一件事、排除 secrets 與大檔、距上次 commit 超過 30 分鐘就主動提交。使用者說 commit、提交、推送、push，或完成一個功能或階段（工作順序第 11 步）時使用。建立新 repo 請使用者輸入 /andy-init，git 忽略 .claude 請使用者輸入 /andy-remove-ai-file。
disable-model-invocation: false
---

# Commit 規則

## header 類型

| header | 用途 |
| --- | --- |
| feat | 新增功能 |
| fix | 修復功能 |
| style | 只調整 format，不改行為 |
| docs | 只改文件檔案 |
| init | 初始化專案 |

## 格式

`{header}({yyyymmddss}): {說明}`

- `yyyymmdd` 是當天日期，`ss` 是當天第幾個 commit，從 `00` 開始。
- 範例：`init(2026120600): 初始化專案`、`feat(2026120601): 新增登入功能`
- 序號用 `git log --oneline` 查當天最後一個，再加 1。超過 99 時改用 3 位數，例如 `100`。

## 主動檢查距上次 commit 的時間

不等使用者提醒，Claude 要主動檢查。時間記在本資料夾的 `last_time.json`（`.claude/skills/andy-commit/last_time.json`）。

檢查時機：只在完成一個小功能或一個階段後，且程式可編譯、lint 通過。不在每輪回覆或每次新任務前檢查，避免半成品被提交。

檢查步驟：

1. 讀 `last_time.json`。檔案不存在，或與 `git log -1 --format=%cI` 不一致時，以 git 為準並重寫檔案。
2. 用 `git status --short` 看有沒有未 commit 的變更。沒有變更就不用提醒。
3. 剛完成的是小功能：有變更且距上次 commit 超過 30 分鐘，直接 commit 並 `git push`，不問使用者。未超過 30 分鐘就不提交，累積到下次檢查。
4. 變更包含多個功能或修正時，依「一個 commit 一件事」拆成多個 commit，逐一 push。
5. 依 repo 可見度決定範圍：
   - private repo：所有變更都 commit 並 push（含 `.claude/`、`CLAUDE.md`、settings、ref、docs、mcp、agents），只擋規則 9 的「不推送清單」。其餘一律上傳，不自己多加限制。
   - public 或無法判斷：只 `git add` 自己這次改的檔案，使用者原本就有的未提交變更不要帶入。
   - 兩種情況都要在回覆中說明哪些檔案因「不推送清單」沒提交。
6. commit 與 push 完成後，立刻重寫 `last_time.json`，回覆時只報結果：commit 訊息與 push 狀態。
7. push 失敗（衝突、無權限、網路）時，回報錯誤原因，不用 force push 硬推。
8. 剛完成的是階段（工作順序第 10 步，第 11 步提交）：不看 30 分鐘，一律 commit 並 push。

格式：

```json
{
  "last_commit_time": "2026-12-07T01:11:05+08:00",
  "last_commit_hash": "c188e05"
}
```

1. 時間用 ISO 8601 含時區，來源是 `git log -1 --format=%cI`。
2. 每次 commit 完成後，立刻重寫這個檔案。
3. 這個檔案只是快取，與 git 衝突時以 git 為準。
4. 檔案已加入 `.gitignore`，不進版本控制，每個使用者在本機各自產生。第一次使用、檔案不存在時，由 Claude 依 `git log -1` 自動建立，不用手動準備。

## 邏輯

1. 一次 commit 只對一個功能或一個修正，不混在一起。
2. 說明要短，一行說完，用繁體中文。
3. 完成一個小功能後，依「主動檢查」第 3 步決定是否 commit，不要累積大量變更。
4. commit 後可自動 `git push`，不需再問。禁止 force push（`--force`、`-f`、`--force-with-lease`）。
   - push 前提：先用 `git remote get-url origin` 檢查。網址必須包含 `Andy-0614`（例如 `github.com/Andy-0614/<repo>`）才允許自動 push。
   - 網址不含 `Andy-0614`、沒有 remote、或無法判斷時，只 commit，不 push，並告知使用者自行手動 push。使用者明確要求 push 也一樣，Claude 不推送到非 `Andy-0614` 的 remote。
   - 有多個 remote 時，只對網址含 `Andy-0614` 的 remote push，其餘不動。
   - 「主動檢查」流程裡的 push 也適用同一條件。
5. commit 訊息、PR 標題與內文、issue 文字，都不加 `Co-Authored-By`、「Generated with Claude Code」或任何 Claude 署名與標籤，確保貢獻者清單不出現 Claude。
6. 用 `git add <檔案>` 指定檔案，不要無腦 `git add .`，避免帶入 secrets。private repo 要全部提交時，先列出 `git status --short` 與 `git ls-files --others --ignored --exclude-standard -- .claude CLAUDE.md`（後者會連專案 `.gitignore` 忽略的檔案一起列出，再用 `git check-ignore -v` 逐檔判斷來源，只有來源是全域的才加 `-f`），扣掉「不推送清單」後，再逐一 `git add`。「不推送清單」以外的檔案不可自行跳過。
7. 使用者的全域 gitignore（`~/.config/git/ignore`）忽略 `.claude/` 與 `CLAUDE.md`。判斷方式：`git check-ignore -v <檔案>`，輸出的來源不是專案內的 `.gitignore` 或 `.git/info/exclude`（即全域，例如 `~/.config/git/ignore`）時，一律用 `git add -f`，不論新檔或已追蹤。來源是專案自己的 `.gitignore` 時，尊重它，不加 `-f`。不加 `-f` 時，`git add` 會回傳非 0 讓 `&&` 鏈中斷，後面的 commit 與 push 都不會執行。private repo 時，`.claude/settings.json`、`.claude/ref/`、`.claude/docs/`、`.claude/mcp/`、`.claude/agents/` 也一併加入，不再排除。public repo 時 `.claude/ref/` 與 `.claude/docs/` 一律不加（內有他人版權的資料，例如 Apple、Google 文件與第三方截圖），其餘三項不強制加入。
8. 判斷 repo 是否 private：`gh repo view --json isPrivate`。回傳 `true` 才算 private。`gh` 失敗、未登入、查不到時，一律當 public 處理。
9. 不推送清單（任何 repo 都適用，private 也不例外）。掃描模式與回報方式以 `andy-security`「一、提交前掃描」為準：
   - 本身就是密碼的檔案，檔名清單見 `andy-security` 一、1。
   - 內容含真的密碼或金鑰的檔案。只看「真值」，不看字樣：文件只是提到 `token`、`password` 這些字，不算。掃描模式與命中後的回報方式（遮蔽值、回報檔名與行號）一律以 `andy-security`「一、提交前掃描」為準，這裡不重複列出。
   - `.mcp.json`、`.claude/settings.local.json` 不看檔名，一樣用上面的模式掃描內容。`.claude/settings.local.json` 已在專案 `.gitignore`，依規則 7 尊重它。
   - 單檔超過 50 MB 的檔案，檢查指令見 `andy-security` 一、3。
   - `.claude/temp/` 與 `.claude/ref/` 底下第三方 clone 帶的 `.git/`（嵌入式 repo）。
   - 已在專案 `.gitignore` 的檔案（`node_modules/`、`build/`、`__pycache__/` 等）。
   - 不推送清單的檔案已被追蹤時，不自動移除，回報使用者決定。
10. 用 `&&` 串 `git add` 與 `git commit` 時，`add` 回傳非 0 會讓後面全部中斷。每次 commit 後檢查 `git status`，確認沒有遺漏的暫存檔案。
11. 每次 `git add` 之前，先載入 `andy-security` 做提交前掃描。命中才擋，沒命中照常全部提交。
