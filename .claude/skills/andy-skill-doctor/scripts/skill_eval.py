# uv + python 3.13
"""Deterministic helpers for skill blind tests.

skill 盲測的確定性步驟：去掉預期答案、核對情境數。

用法：
	uv run --no-project python skill_eval.py strip <evals 檔>
	uv run --no-project python skill_eval.py count <資料夾>
"""

import io
import sys
from pathlib import Path

EVALS_PREFIX: str = "evals_"
INPUTS_PREFIX: str = "inputs_"
EXPECT_LINE_START: str = "預期"
SKILL_HEADING: str = "## "
SCENARIO_HEADING: str = "### "
TITLE_HEADING: str = "# "
COUNTED_PREFIXES: list[str] = ["evals_", "inputs_", "answers_", "retest"]
EXPECTED_ARG_COUNT: int = 3


def use_utf8_stdout() -> None:
	if isinstance(sys.stdout, io.TextIOWrapper):
		sys.stdout.reconfigure(encoding="utf-8")


def write_text(message: str) -> None:
	sys.stdout.write(message + "\n")


def strip_expectations(text: str) -> str:
	lines: list[str] = text.replace("\r\n", "\n").split("\n")
	kept_lines: list[str] = []
	is_skipping: bool = False
	index: int = 0
	while index < len(lines):
		line: str = lines[index]
		index = index + 1
		if line.startswith((SKILL_HEADING, SCENARIO_HEADING)):
			is_skipping = False
		if line.startswith(EXPECT_LINE_START):
			is_skipping = True
			continue
		if line.startswith(TITLE_HEADING):
			continue
		if is_skipping:
			continue
		kept_lines.append(line)
	return "\n".join(kept_lines)


def run_strip(evals_path: Path) -> int:
	if not evals_path.name.startswith(EVALS_PREFIX):
		write_text("檔名必須以 evals_ 開頭：" + evals_path.name)
		return 1
	if not evals_path.is_file():
		write_text("找不到檔案：" + str(evals_path))
		return 1
	inputs_name: str = INPUTS_PREFIX + evals_path.name[len(EVALS_PREFIX) :]
	inputs_path: Path = evals_path.with_name(inputs_name)
	text: str = evals_path.read_text(encoding="utf-8")
	inputs_path.write_text(strip_expectations(text), encoding="utf-8")
	write_text("已寫入 " + str(inputs_path))
	return 0


def count_headings(path: Path) -> tuple[int, int]:
	skill_count: int = 0
	scenario_count: int = 0
	lines: list[str] = path.read_text(encoding="utf-8").split("\n")
	index: int = 0
	while index < len(lines):
		line: str = lines[index]
		index = index + 1
		if line.startswith(SCENARIO_HEADING):
			scenario_count = scenario_count + 1
			continue
		if line.startswith(SKILL_HEADING):
			skill_count = skill_count + 1
	return (skill_count, scenario_count)


def has_counted_prefix(name: str) -> bool:
	prefix_index: int = 0
	while prefix_index < len(COUNTED_PREFIXES):
		if name.startswith(COUNTED_PREFIXES[prefix_index]):
			return True
		prefix_index = prefix_index + 1
	return False


def run_count(folder: Path) -> int:
	if not folder.is_dir():
		write_text("找不到資料夾：" + str(folder))
		return 1
	paths: list[Path] = sorted(folder.glob("*.md"))
	index: int = 0
	while index < len(paths):
		path: Path = paths[index]
		index = index + 1
		if not has_counted_prefix(path.name):
			continue
		skill_count, scenario_count = count_headings(path)
		write_text(path.name + " skills=" + str(skill_count) + " scenarios=" + str(scenario_count))
	return 0


def main() -> int:
	use_utf8_stdout()
	if len(sys.argv) != EXPECTED_ARG_COUNT:
		write_text("用法：skill_eval.py strip <evals 檔> | count <資料夾>")
		return 1
	command: str = sys.argv[1]
	target: Path = Path(sys.argv[2])
	if command == "strip":
		return run_strip(target)
	if command == "count":
		return run_count(target)
	write_text("未知的指令：" + command)
	return 1


if __name__ == "__main__":
	sys.exit(main())
