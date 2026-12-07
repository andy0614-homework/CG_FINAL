---
name: andy-decide-model
description: 決定何時呼叫 subagent 與用哪個模型。簡單問句交給 Haiku（andy-haiku），階段完成交給 Opus 評分（andy-opus-judge），主線平時用 Sonnet。呼叫 subagent 前、階段完成要評分時使用。切換主線模型這個動作本身用 andy-change-model。
disable-model-invocation: false
---

# 模型選擇

主線預設用 Sonnet 5.5（`claude-sonnet-5-5`）。Claude 無法在對話中途改自己的模型，所以其他模型一律透過 Subagent 呼叫，Agent 工具用 `model` 參數指定。

## 選擇表

| 情況 | 模型 | 做法 |
| --- | --- | --- |
| 平時開發、寫程式、改檔案 | Sonnet 5.5 | 主線直接做 |
| 簡單問句，不改任何檔案 | Haiku 5.5 | 呼叫 `andy-haiku` subagent 回答 |
| 一個段落完成，需要評分、確定走向 | Opus 5.5 | 呼叫 `andy-opus-judge` subagent 評分 |
| 搜尋、整理、批次小工作 | Haiku 5.5 | 主線呼叫 `andy-haiku` |

## 判斷「簡單問句」

同時符合才算：

1. 只需要回答，不新增、修改、刪除檔案，也不需要執行會改變狀態的指令。
2. 答案不需要大量讀程式碼或多步推理。
3. 不屬於需要查證的問句：觸發 `andy-check-tech` 問句觸發或 `andy-search-github` 的問句，需要 context7、瀏覽器或 `gh`，`andy-haiku` 沒有這些工具，由主線處理。

不確定時用 Sonnet，不要用 Haiku 硬答。

## Opus 評分流程

1. 一個段落完成後（功能做完、方案定案前、重大取捨），呼叫 `andy-opus-judge`。
2. 給它：目標、已完成的內容、可選的走向。
3. 它回傳：分數（1 到 10）、主要風險、建議的下一步。
4. 主線把結果交給使用者，由使用者決定走向。

不要每個小步驟都找 Opus，成本高。

## 規則

1. Subagent 之間不再往下呼叫其他 subagent，避免成本失控。
2. 模型 ID：Haiku `claude-haiku-5-5`、Sonnet `claude-sonnet-5-5`、Opus `claude-opus-5-5`。
3. 要使用者自己換主線模型時，參考 `andy-change-model`。
