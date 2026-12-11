# Contributing to uQportal

1. Fork the repository and create a branch from `main`.
2. Make your change and add or update tests.
3. Run the checks listed under "Verify" in `AGENTS.md` (at least
   `cmake --build build && ctest --test-dir build && node --test 'tests/**/*.test.mjs'`).
4. Open a pull request describing what changed and why.
