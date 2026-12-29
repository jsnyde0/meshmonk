# Agent Instructions

This project uses **bd** (beads) for issue tracking. Run `bd prime` for full workflow context.

## Quick Reference

```bash
bd ready              # Find available work
bd show <id>          # View issue details
bd update <id> --claim  # Claim work atomically
bd close <id>         # Complete work
bd dolt push          # Push beads data to remote
```

## Non-Interactive Shell Commands

**ALWAYS use non-interactive flags** with file operations to avoid hanging on confirmation prompts.

Shell commands like `cp`, `mv`, and `rm` may be aliased to include `-i` (interactive) mode on some systems, causing the agent to hang indefinitely waiting for y/n input.

**Use these forms instead:**
```bash
# Force overwrite without prompting
cp -f source dest           # NOT: cp source dest
mv -f source dest           # NOT: mv source dest
rm -f file                  # NOT: rm file

# For recursive operations
rm -rf directory            # NOT: rm -r directory
cp -rf source dest          # NOT: cp -r source dest
```

**Other commands that may prompt:**
- `scp` - use `-o BatchMode=yes` for non-interactive
- `ssh` - use `-o BatchMode=yes` to fail instead of prompting
- `apt-get` - use `-y` flag
- `brew` - use `HOMEBREW_NO_AUTO_UPDATE=1` env var

<!-- BEGIN BEADS INTEGRATION v:1 profile:minimal hash:ca08a54f -->
## Beads Issue Tracker

This project uses **bd (beads)** for issue tracking. Run `bd prime` to see full workflow context and commands.

### Quick Reference

```bash
bd ready              # Find available work
bd show <id>          # View issue details
bd update <id> --claim  # Claim work
bd close <id>         # Complete work
```

### Rules

- Use `bd` for ALL task tracking — do NOT use TodoWrite, TaskCreate, or markdown TODO lists
- Run `bd prime` for detailed command reference and session close protocol
- Use `bd remember` for persistent knowledge — do NOT use MEMORY.md files

<!-- END BEADS INTEGRATION -->

## Build & Test

Verification inventory, rungs and fit profiles: `.claude/verification.md`. Gate command (needs `uv sync --extra dev --extra io` once):

```bash
uv run pytest tests/ -q --ignore=tests/test_golden.py && uv run pytest tests/test_golden.py -v -m "not advisory"
```

## Publishing pushes

A push to `main` publishes: CI's `deploy-docs` job (`.github/workflows/ci.yml`) deploys the docs site to GitHub Pages. A `v*` tag push runs `release.yml`. Both need the human's explicit ask. Pushes to other branches run CI, plus the benchmark gate when they touch compiled code or benchmarks.

## CI check before closing a bead

CI on main was once red for seven months while beads closed on local gates alone. Main has no branch protection, so this check is the guardrail (human ruling 2026-12-29). The seat that stamps and closes a bead runs:

```bash
gh run list -w CI -b main -L 1      # latest CI run on main
gh run list --commit <sha>          # for a bead that changed code: every run at its final commit
```

- **Latest CI run on main is `success`:** go on.
- **Still running:** wait for it.
- **Red:** do not close. If the bead caused it, fix it. If not, check that an open bead covers the failure (file one if none does), name that bead in the stamp's notes, then close.
- **A bead that changed code** also needs every run at its final commit green. All jobs in the `CI` workflow count; there is no optional one.

Failures between closes reach the human by GitHub's failed-workflow email, which is a setting on their account. If main goes red unnoticed again, revisit branch protection.
