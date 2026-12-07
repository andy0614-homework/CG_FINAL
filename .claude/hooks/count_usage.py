# uv + python 3.12 + stdlib only
"""Count skill, MCP tool and agent switches into <project root>/config.json.

Hook usage (see .claude/settings.json):
    PostToolUse      matcher "Skill|Agent|mcp__.*"  -> counts Skill, Agent (subagent) and MCP tools
    UserPromptSubmit                                -> counts "/andy-xxx" typed by the user,
                                                       and the main agent answering the prompt

Agent counting ("agents" table is keyed by model family: haiku, opus, sonnet; "last_responder"
remembers which family answered last). The main agent is not listed on its own, its answers
count for its model family (settings.json "model"); a model outside haiku, opus, sonnet is not counted:
    every subagent call            -> the subagent's model family +1 (each call counts)
    control returns to main agent  -> main's model family +1, only when the last responder
                                      was a different family
    so three Sonnet answers in a row count once; sonnet -> haiku -> sonnet counts sonnet twice,
    haiku once
A subagent's model comes from the Agent call's "model", else the "model:" line in
.claude/agents/<name>.md, else the main model.
Manual usage:
    python count_usage.py --reset             -> empty config.json (used by /andy-clear)

A hook must never break Claude Code, so every path ends with exit code 0.
"""

import inspect
import json
import os
import sys
import time
from pathlib import Path

LOG_FLAG: bool = True
LOG_COLORS: dict[str, str] = {
	"Debug": "90",
	"Info": "32",
	"Warn": "33",
	"Error": "31",
}
COLOR_RESET: str = "\033[0m"

CONFIG_NAME: str = "config.json"
LOCK_NAME: str = "config.json.lock"
LOCK_RETRY_COUNT: int = 40
LOCK_RETRY_SECONDS: float = 0.05
LOCK_STALE_SECONDS: float = 5.0
MCP_PREFIX: str = "mcp__"
SKILL_TOOL_NAME: str = "Skill"
AGENT_TOOL_NAMES: tuple[str, ...] = ("Agent", "Task")
DEFAULT_FAMILIES: tuple[str, ...] = ("haiku", "opus", "sonnet")


def log(level: str, message: str) -> None:
	"""Write a colored log line with caller file:line to stderr when LOG_FLAG is on."""
	if not LOG_FLAG:
		return

	caller_name = "unknown"
	caller_line = 0
	current_frame = inspect.currentframe()
	if current_frame is not None and current_frame.f_back is not None:
		caller_name = Path(current_frame.f_back.f_code.co_filename).name
		caller_line = current_frame.f_back.f_lineno

	level_text = "[" + level + "]"
	is_color_on = sys.stderr.isatty() and "NO_COLOR" not in os.environ
	if is_color_on and level in LOG_COLORS:
		level_text = "\033[" + LOG_COLORS[level] + "m" + level_text + COLOR_RESET

	timestamp = time.strftime("%Y-%m-%d %H:%M:%S")
	location = caller_name + ":" + str(caller_line)
	sys.stderr.write(level_text + "(" + timestamp + ") " + location + " " + message + "\n")


def now_text() -> str:
	"""Return the current local time as an ISO 8601 text with time zone."""
	return time.strftime("%Y-%m-%dT%H:%M:%S%z")


def project_root() -> Path:
	"""Return the project root from CLAUDE_PROJECT_DIR, or the script's grandparent."""
	env_dir = os.environ.get("CLAUDE_PROJECT_DIR", "")
	if env_dir != "":
		return Path(env_dir)
	return Path(__file__).resolve().parent.parent.parent


def default_agent_counts() -> dict[str, int]:
	"""Return the agent table with every default model family at zero."""
	counts: dict[str, int] = {}
	for family in DEFAULT_FAMILIES:
		counts[family] = 0
	return counts


def family_from_text(text: str) -> str:
	"""Map a model id or alias (claude-sonnet-5-5, haiku, ...) to haiku, opus or sonnet. "" if none."""
	lowered = text.lower()
	for family in DEFAULT_FAMILIES:
		if family in lowered:
			return family
	return ""


def normalize_agent_counts(raw: dict[str, int]) -> dict[str, int]:
	"""Fold old keys such as main(claude-sonnet-5-5) into the three families, drop the rest."""
	counts = default_agent_counts()
	keys = list(raw)
	index = 0
	while index < len(keys):
		family = family_from_text(keys[index])
		if family != "":
			counts[family] = counts[family] + raw[keys[index]]
		index = index + 1
	return counts


def empty_config() -> dict[str, object]:
	"""Build a fresh config with zero counts."""
	return {
		"since": now_text(),
		"updated": now_text(),
		"skills": {},
		"mcp_servers": {},
		"mcp_tools": {},
		"agents": default_agent_counts(),
		"last_responder": "",
	}


def read_counts(config: dict[str, object], key: str) -> dict[str, int]:
	"""Read one counter table from the config, dropping anything that is not str -> int."""
	counts: dict[str, int] = {}
	table = config.get(key)
	if not isinstance(table, dict):
		return counts
	for name in table:
		value = table[name]
		if isinstance(name, str) and isinstance(value, int):
			counts[name] = value
	return counts


