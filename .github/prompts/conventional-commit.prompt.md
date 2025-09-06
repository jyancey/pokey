---
mode: 'agent'
description: 'Generate and validate Conventional Commit messages with optional scope, body, and breaking change footer; safely stages and commits when explicitly confirmed.'
tools: ['run_in_terminal','get_terminal_output']
---

# Conventional Commit Assistant

Quick Start:
1. Review staged changes (we will run `git diff --cached --name-status`).
2. If nothing staged, stage files first or ask for help selecting.
3. Provide commit intent; assistant proposes message.
4. Confirm before auto-running commit. (No commit executed without explicit user "confirm commit" phrase.)

## Commit Message XML Template
```xml
<commit-message>
  <type>feat|fix|docs|style|refactor|perf|test|build|ci|chore|revert</type>
  <scope>(optional-scope)</scope>
  <description>imperative,  ≤72 chars</description>
  <body>(optional: wrapped at ~72 chars per line)</body>
  <footer>(optional: BREAKING CHANGE: ..., Closes #123)</footer>
</commit-message>
```

## Validation Rules
- type: required, one of allowed
- description: required, imperative verb, no period at end
- scope: no spaces, kebab-case if used
- breaking: use `!` after type OR footer with `BREAKING CHANGE:`
- body/footer separated from header by blank line if present

## Examples
```xml
<examples>
  <example>feat(board): add incremental zobrist hashing</example>
  <example>fix(search): correct null move pruning edge case</example>
  <example>perf(eval): cache piece-square tables in L2</example>
  <example>feat!: switch time control parser (BREAKING CHANGE: CLI flag renamed)</example>
</examples>
```

## Safety Workflow
1. Show staged file list.
2. If no staged files: offer to stage (`git add <paths>`) instead of committing.
3. Echo final commit string for confirmation.
4. Only on explicit user confirmation: `git commit -m "..."` (include body via here-doc if needed).
5. Advise follow-up: push or amend.

## Output Format
Return:
```json
{
  "header": "type(scope): description",
  "body": "optional body or ''",
  "footer": "optional footer or ''",
  "command": "git commit -m 'header'" // or multi-line form
}
```

If invalid, list violations and propose corrected header.

## Reference
Spec: https://www.conventionalcommits.org/en/v1.0.0/
