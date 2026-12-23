# Sessions read by job, and look-up lists live in docs/reference/

- **Decided:** A session reads the every-session list and what CLAUDE.md's "Read first" names for its job, instead of CONTRIBUTING.md, docs/ARCHITECTURE.md, docs/WORKING.md and docs/NEXT-SESSION.md whole. Long lists that are looked up and never read through live in docs/reference/; the first two are what leans on other projects and the self-test flags. The file-by-file list stays in docs/ARCHITECTURE.md.
- **Date:** 2026-12-08
- **Why:** The whole list cost about 110,000 tokens before any work, and an emulator build session ran out of room within two minutes. Most of it was look-up lists no job reads through. The file-by-file list stays where it is because every new file changes it, and one place to update is safer than two.
- **Numbers:** #813, "Lighter reading list for sessions"; #816, "Sessions read by job, look-up lists in docs/reference/, build briefs".
- **Replaces:** none.
