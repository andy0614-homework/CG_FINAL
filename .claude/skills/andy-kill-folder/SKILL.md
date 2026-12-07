---
name: andy-kill-folder
description: 解決 Windows 資料夾被占用、無法刪除或移動的問題。出現「資料夾正在使用中」「另一個程式正在使用此檔案」「Access is denied」「EBUSY」「EPERM」，或使用者要刪除、移動、重新命名資料夾卻失敗時使用。
disable-model-invocation: false
---

# 解除資料夾占用

目標：找出占用資料夾的程序，經使用者確認後結束，再完成原本的刪除、移動或重新命名。

## 流程

1. 確認目標資料夾的絕對路徑。
2. 找占用者，依序嘗試，找到即停：
   1. 比對程序路徑與命令列：

      ```powershell
      $target = 'C:\path\to\folder'
      Get-CimInstance Win32_Process |
        Where-Object { $_.ExecutablePath -like "$target*" -or $_.CommandLine -like "*$target*" } |
        Select-Object ProcessId, Name, CommandLine
      ```

   2. 找工作目錄停在該資料夾的 shell。VS Code 終端機、cmd、PowerShell 開在該資料夾時，會占用它。看 `CommandLine` 與使用者開著的終端機。
   3. 用 skill 內附的 Sysinternals `handle64.exe` 找開啟的檔案控制代碼（需系統管理員權限）：

      ```powershell
      .claude\skills\andy-kill-folder\bin\handle64.exe -accepteula -nobanner $target
      ```

      `bin/` 不進版本控制（第三方二進位檔，EULA 限制再散布）。`bin\handle64.exe` 不存在時，從 Microsoft 官方 Sysinternals 下載 `Handle.zip`（`https://learn.microsoft.com/sysinternals/downloads/handle`），解壓出 `handle64.exe` 與 `Eula.txt` 放進 `bin\`，並確認簽章為 Microsoft Corporation（`Get-AuthenticodeSignature`）。下載前依 `andy-security` 二處理：先存 `.claude/temp/`，列出下載網址與副作用並取得使用者同意，驗證簽章後才搬進 `bin\`。
3. 列出找到的程序（PID、名稱、命令列），請使用者確認要結束哪些。
4. 確認後才結束：

   ```powershell
   Stop-Process -Id <PID>
   ```

   - 先不加 `-Force`。程序不退出，再向使用者確認後才加。
5. 重試原本的操作。成功就依規則 7 回報占用者、結束了哪些程序、操作是否成功；失敗就回到步驟 2 再查。

## 規則

1. 結束程序前必須先取得使用者確認。程序可能有未儲存的資料。
2. 不結束系統程序：`System`、`explorer.exe`、`svchost.exe`、`csrss.exe`、`wininit.exe`、`services.exe`。只有 `explorer.exe` 占用時，建議使用者登出或重新啟動，不自行結束。
3. 不結束目前正在跑的 Claude Code 自己的程序，以及它的父程序（終端機）。
4. 不用 `Remove-Item -Recurse -Force` 硬刪來略過占用，使用者要求硬刪或說「不用查」時也一樣，仍先查占用者。先找出占用者，並向使用者說明原因：占用程序可能有未儲存的資料，硬刪也常失敗。使用者看過占用者清單仍堅持硬刪，再次確認後才執行。
5. 常見占用者：VS Code 或終端機開在該資料夾、檔案總管預覽窗格、防毒軟體掃描、`node` 開發伺服器、`python` 虛擬環境、OneDrive 同步、被中斷而殘留的子程序。
6. 臨時腳本放 `.claude/temp/`，檔名依 `andy-file-name`。
7. 完成後回報：占用者是誰、結束了哪些程序、操作是否成功。
