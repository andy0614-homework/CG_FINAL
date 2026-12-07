---
name: andy-widget-name
description: 使用者用中文說元件、版面、狀態或設計術語（下拉選單、麵包屑、骨架屏、吐司等）時，查本表對應英文名稱。對不到或有多個可能時，用 andy-grill-me 反問實際的英文名稱，確認後才寫程式。使用者用中文說套件（函式庫）名稱時也使用，交給 andy-grill-me 反問英文名稱。設計規範細節用 andy-android 或 andy-ios。
disable-model-invocation: false
---

# 元件英文名稱對照

使用者用中文說元件時，先查下表，程式碼、檔名、討論一律用英文名稱。

## 用法

1. 中文詞在表內只對到一個英文名稱：直接用，第一次出現時附上中文。表中同一列用 `/` 並列的名稱（例如 `Toast / Notification`）算同一個元件，用第一個名稱。
2. 對不到，或對到多個（例如「彈出視窗」可能是 Modal、Popover、Popconfirm）：載入 `andy-grill-me`，用 `AskUserQuestion` 反問，選項放 2 到 4 個英文名稱。
3. 套件名稱（函式庫）不在表內。使用者用中文說套件時，同樣用 `andy-grill-me` 反問實際的英文套件名。選項依 `andy-check-tech` 查近一年主流的 2 到 4 個套件，不憑記憶列。
4. 確認前不寫程式、不裝套件。

## 1. 導覽與結構（Navigation & Layout）

| English | 中文 | 說明 |
| --- | --- | --- |
| Breadcrumb | 麵包屑、路徑導覽 | 顯示目前在網站層級中的位置，例如 首頁 > 分類 > 商品 |
| Pagination | 分頁 | 把大量資料分成多頁的控制器，例如 < 1 2 3 > |
| Navbar / Header | 導覽列、頁首 | 網站最上方的選單區，通常有 Logo 與主要連結 |
| Sidebar / Drawer | 側邊欄、抽屜 | 側邊選單，Drawer 通常指可滑出或收合的側邊欄 |
| Footer | 頁尾 | 網站最下方，放版權宣告、聯絡資訊 |
| Tabs | 分頁籤 | 在同一區塊切換不同內容 |
| Steps / Stepper | 步驟條 | 顯示任務進度，例如結帳流程 Step 1、2、3 |
| Dropdown / Menu | 下拉選單 | 點擊後展開更多選項 |
| Accordion / Collapse | 手風琴、折疊面板 | 點標題展開或收合詳細內容 |
| Hamburger Menu | 漢堡選單 | 三條線圖示（≡）的選單按鈕，常見於行動版 |

## 2. 資料輸入（Data Entry / Form）

| English | 中文 | 說明 |
| --- | --- | --- |
| Input / TextField | 輸入框 | 單行文字輸入欄位 |
| Textarea | 多行輸入框 | 可輸入多行文字，例如留言板 |
| Select / Combobox | 下拉選擇框 | 從清單選一個項目 |
| Checkbox | 核取方塊、複選框 | 方形框，可多選（☑） |
| Radio Button | 單選框 | 圓形框，一組中只能選一個（◉） |
| Switch / Toggle | 開關 | 兩種狀態切換（ON / OFF） |
| Slider | 滑桿 | 拉動滑塊選擇數值 |
| Date Picker | 日期選擇器 | 彈出月曆選日期 |
| Time Picker | 時間選擇器 | 選擇時間 |
| File Upload | 檔案上傳 | 選擇或拖曳檔案上傳的區域 |
| Button | 按鈕 | 觸發動作，分 Primary 主要、Secondary 次要 |
| Icon Button | 圖示按鈕 | 只有圖示、沒有文字的按鈕 |
| FAB（Floating Action Button） | 浮動操作按鈕 | 浮在畫面上、代表主要動作的圓形按鈕 |

## 3. 資料展示（Data Display）

| English | 中文 | 說明 |
| --- | --- | --- |
| Table | 表格 | 以行列顯示資料 |
| List | 列表 | 垂直排列的資料項目 |
| Card | 卡片 | 包住圖片、標題、摘要的矩形容器，常用於商品或文章 |
| Carousel / Slider | 輪播、幻燈片 | 自動或手動切換圖片或內容。與輸入的 Slider 不同，通常寫 Carousel |
| Avatar | 頭像 | 使用者的大頭貼或縮寫 |
| Badge | 徽章、標記 | 顯示數字或狀態的小圖示，例如購物車旁的紅色數字 |
| Tag / Chip | 標籤 | 顯示分類或關鍵字的膠囊狀元件 |
| Tooltip | 提示框 | 滑鼠懸停時出現的說明文字 |
| Popover | 彈出框 | 點擊或懸停後出現的較大內容，可含操作 |
| Tree | 樹狀結構 | 顯示階層資料，例如資料夾結構 |
| Empty State | 空狀態 | 沒有資料時顯示的圖示與引導文字 |

## 4. 回饋與互動（Feedback）

| English | 中文 | 說明 |
| --- | --- | --- |
| Modal / Dialog | 模態框、對話框 | 覆蓋在頁面上的視窗，處理後才能回到原頁面 |
| Alert / Message | 警告、訊息條 | 頁面內醒目的提示，分成功、錯誤、警告 |
| Toast / Notification | 吐司、通知 | 浮動的短暫訊息，幾秒後自動消失 |
| Progress Bar | 進度條 | 以長條顯示操作完成百分比 |
| Spinner / Loader | 載入指示器 | 載入中的旋轉圈圈或動畫 |
| Skeleton | 骨架屏 | 載入前顯示的灰色佔位區塊 |
| Popconfirm | 氣泡確認框 | 操作旁的小型確認框，例如「確定刪除？」 |

## 5. 設計術語（Design Terminology）

| English | 中文 | 說明 |
| --- | --- | --- |
| Hero Section | 首頁主視覺區 | 首頁最上方的滿版大圖或關鍵訊息區 |
| Call to Action（CTA） | 行動呼籲 | 引導使用者點擊的主要按鈕，例如「立即註冊」 |
| Responsive | 響應式、自適應 | 版面隨螢幕寬度自動調整 |
| Sticky / Fixed | 釘選、固定 | 捲動時固定在畫面某處 |
| Hover | 懸停 | 滑鼠游標移到元素上的狀態 |
| Active / Focus | 啟動、聚焦 | 元素被點擊或選取時的狀態 |
| Disabled | 禁用 | 元素不可點擊或編輯的狀態 |
| Wireframe | 線框圖 | 低保真草圖，規劃版面結構 |
| Mockup | 視覺稿 | 高保真的視覺設計圖 |
| Prototype | 原型 | 可互動的模擬操作樣本 |
