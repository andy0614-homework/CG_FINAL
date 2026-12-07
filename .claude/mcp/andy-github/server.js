// 只提供「新增 repo」的 MCP server。沒有 push / delete / 修改等任何其他功能。
import { McpServer } from "@modelcontextprotocol/sdk/server/mcp.js";
import { StdioServerTransport } from "@modelcontextprotocol/sdk/server/stdio.js";
import { execFileSync } from "node:child_process";
import { z } from "zod";

const token = () =>
  process.env.GITHUB_TOKEN ||
  execFileSync("gh", ["auth", "token"], { encoding: "utf8" }).trim();

const server = new McpServer({ name: "andy-github", version: "1.0.0" });

server.tool(
  "create_repository",
  "在目前登入的 GitHub 帳號下新增一個 repo（預設 private）。不會 push 任何內容。",
  {
    name: z.string().regex(/^[A-Za-z0-9._-]+$/).describe("repo 名稱"),
    description: z.string().optional().describe("repo 描述"),
    private: z.boolean().default(true).describe("是否為 private，預設 true"),
  },
  async ({ name, description, private: isPrivate }) => {
    const res = await fetch("https://api.github.com/user/repos", {
      method: "POST",
      headers: {
        Authorization: `Bearer ${token()}`,
        Accept: "application/vnd.github+json",
        "User-Agent": "andy-github",
      },
      body: JSON.stringify({ name, description, private: isPrivate }),
    });
    const data = await res.json();
    if (!res.ok) {
      return { isError: true, content: [{ type: "text", text: `失敗 ${res.status}: ${data.message}` }] };
    }
    return {
      content: [{ type: "text", text: JSON.stringify({ full_name: data.full_name, private: data.private, html_url: data.html_url, clone_url: data.clone_url }) }],
    };
  }
);

await server.connect(new StdioServerTransport());
