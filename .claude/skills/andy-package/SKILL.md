---
name: andy-package
description: 套件管理工具規則。Python 一定用 uv，JavaScript 與 TypeScript 用 pnpm（npm 只在 pnpm 不可用或使用者指定時用）。Rust 用 cargo。安裝、移除、升級套件，建立新專案，建立虛擬環境，或使用者說 pip、npm install、requirements.txt、node_modules、裝套件時使用。選哪個技術或版本是否主流用 andy-check-tech。
---

# 套件管理工具

每個專案用同一套快速、有 lockfile、可重現的工具，環境乾淨。

| 語言 | 必用 | 禁止 |
| --- | --- | --- |
| Python | `uv`，沒有例外 | `pip`、`pip3`、`python -m pip`、`poetry`、`pipenv`、`conda`、手動 `python -m venv` |
| JavaScript、TypeScript | `pnpm` | `yarn`、`bun`（使用者沒指定時） |
| Rust | `cargo` | 無 |
| 其他 | 該語言官方工具，沒列的先問使用者 | 無 |

`npm` 只在下列情況使用：pnpm 不可用且使用者不同意安裝；使用者明確指定 npm；專案已有 `package-lock.json`。最後一種先用 npm 完成這次安裝，再回報一句：可用 `pnpm import` 轉成 `pnpm-lock.yaml`，確認後刪 `package-lock.json`，不混用兩種 lockfile。使用者同意才遷移，不先停下來問。

專案已用別的工具：只回報，不自動換，使用者同意才遷移。

## 工具本身

1. 沒裝的工具先問使用者再裝（依 `andy-path` 檢查）。安裝方式優先 `scoop install <工具>`，沒有 scoop 用 `winget install`，禁止 `curl ... | sh`、`irm ... | iex`。
2. 查版本是否落後：只告知，不自動升級。升級方式依當初安裝方式（scoop 用 `scoop update <工具>`，pnpm 用 `pnpm self-update`）。
3. 工具版本與查證依 `andy-check-tech`。

## Python：uv

既有資料夾沒有 `pyproject.toml` 時，先告知使用者並在該資料夾執行 `uv init`，再 `uv add`。

新專案（專案放 `src/<專案名>/`，見 `andy-folder-struct`）：

```bash
cd src
uv init --package <專案名>
cd <專案名>
uv python pin <版本>   # 版本依 andy-check-tech 查證
uv add <套件>
uv add --dev ruff mypy
uv run python <入口檔>
```

| 目的 | 指令 |
| --- | --- |
| 加套件 | `uv add <套件>`，開發用加 `--dev` |
| 移除 | `uv remove <套件>` |
| 依 lockfile 還原 | `uv sync` |
| 更新 lockfile | `uv lock` |
| 依賴樹 | `uv tree` |
| 執行 | `uv run <指令>`（自動同步環境，不手動啟用 `.venv`） |
| 單檔臨時腳本 | 在 `.claude/temp/` 內、沒有 `pyproject.toml` 時用 `uv run <腳本>.py`，不必 `uv init`；需要套件時用 `uv run --with <套件> <腳本>.py` |
| 一次性工具 | `uvx <工具>` |
| 建置 | `uv build` |
| 缺 Python 版本 | `uv python install <版本>` |

規則：

1. 依賴只寫在 `pyproject.toml`，不另外維護 `requirements.txt`。只有要維護舊的 `requirements.txt` 時才用 `uv pip install -r`，並告知原因。
2. `uv.lock` commit，`.venv/` 不 commit（寫進 `.gitignore`）。
3. 文件寫 `pip install X` 時改成 `uv add X`。
4. lint 與型別工具（`ruff`、`mypy`）用 `uv add --dev` 裝，用 `uv run` 執行。

## JavaScript、TypeScript：pnpm

```bash
mkdir -p src/<專案名> && cd src/<專案名>
pnpm init
pnpm add <套件>
pnpm add -D typescript eslint @eslint/js typescript-eslint prettier   # 版本與設定依 andy-lint-format
pnpm run <腳本>
```

| 目的 | 指令 |
| --- | --- |
| 還原環境 | `pnpm install`（CI 與驗證用 `--frozen-lockfile`） |
| 加套件 | `pnpm add <套件>`，開發用加 `-D` |
| 移除、更新 | `pnpm remove <套件>`、`pnpm update` |
| 執行腳本 | `pnpm run <腳本>` |
| 專案內執行工具 | `pnpm exec <指令>` |
| 一次性工具 | `pnpm dlx <工具>`（取代 `npx`） |

規則：

1. `package.json` 寫 `"packageManager": "pnpm@<版本>"` 固定版本。
2. `pnpm-lock.yaml` commit，`node_modules/` 不 commit。不混用 `package-lock.json`，要換就刪掉另一個並告知。
3. 不在專案裡 `npm install -g`，全域工具改用 `pnpm dlx` 或放開發依賴。
4. 依賴的安裝腳本需核准時用 `pnpm approve-builds`，不全部放行。

## Rust：cargo

在 `src/` 下 `cargo new <專案名>`。在既有 git repo 內不會產生 `.gitignore`，根目錄 `.gitignore` 要有 `target/`。`Cargo.lock` commit。

## 遷移（需使用者同意）

| 從 | 到 | 做法 |
| --- | --- | --- |
| `requirements.txt` | uv | `uv init`，再 `uv add -r requirements.txt` |
| `pip` 與手動 `venv` | uv | 刪舊 `venv/`，`uv sync` 建 `.venv/` |
| `package-lock.json` | pnpm | `pnpm import` 轉成 `pnpm-lock.yaml`，確認後刪 `package-lock.json` |

遷移後跑一次測試或 lint 確認行為沒變。

## 回報與安全

回報：用了哪個工具與版本、裝了哪些套件與寫進哪個檔案、有沒有改 lockfile、本機工具落後時一句話提醒。

安裝不熟悉的套件前先載入 `andy-security`「三、skill 與套件掃描」。主流套件（`pygame-ce`、`ruff`）不用逐一掃。禁止 `curl ... | sh` 這類下載後直接執行，除非使用者看過內容並同意。
