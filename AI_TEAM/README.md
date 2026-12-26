# Spookify AI Engineering Team

This directory defines a controlled collaboration workflow for ChatGPT and Claude.

## Current status

This is the initial collaboration workspace and operating protocol. It is **not yet an autonomous running service**. Automated agent execution requires configured OpenAI and Anthropic API credentials plus a coordinator runner. Do not treat a written protocol as proof that either AI is running in the background.

## Roles

- **ChatGPT — architecture and independent review:** analyse problem reports, challenge assumptions, review proposed diffs, and check acceptance criteria.
- **Claude — investigation and implementation:** inspect repository code, gather evidence, propose root causes, implement approved-scope fixes on an isolated branch, and report test results.
- **Coordinator — workflow controller:** pass structured context between agents, limit debate rounds, preserve logs, run checks, and create a pull request only when gates are satisfied.
- **Human owner — final authority:** approves scope, hardware tests, and all merges.

## Workflow

1. Open a GitHub issue describing the problem and add the `ai-team` label.
2. The coordinator should capture the issue, repository state, relevant files, and acceptance criteria.
3. Claude investigates and returns evidence, suspected cause, and a minimal proposed patch.
4. ChatGPT independently reviews the evidence and patch. It can accept, request changes, or ask for more evidence.
5. The coordinator allows at most three debate/revision rounds by default. If unresolved, it stops and requests human input.
6. After review acceptance, run repository checks and produce a pull request against `chatgpt` (never `main`).
7. Human approval is required before merge. Physical ESP32 testing remains a human task unless a real hardware test rig is connected.

## Safety rules

- Never write to, push to, or merge into `main`.
- Use isolated branches named `ai/<issue-number>-<short-slug>`.
- Never merge automatically. Never bypass branch protection.
- Do not expose API keys in files, logs, issues, or commits. Store them as GitHub Actions secrets.
- Do not claim tests passed unless the exact commands ran and their exit codes were captured.
- Do not claim hardware validation without physical test evidence.
- Keep changes minimal and scoped to the issue.
- Preserve the existing `PROBLEM.md` history; append new entries rather than replacing prior reports.
- If agents disagree after three rounds, stop and ask the human owner.

## Required secrets for a future coordinator

- `ANTHROPIC_API_KEY`: Claude API access.
- `OPENAI_API_KEY`: OpenAI API access for automated ChatGPT review.
- `AI_TEAM_APP_TOKEN` (optional): a narrowly scoped GitHub App token if the default workflow token cannot create branches or pull requests.

The repository's GitHub Actions workflow token should receive only the permissions required for the workflow. Do not grant broad account credentials.

## Files

- [PROTOCOL.md](PROTOCOL.md) — message format, debate rules, and gates.
- [TASKS.md](TASKS.md) — work queue.
- [DISCUSSION.md](DISCUSSION.md) — append-only agent discussion log.
- [CHANGELOG.md](CHANGELOG.md) — verified changes and test evidence.
- [SECRETS.md](SECRETS.md) — setup checklist (no secret values).
