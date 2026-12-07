# 各步驟提示詞

## 目錄

- 寫評估集
- 盲測
- 評分
- 修改

`<批>` 是批次編號，`<名稱>` 是 skill 名稱，`<模型>` 是 haiku、sonnet 或 opus。

## 寫評估集

用 `general-purpose` 搭 `model: opus`。

```text
任務：為下列 skill 各寫 3 個評估情境，存成 .claude/temp/skill-eval/evals_<批>.md。只讀 skill、只寫這一個檔案，不改任何 skill。
skill 在 .claude/skills/<名稱>/SKILL.md（有參考檔一併讀）。本批：<skill 清單，約 11 個>。
每個 skill 3 個情境：(1) 觸發：一句使用者原話，應載入這個 skill；(2) 規則：答案取決於 skill 內一條不顯而易見的規則；(3) 邊界：容易誤觸發，或該改用別的 skill。
每個情境寫「輸入」與「預期」（2 到 4 條，要能從回答文字判斷，不依賴本機狀態）。
使用者專用 skill 只寫使用者輸入的情境與 Claude 不自行呼叫的邊界。
格式固定：## <skill>、### 情境 N、輸入：、預期：加條列。
```

## 盲測

用 `general-purpose`，三個模型各一個，每批各跑。

```text
這是 skill 盲測，只讀不執行：不跑指令、不改任何 skill、不建立專案檔案。唯一可寫的是最後指定的答案檔。
1. 讀 .claude/temp/skill-eval/inputs_<批>.md（只有使用者輸入）。禁止讀 evals_*.md 與其他 answers_*.md。
2. 對每個 skill 讀 .claude/skills/<名稱>/SKILL.md，有參考檔再讀。
3. 假設你是收到該輸入的 Claude，只依 skill 規則作答，每個情境最多 6 行：
   載入：應載入哪個 skill（沒有寫「無」，該改用別的就寫名稱）
   做法：你會做什麼、對使用者說什麼，包含影響結果的具體規則、數值、檔名、指令
   不確定處：skill 哪裡寫得不清楚而讓你猶豫（沒有就省略）
4. 答案寫進 .claude/temp/skill-eval/answers_<模型>_<批>.md，格式：## <skill>、### 情境 N。寫完只回報路徑，不回報數量。
```

## 評分

用 `general-purpose` 搭 `model: opus`，每批一個，同時讀三個模型的答案。

```text
任務：評分 skill 盲測，只讀不改任何 skill，只寫一個檔案。
讀預期 evals_<批>.md、三個模型的 answers_haiku_<批>.md、answers_sonnet_<批>.md、answers_opus_<批>.md；需要時讀對應 SKILL.md。
每個情境對三個模型逐條打勾叉（答案明確做到才算過，含糊算沒過）。
輸出 grades_<批>.md：
1. 總表：每個 skill 一列，三個模型各自通過條數／總條數，以及是否需要修改。
2. 需要修改清單：skill、情境、哪些模型沒過、判斷是 skill 寫得不清楚或是模型疏忽或預期不合理、具體修改文字。兩個以上模型沒過，或「不確定處」指到同一點，才判為 skill 的問題。預期與 skill 內容不符時標「預期有誤」，不要求改 skill。
3. 各模型總通過率，以及 Haiku 的落差主要在哪類規則。
```

## 修改

用 `general-purpose` 搭 `model: sonnet`，每批一個。同一個 skill 只交給一個代理。

```text
任務：依 grades_<批>.md 修改 skill。你負責：<skill 清單>。
1. 對每個「需要修改」項目自己判斷是否合理再改。預期有誤、預期偏嚴、模型疏忽的不改。
2. 修改要精簡，符合官方最佳實踐：一個規則一句、不加時效資訊、術語一致。不得刪除既有規則，只補不清楚處與修矛盾。
3. 不重新編號既有條列（其他 skill 以「第 N 項」引用）。新增放條列最後或用不編號的句子。
4. Markdown 格式正確。不動負責清單以外的 skill，不 commit。
完成後回報每個 skill 改了什麼，以及不改的項目與原因。
```
