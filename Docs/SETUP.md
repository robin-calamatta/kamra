# KAMRA — Remaining setup

Done so far: Claude Code, Git/LFS/gh, Visual Studio 2026 + .NET SDK, Unreal Engine 5.8.4, page file, project created and opening.

Project: `D:\Unreal Engine\Kamra\` · Engine: `D:\UE_5.8\`

---

## Step 1: Turn on Unreal MCP (lets Claude work inside the editor)

With Kamra open in Unreal:

1. **Edit → Plugins**.
2. Search **Unreal MCP**. Make sure it's ticked (it should be already).
3. Search **All Toolsets**. Tick it.
4. Click **Restart Now**. Unreal reopens the project.
5. **Edit → Editor Preferences** → left list: **Agentic Workflows → Model Context Protocol**.
6. Check **Auto Start Server** is ticked. Leave the port at **8000**.
7. Under **MCP Client**, set **Client Selection** to **Claude Code**.
8. Click **Generate Client Config**.
9. Open **Window → Output Log** and check for a line with `http://127.0.0.1:8000/mcp`.

✅ A file named `.mcp.json` appears in `D:\Unreal Engine\Kamra\`.
In File Explorer, turn on **View → Show → Hidden items** if you can't see it.

**If it isn't there:** look in `D:\UE_5.8\` instead. Unreal puts it in the engine folder if it thinks the engine is a "source build". If it's there, tell Claude and it will copy the entry into your project.

⚠️ Never change the bind address to `any` or add "Additional Allowed Origins". The server has no password and must stay local-only.

---

## Step 2: Start Claude Code in the desktop app

1. Keep **Unreal open** with Kamra loaded (MCP only works while it's running).
2. Fully quit the Claude desktop app (tray icon → **Quit**) and reopen it.
3. Click the **Code** tab at the top.
4. Under the message box, set:
   - **Environment:** Local (if none: **New environment → Local → Create environment**)
   - **Folder:** `D:\Unreal Engine\Kamra`
   - **Permission mode:** **Manual**
5. Paste this as the first message:

   ```text
   Read CLAUDE.md and Docs/BRIEF.md. Perform the Section 12 read-only environment audit
   and report back: engine version, path and how it is registered, project path, Visual
   Studio C++ components, Git/LFS/gh status, write access to this folder, which asset
   folders/downloads exist, free disk space on C: and D:, and whether the unreal-mcp
   server is reachable. Don't create, change, install or commit anything yet.
   ```
6. If it asks to approve the **unreal-mcp** server, approve it.

✅ **Connection test:** click any object in your Unreal level, then ask Claude:
**"What actors do I have selected?"** It should name the object.

---

## Step 3: After the audit

Claude will propose Milestone 1: create the GitHub repo, first commit, and tidy the template (e.g. removing the Shooter variant). It will ask before each of those. Read what it proposes, then say yes or no.

---

## Later: Blender connection (before the art pass)

1. In PowerShell:
   ```powershell
   cd "D:\Unreal Engine\Kamra"
   claude mcp add --scope project blender -- uvx mcp-for-blender
   ```
2. Install the Blender addon: run `uvx mcp-for-blender setup` and follow its prompts.
   If that fails, follow the manual-setup section at https://github.com/ahujasid/mcp-for-blender
3. In Blender: press **N** in the 3D viewport → **BlenderMCP** tab → **Connect**. Leave Sketchfab/Hyper3D **off**.
4. Restart the Claude Code session.

✅ Ask Claude: **"What objects are in the Blender scene?"**

---

## Tips for your 16 GB machine
- Close Chrome before big builds or shader compiles.
- Don't run heavy Blender work while Unreal compiles shaders.
- If a build crashes with "paging file is too small", it's memory, not your code.

## Reference docs
- Unreal MCP: https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-mcp-in-unreal-editor
- Claude Code desktop: https://code.claude.com/docs/en/desktop
- Claude Code setup/troubleshooting: https://code.claude.com/docs/en/setup
- Blender MCP: https://github.com/ahujasid/mcp-for-blender
