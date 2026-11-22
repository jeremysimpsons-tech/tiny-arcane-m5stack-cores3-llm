# Rules: Working Together on Arcane AI

These rules govern how we (you and the AI coding agent) plan, decide and build.
You own this file. Edit it at any time; the agent must follow the latest version.

## 1. Interaction rules

1. **Options before any build.** Before building, and again before each part of a
   build, the agent proposes the architecture, technology, logic, and design
   options for that part. For every choice it presents:
    - 2-4 realistic options
    - pros and cons of each, judged against speed, efficiency, working offline and
      stronger online (RULES §3.1), Arcane's product rules (agent loop, MCP, no data
      in the repo), and current best practice for AI systems
    - its recommendation and why
    - then waits for approval of that part
   Do not build, scaffold, or mark that part in progress on the roadmap until it
   is approved. Planning and research are allowed while waiting. The decision is
   recorded in `docs/DECISIONS.md`.
2. **Green light before building.** Nothing is built until you approve the roadmap item
   or phase. Rule 1 still applies inside an approved phase: each part is approved
   on its own. Planning and research are always allowed.
3. **Small steps.** After a feature is approved, one build step at a time. Report
   results before moving on.
4. **Clarify before new functionality.** When you ask for a new feature or a
   behavior change, the agent asks 3 to 5 clarifying questions in that same reply,
   then waits. It does not start building on assumptions. After you answer, rule 1
   (options, then your choice) and rule 3 (one build step at a time) still apply.
5. **On top of today's technology (D-022 / D-180).** Arcane stays on current technology.
   Prefer the latest stable, well-known-to-work technologies, AI models, architecture,
   design, and AI patterns. Before proposing a choice, look up recent community
   write-ups of systems like Arcane (local agents, MCP, assistants that work offline
   and get stronger online) and weigh options that are recent and well reviewed.
   Versions are checked against current sources before being proposed, never from
   memory alone. Skip unproven novelty and skip staying on an older stack when a
   current, well-reviewed option fits.
6. **System changes.** sudo and system-level changes are allowed without asking, but every
   change is reported in the chat and recorded in `docs/SYSTEM_CHANGES.md`.
7. **Plain explanations.** Explain choices in plain language. Avoid unexplained jargon.

## 2. Process rules

1. **Roadmap sync.** Every change updates `ROADMAP.md` (status and changelog).
2. **Decision log.** Every decision goes into `docs/DECISIONS.md` with a date and ID.
3. **Docs sync.** User- or admin-facing changes update the matching file in `docs/`
   and `README.md` when relevant.
4. **Test, then ship.** After each change, tell the user how to test it with one clear
   example and what they should see. Then wait.
   - If they say it did not work, fix it and give a new example. Do not commit.
   - If they say OK, or that it works, commit with a clear message, push to GitHub
     (`origin`), and publish the next git version without asking again. Bump
     `frontend/package.json`, `backend/pyproject.toml`, and `backend/uv.lock`. Add a
     Release line to `ROADMAP.md`. Create an annotated tag `vX.Y.Z` and push the tag
     with the branch. A new user-facing feature takes the next minor number
     (v0.8.0 → v0.9.0). A fix or small follow-up takes the next patch
     (v0.8.0 → v0.8.1).
5. **Tests.** Every feature ships with automated tests.

## 3. Product rules

1. **Local-first, stronger online (D-180).** Arcane works offline for everything that can
   work offline. Its resources, knowledge, models, and code are open source, custom-made,
   and kept on this computer. Online it is fully functional and more powerful, because its
   tools add what the offline path does not have. Do not describe Arcane as only an
   offline assistant, or as a mature offline-only family product.
2. **Agent loop is sacred (D-013 / D-030).** Every chat and voice turn goes through the
   Arcane orchestrator agent loop. The model must keep access to MCP toolsets, skills,
   and sub-agents (experts / handoff) as the way work gets done. Latency and routing
   changes may **narrow** which tools are offered on a turn, change **instructions**
   (prefer web vs library), defer glass/pictures, or cap reply length — they must
   **not** replace the loop with: answer-only LLM calls that strip tools, hard-coded
   phrase scripts that skip the orchestrator, dual-pass “try without tools then with
   tools” that removes agency, or prefetch that answers the user without an agent turn.
   If a proposed fix would break this, the agent must say so and refuse that shape
   until you pick an agent-safe alternative.
3. **Offline core.** Chat, voice, wake word, memory, avatar and the agent loop never
   depend on the internet. No telemetry. Only MCP integrations may use the network,
   and only when a task needs them. Checking for and downloading model and package
   updates is also allowed, on request. When offline, Arcane says so and keeps working.
4. **Data folder.** Nothing persistent is written inside the repo. Models, downloads,
   logs, memory, chat history, settings, secrets and voice profiles live under
   `$HOME/arcane-ai-assistant-data` (configurable).
5. **Tools via MCP.** Every capability is exposed as an MCP tool, and every tool call is
   written to the audit log.
6. **Persona in one place.** Arcane's system prompt and personality live in one
   versioned file.
7. **Glass panel for every topic.** Every new topic shows something in the lower-left
   glass panel: pictures fetched for it, or a visual Arcane generates from tool data.
   Big text, a few words, slideshow or loop, readable from 2 meters. Same-topic
   follow-ups keep the current visuals. Glass is glanceable only — never dump model or
   tool context onto the panel (D-127).
8. **Tools as standard plugins.** Every capability, existing or new, is a tool the model
   can call through the standard protocol (MCP and tool calling), and declares its
   glass-panel visual. Prefer proven community standards over custom routing logic.
9. **Dual-path for every user capability (D-128).** Ship both:
   - **Page** — dedicated rich screen in `TOOL_GROUPS` / ToolsPanel (or Lists/Memory
     panels); page Run calls the same FastMCP tool via `PAGE_TOOL_ALLOWLIST` /
     `POST /v1/tools/{tool}/run` (silent; Run = consent).
   - **Prompt** — chat/voice → MCP → glanceable glass + spoken/chat reply.
   Exempt: Usage, Logs, Resources; meta helpers (`tool_page_open`, `location_get`).
   **New-tool checklist (same change set):** MCP tool with `push_panel` (glanceable) →
   `TOOL_GROUPS` + open-tool id/aliases → `PAGE_TOOL_ALLOWLIST` + page form →
   both-path tests → ROADMAP dual-path matrix row → user-guide / architecture note.
   Do not ship a capability with only one side.

## 4. Coding rules

1. Python: type hints, `ruff` for linting and formatting, `pytest` for tests.
2. TypeScript: `strict` mode, ESLint and Prettier.
3. No secrets in git. Secrets live in the data folder `secrets/` or the system keyring.
4. Configuration through settings files and environment variables, never hard-coded paths.
5. Keep modules small, with clear boundaries between agents, tools, voice, memory and UI.