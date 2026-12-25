# T42 Release build

Status: blocked
Depends on: T40, T41
Read: PLAN sections 1, 2, 10

## Do

Starts as `blocked`: the owner first agrees the crash log design, the version scheme, the macOS architecture and the place where the zips are published.

version number, icon written by `tools/gen_icon.py` (standard library only), crash log, `THIRD_PARTY.md`, player `README.md`, tagged Windows zip and macOS app zip from CI. Code signing costs money, so the macOS app is ad-hoc signed and not notarized, and the Windows exe is unsigned; the player `README.md` explains how to open them.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] tagging a commit produces both zips.
  - Command: push a test tag after the owner confirms, then `gh release view`.
  - Pass: the release holds two zips.
- [ ] [manual] Every dependency and font licence is listed.
  - Command: compare the `FetchContent_Declare` names in the CMake files with `THIRD_PARTY.md`.
  - Pass: every name, glad and the font are listed.

## Results

_commands run, output summary, commit_
