---
name: andy-search-github
description: 檢查 GitHub 上有沒有可複用的 repo 程式碼。開始實作新功能、寫工具函數、引入新能力前使用，使用者說有沒有現成的、開源、輪子、可以直接用的函式庫時也使用。查官方文件與版本用 andy-browser 與 context7。套件安裝用 andy-package，主流度用 andy-check-tech。
disable-model-invocation: false
---

# 搜尋 GitHub 可複用程式碼

目標：實作前先找現成的 repo 或程式碼，能複用就不從零寫。

## 流程

1. 把需求濃縮成 2 到 3 組英文關鍵字，加上語言，例如 `markdown lint typescript`。語言不明時依專案既有程式語言推斷，推斷不出先問使用者。
2. 用 `gh` CLI 搜尋：

   ```sh
   gh search repos "<關鍵字>" --language <語言> --sort stars --limit 10
   gh search code "<關鍵字>" --language <語言> --limit 10
   ```

3. 對候選 repo 逐一檢查：
   - 授權：必須能合法複用（MIT、Apache-2.0、BSD 優先）。無授權或 GPL 類要告知使用者：GPL 程式碼複製進非 GPL 專案，整個專案須改用 GPL。不論哪種授權，複製程式碼都要保留原授權聲明並告知來源網址（見下方規則 2）。
   - 活躍度：最後 commit 在近一年內，issue 與 PR 有人回應。
   - 品質：star 數、有測試、有文件、依賴少。
   - 契合度：功能是否真的符合需求，不只是名稱相似。
4. 回報最多 3 個候選，說明各自優缺點，以及建議做法：直接當依賴安裝、複製部分程式碼，或自己寫。
5. 由使用者決定採用哪個，決定前不下載、不安裝、不複製程式碼。

## 回報格式

每個候選一行：`owner/repo 星數 最後更新 授權 一句話優缺點`。

## 規則

1. 搜尋只讀取，不寫入、不 fork、不開 issue。
2. 複製程式碼要保留原授權聲明，並告知使用者來源網址。
3. 找不到合適的 repo 時，直接說明並改為自己實作。
4. 使用者的專案名稱、路徑、程式碼不放進搜尋關鍵字。
5. 搭配 `andy-check-tech` 確認候選 repo 的技術是主流版本。

## 安全檢查

找到的 repo 要 clone、下載或引入前，先載入 `andy-security`「二、第三方內容唯讀審查」。只讀不跑，使用者同意後才執行其中的腳本。引入別人的 skill 時，加跑「三、skill 與套件掃描」。
