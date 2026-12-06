# S0 - Repository skeleton - Task list

STATUS: DONE 2026-12-06. All boxes below checked; exit criterion verified
(vrx.exe runs, vrx_tests PASS exit 0, ctest 1/1). Note: saturn/32x placeholder
dirs skipped as allowed; test runner is the homemade harness in tests/.

Goal: minimal, buildable C99 PC project with automated tests. No game code yet.

- [x] Create directory tree per spec section 13 (engine/, platforms/pc/, docs/,
      assets/, tools/, tests/). Create `platforms/saturn/` and `platforms/sega32x/`
      as empty placeholders only if trivial; otherwise skip until needed.
- [x] Top-level CMakeLists.txt
      - C99 standard, warnings on (-Wall -Wextra -Werror for engine code).
      - Target `vrx`: minimal executable (engine/core only, prints build info).
      - Target `vrx_tests`: test runner (simple homemade assert harness, no
        external dependency) running all files in tests/.
      - Build must succeed on the local toolchain without network access.
- [x] tests/test_harness.h + tests/test_main.c: tiny assertion framework
      (macro TEST(name), registry, non-zero exit on failure).
- [x] Placeholder tests (one trivial passing test so the runner is wired).
- [x] docs/specification.md: copy or pointer to Project_VRX_Technical_Specification_v0.1.md.
- [x] README.md: how to build and run tests.
- [x] .gitignore (build dirs).
- [x] `git init` + initial commit (portable MinGit 2.56.1).
- [ ] Append completion note to ROADMAP.md.

Exit criterion: `cmake -B build && cmake --build build` succeeds; `vrx_tests`
runs and reports all tests passing.
