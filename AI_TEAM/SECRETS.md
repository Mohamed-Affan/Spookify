# Secure Setup Checklist

Do not paste secret values into GitHub files, issues, commits, or chat logs.

## Required GitHub Actions secrets

- [ ] `ANTHROPIC_API_KEY` — create an Anthropic API key with appropriate billing and access.
- [ ] `OPENAI_API_KEY` — create an OpenAI API key with appropriate billing and access.

## Repository settings

1. Open the repository Settings → Secrets and variables → Actions.
2. Add the two secrets above.
3. Keep workflow permissions least-privilege.
4. Do not enable automatic merging.
5. Keep the default protected branch and all human approval requirements intact.

## Important

The API keys are separate from Claude Pro / ChatGPT Go or other consumer subscriptions. Consumer chat subscriptions do not automatically provide API credits.

The initial workspace is documentation only. Do not enable a workflow that can modify code until its coordinator implementation, permissions, prompt boundaries, retry limits, and pull-request behaviour have been reviewed.
