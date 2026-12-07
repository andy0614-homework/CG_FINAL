---
name: andy-math
description: 數學符號圖示規則。介面、計算機、教學頁、遊戲需要數學符號（根號、除號、乘號、π、∑、∫、括號等）當圖形時使用，一律從 svgrepo、loading.io、flaticon 抓現成 SVG，不自己畫。只是文字顯示的符號（÷ × √）改用 Unicode 字元。應用程式圖示改用 andy-app-icon。介面一般圖示用 andy-ui 的 Lucide。
disable-model-invocation: false
---

# 數學符號

目標：數學符號圖形用現成 SVG，風格一致、授權明確，不自己手繪或用程式生成路徑。

## 先判斷要不要用 SVG

1. 只是文字內顯示（按鈕標籤、算式、歷史列）：用 Unicode 字元，例如 `÷`（U+00F7）、`×`（U+00D7）、`−`（U+2212）、`√`（U+221A）、`±`（U+00B1）。字型缺字時，載入含數學符號的字型（Windows 用 Segoe UI Symbol），不要改畫圖。
2. 需要當圖形用（大圖示、按鈕圖示、標誌、教學插圖）：用下方來源的 SVG。
3. 一個專案兩者混用時，同一個符號只選一種，不重複實作。

## 來源

下列網址由使用者提供。授權依每個圖示頁面為準，使用前必須逐個確認。

| 來源 | 網址 | 備註 |
| --- | --- | --- |
| SVG Repo | `https://www.svgrepo.com/vectors` | 每個圖示的授權不同，頁面上標示。可直接下載 SVG |
| Loading.io 開源圖示 | `https://loading.io/icon/open-source/c/math/` | 開源分類的數學圖示，授權逐個確認 |
| Flaticon | `https://www.flaticon.com/free-icons/square-root` | 免費圖示通常要求署名，下載可能要登入。需署名時必須署名 |

搜尋其他符號時，把網址最後的分類或關鍵字換掉，例如 `square-root` 換成 `pi`、`division`、`sigma`。

2026-12-07 用 curl 直接請求三個網址，分別回 HTTP 429、403、403，被防爬擋下。抓取改用 `andy-browser` 的 Playwright MCP 或 Chrome 瀏覽器工具，不要硬刷 curl。

## 流程

1. 查 `.claude/temp/` 與專案 `src/<專案名>/src/assets/icons/math/` 有沒有已經下載過的同符號，有就沿用。
2. 用瀏覽器開來源頁，搜尋符號，每個符號挑 1 個，同一專案盡量來自同一套（線條粗細、圓角、填色風格一致）。
3. 記下圖示頁網址、作者、授權。授權是 CC0、MIT、Apache-2.0、CC BY 可用。授權不明、禁止商用、禁止修改的不用。
4. 下載 SVG，先存 `.claude/temp/`，依 `andy-folder-struct`。
5. 載入 `andy-security` 掃描 SVG，確認沒有下列內容，有就丟棄換一個：
   - `<script>`、`onload`、`onclick` 等事件屬性。
   - `<foreignObject>`。
   - 指向外部網址的 `href`、`xlink:href`、`<image>`、`@import`。
6. 通過後放進專案 `src/<專案名>/src/assets/icons/math/`，檔名依 `andy-file-name`，例如 `square_root.svg`。
7. 在同資料夾寫 `LICENSES.md`，每個圖示一列：檔名、來源網址、作者、授權。需署名的授權，在畫面或文件中也要署名。
8. 顏色由 CSS 控制：只把 SVG 內的固定顏色改成 `currentColor`，或在載入時覆蓋。路徑資料不動。顏色寫進主題檔，不寫死在元件，見 `andy-ui`。

## 規則

1. 禁止自己手寫或用程式生成 SVG 路徑來充當數學符號。
2. 只允許對下載的 SVG 做：改顏色、調整 `viewBox` 留白、縮放。不改路徑形狀。
3. 找不到合適符號時，回報使用者，由使用者決定換符號、換來源或改用文字字元。
4. 不在搜尋關鍵字、請求中帶使用者的專案名稱與路徑，見 `andy-search-github` 規則 4。
5. 大量下載（超過 20 個）前先問使用者。

## 完成條件

1. 每個用到的 SVG 都在 `LICENSES.md` 有一列。
2. 沒有未掃描的 SVG 進入專案。
3. 回報：用了哪些符號、來源、授權、是否需要署名。
