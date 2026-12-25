# T42 Release build

Status: blocked
Depends on: T40, T41
Read: PLAN sections 1, 2

## Do

Starts as `blocked`: the crash log design is agreed with the owner first.

version number, icon written by `tools/gen_icon.py` (standard library only), crash log, `THIRD_PARTY.md`, player `README.md`, tagged Windows zip and macOS app zip from CI. Code signing costs money, so the macOS app is ad-hoc signed and not notarized, and the Windows exe is unsigned; the player `README.md` explains how to open them.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] tagging a commit produces both zips.
  - Command: _todo_
- [ ] [manual] Every dependency and font licence is listed.
  - Command: _todo_

## Results

_commands run, output summary, commit_
