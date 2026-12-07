# 設定檔與指令

## 目錄

- 指令
- .editorconfig
- Python（ruff、mypy）
- TypeScript（prettier、eslint）
- Rust（rustfmt）
- 相容性注意

## 指令

先用 `andy-path` 確認工具已安裝。沒裝先問使用者。

| 語言 | 格式化 | Lint | 型別 |
| --- | --- | --- | --- |
| Python | `uv run ruff format .` | `uv run ruff check --fix .` | `uv run mypy --strict .` |
| TypeScript、JavaScript | `pnpm exec prettier --write .` | `pnpm exec eslint . --fix --max-warnings 0` | `pnpm exec tsc --noEmit` |
| Rust | `cargo fmt` | `cargo clippy --all-targets -- -D warnings` | `cargo check --all-targets`、`cargo test` |

使用者指定檔案或資料夾時，把三項指令最後的 `.` 換成該路徑。

## .editorconfig

```ini
root = true

[*]
indent_style = tab
indent_size = 4
tab_width = 4
end_of_line = lf
insert_final_newline = true
trim_trailing_whitespace = true

[*.{yml,yaml,json,md,toml}]
indent_style = space
indent_size = 2
```

## Python

```toml
# pyproject.toml
[tool.ruff]
line-length = 100
exclude = [".venv", "venv", "node_modules", "dist", "build", "vendor", "__pycache__"]

[tool.ruff.format]
indent-style = "tab"

[tool.ruff.lint]
select = ["ALL"]
ignore = [
  # 與 formatter 衝突（ruff 官方列出）
  "W191", "E111", "E114", "E117", "D206", "D300",
  "Q000", "Q001", "Q002", "Q003", "Q004", "COM812", "COM819", "ISC001",
  # D203、D213 與 D211、D212 互斥
  "D203", "D213",
  # 專案選擇：不強制 docstring（註解只寫為什麼）、規則 3 例外的等價實現註解、不強制版權聲明
  "D1", "ERA001", "CPY001",
  # 與規則 3 衝突：會逼人改寫成 comprehension、三元、enumerate
  "PERF401", "PERF403", "SIM108", "SIM110", "SIM111", "C4", "FURB", "PLR1702",
]
```

mypy 用 `--strict`，不用 pyright。ruff 取代 black 與 flake8。

## TypeScript

`.prettierrc.json`：

```json
{
  "useTabs": true,
  "tabWidth": 4,
  "printWidth": 100,
  "singleQuote": true,
  "overrides": [
    { "files": ["*.json", "*.md", "*.yml", "*.yaml"], "options": { "useTabs": false, "tabWidth": 2 } }
  ]
}
```

`eslint.config.js`（flat config，`ignores` 必須是獨立物件才是全域忽略）：

```js
import js from '@eslint/js';
import { defineConfig } from 'eslint/config';
import tseslint from 'typescript-eslint';

export default defineConfig([
	{ ignores: ['node_modules/**', 'dist/**', 'build/**'] },
	{
		files: ['**/*.ts'],
		extends: [js.configs.recommended, tseslint.configs.strictTypeChecked],
		languageOptions: {
			parserOptions: { projectService: true, tsconfigRootDir: import.meta.dirname },
		},
		rules: {
			'no-ternary': 'error',
			'no-nested-ternary': 'error',
			'@typescript-eslint/no-explicit-any': 'error',
			'@typescript-eslint/explicit-function-return-type': 'error',
		},
	},
]);
```

`tsconfig.json` 開 `"strict": true`、`noImplicitAny`、`noUncheckedIndexedAccess`、`noImplicitReturns`。

## Rust

`rustfmt.toml`：

```toml
hard_tabs = true
tab_spaces = 4
max_width = 100
```

clippy 建議的寫法與規則 3 衝突時，以 clippy 零警告為準，該行旁寫一行理由，不用 `#[allow]`。

## 相容性注意

版本會變，設定前依 `andy-check-tech` 重新查證。已知：

1. typescript-eslint 的 peer 依賴限制 `typescript` 主版本，需釘在它支援的範圍。
2. ESLint 只用 flat config（`eslint.config.js`），不用 `.eslintrc`。
3. Biome 型別感知規則比 typescript-eslint 少，使用者指定才換。
