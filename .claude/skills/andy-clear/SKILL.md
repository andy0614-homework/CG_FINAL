---
name: andy-clear
description: 使用者輸入 /andy-clear 時使用。清空專案根目錄 config.json 的 skill 與 MCP 呼叫次數，然後請使用者輸入 /clear 清空對話。這個 skill 只能由使用者輸入觸發，Claude 不自行呼叫。使用者用白話要求歸零或清對話時，不執行、不手改 config.json，只回覆請使用者輸入 /andy-clear，再輸入 /clear。
disable-model-invocation: true
---

# /andy-clear

目標：把呼叫次數歸零，並準備清空對話。

`config.json` 由 `.claude/hooks/count_usage.py` 維護，記錄每個 skill、每個 MCP server、每個 MCP tool 被呼叫幾次。

## 步驟

1. 執行重設：

   ```bash
   uv run --no-project python "$CLAUDE_PROJECT_DIR/.claude/hooks/count_usage.py" --reset
   ```

2. 讀取 `config.json`，確認 `skills`、`mcp_servers`、`mcp_tools`、`agents` 的 `haiku`、`opus`、`sonnet` 都是 0，`last_responder` 是空字串，`since` 是剛剛的時間。
3. 回覆使用者兩件事：已歸零、請輸入 `/clear` 清空對話。

## 限制

1. `/clear` 是 Claude Code 內建指令，skill 與模型都不能代為執行。所以本指令只能重設 `config.json`，最後一步必須由使用者自己輸入 `/clear`。
2. 重設失敗（例如 `uv` 找不到）時，回報錯誤原因，不要手動改寫 `config.json` 假裝成功。
3. 不要在這個流程裡做其他事，也不要順手 commit。
