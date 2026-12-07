---
name: andy-button
description: 按鈕與互動回饋規則。做或改任何按鈕、可點擊元件、開關、表單送出時使用。每個操作都必須立刻有回應，讓使用者知道有按到、有輸入成功。回饋只用放大縮小、位移、文字變化、圖示切換，禁止用改變顏色當回饋。配色與版面用 andy-ui，鍵盤按鍵對應用 andy-input。
---

# 按鈕與操作回饋

每次操作，一瞬間看到「有按到」，之後看到「成功或失敗」。回饋靠形狀、位置、文字，不靠顏色。

## 核心規則

1. 每個操作都要有回應：點擊、觸控、鍵盤、快捷鍵、送出、複製、切換、停用狀態下的點擊。
2. 按下 1 幀內開始回應（100 ms 內）。要等待時先給「已收到」，再顯示處理中。
3. 兩段回饋：按下當下的縮放或位移；之後用文字、圖示、動作表達成功或失敗。
4. 禁止用顏色當回饋：hover、按下、聚焦、成功、失敗、選取時，背景色、文字色、邊框色、陰影色、透明度色階都不變。
5. 按鈕顏色在所有狀態固定，只在主題檔（CSS 變數或 theme 檔，見 `andy-ui`）定義一次並記錄在 `design.md`。依設計規範的角色色（例如 Destructive 的紅色）可以當靜態外觀，只要所有狀態都不變；禁止的是用顏色變化表達狀態。

## 允許的手段與數值

| 手段 | 用途 | 值 |
| --- | --- | --- |
| 縮小 | 按下 | 0.94 到 0.97 |
| 放大 | hover、放開回彈、成功彈一下 | hover 1.03 到 1.05；成功 1.08 到 1.12 後回 1 |
| 位移 Y | 按下下沉 | 1 到 2 px |
| 左右抖動 | 失敗、停用被點 | ±4 px，左右各一次，約 240 ms |
| 文字變化 | 成功、處理中、失敗 | 「儲存」改「已儲存」、「送出」改「處理中…」 |
| 圖示切換 | 成功、載入 | 加勾號；載入時旋轉（形狀動作） |
| 數值跳動 | 計數器、輸入欄 | 更新時小幅放大再回彈 |

## 狀態對照

| 狀態 | 回饋 |
| --- | --- |
| hover（僅有滑鼠） | 放大到 1.04 |
| 按下 | 縮到 0.95、下沉 1 px，立即生效 |
| 放開 | 回彈到 1，可略超過 |
| 處理中 | 文字改處理中、圖示旋轉，重複點擊只抖動不重送 |
| 成功 | 文字改完成用語、彈一次，1.2 到 2 秒後還原 |
| 失敗 | 抖動一次，文字說明原因與下一步（`andy-ui` 文案規則） |
| 停用 | 被點擊時抖動並顯示原因 |
| 聚焦（鍵盤） | 輪廓線加位移偏移，輪廓線顏色固定 |
| 開關 | 滑塊位移、勾號、文字「開」「關」，不靠顏色區分 |

## 鍵盤與其他輸入

1. 鍵盤快捷鍵播放與點擊同一個按下動畫。依 `andy-input`，用 `just_pressed` 的動作名稱驅動按鈕動畫。
2. 輸入文字或數字時，同一幀顯示新字元；計算機類按鈕按下數字鍵時該鍵縮放、顯示區同時更新。
3. 長按重複的按鍵，每次重複給一次小回饋。
4. 觸控沒有 hover，用 `@media (hover: hover)` 包住 hover 效果。

## 動效

1. 只動 `transform`（`andy-ui` 稽核的動效項），不動 `width`、`top`、`margin`。
2. 按下 60 到 100 ms，放開回彈 120 到 200 ms，抖動 240 ms，曲線 ease-out。
3. 支援 `prefers-reduced-motion`：關掉縮放、位移、抖動，文字與圖示回饋必須保留。
4. 連點時動畫可被打斷重來，不排隊、不疊加。
5. 還原文字用計時器，再次觸發先清掉舊計時器。
6. 可點區域至少 44 px，縮小後的視覺尺寸不低於可點區域的 90%。

網頁範例：

```css
.button { transition: transform 120ms ease-out; }

@media (hover: hover) {
	.button:hover { transform: scale(1.04); }
}

.button:active,
.button[data-pressed='true'] {
	transform: translateY(1px) scale(0.95);
	transition-duration: 70ms;
}

.button:focus-visible { outline: 2px solid currentColor; outline-offset: 3px; }
.button[data-state='error'] { animation: button-shake 240ms ease-out; }

@keyframes button-shake {
	0%, 100% { transform: translateX(0); }
	25% { transform: translateX(-4px); }
	75% { transform: translateX(4px); }
}

@media (prefers-reduced-motion: reduce) {
	.button, .button:hover, .button:active, .button[data-pressed='true'] {
		transition: none;
		transform: none;
	}
	.button[data-state='error'] { animation: none; }
}
```

桌面與遊戲框架（egui、pygame-ce、Qt）：每個按鈕維護 0 到 1 的按下進度，按下趨近 1、放開回 0，繪製時用它縮放與位移矩形。框架 API 用 `context7` 查證。文字由語系檔提供（`andy-ui` 內容抽離）。

## 與其他 skill

本 skill 是按鈕回饋的唯一細節來源，其他 skill 只放一句規則加指向。

| skill | 配合 |
| --- | --- |
| `andy-ui` | 稽核的互動項依本 skill 稽核清單檢查 |
| `andy-android` | 不採用 state layer，改用本 skill 回饋，偏離寫進 `design.md` |
| `andy-ios` | 以顏色表達的狀態改用本 skill，偏離寫進 `design.md` |
| `andy-input` | 鍵盤與滑鼠共用同一套回饋 |
| `andy-widget-name` | 按鈕類元件英文名稱先確認再套用本 skill |

衝突優先順序：使用者指示、本 skill 的「不用顏色回饋」、設計系統規範、`andy-ui` 預設。使用者要求用顏色或陰影當回饋時，先說明規則並提出縮放、位移替代，問一次；使用者堅持才照做。拒絕顏色回饋時，提出的替代方案要一併符合「鍵盤與其他輸入」第 4 項與「動效」：hover 包 `@media (hover: hover)`、只動 `transform`、`prefers-reduced-motion` 時關掉縮放、位移、抖動並保留文字與圖示回饋。偏離規則或設計系統時寫進 `design.md` 的「參考」區：偏離哪條、改用什麼、理由。

## 稽核清單

完成後實際啟動操作，不只讀程式碼。

1. 每個可操作元件按下當下有縮放或位移。
2. 每個結果有文字或圖示變化。
3. 所有狀態下背景色、文字色、邊框色都沒變（檢查 `:hover`、`:active`、`:focus` 規則裡有沒有 `color`、`background`、`border-color`、`box-shadow`）。
4. 鍵盤與滑鼠回饋一致。
5. 連點 10 次，動畫不卡、不堆疊，文字正確還原。
6. 停用中點擊有回應。
7. 開啟減少動態效果後仍看得到文字或圖示回饋。
8. `design.md` 有按鈕回饋規則與偏離紀錄。
9. 回報檢查了哪些元件、修了什麼、例外與理由。
