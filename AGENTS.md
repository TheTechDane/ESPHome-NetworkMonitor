# Project Rules (`ESPHome-NetworkMonitor`)

## Versioning Policy
- Track firmware/project versions in `VERSION.md` (and `esphome/wan-monitor.yaml` `project.version`).
- **Only increment the subversion** (`1.01` → `1.02` → `1.03` → `1.04`) unless the user explicitly instructs a major version change.
- **Never bump automatically** on small edits — always ask the user before incrementing the subversion.
- The `enclosure/` subproject is versioned independently in `enclosure/VERSION.md` (see `enclosure/AGENTS.md`).

## Git & Push Policy
- Never run `git commit` or `git push` on the user's behalf unless explicitly instructed and approved; prepare everything cleanly on disk and provide the commands.

## Mandatory Pre-Commit Privacy & Security Audit
Every time changes are prepared for a commit/push, run a privacy & security audit across all files to be committed and report the result before the user pushes:
1. **Secrets & Credentials:** Verify zero real Wi-Fi SSIDs, Wi-Fi passwords, BSSIDs, API keys, OTA passwords, tokens, or `secrets.yaml` files are staged/tracked.
2. **Network & Personal Info:** Verify zero real private/public IP addresses, MAC addresses, hostnames, emails, or personal Windows usernames/paths (e.g., `C:\Users\<user>`) appear in text, YAML, code, or screenshots.
3. **Images & Metadata:** Confirm `docs/images/originals/` is gitignored and that optimized images in `docs/images/` have phone EXIF/GPS metadata stripped (via `scripts/optimize-images.ps1`).
