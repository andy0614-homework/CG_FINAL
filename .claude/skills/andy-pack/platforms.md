# 平台判斷與做法

## 目錄

- 判斷能不能做
- 支援對照表
- 各平台做法

## 判斷能不能做

依序檢查。1 到 3 或對照表不過，回「不行」（缺環境依 SKILL.md 先問）。4 沒處理是「未完成」，不是「不行」。

1. 讀技術棧：`tech_stack.md`、程式檔第一行註解、`Cargo.toml`、`pyproject.toml`、`package.json`。
2. 掃綁死單一系統的程式碼：
   - `win`、`linux`、`mac`：Windows 專用 API、`USERPROFILE`、寫死路徑。
   - `android`、`ios`、`web`：桌面檔案對話框、`Command`、`subprocess`、直接讀寫本機檔案。
3. 看這台電腦（依 `andy-path`）：`uname`、`rustup target list --installed`、`wsl -l -q`、`docker --version`。
4. 列出外部相依，每項要有處理方式（見 deps-page.md）。
5. 對照下表。「可」是依官方文件判斷，只有 Rust 桌面程式的 win 1 實測過。

## 支援對照表

| 技術棧 | win | linux | mac | android | ios | web |
| --- | --- | --- | --- | --- | --- | --- |
| Rust 桌面（egui、iced） | 可 | 可，需 Linux 環境 | 2 可，1 不行（圖形程式），需 macOS 主機 | 不行，除非入口與依賴已改成手機版 | 不行 | 不行，除非無執行緒、檔案、外部程式等原生依賴且能編成 wasm |
| Python 桌面（pygame-ce、tkinter、Qt） | 可 | 可，需 Linux 環境 | 2 可，1 不行，需 macOS 主機 | 不行 | 不行 | 不行 |
| Tauri 2 | 可 | 可，需 Linux 環境 | 2 可，1 不行（圖形程式），需 macOS 主機 | 可，需 Android SDK 與 NDK | 可，需 macOS 主機與 Xcode | 不行，後端指令在瀏覽器跑不起來 |
| Electron | 可 | 可，需 Linux 環境 | 2 可，1 不行（圖形程式），需 macOS 主機 | 不行 | 不行 | 不行 |
| 純網頁（HTML、CSS、JS、Vite） | 不行 | 不行 | 不行 | 不行 | 不行 | 可 |

其他技術棧：先依 `andy-check-tech` 查官方文件，不確定回「不行」並說明缺什麼。回「不行」時附一句怎樣才做得到。

限制：

1. 打包工具多半只能在目標系統建置，PyInstaller 產物綁建置時的作業系統與 CPU 架構。`linux` 用 WSL 或 Docker，`mac`、`ios` 要 macOS 主機。這台沒有 WSL 或 Docker 時依 SKILL.md 先問能不能安裝；`mac`、`ios` 沒有 macOS 主機無法安裝，直接回「不行」。
2. `mac 1` 的裸 Mach-O 在 Finder 雙擊會開終端機，只限命令列程式。PyInstaller 在 macOS 的 `--windowed` 會產出 `.app`，所以 Python 的 `mac 1` 回「不行」。
3. `android`、`ios` 要簽章與 SDK。缺 SDK 依 SKILL.md 先問能不能安裝，缺簽章憑證或裝不了才回「不行」，不產出沒簽章的假成品。

## 各平台做法

打包前確認 release 建置、lint（Rust 用 `cargo clippy --all-targets -- -D warnings`）、測試通過。有視窗的程式先載入 `andy-no-console`，圖示先載入 `andy-app-icon`。所有平台建置完成後，從 `target/`、`build/` 或命令輸出指出的位置複製到 `dist/`，改成 SKILL.md 的檔名格式。工具第一次用先依 `andy-check-tech` 查證，安裝依 `andy-package`。

### win 1：單一 exe

