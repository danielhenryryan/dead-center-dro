# Security

## Reporting a problem

Please open a GitHub issue, or use GitHub's private vulnerability reporting on
this repository if the detail should not be public.

## What is checked, and when

| Check | Tool | When |
|---|---|---|
| Secrets in files and history | gitleaks | Every push and pull request |
| Personal content (home paths, emails, serial numbers, network names) | `tools/security_check.sh` | Before every push, and in CI |
| Code scanning | CodeQL | Every push, and weekly |
| Static analysis | cppcheck | Every push |
| Memory and undefined-behavior errors | AddressSanitizer and UBSan, on the tests and a full simulator run | Every push |
| Compiler warnings | `-Wall -Wextra -Wconversion -Werror` and more on `core/` | Every build |

Dependencies are pinned: LVGL by release and checksum, the firmware's libraries
by the releases and checksums in `firmware/dependencies.lock`, GitHub Actions by commit,
the firmware's build image by checksum, gitleaks by version.

## Rules for this repository

- No passwords, keys, tokens, Wi-Fi names or personal details, in files or in
  commit history.
- Commits use a GitHub no-reply address.

## Rules for the firmware

These are design commitments for the firmware as it is written.

- **Stored data is untrusted.** Settings read from flash are checked for
  format, checksum and range, and rejected whole on any fault. (Done.)
- **Wi-Fi credentials** stay in the Wi-Fi driver's flash storage. They are
  never logged, displayed after entry, or sent anywhere. (Done.) The password
  shows while it is typed, and is cleared from the screen's memory once the
  network is joined or the operator backs out. The flash is not encrypted, so
  someone who takes the unit apart could read it. Forgetting the network erases
  the record, but flash can hold an old copy until it reuses the space.
- **The phone setup network** (planned) runs only while the setup screen is open. It will
  be protected with a password shown on the unit's screen, so the shop Wi-Fi
  password is not typed over an open network.
- **Updates** come only from this repository's releases, over HTTPS with
  certificate checking. The image is verified against a signature before it is
  used, written to the spare slot, and rolled back automatically if it does not
  start. There is no way to upload firmware through a web page.
- **Updates need a stopped spindle.** Installing is refused unless the pickup
  positively reports a stopped spindle. A missing or faulty pickup does not
  count as stopped, apart from the deliberate bench override.
- **The page the unit serves** (planned, for the speeds and feeds library) is
  reachable only on the local network, accepts only the library data, checks
  everything it is sent, and cannot change firmware or Wi-Fi settings.
- **No remote access.** The unit makes outgoing requests to GitHub for updates
  and nothing else. It sends no usage data.

## Not a safety device

Dead Center displays information only. See the note in the README.
