# Security and distribution status

v0.0.1 is experimental. Windows binaries are cross-built. On 2026-10-19 the user
reported that all existing features work on their Windows 11 PC with this device.
This is not validation of every Windows build or both CPU architectures. The
`RELEASE_NOTES.md` records both the initial scope and this later user report.

macOS packages are not Developer ID signed or notarized. Windows executables are
not code signed. The installers do not disable Gatekeeper, SmartScreen, Smart App
Control, driver signature enforcement or SIP. Windows installation invokes
PowerShell with a process-local `ExecutionPolicy Bypass` for the supplied local
installer script; it does not change the machine or user's persistent policy.

Installers register automatic startup for the current user. They do not replace
the operating system's audio driver or request administrator privileges. The
macOS LaunchAgent restarts on disconnect; Windows uses a background tray process
that waits for reconnect. Startup begins after user login, not before it.

Use `SHA256SUMS.txt` from the matching release to check package integrity. A
checksum is not a publisher signature and cannot establish authenticity if both
the package and checksum are replaced by an attacker.

Do not include tokens, private keys, personal email addresses, USB serial numbers,
or unredacted system diagnostics in public issues or contributions. Commit using
your GitHub noreply email when privacy is desired. Rewriting Git history removes
data from the maintained branch, but cannot retract existing clones, forks or
server caches.

For a suspected vulnerability, use GitHub private vulnerability reporting if the
repository offers it; otherwise contact the repository owner privately before
publishing reproduction details. Do not post credentials or exploit payloads in
a public issue.
