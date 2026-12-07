---
name: andy-code-style
description: 程式碼結構與可讀性規則：函數長度、巢狀、early return、錯誤處理、註解、模組化，以及 log 函數（Debug、Info、Warn、Error 等級、顏色、file:line）。寫、改、review 任何程式碼時都要使用。縮排與型別工具設定用 andy-lint-format，命名用 andy-value-name，修 bug 流程用 andy-fix-bug。
---

# 程式碼風格

目標：沒看過這份程式的工程師讀一遍就懂。簡單優先，不炫技。

禁止單行 if else 與三元運算子、只用基本語法、內建函式效能例外，一律以 `andy-lint-format` 規則 3 為準。

## 結構

1. 一個函數只做一件事，約 30 行內。
2. 巢狀不超過 3 層，用 early return 取代深層 `if`。
3. 同樣邏輯出現第 3 次才抽函數，不為「以後可能用到」預先抽象。
4. 函數參數不超過 4 個，多了整理成物件。
5. 不用魔術數字，改用有名字的常數（`andy-value-name`）。
6. 程式拆成小函數，用 `return` 傳結果，不靠全域變數。結果是容器或物件時回傳參考，讓呼叫者決定要不要複製。

## 可讀性

1. 一行只做一件事，不串長鏈式呼叫，中間結果存成有意義的變數。
2. 空行分段：準備資料、處理、輸出。
3. 布林條件太複雜時先存成 `is_` 開頭的變數（TypeScript 用 `is` 加駝峰，`andy-value-name`）。
4. 一行不超過 100 字元。縮排與引號風格交給 formatter。

## 錯誤處理

1. 錯誤要明確處理或往上拋，禁止空的 `catch` 與 `except`。
2. 訊息說明「什麼壞了、輸入是什麼」。
3. 在邊界（使用者輸入、外部 API、檔案）檢查資料，內部函數不重複檢查。

## 註解

1. 程式碼說明做什麼，註解只寫為什麼。不寫與程式碼重複的註解。
2. 刪掉的程式碼直接刪，不註解留著，git 有紀錄。
3. TODO 要寫清楚要做什麼。

## 專業工程師會檢查

- 沒有未使用的變數、import、函數。
- 沒有 hardcode 的密碼、token、路徑，secrets 放環境變數。
- 重要邏輯有測試，修 bug 先補會失敗的測試。
- 命名符合 `andy-value-name`，檔案命名符合 `andy-file-name`。
- 改動範圍只含任務所需，不順手重構無關程式碼。

## Log

1. 專案定義一個 log 函數，取代所有 `print`、`console.log`、`cout`，其他地方禁止直接輸出。
2. 一個旗標（如 `LOG_FLAG`）控制是否輸出，關閉時什麼都不做。
3. 格式 `[Level](time) file:line message`，`file:line` 是呼叫 log 的那一行，不是 log 函數本身。Python 用 `inspect.currentframe()` 的上一層 frame，TypeScript 用 `new Error().stack.split("\n")[2]`（第 0 行是 `Error`，第 1 行是 log 函數，第 2 行是呼叫者），再用正規表示式取出檔名與行號；log 函數外再包一層時索引加 1。不請呼叫者手動傳。
4. 等級固定四個，首字母大寫，不自創。使用者要求其他等級時，說明對應方式（Trace 併入 Debug，Fatal、Critical 併入 Error）並問一次；使用者堅持才加，新等級的格式沿用同一套規則，顏色沿用併入的等級（Trace 用 Debug 的 `90`，Fatal、Critical 用 Error 的 `31`）：

| 等級 | 用途 | ANSI 顏色 |
| --- | --- | --- |
| `Debug` | 開發時才看的細節 | 灰 `90` |
| `Info` | 正常流程的重要節點 | 綠 `32` |
| `Warn` | 出錯但程式能繼續（如退回預設值） | 黃 `33` |
| `Error` | 這次操作失敗，程式仍活著 | 紅 `31` |

5. 只上色等級那段 `[Level]`，結尾加重設碼 `\033[0m`。輸出不是終端機（導向檔案、管道）或設了 `NO_COLOR` 時不加顏色。舊版 Windows 命令提示字元要先啟用虛擬終端機，Windows Terminal 與 VS Code 終端機預設支援。

```python
import inspect
import os
import sys
import time
from pathlib import Path
from types import FrameType

LOG_FLAG: bool = True
LOG_COLORS: dict[str, str] = {"Debug": "90", "Info": "32", "Warn": "33", "Error": "31"}
COLOR_RESET: str = "\033[0m"


def log(level: str, message: str) -> None:
	if not LOG_FLAG:
		return

	caller_name: str = "unknown"
	caller_line: int = 0
	current_frame: FrameType | None = inspect.currentframe()
	if current_frame is not None and current_frame.f_back is not None:
		caller_name = Path(current_frame.f_back.f_code.co_filename).name
		caller_line = current_frame.f_back.f_lineno

	level_text: str = "[" + level + "]"
	is_color_on: bool = sys.stdout.isatty() and "NO_COLOR" not in os.environ
	if is_color_on and level in LOG_COLORS:
		level_text = "\033[" + LOG_COLORS[level] + "m" + level_text + COLOR_RESET

	timestamp: str = time.strftime("%Y-%m-%d %H:%M:%S")
	location: str = caller_name + ":" + str(caller_line)
	sys.stdout.write(level_text + "(" + timestamp + ") " + location + " " + message + "\n")
```

輸出：`[Warn](2026-12-07 13:20:01) main.py:42 DPI awareness failed: ...`

## 集中抓錯

1. 只在邊界函數（程式入口、外部 API、檔案 I/O、使用者輸入）與最上層主迴圈用 `try`、`except`（或 `catch`），抓到交給 log 輸出，內部函數不重複包。
2. 錯誤資訊在 catch 處集中輸出一次，不分散到處打印。
3. 抓到後要處理或往上拋，不可吞掉。
