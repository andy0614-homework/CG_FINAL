---
name: andy-input
description: 鍵盤輸入處理規則，適用任何 App、遊戲、網頁。把實體按鍵用一張 map 對應成抽象動作名稱（例如 a 與 left 都對應「左」），程式其他地方只用動作名稱偵測，不直接判斷按鍵。寫、改鍵盤、手把、快捷鍵、操控相關程式時使用。按鈕按下的視覺回饋用 andy-button。
---

# 輸入抽象化

程式只認「動作名稱」，不認實體按鍵。新增、換鍵、改鍵只改一張 map。

## 做法

1. 一張 map：按鍵代碼對應動作名稱，多個按鍵可對應同一動作（`a`、`left` 都是「左」）。
2. 動作名稱是資料字串，可用中文（`"左"`、`"跳"`、`"確認"`）。變數、函式、檔名仍依 `andy-value-name`、`andy-file-name` 用英文。
3. 遊戲邏輯、UI、選單只用動作名稱偵測（`isHeld("左")`，Python 寫 `is_held`）。按鍵代碼只在輸入模組的那張 map 出現一次。
4. 動作名稱集中列在輸入模組頂端，其他檔案複製時要完全一致。
5. 新增按鍵只改 map。要支援改鍵就把 map 存成設定檔，啟動時讀入。
6. 滑鼠、觸控、手把用同一套：把來源代碼對應到同一批動作名稱。
7. 介面提示文字（「按 A 向左」）從 map 反查，不寫死。

## 效率

1. 用雜湊表（`Map`、`dict`、`HashMap`、`unordered_map`），查一次 O(1)，不用長串 `if` 或 `switch`。
2. map 啟動時建一次，執行中不重建、不每幀產生新物件。
3. 事件驅動：按下時查一次 map，放進「按住中」集合，不每幀掃全部按鍵。
4. 維護三個集合：`held`（按住中）、`just_pressed`、`just_released`。後兩個每幀結束清空。
5. 同一動作有多個按鍵同時按住時用計數，計數歸零才算放開。
6. 忽略系統長按重複事件（`event.repeat`），重複由「按住中」處理。
7. 視窗失焦（`blur`、focus lost）時清空全部集合，避免按鍵卡住。

## 按鍵代碼

1. 網頁用 `event.code`（實體位置，WASD 在 AZERTY 上位置才正確）。輸入文字（輸入框、聊天）用 `event.key` 或文字輸入事件，不走這張 map。
2. 桌面與遊戲框架用該框架的 scancode 或 key 常數，只放在 map 內。
3. 不用已棄用的 `keyCode` 數字。

## 範例

```typescript
const KEY_MAP: Map<string, string> = new Map([
	['KeyA', '左'],
	['ArrowLeft', '左'],
	['KeyD', '右'],
	['Space', '跳'],
]);

const heldCounts: Map<string, number> = new Map();
const justPressed: Set<string> = new Set();

export function handleKeyDown(event: KeyboardEvent): void {
	if (event.repeat) {
		return;
	}
	const action: string | undefined = KEY_MAP.get(event.code);
	if (action === undefined) {
		return;
	}
	heldCounts.set(action, (heldCounts.get(action) ?? 0) + 1);
	justPressed.add(action);
}

export function handleKeyUp(event: KeyboardEvent): void {
	const action: string | undefined = KEY_MAP.get(event.code);
	if (action === undefined) {
		return;
	}
	const count: number = heldCounts.get(action) ?? 0;
	if (count <= 1) {
		heldCounts.delete(action);
		return;
	}
	heldCounts.set(action, count - 1);
}

export const isHeld = (action: string): boolean => heldCounts.has(action);
export const isJustPressed = (action: string): boolean => justPressed.has(action);
export const endFrame = (): void => justPressed.clear();
```

Python（pygame-ce）同樣結構：`KEY_MAP: dict[int, str]`、`held_counts: dict[str, int]`、`just_pressed: set[str]`。

範例省略 `just_released` 與失焦清空，實作時依效率規則 4、7 補上。範例遵守 `andy-lint-format`（不用三元，早退出）。`??` 只用於取預設值，專案若禁用改 `if`。

## 規則

1. 查到未註冊的動作名稱（可能打錯字）用 `andy-code-style` 的 log 記 `Warn`，不丟例外、不靜默回 `false`。
2. 動作要有回應：`just_pressed` 的動作名稱同時驅動對應按鈕的按下動畫，鍵盤與滑鼠共用同一套回饋，只用縮放、位移、文字、圖示，不改顏色（`andy-button`）。沒有對應按鈕的動作（如「跳」）也要在角色或畫面上有可見反應。
3. 輸入被忽略（動作已停用或不可用）也要回應：抖動或提示文字，不靜默。
4. 寫完用鍵盤實測：單鍵、雙鍵同時按、按住後切換視窗，確認動作不會卡住。
