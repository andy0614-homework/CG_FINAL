---
name: andy-lint-format
description: lint、格式化與型別規則：縮排 tab 4 格、強制型別標註、只用 for、if、else 等基本語法（禁 comprehension、三元、lambda）、修復每一個 lint 錯誤，支援 Python、TypeScript、Rust。寫、改、review 或整理任何非套件程式碼，以及使用者要求修 lint、格式化、補型別時使用。結構與 log 規則用 andy-code-style，命名用 andy-value-name。
---

# Lint 與格式化

目標：專案自己寫的程式碼零 lint 錯誤、型別完整、只用基本語法。與 `andy-code-style` 衝突時以本 skill 為準。

支援 Python（ruff、mypy）、TypeScript（prettier、eslint、tsc）、Rust（cargo fmt、clippy）。其他語言先問使用者。指令與設定檔見 [configs.md](configs.md)。

## 適用範圍

只管專案自己寫的程式碼。不改、不 lint、不格式化：`node_modules/`、`.venv/`、`venv/`、`vendor/`、`dist/`、`build/`、`target/`、`__pycache__/`、第三方原始碼、自動產生的檔案、lockfile。設定檔的排除清單要寫明這些目錄。

## 規則 1：縮排

縮排是 4 格寬的 tab，行中對齊用空格，不混用。JSON、YAML、Markdown、TOML 例外，用 2 空格（`.editorconfig` 設定見 configs.md）。

## 規則 2：強制型別

1. 每個函數的參數與回傳值都標型別，無回傳寫 `-> None`。
2. 模組層級與類別屬性、容易推斷錯誤的變數（空 list、空 dict、`None` 起頭）要標型別。
3. 禁止 `Any`、`any`、`object` 當萬用型別，改用具體型別、`Protocol` 或泛型。Rust 避免用 `dyn Any` 偷懶。
4. 禁止 `# type: ignore`、`@ts-ignore`、`@ts-expect-error`、`# noqa`、`eslint-disable`。只有第三方套件缺型別且無法補時才可用，必須寫明原因與規則代號。
5. Python 用 `mypy --strict`。TypeScript 開 strict 與 `noImplicitAny`、`noUncheckedIndexedAccess`、`noImplicitReturns`。
6. JavaScript 無法標型別時改用 TypeScript，或 JSDoc 加 `// @ts-check` 並開 strict。

## 規則 3：只用基本語法

能用 `for`、`if`、`else`、`while` 寫的，一律用這些。

允許：

1. `for`、`while`、`if`、`elif`、`else`、`return`、`break`、`continue`、變數、函數、類別。
2. 通用基本函式：每個主流語言都有同樣概念的才算，如 `min`、`max`、`abs`、`sort`、取長度、加入元素、字串轉換。
3. 輸出一律用 log 函數（`andy-code-style`），不直接 `print`、`console.log`。
4. `try`、`except`（或 `catch`）處理邊界錯誤。
5. 事件與計時器的單一回呼（`setTimeout(() => ...)`、`addEventListener`），禁止鏈式與巢狀。

禁止（能用基本語法改寫時）：

1. comprehension 與 generator expression。
2. 三元運算子。
3. `map`、`filter`、`reduce`、`lambda`、箭頭函數鏈。
4. 鏈式呼叫超過 2 層、`walrus`（`:=`）、`??` 與 `?.` 串成長串。
5. 裝飾器、元類別、`eval`、`exec`。
6. 單行 `if`（`if x: return`），一律多行加縮排。
7. 單一語言獨有的語法：Python 的 `range`、`enumerate`、`zip`、`reversed`、切片、解包；TypeScript 的 `for...of`、`for...in`、展開、解構。判斷標準：換成別的主流語言寫不出同樣一行，就不算基本。

走訪：Python 用 `while` 加索引（不需要索引時才用 `for item in items`），TypeScript 一律 C 風格 `for`。

```python
def pick_passing_names(names: list[str], scores: list[int]) -> list[str]:
	passing_names: list[str] = []
	index: int = 0
	while index < len(names):
		if scores[index] >= PASSING_SCORE:
			passing_names.append(names[index])
		index = index + 1
	return passing_names
```

描述做法或寫範例時，函數簽名要寫出每個參數的型別與回傳型別，縮排用 tab。

空 list、空 dict 的變數也要標型別，例如 `passing_names: list[str] = []`。

框架規定的語法（React hooks、Flask 路由裝飾器、`@dataclass`、`async`、`await`）可用，只限必需的那一行，函數本體仍遵守本規則。

### 例外：效能明顯較好的內建函式

單一語言獨有的函式（`zip`、`sum`、`str.join`、`sorted` 的 key）在資料量大或官方標示原生實作、效能明顯較好時可用：

1. 只限那一行呼叫，周圍仍遵守本規則。
2. 呼叫下一行用連續註解寫出等價的 `for`、`if`、`else` 實現（Python 連續 `#`，TypeScript `/* */`），邊界情況（空輸入、重複值）要一致。
3. 走訪（包含同時走訪多個清單）不算例外，一律用 `while` 加索引。`zip` 只用在一行內直接交給原生函式，例如 `dict(zip(keys, values))`。
4. 是否算「資料量大」以使用者的描述為準。使用者沒提資料量時，不用本例外。

```python
joined_text: str = ",".join(names)
# 等價實現：
# joined_text = ""
# index = 0
# while index < len(names):
#     if index > 0:
#         joined_text = joined_text + ","
#     joined_text = joined_text + names[index]
#     index = index + 1
```

## 規則 4：修復每一個 lint 錯誤

目標是零錯誤、零警告（`eslint --max-warnings 0`），不是變少。

1. 依序跑格式化、lint、型別檢查，記下錯誤總數。
2. 先 `--fix` 修能自動修的。
3. 剩下逐條手動修到根因，不關規則、不加 ignore。
4. 重跑三項直到全 0。有測試就跑測試，確認行為沒變。
5. 規則與基本語法衝突（例如規則要求用 comprehension）時，在設定檔關掉該規則並寫一行理由。Rust 不用 `#[allow]`，見 configs.md。
6. 回報修前與修後的數字、改了哪些檔案、關了哪些規則與理由。