def load_config(path: Path) -> dict[str, object]:
	"""Load config.json, or return a fresh one when it is missing or broken."""
	if not path.exists():
		return empty_config()
	try:
		loaded = json.loads(path.read_text(encoding="utf-8"))
	except (OSError, json.JSONDecodeError) as error:
		log("Warn", "config.json unreadable, starting fresh: " + str(error))
		return empty_config()
	if not isinstance(loaded, dict):
		log("Warn", "config.json is not an object, starting fresh")
		return empty_config()

	config = empty_config()
	since = loaded.get("since")
	if isinstance(since, str):
		config["since"] = since
	config["skills"] = read_counts(loaded, "skills")
	config["mcp_servers"] = read_counts(loaded, "mcp_servers")
	config["mcp_tools"] = read_counts(loaded, "mcp_tools")
	config["agents"] = normalize_agent_counts(read_counts(loaded, "agents"))
	last_responder = loaded.get("last_responder")
	if isinstance(last_responder, str):
		config["last_responder"] = family_from_text(last_responder)
	return config


def sorted_counts(counts: dict[str, int]) -> dict[str, int]:
	"""Return the counts ordered by call count (high first), ties keep name order."""
	names = list(counts)
	names.sort()
	index = 1
	while index < len(names):
		current = names[index]
		position = index
		while position > 0 and counts[names[position - 1]] < counts[current]:
			names[position] = names[position - 1]
			position = position - 1
		names[position] = current
		index = index + 1

	ordered: dict[str, int] = {}
	for name in names:
		ordered[name] = counts[name]
	return ordered


