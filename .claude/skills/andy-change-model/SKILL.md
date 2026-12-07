---
name: andy-change-model
description: 切換模型或 Effort Level 前的檢查與建議。使用者說換模型、/model、/effort、升級或降級模型、問切換有什麼影響時使用。只管怎麼切換，決定該用哪個模型改用 andy-decide-model。
disable-model-invocation: false
argument-hint: "[A|B|C][1-5]，例如 A3 或 B 2"
---

# 切換模型

## 切換時會發生什麼事

1. 對話內容保留：同一個工作階段用 `/model` 切換，先前的訊息與脈絡通常會延續。
2. 快取失效、成本變高：換模型，或中途改 Effort Level（思考程度），會讓 prompt cache 失效。下一輪要重新讀取並建立快取，context 越大越明顯。
3. 上限與能力有差異：各模型的 context window 不同（部分到 1M，也有 200k 或其他上限）。從大視窗切到小視窗，可能空間吃緊或超限。

## 切換前流程

1. 確認要換的原因（成本、速度、能力）與目標模型。
2. 判斷目前 context 大小與下一步任務，依下表建議。
3. 把建議告訴使用者，由使用者決定。不要自行執行 `/compact`、`/clear` 或 `/model`。

| 情況 | 建議 |
| --- | --- |
| context 已累積很多，任務要延續 | 先 `/compact` 壓成摘要，再切換 |
| 切換同時要開始完全不同的任務 | 用 `/clear` 開乾淨的上下文，再切換 |
| 只是用其他模型處理一個小工作 | 用 Subagent，快取獨立，不打亂主線 |
| 從大視窗切到小視窗模型 | 先 `/compact`，確認 context 放得下 |
| 專案規範、架構決策這類長期資訊 | 寫進 `CLAUDE.md`，不要靠長對話硬撐 |

## 參數速記

`/andy-change-model` 後面可帶一個字母加一個數字，中間空格可有可無，順序不拘。

| 參數 | 對應 | 指令 |
| --- | --- | --- |
| A | Opus 5.5 | `/model claude-opus-5-5` |
| B | Sonnet 5.5 | `/model claude-sonnet-5-5` |
| C | Haiku 5.5 | `/model claude-haiku-5-5` |
| 1 | effort low | `/effort low` |
| 2 | effort medium | `/effort medium` |
| 3 | effort high | `/effort high` |
| 4 | effort xhigh | `/effort xhigh` |
| 5 | effort max | `/effort max` |

規則：

1. 範例：`A3` 或 `A 3` 輸出 `/model claude-opus-5-5` 與 `/effort high`。`B` 只輸出模型指令。`5` 只輸出 effort 指令。
2. 字母大小寫不拘。出現 A、B、C、1 到 5 以外的字元時，列出上表請使用者重打，不猜。
3. 同時出現兩個字母或兩個數字時，不猜，請使用者擇一。
4. Claude 與 skill 都無法代替使用者執行 `/model`、`/effort`（內建指令，只有使用者輸入才生效）。只把算好的指令列出，由使用者貼上執行。
5. 回覆照「回覆格式」，第 3 行放對應指令。指令不被接受時，改用別名：`/model opus`、`/model sonnet`、`/model haiku`。
6. 沒帶參數時，照原本流程問原因與目標模型。

## 回覆格式

用三行說明，不要長篇大論：

1. 切換影響：快取會重建，context 約多大。
2. 建議做法：從上表挑一個。
3. 要切換的指令：例如 `/model claude-haiku-5-5`、`/effort low`。

## 注意

- 切換模型與改 Effort 都會讓快取失效，不要在同一個任務中頻繁來回切換。
- 本專案主線預設 Sonnet 5.5（見 `.claude/settings.json` 與 `andy-decide-model`）。要換模型，最好在工作階段開始時切換，快取尚未建立，成本最低。
