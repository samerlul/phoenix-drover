# Phoenix Drover

A simple voice connection helper for Discord Phoenix, with Sunbird included in setup.

## Published release v0.1.3

- [Windows x64 installer](https://github.com/samerlul/phoenix-drover/releases/download/v0.1.3/DroverPhoenix-Setup-0.1.3-x64.exe)
- [Source ZIP](https://github.com/samerlul/phoenix-drover/releases/download/v0.1.3/DroverPhoenix-Source-0.1.3.zip)
- [SHA-256 checksums](https://github.com/samerlul/phoenix-drover/releases/download/v0.1.3/DroverPhoenix-SHA256SUMS-0.1.3.txt)

This is an independent experimental helper inspired by [Discord Drover](https://github.com/hdrover/discord-drover). It includes an unmodified, separately licensed [Sunbird](https://github.com/sunbird-tools/sunbird) launcher and runtime. Discord and the upstream Drover program are not included. HTTP/SOCKS5 proxy configuration is not implemented in this release.

## Install

1. Run `DroverPhoenix-Setup-0.1.3-x64.exe` for this build.
2. Leave automatic Phoenix setup and Sunbird selected. Missing Phoenix is downloaded (about 261 MB), verified with a pinned SHA-256 hash, and installed in its standard AppData folder. Internet is required.
3. Open **Drover for Phoenix** from the desktop or Start menu.

An existing compatible Phoenix installation is reused without replacing its executable. Automatic setup uses the Windows x64 build listed by [Sunbird](https://sunbird.tools/), downloaded from the mirror recorded in `vendor/phoenix.json`. Downloads with the wrong size or hash are rejected. To select a custom existing native Phoenix folder, turn off automatic setup and Sunbird first. Phoenix is downloaded during setup rather than embedded in the installer.

The helper installs per user in `%LOCALAPPDATA%\DroverPhoenix`; administrator access is not requested. When selected, the bundled Sunbird files are preinstalled to `%LOCALAPPDATA%\Sunbird`, without running them during setup. An existing Sunbird executable and all existing settings are preserved. Its first launch may download official updates or plugins according to Sunbird's own settings.

The helper does not change Discord binaries, its profile, firewall settings, or system proxies. A small background launcher monitors only the selected executable path and loads the voice bridge into matching Phoenix processes. It exits after Phoenix has been closed for 15 seconds. Setup does not add a Windows startup entry.

The bundle contains newly generated random UDP padding, followed by the short Direct-mode discovery prefix. It never includes a packet captured from a user's session. Different networks can behave differently; a successful local test does not guarantee connectivity on every network or Phoenix build. Binaries are unsigned.

## Remove or update

Close Phoenix before updating or uninstalling, because its running process holds the bridge DLL open. Uninstall **Drover for Phoenix** through Windows Installed Apps or its `Uninstall.exe`. Only the helper's named files, shortcuts, and registry entries are removed. Discord, Sunbird, and their account data remain installed. Sunbird is a separate component and can be removed separately using its own uninstallation instructions.

## Privacy

No API key, Discord token, password, account export, browser cookie, or captured voice data is required by setup or included in the bundle. Phoenix Drover has no telemetry or updater; bundled Sunbird uses its own official update and plugin services. The bridge sends the UDP discovery prefix to the same destination as Phoenix's own discovery packet. Its local diagnostic logs contain event names, process IDs, and error codes, not packet payloads or conversations. Local `settings.ini` stores the selected folder and Sunbird option; do not upload that configuration or logs.

## Build

Requirements: Windows x64, PowerShell, `tar.exe`, MinGW-w64 GCC (with `windres`), and NSIS 3.

```powershell
.\scripts\build.ps1 -GccDirectory 'C:\tools\mingw64\bin' -NsisPath 'C:\Program Files (x86)\NSIS\makensis.exe'
.\scripts\test.ps1 -GccDirectory 'C:\tools\mingw64\bin'
.\scripts\package.ps1
```

If these tools are on `PATH`, omit their parameters. The build verifies the SHA-256 of the official Sunbird launcher and versioned release archive, extracts the Windows x64 runtime, and verifies the runtime's own SHA-256. The release URLs and hashes are pinned in `vendor/sunbird.json`. Upload the three versioned files from `dist` as release assets. Commit source files, not `build`, `dist`, `settings.ini`, or logs. Fresh random padding means hashes change between builds.

For unattended setup, `/S` uses automatic Phoenix setup with Sunbird. `/S /PHOENIX="C:\path\to\Phoenix" /SUNBIRD=0` selects an existing native client without Sunbird; `/D=...` optionally chooses the helper installation folder and must be last. `DroverPhoenix.exe --check` validates local configuration, `--once` attaches without remaining in the background, and `--stop` stops its monitor. These monitor commands never close Phoenix or unload a DLL from a running call. Fresh automatic installation closes only a new client started by the prerequisite installer before Sunbird is used.

## Validation

The original local bridge restored voice connectivity in a user test. This distributable is separately tested with loopback UDP, native test fixtures, configuration checks, and temporary install/uninstall checks. Compatibility with every Phoenix or Sunbird update is not guaranteed.

License: MIT for this helper's original code. Third-party projects retain their own licenses.

Bundled Sunbird: launcher v0.8.2, runtime 2026.12.12.2131-2282a20fd, licensed under EUPL-1.2. See `vendor/LICENSE-Sunbird.txt` and `vendor/sunbird.json` for the license, original download URLs, hashes, and corresponding source repository. The installer also places Sunbird's license and source notice beside its executable. Sunbird is distributed unmodified and is not covered by this helper's MIT license.