def save_config(path: Path, config: dict[str, object]) -> None:
	"""Write config.json atomically (temp file then replace)."""
	config["updated"] = now_text()
	config["skills"] = sorted_counts(read_counts(config, "skills"))
	config["mcp_servers"] = sorted_counts(read_counts(config, "mcp_servers"))
	config["mcp_tools"] = sorted_counts(read_counts(config, "mcp_tools"))
	config["agents"] = sorted_counts(read_counts(config, "agents"))
	temp_path = path.with_name(path.name + ".tmp")
	temp_path.write_text(json.dumps(config, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
	temp_path.replace(path)


def acquire_lock(lock_path: Path) -> bool:
	"""Take a simple lock file so parallel hooks do not overwrite each other."""
	attempt = 0
	while attempt < LOCK_RETRY_COUNT:
		try:
			lock_fd = os.open(str(lock_path), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
			os.close(lock_fd)
		except FileExistsError:
			try:
				age = time.time() - lock_path.stat().st_mtime
			except OSError:
				age = 0.0
			if age > LOCK_STALE_SECONDS:
				lock_path.unlink(missing_ok=True)
			time.sleep(LOCK_RETRY_SECONDS)
			attempt = attempt + 1
		else:
			return True
	return False


def bump(root: Path, skill_name: str, mcp_server: str, mcp_tool: str) -> None:
	"""Add one call to the matching counters. Give either skill_name or the two mcp names."""
	config_path = root / CONFIG_NAME
	lock_path = root / LOCK_NAME
	if not acquire_lock(lock_path):
		log("Warn", "could not lock config.json, count skipped")
		return
	try:
		config = load_config(config_path)
		if skill_name != "":
			skills = read_counts(config, "skills")
			skills[skill_name] = skills.get(skill_name, 0) + 1
			config["skills"] = skills
		if mcp_server != "":
			servers = read_counts(config, "mcp_servers")
			servers[mcp_server] = servers.get(mcp_server, 0) + 1
			config["mcp_servers"] = servers
			tools = read_counts(config, "mcp_tools")
			tool_key = mcp_server + "/" + mcp_tool
			tools[tool_key] = tools.get(tool_key, 0) + 1
			config["mcp_tools"] = tools
		save_config(config_path, config)
	finally:
		lock_path.unlink(missing_ok=True)


def main_family(root: Path) -> str:
	"""Return the main agent's model family from settings.json "model". "" when unknown."""
	settings_path = root / ".claude" / "settings.json"
	try:
		settings = json.loads(settings_path.read_text(encoding="utf-8"))
	except (OSError, json.JSONDecodeError):
		return ""
	if not isinstance(settings, dict):
		return ""
	model = settings.get("model")
	if not isinstance(model, str):
		return ""
	return family_from_text(model)


def frontmatter_model(agent_path: Path) -> str:
	"""Read the "model:" value from an agent file's frontmatter. "" when missing."""
	try:
		lines = agent_path.read_text(encoding="utf-8").splitlines()
	except OSError:
		return ""
	is_inside = False
	for line in lines:
		if line.strip() == "---":
			if is_inside:
				return ""
			is_inside = True
			continue
		if is_inside and line.startswith("model:"):
			return line[len("model:") :].strip()
	return ""


def subagent_family(root: Path, agent_input: object) -> str:
	"""Find the model family of a subagent call: call model, agent file model, main model."""
	if isinstance(agent_input, dict):
		call_model = agent_input.get("model")
		if isinstance(call_model, str) and family_from_text(call_model) != "":
			return family_from_text(call_model)
		agent_name = agent_input.get("subagent_type")
		is_plain_name = isinstance(agent_name, str) and "/" not in agent_name and "\\" not in agent_name
		if isinstance(agent_name, str) and agent_name != "" and is_plain_name:
			file_model = frontmatter_model(root / ".claude" / "agents" / (agent_name + ".md"))
			if family_from_text(file_model) != "":
				return family_from_text(file_model)
	return main_family(root)


def record_responder(root: Path, subagent_model: str) -> None:
	"""Count who answered. Give a subagent's model family, or "" when only main answered.

	A subagent call always counts once. The main agent's family counts only when the last
	responder was a different family, so consecutive answers from one model collapse into one.
	"""
	config_path = root / CONFIG_NAME
	lock_path = root / LOCK_NAME
	if not acquire_lock(lock_path):
		log("Warn", "could not lock config.json, agent count skipped")
		return
	try:
		config = load_config(config_path)
		agents = read_counts(config, "agents")
		main_name = main_family(root)
		last_responder = config.get("last_responder")
		if subagent_model != "":
			agents[subagent_model] = agents.get(subagent_model, 0) + 1
			last_responder = subagent_model
		if main_name != "" and last_responder != main_name:
			agents[main_name] = agents.get(main_name, 0) + 1
			last_responder = main_name
		config["agents"] = agents
		config["last_responder"] = last_responder
		save_config(config_path, config)
	finally:
		lock_path.unlink(missing_ok=True)


def reset(root: Path) -> None:
	"""Empty config.json. Used by /andy-clear."""
	config_path = root / CONFIG_NAME
	lock_path = root / LOCK_NAME
	if not acquire_lock(lock_path):
		log("Error", "could not lock config.json, reset skipped")
		return
	try:
		save_config(config_path, empty_config())
	finally:
		lock_path.unlink(missing_ok=True)
	log("Info", "config.json reset")


def split_mcp_name(tool_name: str) -> tuple[str, str]:
	"""Split mcp__<server>__<tool> into (server, tool). Returns ("", "") for other names."""
	if not tool_name.startswith(MCP_PREFIX):
		return ("", "")
	rest = tool_name[len(MCP_PREFIX) :]
	separator = rest.find("__")
	if separator <= 0:
		return (rest, "unknown")
	return (rest[:separator], rest[separator + 2 :])


def handle_tool_use(root: Path, payload: dict[str, object]) -> None:
	"""Count a PostToolUse event for the Skill tool or an MCP tool."""
	tool_name = payload.get("tool_name")
	if not isinstance(tool_name, str):
		return
	if tool_name in AGENT_TOOL_NAMES:
		record_responder(root, subagent_family(root, payload.get("tool_input")))
		return
	if tool_name == SKILL_TOOL_NAME:
		tool_input = payload.get("tool_input")
		if isinstance(tool_input, dict):
			skill_name = tool_input.get("skill")
			if isinstance(skill_name, str) and skill_name != "":
				bump(root, skill_name, "", "")
		return
	server = split_mcp_name(tool_name)[0]
	tool = split_mcp_name(tool_name)[1]
	if server != "":
		bump(root, "", server, tool)


def is_known_skill(root: Path, name: str) -> bool:
	"""Return True when name is a project skill folder or a plugin-namespaced skill."""
	if ":" in name:
		return True
	return (root / ".claude" / "skills" / name / "SKILL.md").exists()


def handle_prompt(root: Path, payload: dict[str, object]) -> None:
	"""Count a skill the user invoked by typing /name at the start of the prompt."""
	prompt = payload.get("prompt")
	if not isinstance(prompt, str):
		return
	text = prompt.strip()
	if not text.startswith("/"):
		return
	words = text.split()
	if len(words) == 0:
		return
	name = words[0][1:]
	if name != "" and is_known_skill(root, name):
		bump(root, name, "", "")


def main() -> None:
	"""Entry point. Always returns normally so the hook exits with code 0."""
	root = project_root()
	if "--reset" in sys.argv:
		reset(root)
		return

	raw = sys.stdin.read()
	if raw.strip() == "":
		return
	try:
		payload = json.loads(raw)
	except json.JSONDecodeError as error:
		log("Warn", "hook input is not JSON: " + str(error))
		return
	if not isinstance(payload, dict):
		return

	event_name = payload.get("hook_event_name")
	if event_name == "PostToolUse":
		handle_tool_use(root, payload)
	if event_name == "UserPromptSubmit":
		handle_prompt(root, payload)
		record_responder(root, "")


if __name__ == "__main__":
	try:
		main()
	except (OSError, ValueError, TypeError, KeyError, RuntimeError) as error:
		log("Error", "count_usage failed: " + str(error))
	sys.exit(0)
