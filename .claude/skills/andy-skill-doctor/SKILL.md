---
name: andy-skill-doctor
description: 檢查並修正 andy-* skill 的品質：對照官方 Skill 最佳實踐做結構檢查，用 Haiku、Sonnet、Opus 盲測觸發與規則遵守度，依結果修改，最後請使用者輸入內建 /skill-doctor 看使用量。使用者輸入 /andy-skill-doctor 時使用。會消耗大量 token，只能由使用者輸入觸發，Claude 不自行呼叫。只看使用量與 context 成本用內建 /skill-doctor，不用本 skill。
disable-model-invocation: true
---

# /andy-skill-doctor

目標：用同一套流程找出 skill 寫得不清楚的地方，修掉，再確認修好。

## 開始前

1. 先警告使用者：這個流程會呼叫大量 subagent，耗很多 token（見「成本」）。
2. 用 `AskUserQuestion` 問範圍，推薦選項放第一個：
   1. 只測這次改過的 skill（`git diff --name-only -- .claude/skills`）。
   2. 使用者指定的 skill。
   3. 全部 `andy-*`（最貴）。
3. 使用者沒確認範圍前，不啟動任何 subagent。
4. 使用者確認範圍後，先做流程第 1 步結構檢查，由主線自己做，不派 subagent。

## 流程

```text
- [ ] 1. 結構檢查（自己做，不花 subagent）
- [ ] 2. 寫評估集
- [ ] 3. 去掉預期，核對數量
- [ ] 4. 三模型盲測
- [ ] 5. 評分
- [ ] 6. 修改
- [ ] 7. 重測失敗的情境
- [ ] 8. 回報，請使用者輸入 /skill-doctor
```

1. 結構檢查，對照 `.claude/ref/skill-best-practices/best_practices.txt`（沒有就依 `andy-browser` 重抓）：
   1. frontmatter 有效，`name` 與資料夾同名。
   2. `description` 寫了做什麼、何時用、何時改用別的 skill，沒有 `<` 或 `>`。
   3. 主檔約 100 行內（上限 500）。超過就檢查能不能拆成參考檔，參考檔只放一層，超過 100 行要有目錄。
   4. 沒有時效資訊（日期、環境快照、版本號）、術語一致、不給過多選項。
   5. 確定性步驟（掃描、比對、格式檢查）該寫成腳本，不靠文字叫模型逐步做。
2. 寫評估集：Opus 依每個 skill 寫 3 個情境（觸發、規則、邊界），每批約 11 個 skill，存 `.claude/temp/skill-eval/evals_<批>.md`。使用者專用 skill 只測使用者輸入與 Claude 不自行呼叫。
3. 去掉預期，並用腳本核對數量：

   ```bash
   uv run --no-project python "$CLAUDE_PROJECT_DIR/.claude/skills/andy-skill-doctor/scripts/skill_eval.py" strip <evals 檔>
   uv run --no-project python "$CLAUDE_PROJECT_DIR/.claude/skills/andy-skill-doctor/scripts/skill_eval.py" count .claude/temp/skill-eval
   ```

4. 盲測：Haiku、Sonnet、Opus 各一個 subagent 跑每一批，並行。只給輸入檔，不給預期。答案存 `answers_<模型>_<批>.md`。
5. 評分：Opus 對照預期逐條打勾，輸出 `grades_<批>.md`（總表、需要修改清單、預期有誤）。
6. 修改：只修「skill 的問題」。判定：兩個以上模型沒過，或模型的「不確定處」指到同一點。單一模型疏忽不算，預期寫錯的改評估集，不改 skill。
7. 重測：只跑判定為 skill 問題的情境，用 Haiku 與 Sonnet。最多重跑兩輪。
8. 回報：範圍、各模型通過率、修了什麼、不修的原因與還沒驗證的項目。最後請使用者自己輸入 `/skill-doctor`，看每個 skill 的使用量與 context 成本。

各步驟的提示詞見 [prompts.md](prompts.md)。

## 完成條件

1. 結構檢查全過。
2. 重測中，原本失敗的情境 Sonnet 全過。Haiku 仍失敗的，標成模型限制，或再改一輪。
3. 不追求 10/10：評分者每輪都會挑出新的字句問題，用上面的條件收尾。

## 規則

1. subagent 不能再呼叫 subagent，全部由主線派。
2. 盲測者不能讀 `evals_*.md` 與其他 `answers_*.md`。
3. Haiku 要用 `general-purpose` 搭 `model: haiku`，因為 `andy-haiku` 沒有寫檔工具。
4. subagent 自報的情境數可能數錯，以 `count` 的結果為準。
5. `/skill-doctor` 是內建斜線指令，skill 與模型都不能代為執行，只能請使用者輸入。
6. 評估檔放 `.claude/temp/`，不 commit。修改後的 commit 依 `andy-commit`，使用者沒說就不提交。

## 成本

1. 全測 34 個 skill 時約用了 30 個 subagent，每個約 2.5 萬到 12 萬 token（粗估，會隨 skill 長度變動）。
2. 省錢順序：只測改過的 skill、結構檢查先做、重測只跑失敗情境、Haiku 當最弱基準。

## 限制

1. 盲測是「讀 skill 後口述會怎麼做」，沒有實際執行，也沒測 description 在真實 skill 清單裡被選中的機率。
2. 內建 `/skill-doctor` 只報使用量與 context 成本，不測行為。`claude plugin eval` 能測 skill 是否被觸發，但要先把 skill 包成 plugin，本流程沒用它，也沒實測。
3. 腳本只在 Windows 與 `uv run --no-project` 下測過。
