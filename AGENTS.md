# CMST Git workflow

Automatically create a local Git commit for each completed Codex update unless the user requests otherwise.

- Confirm the repository root is this CMST directory. Check the working tree before editing and preserve unrelated changes, including staged work.
- Run relevant checks and review the diff. Commit only the update's changes with a descriptive message. Exclude secrets, personal data, recordings, backups, build products and generated packages.
- Verify the commit and report its short hash and test results. If committing is blocked, report the blocker and leave the changes intact.
- Keep commits local unless the user explicitly requests a push.

## Engineering policy

Observe. Analyze. Visualize. Protect. Never Interfere.

Follow SECURITY_POLICY.md. Inspect first, preserve a recoverable checkpoint and use a feature branch. Work on one phase at a time. Never fabricate measurements or relationships. Preserve read-only behavior and explicit consent. Keep the terminal numeric. Do not add communication services, honeypots or unverified motion detection. Check exact dependency versions, licenses and security before integration. Document unresolved limitations and retain all required notices. Never publish, rewrite history or remove user data without authorization.
