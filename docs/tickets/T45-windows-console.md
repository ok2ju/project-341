# T45 Windows console window

Status: todo
Depends on: T42
Read: PLAN sections 1, 2, 11

## Do

On Windows the game is a console program (`add_executable` in `src/CMakeLists.txt` has no `WIN32`). So a start by double click opens a console window beside the game window. The owner asked for this ticket at the review of 2026-12-31 (decision 668).

A release build on Windows opens no console window of its own. A start from a terminal still prints there, and so does a start with the output in a pipe or a file, as `ctest` and `> file` do: the line of `--version`, the report of `--headless`, the report of `--benchmark`, the `[error]` line of a wrong command line, and the `[crash]` block on stderr. The exit codes stay as they are. macOS does not change.

## Do not

Do not add a dependency. Do not change what the program prints, or the debug build.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] The Windows exe of a release build is a program of the GUI subsystem.
  - Command: `llvm-objdump -p project341.exe | grep -i subsystem`, on the exe of the Windows zip of the CI run.
  - Pass: the line names the Windows GUI subsystem.
- [ ] [manual] The tests that read the output of the game still pass on Windows.
  - Command: `gh pr checks`, for the jobs `windows-debug` and `windows-release`.
  - Pass: both jobs are green, with the same number of tests as before the change.

OWNER: on the Windows PC, start `project341.exe` of the new zip by double click: no console window opens. Then, in a Command Prompt in that folder, `project341.exe --version` prints `Project 341` and the version, and `project341.exe --benchmark frames.csv` prints its 9 lines.

## Results

_commands run, output summary, commit_
