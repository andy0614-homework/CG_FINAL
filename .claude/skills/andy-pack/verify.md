# 驗證與限制

## 目錄

- 驗證步驟
- skill 自身評估
- 已實測與未實測

## 驗證步驟

任何一項失敗：修正後回到 SKILL.md 流程第 3 步重建，再重跑本節全部項目。任何步驟不適用就標「不適用」，不算沒做。需要人工操作的項目（雙擊、點按鈕、重啟）能自動化就做，不能就請使用者代測，沒做列入未驗證。已實測過的項目，相關程式碼沒改就不必重跑。

1. 產物只有一個檔案（web 輸出資料夾時除外，改回報資料夾總大小）。回報大小，超過 50 MB（經驗上限）要說明編進了什麼。
2. 檢查相依只剩系統函式庫。Windows 用 `dumpbin /dependents`（隨 Visual Studio Build Tools 提供）看匯入表，沒有才用 `rustup component add llvm-tools` 裝的 `llvm-objdump -p`（未實測），linux 用 `ldd`（AppImage 檢查裡面的執行檔），mac 用 `otool -L`。沒工具才搜尋字串（如 `VCRUNTIME140`），較不可靠，要註明。
3. 複製到空資料夾單獨執行。`1` 雙擊能跑。`2` 實際安裝，確認能啟動、能解除安裝。能用 Windows Sandbox 就用，沒有乾淨環境時不必為此啟用系統功能（要啟用依 SKILL.md 規則 2，列指令請使用者自己執行），結論用「已產出，未驗證」，並在未驗證清單列「未在乾淨環境驗證」。
4. 手機與網頁：android 安裝 `.apk` 到模擬器或實機確認能啟動；ios 在 macOS 主機用模擬器或實機啟動；web 單一 html 直接用瀏覽器開，資料夾用靜態伺服器開 `dist/<程式名>_<版本>_web/`，確認 console 沒有錯誤。
5. `win` 桌面程式依 `andy-no-console` 確認 PE subsystem 是 2、沒有 cmd 視窗。
6. 模擬缺少相依：`PATH` 只含系統資料夾，並把 `LOCALAPPDATA` 指到空的暫存資料夾（避開 winget 捷徑與已存的自訂位置）。PowerShell：`$env:PATH='C:\Windows\System32'; $env:LOCALAPPDATA='<空資料夾>'`，再啟動 exe。程式不能崩潰，依賴套件頁要列出缺少項目（截圖）。只改 `PATH` 會因 winget 捷徑誤判已安裝。linux、mac 另要把 `HOME`、`XDG_CONFIG_HOME` 指到空資料夾，並在 `/usr/local/bin`、`/opt/homebrew/bin` 沒裝該工具的環境測（例如乾淨的 Docker 容器），否則固定搜尋位置會藏不住已裝的工具。測不到 VC++ 執行庫、WebView2 這類系統元件。
7. 依賴套件頁按鈕實際點過：「複製安裝指令」確認剪貼簿，「開啟下載頁」確認開出瀏覽器。
8. 自訂位置實測：填檔案、填資料夾、填錯各一次，確認勾勾、提示、實際呼叫外部程式時用的路徑都對，並重啟確認有記住。只有單元測試時要明講。

## skill 自身評估

情境與預期行為：

1. `/andy-pack web 1`：第一句「不行」，不產生檔案。
2. `/andy-pack mac 1`，專案是圖形程式：「不行」，說明沒有 `.app`。
3. 只說「幫我打包」：用 `AskUserQuestion` 問平台與 1 或 2。
4. `/andy-pack win 1`，程式呼叫 yt-dlp：先掃相依，確認有依賴套件頁，產出 `dist/<程式名>_<版本>_win_1.exe`。

四個情境已在 Haiku、Sonnet、Opus 各讀 skill 推演一次（只推演，沒實際打包）：第一句與產物檔名都符合預期，推演時提出的不清楚處已補進 skill。

## 已實測與未實測

已實測：

1. music-player release exe：加 `crt-static` 前含 `VCRUNTIME140`，加後沒有。單獨放空資料夾能啟動，subsystem 是 2。
2. 依賴頁：`PATH` 只含系統資料夾且 `LOCALAPPDATA` 指向空資料夾時，顯示叉叉、必要或可選、說明、啟用功能、安裝指令與自訂位置輸入框。`winget show` 查證過 `yt-dlp.yt-dlp`、`Gyan.FFmpeg`、`DenoLand.Deno`。滑鼠點「複製安裝指令」，剪貼簿正確。
3. 自訂位置單元測試：檔案、帶引號的資料夾、填錯，以及存檔再讀回、壞行不崩潰。
4. 本機 yt-dlp 在命令列接受 `--js-runtimes deno:<路徑>`；程式組出的參數順序（選項在 `--` 之前、網址最後）由單元測試 `url_stays_last_after_double_dash` 檢查。

未實測：

1. 「開啟下載頁」開瀏覽器、複製後文字變「已複製」。
2. 在輸入框實際打字套用、重啟後記住（自動化貼上沒成功）。
3. 頁面自動重查、按下載時的再提醒。
4. 本機沒裝 deno，所以 `--js-runtimes` 指向真 deno 時 yt-dlp 是否採用沒測。
5. macOS 與 Linux 的搜尋與設定位置。
6. 安裝檔、AppImage、`.deb`、`.dmg`、`.apk`、`.ipa` 都沒產生過；Python、Electron 的各平台寫法；Rust musl 執行檔；`trunk build`；web 的 `pnpm build` 與內嵌成單一 html；`tauri build --no-bundle`。
7. 沒確認能否用 Windows Sandbox 或其他乾淨環境，所以「未在乾淨環境驗證」。
8. 「skill 自身評估」的四個情境只做了推演，沒有在三個模型上實際端到端打包。
