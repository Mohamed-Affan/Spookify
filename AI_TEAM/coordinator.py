"""Safe, read-only prototype for the Spookify AI team.

This first version deliberately does not edit repository files, create branches,
open pull requests, or merge code. It reads one GitHub issue, asks Claude for
an evidence-based investigation, then asks OpenAI to independently review it.
Secrets are read only from environment variables.
"""
from __future__ import annotations

import json
import os
import sys
import urllib.error
import urllib.request

REPO = "Mohamed-Affan/Spookify"
MAX_BODY_CHARS = 12_000


def request_json(url: str, *, headers: dict[str, str], payload: dict | None = None) -> dict:
    data = None if payload is None else json.dumps(payload).encode("utf-8")
    req = urllib.request.Request(url, data=data, headers=headers, method="GET" if data is None else "POST")
    try:
        with urllib.request.urlopen(req, timeout=60) as response:
            return json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as exc:
        detail = exc.read().decode("utf-8", errors="replace")[:2000]
        raise RuntimeError(f"HTTP {exc.code} from {url}: {detail}") from exc


def github_issue(issue_number: int, token: str) -> dict:
    return request_json(
        f"https://api.github.com/repos/{REPO}/issues/{issue_number}",
        headers={
            "Accept": "application/vnd.github+json",
            "Authorization": f"Bearer {token}",
            "X-GitHub-Api-Version": "2022-11-28",
        },
    )


def ask_claude(issue: dict, api_key: str) -> str:
    prompt = f"""You are Claude, the investigation and implementation engineer for Spookify.
Investigate only from the supplied issue text. Do not invent repository facts or claim
you inspected source files that were not supplied. Separate confirmed facts from
hypotheses. Return: summary, evidence needed, likely investigation paths, minimal
proposed next step, risks, and tests required. Do not propose changing main.

Issue #{issue['number']}: {issue['title']}
Body:
{(issue.get('body') or '')[:MAX_BODY_CHARS]}
"""
    result = request_json(
        "https://api.anthropic.com/v1/messages",
        headers={
            "x-api-key": api_key,
            "anthropic-version": "2023-06-01",
            "content-type": "application/json",
        },
        payload={
            "model": os.getenv("CLAUDE_MODEL", "claude-3-7-sonnet-latest"),
            "max_tokens": 1800,
            "messages": [{"role": "user", "content": prompt}],
        },
    )
    return "\n".join(block.get("text", "") for block in result.get("content", []) if block.get("type") == "text")


def ask_openai(issue: dict, claude_report: str, api_key: str) -> str:
    prompt = f"""You are ChatGPT, the independent architecture and safety reviewer for Spookify.
Review Claude's report critically. Do not claim access to source files or logs not supplied.
Identify unsupported assumptions, missing evidence, safety risks, and the next best action.
Do not authorize code changes or merging. Separate blocking concerns from suggestions.

Issue #{issue['number']}: {issue['title']}
Issue body:
{(issue.get('body') or '')[:MAX_BODY_CHARS]}

Claude investigation:
{claude_report[:16000]}
"""
    result = request_json(
        "https://api.openai.com/v1/responses",
        headers={
            "Authorization": f"Bearer {api_key}",
            "Content-Type": "application/json",
        },
        payload={
            "model": os.getenv("OPENAI_MODEL", "gpt-4.1"),
            "input": prompt,
        },
    )
    if result.get("output_text"):
        return result["output_text"]
    pieces = []
    for item in result.get("output", []):
        for content in item.get("content", []):
            if content.get("type") == "output_text":
                pieces.append(content.get("text", ""))
    return "\n".join(pieces)


def main() -> int:
    if len(sys.argv) != 2 or not sys.argv[1].isdigit():
        print("Usage: python AI_TEAM/coordinator.py <issue-number>", file=sys.stderr)
        return 2

    required = ["GITHUB_TOKEN", "ANTHROPIC_API_KEY", "OPENAI_API_KEY"]
    missing = [name for name in required if not os.getenv(name)]
    if missing:
        print("Missing required environment secrets: " + ", ".join(missing), file=sys.stderr)
        print("Add them as repository Actions secrets; never paste keys into Git.", file=sys.stderr)
        return 2

    issue = github_issue(int(sys.argv[1]), os.environ["GITHUB_TOKEN"])
    if "pull_request" in issue:
        print("This prototype accepts issues only, not pull requests.", file=sys.stderr)
        return 2

    claude_report = ask_claude(issue, os.environ["ANTHROPIC_API_KEY"])
    review = ask_openai(issue, claude_report, os.environ["OPENAI_API_KEY"])

    print("# Claude investigation\n")
    print(claude_report)
    print("\n# ChatGPT independent review\n")
    print(review)
    print("\n# Safety status\n")
    print("READ-ONLY prototype: no repository files, branches, pull requests, or merges were changed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
