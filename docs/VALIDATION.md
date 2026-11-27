# Source package validation

The packaging pass was tested on Linux using the dependency snapshots included in the original v0.7.3 archive (GLM 1.1.0, Dear ImGui 1.92.8 WIP, GLFW 3.5.0). Their exact commit IDs are unavailable in that archive. The GitHub fork's pinned submodule revisions were not inspected.

- CMake Release headless configuration: passed.
- `StewartProps`, `StewartVehicles`, `StewartLocomotion`, `StewartNPC`: all compiled and linked successfully.
- CLI no-argument invocation: all returned a nonzero status as expected.
- Existing lip-sync regression: passed (five WAV formats, malformed WAV/TSV, timing, silence, synthetic Russian speech, JSON export).
- Project Python source syntax and JSON parsing: passed.
- Windows GUI build, MSVC, Godot import/runtime and fresh extraction from PC game archives: not tested in this packaging pass (no Windows/Godot/game files available).

Historical extraction reports and catalogs from previous development versions remain in `tests/reference/`. They are not new test results. Older notes in `docs/history/` and template documentation may refer to retired build script names, old report paths or separate asset archives. Follow the current README for build instructions.
