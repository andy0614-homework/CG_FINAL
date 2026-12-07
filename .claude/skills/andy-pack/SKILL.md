---
name: andy-pack
description: 把專案打包成單一執行檔或安裝檔（exe、NSIS、msi、AppImage、deb、dmg、apk、ipa、靜態網頁），並處理外部相依與驗證。使用者輸入 /andy-pack 加平台（linux、win、mac、ios、android、web）與 1 或 2，或說打包、做安裝檔、發布執行檔、產出單一 exe 時使用。只是 cargo build --release 不使用。release 不出現 cmd 視窗用 andy-no-console，圖示用 andy-app-icon。
---

# 打包

用法：`/andy-pack <平台> [1|2]`。目標：產出一個檔案，使用者拿到就能跑或安裝，缺外部程式時知道怎麼補。

## 參數

| 平台 | 1：單一執行檔，雙擊就跑 | 2：安裝檔，產物是單一檔案 |
| --- | --- | --- |
| `win` | 單一 exe | NSIS `.exe`，要求時才用 `.msi` |
| `linux` | AppImage（命令列程式可用靜態執行檔） | `.deb` |
| `mac` | Mach-O 執行檔，只限命令列程式 | `.dmg` |
| `android`、`ios`、`web` | 不分 1 2 | `.apk`（或 `.aab`）、`.ipa`、單一 `.html` 或靜態網站資料夾 |

`win`、`linux`、`mac` 沒帶 1 或 2、只輸入 `/andy-pack` 沒帶參數，或用「打包」「做安裝檔」等自然語句觸發而沒帶平台時，用一次 `AskUserQuestion` 同時問平台與 1 或 2（`android`、`ios`、`web` 不問 1 或 2），不自己決定、不回「不行」。

## 回「不行」

第一句「不行」，接一行原因與怎樣才做得到。不產生任何檔案，不用資料夾、zip、`.app` 繞過。同時符合多條時先講最前面那條（輸入本身的錯優先，其次技術棧，最後環境）；給的替代指令本身也做不到時，一併說明。

| 情況 | 回答 |
| --- | --- |
| `web`、`android`、`ios` 帶了 1 或 2 | 「不行。web 本來就不分 1 2。」手機寫「手機也不分 1 2。」，接「改輸入 `/andy-pack web`」（手機換成對應平台） |
| 明確輸入 `/andy-pack` 但格式錯（`win 3`、`windows`、`mac 1 x`） | 「不行。用法：`/andy-pack <linux\|win\|mac\|ios\|android\|web> [1\|2]`」，不猜 |
| 技術棧或程式碼生不出該平台 | 「不行。<原因>。」 |
| `mac 1` 但程式有圖形視窗 | 「不行。沒有 .app 就沒有正常的雙擊啟動，.app 又是資料夾。」 |
| 這台缺必要環境 | 先問能不能安裝，不同意或裝不了才回「不行。缺 <什麼>。」 |

## 流程

```text
- [ ] 1. 判斷能不能做、查支援表（platforms.md）
- [ ] 2. 掃外部相依並處理（deps-page.md）
- [ ] 3. 依平台建置（platforms.md）
- [ ] 4. 驗證（verify.md）
- [ ] 5. 依結論回報
```

第 4 步有項目失敗：修正原因，回到第 3 步重建，重跑第 4 步全部項目。全部通過，或確定本機無法驗證，才進第 5 步。

細節在同資料夾的檔案，用到才讀：

1. [platforms.md](platforms.md)：判斷、支援表、各平台建置做法。
2. [deps-page.md](deps-page.md)：外部相依處理、依賴套件頁、自訂位置。
3. [verify.md](verify.md)：驗證步驟、已實測與未實測。

## 輸出

1. 產物放 `src/<專案資料夾>/dist/`（`src/` 底下的專案資料夾），這次只產生一個檔案（web 輸出資料夾時除外），中間產物留在 `target/`、`build/`。`dist/` 可有先前打包留下的檔案，不刪，驗證只看這次的產物。
2. 套件名取 `Cargo.toml`、`pyproject.toml`、`package.json` 的名稱，保留連字號，打包設定、設定資料夾用套件名，執行檔路徑用實際執行檔名（Rust 預設等於套件名，有 `[[bin]] name` 時用該名，PyInstaller 用 `--name` 或入口檔名）。只有產物檔名用 `<程式名>`＝套件名連字號換底線。檔名 `<程式名>_<版本>_<平台>_<1或2>.<副檔名>`，例如 `music_player_0.1.0_win_1.exe`。android、ios、web 不分 1 2，省略該段，例如 `my_app_0.1.0_android.apk`（僅示範檔名格式）；web 輸出單一檔案時 `<程式名>_<版本>_web.html`，輸出資料夾時 `<程式名>_<版本>_web/`。版本號照原樣，可含 `.`、`-`。
3. `dist/` 寫進專案 `.gitignore`，產物不 commit，發布用 GitHub Release 之類。
4. 不輸出 zip、`.app`、多檔案資料夾（`web` 除外）。

## 結論

| 結論 | 條件 |
| --- | --- |
| 不行 | 見上，沒產生檔案 |
| 未完成 | 外部相依沒處理，或使用者不同意加入依賴套件頁 |
| 已產出，未驗證 | 產物存在，驗證有項目沒做，逐項列出 |
| 成功 | 驗證全做過，外部相依都已處理 |

回報：平台、1 或 2、產物路徑與大小、工具與版本、外部相依與處理方式、使用者要自己安裝什麼（指令）、驗證做了與沒做的、結論。

## 規則

1. 工具與版本依 `andy-check-tech` 查證，安裝依 `andy-package`，新工具先 `andy-security`。只用 cargo 時，回報 `cargo --version` 即可。
2. 只裝打包用工具與建置環境，例如 cargo-packager、pyinstaller、electron-builder、trunk、`rustup target add`、WSL、Docker、Android SDK 與 NDK，每項先取得使用者同意。要設環境變數（如 `ANDROID_HOME`）或開系統功能時，列出指令請使用者自己執行，不自己改。不替使用者裝程式需要的外部相依，不改全域設定。
3. 簽章、公證、上架需要使用者的帳號與憑證，不自己設定，不把憑證寫進專案。
4. 做不到就回「不行」，不產出降級替代品。使用者主動要求才提供，並說明差在哪。
