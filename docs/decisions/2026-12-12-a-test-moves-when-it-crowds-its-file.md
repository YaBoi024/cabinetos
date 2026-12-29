# A test moves to a file of its own when it crowds its feature's file

- **Decided:** A feature's self-test lives in the feature's own file until it gets in the way of reading the feature, then moves to `<feature>_test.cpp`; a test that sits away from what it checks moves too. A test at about half its file stays. A test that would need the feature's private parts opened up in a header to move, or that only works inside another test's scratch folder, stays where it is.
- **Date:** 2026-12-12
- **Why:** A file is what a person opens to learn one thing (a-files-length-is-not-the-test). Checks beside the code they check help until they outgrow it; then they are what a reader scrolls past. Size only says where to look. Moving a test that reaches private names would widen what other files can touch, which costs more than the scrolling.
- **Numbers:** none; MMagTech left the call to the session after the drift check of the files that grew since the restructure (#398).
- **Replaces:** none.
