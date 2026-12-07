---
name: andy-no-console
description: 讓 release 版的 Windows 程式不會跳出 cmd 或黑色 console 視窗，連呼叫外部程式（yt-dlp、ffmpeg、PowerShell）時也不閃視窗。建立、建置、打包、發布 Rust、Python、Node、Tauri、Electron 的桌面程式或 exe 時使用，程式會用 Command、subprocess、spawn 呼叫別的程式時也使用，使用者說「cmd 視窗」「黑視窗」「console」「閃一下」「release」「打包」「發布」時使用。視窗模糊用 andy-window，圖示用 andy-app-icon。
disable-model-invocation: false
---

# release 不出現 cmd 視窗

目標：使用者雙擊 release 的 exe，只看到程式自己的視窗，不出現 cmd、黑色 console、閃一下就消失的視窗。debug 版可以保留 console，方便看 log。

## 成因

1. Windows 的 exe 有兩種 subsystem：console（3）與 GUI（2）。console 版雙擊時，系統會自動開一個 cmd 視窗。Rust、Python 打包出來的 exe 預設都是 console 版。
2. 程式呼叫外部程式（`yt-dlp`、`ffmpeg`、`powershell`、`git`）時，子程序若是 console 程式，每次呼叫都會閃一個視窗，除非明確要求不顯示。
3. 所以要處理兩處：主程式的 subsystem，以及每一個子程序的啟動旗標。

## 主程式

| 技術 | 做法 |
| --- | --- |
| Rust | `main.rs` 最前面（註解之後、`mod` 之前）加 `#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]`。debug 保留 console，release 變 GUI |
| Tauri | 專案範本的 `main.rs` 已有同一行，不要刪。新增 Rust 程式碼時確認它還在 |
| Python 打包 | PyInstaller 加 `--noconsole`（等同 `--windowed`）。直接執行腳本用 `pythonw.exe`，不用 `python.exe` |
| Electron | 預設就是 GUI。主程序不要用 `console` 版的啟動捷徑 |
| 捷徑或批次檔 | `.bat` 一定會開 cmd。要隱藏改用 `.vbs` 搭配 `wscript.exe`，或直接指向 exe。`powershell -WindowStyle Hidden` 仍會閃一下，不算隱藏 |

## 子程序

每一個呼叫外部程式的地方都要加旗標，不能只加一處。

| 技術 | 做法 |
| --- | --- |
| Rust | `use std::os::windows::process::CommandExt;`，`command.creation_flags(0x0800_0000);`（`CREATE_NO_WINDOW`）。用 `#[cfg(windows)]` 包住，常數取名 `CREATE_NO_WINDOW` |
| Python | `subprocess.run(..., creationflags=subprocess.CREATE_NO_WINDOW)`，`Popen` 同理 |
| Node | `child_process.spawn(..., { windowsHide: true })` |
| PowerShell 腳本呼叫 | `Start-Process -WindowStyle Hidden`，並接受可能仍會短暫出現，優先改成程式內直接呼叫 |

子程序的 stdin、stdout、stderr 要明確指定（`Stdio::null()`、`Stdio::piped()`），不繼承父程序，否則沒有 console 時會失敗。

## 沒有 console 之後

1. stdout 與 stderr 不存在。`andy-code-style` 的 log 函數寫到 stdout 時，release 看不到也不能崩潰：寫入失敗要忽略。需要在 release 留紀錄時，另外寫到 log 檔，位置放 `%LOCALAPPDATA%\<程式名>\`，不放程式資料夾。
2. Python 打包成無 console 後，`sys.stdout` 與 `sys.stderr` 會是 `None`，直接 `print` 或 `write` 會出錯。先檢查是否為 `None` 再寫。
3. 啟動失敗時沒有任何提示。啟動階段的錯誤要用對話框或 log 檔告知使用者，不能靜默結束。
4. 程式崩潰訊息看不到。Rust 設 panic hook 寫進 log 檔。

## 驗證（建置後必做）

不能只讀程式碼，要檢查建好的 release exe。

1. 檢查 subsystem，結果必須是 `2`。`3` 代表會開 cmd 視窗。`<exe 路徑>`：Rust 是 `target/release/<程式名>.exe`，PyInstaller 是 `dist/<程式名>.exe`。

   ```bash
   uv run --no-project python .claude/skills/andy-no-console/scripts/check_no_console.py subsystem <exe 路徑>
   ```

   腳本 exit 0 才算過。

   結果是 `3` 時，依「主程式」表加上 `windows_subsystem`（PyInstaller 加 `--noconsole`），重建後再檢查一次。

   Tauri 的 exe 在 `src-tauri/target/release/<程式名>.exe`，安裝檔在 `src-tauri/target/release/bundle/` 的 `nsis/` 與 `msi/`。用 `--target` 時，路徑會多一層目標三元組。

2. 找出所有呼叫外部程式的位置，並比較每個檔案的呼叫數與不顯示視窗旗標數：

   ```bash
   uv run --no-project python .claude/skills/andy-no-console/scripts/check_no_console.py calls <原始碼資料夾>
   ```

   旗標數比呼叫數少時 exit 1。這只是線索：數量相等不代表每一處都對，要逐處確認旗標加在對的呼叫上。
3. 實際啟動 release exe，操作一次會呼叫外部程式的功能，用 `tasklist` 或工作管理員確認沒有 `cmd.exe`、`conhost.exe` 掛在它底下。
4. 打包流程要檢查的是最終產物（`dist/`、安裝檔裡的 exe），不是中間產物。

## 完成條件

1. release exe 的 subsystem 是 2，Rust 與 PyInstaller 打包的 exe 都用上方「驗證」第 1 點的檢查。
2. 每一個子程序都有不顯示視窗的旗標。
3. debug 仍保有 console，開發時看得到 log。
4. 回報：檢查了哪個 exe、subsystem 數值、找到幾處子程序呼叫、各自怎麼處理。沒實際啟動檢查過時要明講。

## 驗證限制

1. 兩支檢查已在本機 Windows 10 用 `python.exe`（回報 3）與 `pythonw.exe`（回報 2）實測。Rust 的 `windows_subsystem` 與子程序旗標也已實測：加入前 release exe 的 subsystem 是 `3`，加入後是 `2`，`CREATE_NO_WINDOW` 為 `0x08000000`。
2. Python、Node、Tauri、Electron 的寫法依各工具文件，沒有在本機實際打包測試。
3. 只涵蓋 Windows。macOS 與 Linux 沒有 cmd 視窗問題。
