# Code signing policy

LTAKey releases are **not signed yet**. We intend to apply to SignPath Foundation. This page describes how releases
will be signed if the project is accepted, and it will be updated when that happens.

Bản phát hành của LTAKey hiện **chưa có chữ ký số**. Trang này mô tả cách ký nếu dự án được SignPath Foundation chấp nhận.

## How releases are made

- Every release is built from this repository by GitHub Actions (`.github/workflows/build.yml`), which also runs all tests.
- Only files built from this repository are to be signed: `LTAKey.exe`, `LTAKeyIme64.dll`, `LTAKeyIme32.dll` and the installer.
- Each signing request is to be approved by hand by an approver listed below.
- `SHA256SUMS.txt` in each release lists the SHA-256 of the files.

## Roles

- Committers and reviewers: LTA, the owner of this repository
- Approvers: LTA, the owner of this repository

Changes proposed by anyone else are reviewed by a committer before they are merged.

## Privacy policy

This program will not transfer any information to other networked systems unless specifically requested by the user or
the person installing or operating it.

LTAKey has to see key presses to turn them into Vietnamese letters. It keeps only the text being typed, in memory, and
does not write key presses to disk. Settings, macros and app rules are stored next to `LTAKey.exe`. When the Windows IME
mechanism is installed, a copy of the current settings, macros and key map is kept in `HKCU\Software\LTAKeyIme`.

## Changes to the system

- The installer works per user and lists its options: start with Windows, desktop icon, Windows IME.
- Installing the Windows IME needs administrator approval and copies DLLs to `Program Files\LTAKey`.
- Uninstall from Windows Settings > Apps. The portable version has no uninstaller: remove the IME in
  LTAKey (Hệ thống > Gỡ) before deleting the folder.

## Reporting a problem

Open an issue in this repository.
