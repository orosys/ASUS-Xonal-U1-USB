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

The standard dial installers register automatic startup for the current user.
They leave the operating system's audio driver in place and run without
administrator privileges. The macOS LaunchAgent restarts on disconnect.
Windows uses a background tray process that waits for reconnect.

The separate macOS 0.0.3 `Install-Mic.command` requires administrator
authentication to install a system-wide, ad-hoc signed AudioServerPlugIn at
`/Library/Audio/Plug-Ins/HAL/XonarU1Mic.driver`. Restarting Core Audio interrupts
playback and calls and requires a separate confirmation. The plug-in provides
an input and a hidden audio feed. The feed is an audio endpoint and should not
be considered a private or authenticated channel between applications.

The per-user `local.xonar-u1.mic` LaunchAgent starts on login and needs macOS
microphone permission. It reads the U1 when the virtual input is in use and
unmuted, processes samples in memory and sends them to the virtual input.
The service logs status, never audio, and does not send samples over a network.
Applications using this input control what they do with the signal.
Hardware boost also affects the original U1 input. `Uninstall-Mic.command`
removes the per-user service and offers separate choices to turn off boost
and remove the shared plug-in. Removing the plug-in affects all users.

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
