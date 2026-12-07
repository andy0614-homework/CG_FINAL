---
name: andy-window
description: 解決視窗 DPI 縮放與視窗拉大造成的畫面模糊、字體鋸齒、字體破碎問題。建立或修改桌面視窗、遊戲視窗（pygame-ce、tkinter、Qt）、網頁 canvas，或使用者說「模糊」「字很糊」「鋸齒」「拉大變糊」「DPI」「縮放 125% 150%」時使用。只有縮放比例變動或視窗拉大後才糊才屬本 skill；顏色太暗、對比不足、版面太擠造成的「不清楚」用 andy-ui。使用者已說明成因是顏色、對比或版面時，直接改用 andy-ui，不必先問縮放；沒說成因才問一次是否只在縮放或拉大後才糊。
---

# 視窗 DPI 與縮放

目標：任何縮放比例（100% 到 300%）與任何視窗大小下，字體與線條清晰，不被系統拉伸。

## 成因

1. Windows 預設把沒宣告 DPI 的程式當 DPI unaware，以 96 DPI 畫好再拉伸整個視窗，所以模糊。
2. System DPI aware 只在單一縮放比例清晰，換螢幕或改縮放就會糊。
3. 先用小解析度畫再放大（pygame 的 `SCALED`、小 Surface 加 `transform.scale`），字體邊緣被放大成鋸齒或糊邊。
4. 網頁 `<canvas>` 內部像素少於螢幕實際像素，被瀏覽器拉伸。

## 通用規則

1. 建立任何視窗之前先宣告 Per-Monitor V2 DPI 感知。依 Microsoft 文件，必須在呼叫任何依賴 DPI 的 API 之前，之後再改會被拒絕（`ERROR_ACCESS_DENIED`）。
2. 宣告後系統不再拉伸，程式自己依縮放比例放大字體與版面。
3. 字體用「實際像素大小」渲染（字級乘縮放比例），不先畫小再放大。
4. 視窗拉大時重算版面與字級，不拉伸點陣圖。
5. 打包成 exe 時優先用 application manifest 宣告，比 API 呼叫穩。

## Python：宣告 DPI 感知（Windows）

放在 `import pygame` 與建立視窗之前。`-4` 是 `DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2`。

```python
import ctypes
import sys

DPI_AWARENESS_PER_MONITOR_AWARE_V2: int = -4


def enable_dpi_awareness() -> bool:
	if sys.platform != "win32":
		return False
	try:
		result: int = ctypes.windll.user32.SetProcessDpiAwarenessContext(
			ctypes.c_void_p(DPI_AWARENESS_PER_MONITOR_AWARE_V2),
		)
	except (AttributeError, OSError):
		return False
	return result != 0
```

回傳 `False` 代表已被設定過或系統太舊，不是錯誤。實作時 `except` 補 `Warn` log（`andy-code-style`）。縮放比例：`ctypes.windll.user32.GetDpiForWindow(hwnd) / 96`，pygame-ce 的 `hwnd` 是 `pygame.display.get_wm_info()["window"]`。

## pygame-ce

底層是 SDL2，兩條路擇一，不混用。

### 路線 A：清晰優先（有文字的 UI 與遊戲，建議）

1. 呼叫 `enable_dpi_awareness()`，或在 `pygame.init()` 前設環境變數 `SDL_WINDOWS_DPI_AWARENESS=permonitorv2`。
2. 用 `pygame.RESIZABLE`，不用 `pygame.SCALED`。
3. 收到 `pygame.VIDEORESIZE` 用新視窗大小重算 `scale = height / DESIGN_HEIGHT`，字體用 `pygame.font.Font(None, round(base_size * scale))` 重建。
4. 字體 `render` 一律 `antialias=True`。
5. 位置與尺寸乘 `scale` 後取整數，不用小數座標（邊緣會被抗鋸齒成半透明線）。
6. 放大整個畫面用 `pygame.transform.smoothscale`，或直接在目標解析度繪製，不用 `transform.scale`。

### 路線 B：像素風遊戲（要保留方塊感）

1. 用 `pygame.SCALED`，視窗模式用整數倍縮放，不產生糊邊。
2. 不設 `SDL_HINT_RENDER_SCALE_QUALITY`，會改成小數倍縮放而變糊。
3. 文字會被放大成方塊字，這是預期行為，回答時要先說明。
4. 全螢幕時 `SCALED` 會 letterbox，像素大小不均勻。
5. 要自己放大畫面時用整數倍 `pygame.transform.scale`（最近鄰），不用 `smoothscale`。
6. 需要清晰字體時，整個改用路線 A，或把文字畫在放大後的獨立圖層。

## tkinter

1. `tk.Tk()` 之前呼叫 `enable_dpi_awareness()`。
2. 用 `root.tk.call("tk", "scaling", dpi / 72)` 調字體縮放，`dpi` 在 `tk.Tk()` 建立後取自 `root.winfo_fpixels("1i")`（`GetDpiForWindow` 需要 `hwnd`，視窗建立前拿不到）。
3. 字體用 `tkinter.font.Font(size=...)` 依縮放比例調整，不寫死像素。

## Qt（PySide6、PyQt6）

Qt 6 預設處理高 DPI。

1. 不自己設 `QT_SCALE_FACTOR`（只用於除錯）。
2. `QT_SCALE_FACTOR_ROUNDING_POLICY` 預設 `PassThrough`（125%、150% 用小數縮放），字體仍糊時才改 `Round`。
3. `QImage`、`QPixmap` 是原始像素，高 DPI 圖要提供 `@2x` 或設 `devicePixelRatio`。
4. 自己用 OpenGL 或低階 API 繪製時乘上 `QWindow.devicePixelRatio()`。

## 網頁 canvas

一般 HTML 文字由瀏覽器處理，只有 `<canvas>` 需要：內部像素 = CSS 大小 × `devicePixelRatio`，再用 `context.scale` 回到 CSS 座標。

```typescript
const CANVAS_CSS_SIZE_PX: number = 200;
const ratio: number = window.devicePixelRatio;
canvas.style.width = String(CANVAS_CSS_SIZE_PX) + 'px';
canvas.style.height = String(CANVAS_CSS_SIZE_PX) + 'px';
canvas.width = Math.floor(CANVAS_CSS_SIZE_PX * ratio);
canvas.height = Math.floor(CANVAS_CSS_SIZE_PX * ratio);
context.scale(ratio, ratio);
```

視窗縮放或拖到另一台螢幕時 `devicePixelRatio` 會變，在 `resize` 事件重算。

## 檢查清單

1. DPI 感知宣告在建立視窗之前。
2. Windows 縮放調到 125%、150%、200% 各看一次字體與線條。
3. 拉大縮小視窗，字體與版面跟著重算，沒有拉伸痕跡。
4. 有第二台不同縮放的螢幕就拖過去看。
5. 文字 `antialias=True`，沒有先縮小再放大的畫面。
6. 回報用哪條路線、縮放比例怎麼取得、驗證過哪些縮放值。沒實際開視窗驗證要明講。

## 驗證限制

`SetProcessDpiAwarenessContext(-4)` 只在 Windows 10 實測回傳成功，沒有用 pygame 視窗在多縮放比例下目測。只涵蓋 Windows，macOS 與 Linux 的高 DPI 行為不同（pygame-ce 用 `allow_high_dpi`）。
