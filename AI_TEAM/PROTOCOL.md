# AI Team Collaboration Protocol

## 1. Required message format

Every agent message must contain:

- **Role:** ChatGPT, Claude, or Coordinator
- **Issue:** GitHub issue number and title
- **Repository state:** branch and commit SHA inspected
- **Evidence:** file paths, line ranges, logs, test output, or reproducible observations
- **Finding:** fact separated from hypothesis
- **Proposal:** smallest safe next action
- **Risks:** regressions, hardware dependencies, and unknowns
- **Status:** INVESTIGATING, NEEDS_EVIDENCE, READY_FOR_REVIEW, CHANGES_REQUESTED, BLOCKED, or COMPLETE

No agent may state a hypothesis as a confirmed root cause.

## 2. Investigation and debate

1. Claude inspects the current source and issue evidence before editing.
2. Claude submits findings and a patch proposal.
3. ChatGPT reviews independently against the source, evidence, scope, and acceptance criteria.
4. If ChatGPT requests changes, it must cite a concrete concern and desired evidence.
5. Claude responds with evidence or a revised patch.
6. Maximum three review rounds. If unresolved, mark BLOCKED and ask the human owner.

## 3. Implementation rules

- Work only on an issue-specific branch based on `chatgpt`.
- Do not modify unrelated files.
- Do not change hardware pin mappings, sensor calibration defaults, display rotation, or other hardware-sensitive behaviour without explicit issue scope and evidence.
- Keep generated assets and large binaries out of the patch unless required.
- Never commit secrets, credentials, personal data, or local environment files.
- Preserve `PROBLEM.md` history.

## 4. Review gates

A change can be marked READY_FOR_HUMAN only when:

- Acceptance criteria are addressed.
- Diff is limited to the issue.
- Relevant automated checks have actually run.
- Test output and commit SHA are recorded.
- ChatGPT review has no unresolved blocking findings.
- Known limitations and required physical tests are listed.

A pull request is not permission to merge. The human owner must approve and merge it.

## 5. Git safety

Allowed targets:
- Base branch for feature work: `chatgpt`
- Agent work branches: `ai/<issue-number>-<short-slug>`
- Collaboration documentation branch: `ai-collaboration`

Forbidden:
- Any write, commit, push, or merge to `main`.
- Automatic merge or auto-approval.
- Force-push to shared branches.

## 6. Hardware verification

For ESP32, TFT, MPU6050, DHT11, APDS-9960, and touch behaviour, software checks are not hardware validation. Mark physical tests as PENDING until a person runs them on the actual device and records observations.
