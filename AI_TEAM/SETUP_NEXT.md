# Next setup steps — API keys not yet available

The collaboration branch and protocol exist. The read-only coordinator prototype and manual workflow are now prepared, but the workflow cannot run until API secrets are configured.

## 1. Create API access

Open the official developer platforms:
- OpenAI API: https://platform.openai.com/api-keys
- Anthropic Console: https://console.anthropic.com/

Create API keys only if you are comfortable with separate API billing. ChatGPT and Claude consumer subscriptions do not automatically pay for API usage.

## 2. Add keys privately

In GitHub:
1. Open Settings → Secrets and variables → Actions.
2. Add `ANTHROPIC_API_KEY`.
3. Add `OPENAI_API_KEY`.
4. Never commit key values or paste them into `AI_TEAM/SECRETS.md`.

GitHub provides `GITHUB_TOKEN` to the workflow automatically.

## 3. Run the first safe test

1. Create a GitHub issue with a reproducible Spookify problem.
2. Open Actions → Spookify AI Team - Read-only Review.
3. Choose Run workflow and enter the issue number.
4. Inspect the run log for Claude's investigation and ChatGPT's review.

## 4. Current limitations

This prototype is deliberately read-only. It does not fetch source files, debate in multiple rounds, edit firmware, create branches, or open pull requests. It only passes the issue text from Claude to ChatGPT and prints both responses in the workflow log.

Before enabling code-writing automation, add source-file retrieval, bounded review rounds, patch isolation, test execution, artifact retention, PR creation against `chatgpt`, and human approval. Never grant write access to `main`.
