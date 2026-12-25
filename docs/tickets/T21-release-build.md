# T21 Release build

Status: todo
Depends on: T19, T20
Read: PLAN sections 1, 2

## Do

version number, icon written by `tools/gen_icon.py` (standard library only), crash log (its design is agreed with the owner when the ticket starts), `THIRD_PARTY.md`, player `README.md`, tagged Windows zip and macOS app zip from CI. Code signing costs money, so the macOS app is ad-hoc signed and not notarized, and the Windows exe is unsigned; the player `README.md` explains how to open them.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

Folder: tests/acceptance/T21-release-build/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] tagging a commit produces both zips
  - Command: _todo_
- [ ] every dependency and font licence is listed
  - Command: _todo_
- [ ] OWNER CHECK: the zip runs on a Windows PC with no developer tools.

## Results

_commands run, output summary, commit_
