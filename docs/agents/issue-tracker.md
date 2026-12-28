# GitHub Issues

Use `gh` from this clone for issues and specs. Before creating the first
issue in a session, verify `gh repo view --json nameWithOwner` returns
`abbecool/Spelmotor`. Ask before filing elsewhere.

- Publish with `gh issue create --title "..." --body-file <file>`.
- Fetch with `gh issue view <n> --json number,title,body,labels,comments`.
- List with `gh issue list --state open` and optional `--label` filters.
- Use `gh issue edit <n>` with `--add-label` or `--remove-label`.
- Link children with `gh issue edit <parent> --add-sub-issue <child>`.
- Record blockers with `gh issue edit <child> --add-blocked-by <blocker>`.
  If unavailable, write `Part of #<parent>` or `Blocked by: #<n>` at the
  top of the child issue. Work can start when all blockers are closed.
- Explain closure with `gh issue comment <n> --body "..."` before
  running `gh issue close <n>`.

**PRs as a request surface: no.**
