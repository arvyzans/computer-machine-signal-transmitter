# Security assessment and reporting

See [policy](SECURITY_POLICY.md) and [feasibility results](docs/FEASIBILITY.md). Report suspected problems privately to the project owner. Include the version, OS, expected and observed behavior and a minimal synthetic example. Omit database files, addresses, credentials, personal logs and recordings. No public disclosure contact or response SLA has been established.

The security boundary is the macOS account. The local grant is a preference, not an identity check. Same-account programs can read or modify data. Existing grants do not imply router, discovery or recording permission. The new probe checks owner, mode, link count, schema and SQLite integrity, opens the database read-only and checks consent between samples. It can create a local radio lock. File permissions do not provide encryption or authenticity. SQLite quick_check does not verify application code.

Legacy monitor and doctor paths may log diagnostics and apply retention. The original live doctor displays addresses. Session and event summaries can persist with raw recording off. Fine-grained legacy grants, complete deletion controls, encrypted backup, resource limits for hostile imports, ACL review and race testing remain open. The default backup target is now Application Support. Older ignored workspace snapshots were left intact. Do not upload or distribute working directories.

Binary release is blocked pending dependency review, corresponding source verification, signing and notarization review, hardware testing, long-run and concurrent revocation testing. Passing tests are not a security certification.

## Desktop development build

The dashboard shares the core with the terminal. Opening it initializes local storage and can apply retention. It starts no network measurement until a source is explicitly started. Traffic acquisition and optional persistence require separate interactive confirmation. Traffic and topology exports can disclose addresses and observation times. A supplied topology dataset is untrusted and does not authorize a network operation. Use separate macOS accounts for user isolation.

The development dashboard uses local alpha Qt frameworks and platform plugins. Use trusted, access-controlled framework and plugin directories. No Qt networking, web browser, script engine or WebSocket service was added. This review does not certify the development framework, Qt plugins or OS libraries. The standalone terminal package contains no Qt binaries. Previous installer archives may still include user-supplied artwork.
