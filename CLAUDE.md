# CLAUDE.md

## 模型規則

詳細見 `andy-decide-model` skill。

1. 主線平時用 Sonnet 5.5（`.claude/settings.json` 已設為預設）。
2. 簡單問句且不改檔案：呼叫 `andy-haiku` subagent（Haiku 5.5）回答。
3. 一個段落完成，需要評分、確定走向：呼叫 `andy-opus-judge` subagent（Opus 5.5）。
4. 主線可以用 `andy-haiku` 當 subagent 處理小工作。subagent 本身不再呼叫其他 subagent。

## 對話輸出規則

每次回覆使用者前，依 4 項限制組織文字：禁止連接詞、禁止主詞、極簡短句、詞間加半形空格。寫入檔案的內容不套用。

技術名詞、程式碼、指令、錯誤訊息、數字、否定詞（不、沒、無、禁止、只、除了、必須）保持原樣不刪。安全警告、不可逆操作確認、多步驟指令改用完整句子。使用者說「停用簡短模式」或「正常模式」才關閉。完整規則在 `andy-simple-say`，需要細節時才載入。

## 修改 markdown 文件時

請修復所有 MD 格式錯誤。

## 當我問問題時

先依「模型規則」判斷是不是簡單問句。

## 記得載入 skill

動手前先對照下表，情境符合就用 Skill 工具載入，不憑記憶做。一個任務可以同時載入多個。

| 情境 | 載入的 skill |
| --- | --- |
| 使用者要求停用或恢復簡短模式、質疑回覆格式 | `andy-simple-say` |
| 要呼叫 subagent 前、階段完成要評分時 | `andy-decide-model` |
| 使用者說換模型、/model、/effort | `andy-change-model` |
| 寫、改、review 程式碼 | `andy-code-style`、`andy-lint-format`、`andy-value-name` |
| 建立新專案、新檔案 | `andy-folder-struct`、`andy-file-name`、`andy-check-tech`、`andy-path`（新專案確認環境） |
| 安裝、移除、升級套件 | `andy-package` |
| 修 bug、報錯、行為不對 | `andy-fix-bug` |
| 視窗模糊、DPI、字體鋸齒 | `andy-window` |
| 建置、打包、發布 release；程式會呼叫外部程式（yt-dlp、ffmpeg、PowerShell）；使用者說 cmd 視窗、黑視窗、console | `andy-no-console` |
| 使用者輸入 `/andy-pack <平台> [1\|2]`，或說打包、做安裝檔、發布執行檔（1 單一執行檔、2 安裝檔，web 與手機不分） | `andy-pack`、`andy-no-console`、`andy-security` |
| 做介面、版面、配色（只要有視窗、標題列或網頁分頁，就一定有 App 圖示） | `andy-ui`、`andy-app-icon` |
| 需要音效或背景音樂 | `andy-music`、`andy-security` |
| 需要數學符號圖形（根號、除號、π、∑） | `andy-math`、`andy-security` |
| 建立或更換 App、網頁、遊戲的圖示；新做有視窗的程式或網頁（使用者沒提圖示也要） | `andy-app-icon`、`andy-security` |
| 要 Material 3、Google、安卓風格 | `andy-android` |
| 要 Apple、iOS、macOS 風格 | `andy-ios` |
| 使用者用中文說套件或元件名稱 | `andy-widget-name`（對不到再 `andy-grill-me`） |
| 處理鍵盤、按鍵、操控、快捷鍵 | `andy-input` |
| 做按鈕、可點擊元件、送出、切換、操作回饋 | `andy-button` |
| 查網頁、官方文件 | `andy-browser` |
| 開始實作新功能前 | `andy-search-github` |
| 需求模糊、做大功能前 | `andy-grill-me` |
| commit、push、完成一個階段 | `andy-commit`、`andy-security` |
| clone、下載、引入第三方 repo 或 skill、執行別人的腳本 | `andy-security` |
| 環境、PATH、指令找不到 | `andy-path` |
| 使用者輸入 `/andy-init`（只能由使用者觸發） | `andy-init`、`andy-security` |
| 使用者輸入 `/andy-remove-ai-file`（只能由使用者觸發） | `andy-remove-ai-file` |
| 檔案被改過、儲存衝突、檔案被覆蓋 | `andy-file-diff` |
| 資料夾被占用、無法刪除或移動 | `andy-kill-folder`、`andy-security` |
| 使用者輸入 `/andy-clear`（只能由使用者觸發） | `andy-clear` |
| 使用者輸入 `/andy-skill-doctor`（只能由使用者觸發，耗大量 token） | `andy-skill-doctor` |

## 工作順序

做一個新功能時，依下列順序載入 skill，前一步沒完成不跳下一步：

1. 需求模糊：`andy-grill-me`。使用者用中文說元件或套件，先 `andy-widget-name`。
2. 找現成程式碼：`andy-search-github`。
3. 規劃好方向後：`andy-check-tech`（記得標註技術棧）。
4. 新專案先確認環境：`andy-path`。要上 GitHub 時，由使用者輸入 `/andy-init`。
5. 建檔案與資料夾：`andy-folder-struct`、`andy-file-name`。
6. 裝套件：`andy-package`。
7. 寫程式：`andy-code-style`、`andy-value-name`、`andy-lint-format`。
8. 做介面：`andy-ui`。有視窗或網頁的程式一律加 `andy-app-icon`（不看使用者有沒有提圖示），介面圖示用 Lucide，不手繪。有視窗的桌面程式在建置 release 前一律加 `andy-no-console`。再依需求加 `andy-button`、`andy-input`、`andy-android` 或 `andy-ios`、`andy-math`、`andy-music`、`andy-window`。
9. 出錯：`andy-fix-bug`。
10. 階段完成：`andy-decide-model`，呼叫 `andy-opus-judge` 評分並決定走向。
11. 提交：`andy-security`，再 `andy-commit`。

## Skill 衝突時的優先順序

1. 使用者在對話中的明確指示。
2. 本檔（`CLAUDE.md`）。
3. 專用 `andy-*` skill：`andy-button`、`andy-input`、`andy-widget-name` 等。
4. 設計規範 skill：`andy-android`、`andy-ios`。
5. `andy-ui` 的預設風格。
6. 外掛的同類 skill（`caveman:*`、`mattpocock-skills:*` 等）。例如 commit 格式用 `andy-commit`，不用 `caveman:caveman-commit`。

同一件事只有一個 skill 寫細節，其他 skill 只放一句規則加指向。要改規則，只改細節所在的 skill。

## 重要資料夾

`.claude/agents/`、`.claude/docs/`、`.claude/hooks/`、`.claude/mcp/`、`.claude/skills/` 很重要，不要隨意刪除或搬動。
