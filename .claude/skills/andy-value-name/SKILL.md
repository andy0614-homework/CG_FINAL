---
name: andy-value-name
description: 變數、函數、類別、常數的命名規則。取名字、重新命名、review 命名時使用，寫任何程式都會用到。檔案與資料夾命名用 andy-file-name。程式結構用 andy-code-style，lint 用 andy-lint-format。
disable-model-invocation: false
---

# 命名規則

## 變數與函數

1. 用小寫英文與底線 `_`：`user_name`、`get_apple()`。
2. 函數用動詞開頭：`get_`、`set_`、`create_`、`delete_`、`is_`、`has_`。
3. 布林變數用 `is_`、`has_`、`can_` 開頭：`is_ready`。
4. 名稱要能說明用途，禁止 `a`、`tmp`、`data1` 這類無意義名稱。迴圈索引 `i`、`j` 除外。

## 常數

全大寫加底線：`MAX_RETRY_COUNT`。所有語言都適用，含 TypeScript、JavaScript、Rust。

## 類別與型別

大駝峰：`UserProfile`。

## 語言慣例優先

該語言有強制慣例時，依專案既有風格，不要混用。TypeScript、JavaScript、C++ 的變數、函數用 camelCase，布林寫 `isReady`、`hasError`，類別用 PascalCase。Python 與 Rust 用 snake_case。
