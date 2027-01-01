# CMST Git workflow

For every completed CMST update, automatically commit locally and publish the verified changes to `arvyzans/computer-machine-signal-transmitter` on GitHub unless the user requests otherwise. The owner has authorized this ongoing workflow.

- Confirm the repository root is this CMST directory. Check the working tree before editing and preserve unrelated changes, including staged work.
- Run relevant checks and review the diff. Commit only the update's changes with a descriptive message. Exclude secrets, personal data, recordings, backups, build products and generated packages.
- Verify the commit and report its short hash and test results. If committing is blocked, report the blocker and leave the changes intact.
- Check the GitHub main branch before publishing. Preserve remote changes and use a fast-forward update only. Never force-push. If histories differ, apply only the reviewed changes on top of the remote head and verify the resulting files. Stop and report any unresolved conflict.
- Run `./tools/cmst-git status -sb` first and use that wrapper for repository operations. In this managed workspace it selects the preserved development history outside build directories. Fresh clones use ordinary Git. Keep any earlier local histories private. Publish only reviewed snapshots on top of the GitHub branch when local history contains retired artwork.
- Verify the GitHub branch after publishing and report the commit link. If publication fails, retain the local commit and report the unsynced changes.

## Engineering policy

Observe. Analyze. Visualize. Protect. Never Interfere.

Follow SECURITY_POLICY.md. Inspect first, preserve a recoverable checkpoint and use a feature branch. Work on one phase at a time. Never fabricate measurements or relationships. Preserve read-only behavior and explicit consent. Keep the terminal numeric. Do not add communication services, honeypots or unverified motion detection. Check exact dependency versions, licenses and security before integration. Document unresolved limitations and retain all required notices. Never publish, rewrite history or remove user data without authorization.