| 技術 | 做法 |
| --- | --- |
| Rust | `.cargo/config.toml` 設 `[target.x86_64-pc-windows-msvc]` 的 `rustflags = ["-C", "target-feature=+crt-static"]`，再 `cargo build --release`。資源用 `include_bytes!`、`include_image!` 編進 exe，圖示用 `build.rs` 嵌入 |
| Python | `uv add --dev pyinstaller`，再 `uv run pyinstaller --onefile --noconsole <入口檔>`。啟動時解壓到暫存資料夾，第一次較慢，要告知使用者 |
| Tauri | `tauri build --no-bundle`（未實測，先依 `andy-check-tech` 查證）。WebView2 是外部相依 |
| Electron | `pnpm add -D electron-builder`，用它的 `portable` 目標，`directories.output` 設成 `build/`（預設 `dist/` 會和產物資料夾衝突） |

Rust 不加 `crt-static` 會相依 `VCRUNTIME140.dll`，沒裝 VC++ 執行庫的電腦打不開，不算單一檔案。

### win 2：安裝檔

1. 預設 NSIS 單一 `.exe`（`cargo packager --release --formats nsis`，Tauri 專案用 `nsis` 目標）。使用者明確要求 `.msi` 才用 `wix`。
   - cargo-packager 設定寫在 `Cargo.toml` 的 `[package.metadata.packager]` 或 `Packager.toml`，至少要 `product-name`、`identifier`、`binaries = [{ path = "<執行檔名>", main = true }]`、`before-packaging-command = "cargo build --release"`。不設 `out-dir`（`binaries` 的相對路徑以它為基準，設到 `dist/` 會找不到執行檔，中間產物也會落在 `dist/`）。一定要加 `--release`，預設會去找 debug 建置。
   - 以上欄位與 `--release` 已查官方文件，沒實跑。
2. 產物是安裝程式本身，不是安裝後的資料夾。
3. 先裝打包工具要依 `andy-package`、`andy-security` 並取得使用者同意。`cargo-packager` 在 Windows 會自動下載 NSIS 工具組，要告知。

### linux

1. `linux 1`：圖形程式用 AppImage（`cargo packager --release --formats appimage`、Tauri 的 `appimage`）。`x86_64-unknown-linux-musl` 靜態執行檔只限命令列程式，egui 這類圖形程式仍要載入系統 X11、Wayland、GL 函式庫。
2. `linux 2`：`.deb`，預設 `cargo packager --release --formats deb`（與 win 2、mac 2 同工具，設定同上）；專案已用 `cargo-deb` 才沿用。
3. 一律在 WSL 或 Docker 內建置。

### mac

1. `mac 1`：只限命令列程式。`cargo build --release --target <目標機 CPU 的 triple>`，沒指定用 `aarch64-apple-darwin`。
2. `mac 2`：`.dmg`（`cargo packager --release --formats dmg`、Tauri 的 `dmg`）。
3. 一律在 macOS 主機。對外發布需簽章與公證，沒有開發者帳號時告知產物只能自己用。

### android、ios、web

1. `android`：Tauri `tauri android build`。預設交付 `.apk`，使用者要上架才交付 `.aab`。
2. `ios`：Tauri `tauri ios build`，只能在 macOS 主機。
3. `web`：建置輸出改到 `build/web/`，不能用預設的 `dist/`（它和產物資料夾是同一個）。Vite 在 `vite.config` 設 `build.outDir: 'build/web'`（不靠命令列參數，build script 組合時參數會接錯地方），Rust wasm 先 `cargo install trunk --locked`，在 `Trunk.toml` 設 `[build] dist = "build/web"` 再 `trunk build --release`（兩者預設 `dist`，已查官方文件，沒實跑）。沒有外部資源檔且建置後小於 1 MB（經驗界線：再大單檔 html 載入慢、難維護）的純 HTML、CSS、JS，內嵌成單一 html，從 `build/web/` 複製到 `dist/` 時改名為 `<程式名>_<版本>_web.html`；否則輸出資料夾，從 `build/web/` 複製到 `dist/` 時命名為 `<程式名>_<版本>_web/`，入口仍是 `index.html`，這是本 skill 唯一的資料夾輸出。內嵌工具依 `andy-check-tech` 查官方文件後選用。檔名規則見 SKILL.md。

Python 與 Electron 在 `win 2`、`linux`、`mac 2` 沒有逐項寫法：先依 `andy-check-tech` 查官方文件，查不到回「不行」，不即興。
