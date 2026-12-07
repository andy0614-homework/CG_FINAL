# uv + python 3.13
"""Windows release checks for andy-no-console.

release 不出現 cmd 視窗的確定性檢查。

用法：
	uv run --no-project python check_no_console.py subsystem <exe>
	uv run --no-project python check_no_console.py calls <原始碼資料夾>

subsystem：印出 exe 的 subsystem，2（GUI）exit 0，其他 exit 1。
calls：列出呼叫外部程式的位置，並比較每個檔案的呼叫數與不顯示視窗旗標數，
旗標比呼叫少時 exit 1。這只是線索，仍要逐處確認。
"""

import io
import re
import struct
import sys
from pathlib import Path

ARG_COUNT: int = 3
HEADER_READ_SIZE: int = 4096
PE_OFFSET_POSITION: int = 0x3C
OPTIONAL_HEADER_OFFSET: int = 24
SUBSYSTEM_FIELD_OFFSET: int = 68
SUBSYSTEM_GUI: int = 2
SUBSYSTEM_CONSOLE: int = 3
SOURCE_SUFFIXES: list[str] = [".rs", ".py", ".ts", ".tsx", ".js", ".mjs"]
SKIP_DIRS: list[str] = [".git", "target", "node_modules", ".venv", "dist", "build", "__pycache__"]
CALL_PATTERN: re.Pattern[str] = re.compile(
	r"Command::new|subprocess\.(run|Popen|call|check_output)|child_process|\bspawn\(",
)
FLAG_PATTERN: re.Pattern[str] = re.compile(
	r"CREATE_NO_WINDOW|creation_flags|windowsHide",
)


def use_utf8_stdout() -> None:
	if isinstance(sys.stdout, io.TextIOWrapper):
		sys.stdout.reconfigure(encoding="utf-8")


def write_text(message: str) -> None:
	sys.stdout.write(message + "\n")


def read_subsystem(exe_path: Path) -> int:
	with exe_path.open("rb") as exe_file:
		data: bytes = exe_file.read(HEADER_READ_SIZE)
	if data[:2] != b"MZ":
		return -1
	pe_offset: int = struct.unpack_from("<I", data, PE_OFFSET_POSITION)[0]
	field_offset: int = pe_offset + OPTIONAL_HEADER_OFFSET + SUBSYSTEM_FIELD_OFFSET
	if field_offset + 2 > len(data) or data[pe_offset : pe_offset + 4] != b"PE\x00\x00":
		return -1
	return int(struct.unpack_from("<H", data, field_offset)[0])


def run_subsystem(exe_path: Path) -> int:
	if not exe_path.is_file():
		write_text("找不到檔案：" + str(exe_path))
		return 1
	subsystem: int = read_subsystem(exe_path)
	write_text("subsystem = " + str(subsystem))
	if subsystem == SUBSYSTEM_GUI:
		return 0
	if subsystem == SUBSYSTEM_CONSOLE:
		write_text("是 console 版，雙擊會開 cmd 視窗")
		return 1
	write_text("不是有效的 Windows exe，或 subsystem 不是 2 與 3")
	return 1


def is_skipped(path: Path, root: Path) -> bool:
	parts: tuple[str, ...] = path.relative_to(root).parts
	index: int = 0
	while index < len(parts):
		if parts[index] in SKIP_DIRS:
			return True
		index = index + 1
	return False


def check_source_file(path: Path) -> tuple[int, int]:
	call_count: int = 0
	flag_count: int = 0
	lines: list[str] = path.read_text(encoding="utf-8", errors="ignore").split("\n")
	index: int = 0
	while index < len(lines):
		line: str = lines[index]
		index = index + 1
		if CALL_PATTERN.search(line) is not None:
			call_count = call_count + 1
			write_text(str(path) + ":" + str(index) + " " + line.strip())
		if FLAG_PATTERN.search(line) is not None:
			flag_count = flag_count + 1
	return (call_count, flag_count)


def run_calls(source_root: Path) -> int:
	if not source_root.is_dir():
		write_text("找不到資料夾：" + str(source_root))
		return 1
	total_calls: int = 0
	missing_files: int = 0
	paths: list[Path] = sorted(source_root.rglob("*"))
	index: int = 0
	while index < len(paths):
		path: Path = paths[index]
		index = index + 1
		if not path.is_file() or path.suffix not in SOURCE_SUFFIXES:
			continue
		if is_skipped(path, source_root):
			continue
		call_count, flag_count = check_source_file(path)
		total_calls = total_calls + call_count
		if flag_count < call_count:
			missing_files = missing_files + 1
			summary: str = " 呼叫 " + str(call_count) + " 處，旗標 " + str(flag_count) + " 處"
			write_text(str(path) + summary)
	total_text: str = "共 " + str(total_calls) + " 處呼叫外部程式，"
	write_text(total_text + "旗標數不足的檔案 " + str(missing_files) + " 個")
	if missing_files > 0:
		return 1
	return 0


def main() -> int:
	use_utf8_stdout()
	if len(sys.argv) != ARG_COUNT:
		write_text("用法：check_no_console.py subsystem <exe> | calls <原始碼資料夾>")
		return 2
	command: str = sys.argv[1]
	target: Path = Path(sys.argv[2])
	if command == "subsystem":
		return run_subsystem(target)
	if command == "calls":
		return run_calls(target)
	write_text("未知的指令：" + command)
	return 2


if __name__ == "__main__":
	sys.exit(main())
