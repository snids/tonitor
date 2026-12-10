# Tonitor (Android port)

Work on `main`: commit and push there, no other branches (the user pulls `main` into Android Studio).

Check NOTES.md for open work (Bugs and Ideas). When something is fixed, move it to the Done section of NOTES.md.

- `firmware/` is the FM-1 firmware (upstream: nzimas/tonitor). Changes there must leave the FM-1 build as it was:
  use hooks that default to the old behaviour (as `NLAYER`, `NVOICE`, `RING_ACQUIRE`, `EV_LOCK` do).
- `firmware/port/` is the engines as a C library for the app (`tonitor_core.h` is its interface).
- `android/` is the Android Studio project (see `android/README.md`). It is built and run in Android Studio on the
  tablet (Galaxy Tab, 1920 x 1200, landscape only); the user reports build errors and test results.
- Tests: `tests/run_tests.sh` (firmware and port), or the port alone: `tests/port/tn_cli.c` (`check`, `threads`).
  After changing `tools/gen_*.py`, run `tools/port_gen.sh` (the app uses the tables in `firmware/port/gen`).
