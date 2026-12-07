# uv + python 3.13
"""Pre-commit secret scan.

提交前掃描：本身就是密碼的檔名、內容含真值的金鑰、超過 50 MB 的檔案。

用法：
	uv run --no-project python scan_secrets.py <檔案...>

有命中時 exit 1，值只顯示前 4 碼。沒有命中 exit 0，用法錯誤 exit 2。
"""

import fnmatch
import io
import re
import sys
from pathlib import Path

MAX_SIZE_BYTES: int = 50 * 1024 * 1024
MASK_VISIBLE_LENGTH: int = 4
MIN_ARG_COUNT: int = 2
SECRET_NAME_PATTERNS: list[str] = [
	".env",
	".env.*",
	"credentials.json",
	"*.pem",
	"*.key",
	"id_rsa*",
	"*.pfx",
	"*.p12",
]
NAME_EXCEPTIONS: list[str] = [".env.example"]
CONTENT_PATTERN: re.Pattern[str] = re.compile(
	r"sk-[A-Za-z0-9_-]{20,}"
	r"|ghp_[A-Za-z0-9]{30,}"
	r"|github_pat_[A-Za-z0-9_]{30,}"
	r"|AKIA[0-9A-Z]{16}"
	r"|-----BEGIN [A-Z ]*PRIVATE KEY-----"
	r"|(api_key|secret|password|token)[A-Za-z_]*\s*[:=]\s*[\"'][^\"'\s]{8,}[\"']",
)


def use_utf8_stdout() -> None:
	if isinstance(sys.stdout, io.TextIOWrapper):
		sys.stdout.reconfigure(encoding="utf-8")


def write_text(message: str) -> None:
	sys.stdout.write(message + "\n")


def mask_value(text: str) -> str:
	if len(text) <= MASK_VISIBLE_LENGTH:
		return "***"
	return text[:MASK_VISIBLE_LENGTH] + "***"


def matches_any(name: str, patterns: list[str]) -> bool:
	index: int = 0
	while index < len(patterns):
		if fnmatch.fnmatchcase(name, patterns[index]):
			return True
		index = index + 1
	return False


def is_secret_name(name: str) -> bool:
	lower_name: str = name.lower()
	if matches_any(lower_name, NAME_EXCEPTIONS):
		return False
	return matches_any(lower_name, SECRET_NAME_PATTERNS)


def scan_content(path: Path) -> list[str]:
	hits: list[str] = []
	text: str = path.read_text(encoding="utf-8", errors="ignore")
	lines: list[str] = text.split("\n")
	index: int = 0
	while index < len(lines):
		match: re.Match[str] | None = CONTENT_PATTERN.search(lines[index])
		index = index + 1
		if match is None:
			continue
		hits.append(str(path) + ":" + str(index) + " 疑似金鑰 " + mask_value(match.group(0)))
	return hits


def scan_file(path: Path) -> list[str]:
	if not path.is_file():
		return [str(path) + " 找不到檔案"]
	hits: list[str] = []
	if is_secret_name(path.name):
		hits.append(str(path) + " 檔名是密碼檔，不提交")
	if path.stat().st_size > MAX_SIZE_BYTES:
		hits.append(str(path) + " 超過 50 MB，不提交，也不掃內容")
		return hits
	hits.extend(scan_content(path))
	return hits


def main() -> int:
	use_utf8_stdout()
	if len(sys.argv) < MIN_ARG_COUNT:
		write_text("用法：scan_secrets.py <檔案...>")
		return 2
	hit_count: int = 0
	index: int = 1
	while index < len(sys.argv):
		hits: list[str] = scan_file(Path(sys.argv[index]))
		index = index + 1
		hit_index: int = 0
		while hit_index < len(hits):
			write_text(hits[hit_index])
			hit_index = hit_index + 1
		hit_count = hit_count + len(hits)
	write_text("掃描 " + str(len(sys.argv) - 1) + " 個檔案，命中 " + str(hit_count) + " 條")
	if hit_count > 0:
		return 1
	return 0


if __name__ == "__main__":
	sys.exit(main())
