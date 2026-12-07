---
name: andy-app-icon
description: 應用程式圖示規則。建立或更換桌面程式、App、網頁（favicon）、遊戲的圖示時使用。新做任何有視窗、標題列、工作列或網頁分頁的程式也一定使用，即使使用者沒提圖示。一律用現成 SVG 圖示轉成各平台格式，不自己畫、不自己生成。使用者說 icon、圖示、app icon、favicon、ico、exe 圖示時使用。介面內的數學符號改用 andy-math。
disable-model-invocation: false
---

# 應用程式圖示

目標：App 圖示來自現成 SVG，授權明確。禁止自己手繪、用程式生成圖形、用 AI 生圖。

## 來源

優先順序：

1. 使用者指定的圖示或檔案。
2. `andy-math` 列出的三個來源（SVG Repo、Loading.io、Flaticon），網址、授權檢查、被擋時的處理、SVG 安全掃描都依該 skill，這裡不重複。
3. 其他類型專案：同樣在 SVG Repo 與 Loading.io 搜尋該類型關鍵字。Flaticon 需署名，列為最後選擇。

## 流程

1. 讀專案的 `design.md`，取得風格與主色。沒有就先依 `andy-ui` 建立。
2. 查 `src/<專案名>/src/assets/app-icon/` 是否已有 `icon.svg`，有就沿用。
3. 開來源頁搜尋，挑 1 個最符合主題、輪廓簡單、在 16 像素仍看得出來的圖示。
4. 確認授權可用（CC0、MIT、Apache-2.0、CC BY）。授權不明、禁止商用或禁止修改的不用。
5. 下載 SVG 到 `.claude/temp/`，依 `andy-math` 流程第 5 步做 SVG 安全掃描。
6. 通過後存成 `src/<專案名>/src/assets/app-icon/icon.svg`，並在同資料夾寫 `LICENSES.md`：來源網址、作者、授權。需署名的授權，在 App 的關於頁或 `README.md` 署名。
7. 轉換成目標平台需要的格式（見下表）。轉換工具與版本依 `andy-check-tech` 查證，安裝依 `andy-package`。
8. 把圖示接進程式，實際啟動 App，截圖確認工作列、視窗標題列、執行檔圖示都正確。

## 格式

| 目標 | 檔案 | 尺寸 |
| --- | --- | --- |
| Windows exe 與視窗 | `icon.ico` | 16、24、32、48、64、128、256 像素都放進同一個檔 |
| macOS | `icon.icns` | 依 Apple 規定的一組尺寸 |
| Linux 與視窗圖示 | `icon.png` | 256 與 512 像素 |
| 網頁 | `favicon.svg` 加 `favicon.ico` | SVG 直接用原檔，ico 含 16、32、48 |

## 可以做、不可以做

可以：

1. 縮放、裁成正方形、補透明邊距。
2. 放在單色圓角方底上，底色取自 `design.md` 色盤。
3. 把單色圖示改成 `design.md` 的主色。

不可以：

1. 重畫路徑、合併多個圖示、手寫 SVG、用程式或 AI 生成圖形。
2. 複製知名品牌的商標或外觀。
3. 在圖示上加文字，包含字母、數字、貨幣符號（`$`、`¥`）、App 名稱縮寫。現成 SVG 原本就畫在圖形內的符號（例如整個圖示就是錢幣加 `$`）不算加文字，可以直接用。

拒絕使用者的加字或合併要求後，提出「可以」段的替代：單一現成圖示、放在 `design.md` 色盤的單色圓角方底、把單色圖示改成主色。改用的現成圖示仍要走流程第 4 到 6 步的授權檢查與 `LICENSES.md` 記錄。

## 接進程式（依專案類型）

1. Rust 桌面程式：用建置腳本把 `icon.ico` 嵌進 exe，視窗圖示用 egui 的 `ViewportBuilder::with_icon` 載入 PNG。crate 與版本先用 `andy-check-tech` 查。
2. Python 桌面程式：視窗圖示用框架提供的設定，打包時指定 `icon.ico`。
3. 網頁：在 `<head>` 放 `<link rel="icon" href="favicon.svg" type="image/svg+xml">`。
4. 路徑與檔名依 `andy-folder-struct`、`andy-file-name`。

## 完成條件

1. `src/<專案名>/src/assets/app-icon/` 有 `icon.svg`、轉出的各格式檔、`LICENSES.md`。
2. 圖示已接進程式，並實際看過成品。
3. 回報：用了哪個圖示、來源網址、授權、是否需要署名。
