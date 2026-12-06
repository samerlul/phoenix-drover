# Phoenix Drover

A simple voice connection helper for Discord Phoenix, with optional Sunbird support.

## Download

- [Windows x64 installer](https://github.com/samerlul/phoenix-drover/raw/refs/heads/main/downloads/DroverPhoenix-Setup-0.1.0-x64.exe)
- [Source ZIP](https://github.com/samerlul/phoenix-drover/raw/refs/heads/main/downloads/DroverPhoenix-Source-0.1.0.zip)
- [SHA-256 checksums](downloads/DroverPhoenix-SHA256SUMS.txt)

The installer applies Direct-mode UDP discovery preparation to the native Rust client. Use the **Drover for Phoenix** shortcut after installation.

This is an independent experimental helper inspired by [Discord Drover](https://github.com/hdrover/discord-drover). It does not include the upstream Drover program, Discord, or Sunbird, and is not affiliated with those projects. HTTP/SOCKS5 proxy configuration is not implemented in this release.

## Install

1. Have a Windows x64 Phoenix build installed. For Sunbird, install a build supported by Sunbird and Sunbird itself first.
2. Run `DroverPhoenix-Setup-0.1.0-x64.exe`.
3. Select the folder containing Phoenix's `Discord.exe` or `DiscordDevelopment.exe`.
4. Enable Sunbird integration if wanted. This requires its standard `%LOCALAPPDATA%\DiscordPhoenix\app` location.
5. Open **Drover for Phoenix** from the desktop or Start menu.

The helper installs per user in `%LOCALAPPDATA%\DroverPhoenix`; administrator access is not requested. It does not change Discord binaries, the Discord profile, firewall settings, or system proxies. A small background launcher monitors only the selected executable path and loads the voice bridge into matching Phoenix processes. It exits after Phoenix has been closed for 15 seconds. No automatic Windows startup is installed.

The bundle contains newly generated random UDP padding, followed by the short Direct-mode discovery prefix. It never includes a packet captured from a user's session. Different networks can behave differently; a successful local test does not guarantee connectivity on every network or Phoenix build. Binaries are unsigned.

## Remove or update

Close Phoenix before updating or uninstalling, because its running process holds the bridge DLL open. Uninstall **Drover for Phoenix** through Windows Installed Apps or its `Uninstall.exe`. Only the helper's named files, shortcuts, and registry entries are removed. Discord, Sunbird, and their account data remain installed.

## Privacy

No API key, Discord token, password, account export, browser cookie, or captured voice data is required or bundled. No telemetry or update service is included. The bridge sends the UDP discovery prefix to the same destination as Phoenix's own discovery packet. Local diagnostic logs contain event names, process IDs, and error codes, not packet payloads or Discord conversations. The local `settings.ini` stores the selected installation folder and the Sunbird option; do not upload that local configuration or logs when publishing the source.

## Build

Requirements: Windows x64, PowerShell, MinGW-w64 GCC (with `windres`), and NSIS 3.

```powershell
.\scripts\build.ps1 -GccDirectory 'C:\tools\mingw64\bin' -NsisPath 'C:\Program Files (x86)\NSIS\makensis.exe'
.\scripts\test.ps1 -GccDirectory 'C:\tools\mingw64\bin'
```

If these tools are on `PATH`, omit their parameters. Upload the setup executable and `SHA256SUMS.txt` from `dist` as GitHub release assets. Commit source files, not `build`, `dist`, `settings.ini`, or diagnostic logs. The build creates fresh random padding, so release hashes change between builds.

For unattended setup, `/S /PHOENIX="C:\path\to\Phoenix" /SUNBIRD=0` selects a native client without Sunbird; `/D=...` optionally chooses the helper installation folder and must be last. `DroverPhoenix.exe --check` validates local configuration, `--once` attaches without remaining in the background, and `--stop` stops its monitor. These commands never close Phoenix or unload a DLL from a running call.

## Validation

The original local bridge restored voice connectivity in a user test. This distributable is separately tested with loopback UDP, native test fixtures, configuration checks, and temporary install/uninstall checks. Compatibility with every Phoenix or Sunbird update is not guaranteed.

License: MIT for this helper's original code. Third-party projects retain their own licenses.
