// 把 .claude/mcp/<名稱>/config.json 合併成專案根目錄的 .mcp.json
// 用法：node .claude/mcp/build_mcp.js
const fs = require("fs");
const path = require("path");

const mcpDir = __dirname;
const rootFile = path.join(mcpDir, "..", "..", ".mcp.json");

const mcpServers = {};
for (const entry of fs.readdirSync(mcpDir, { withFileTypes: true })) {
  if (!entry.isDirectory() || !entry.name.startsWith("andy-")) continue;
  const configFile = path.join(mcpDir, entry.name, "config.json");
  if (!fs.existsSync(configFile)) continue;
  mcpServers[entry.name] = JSON.parse(fs.readFileSync(configFile, "utf8"));
}

fs.writeFileSync(rootFile, JSON.stringify({ mcpServers }, null, 2) + "\n");
console.log("已寫入 .mcp.json：" + Object.keys(mcpServers).join(", "));
