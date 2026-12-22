# A file's length is not the test

- **Decided:** Whether a file is right is whether everything in it belongs to one job. A line count is at most a sign to look. No new line-count threshold is added, and `ci/check-long-files.sh` stays as it is.
- **Date:** 2026-11-15
- **Why:** The aim is code outside contributors can find their way around. Splitting a file to meet a number scatters one job without making it easier to read.
- **Numbers:** none.
- **Replaces:** none.
