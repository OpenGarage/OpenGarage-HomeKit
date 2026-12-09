# Build and Contribute

**Note:** Modern AI coding agents such as **Codex** or **Claude Code** can set up the build tools, compile the firmware and make code changes for you from high-level instructions. To build manually, follow the steps below.

## Build

1. Download and unzip (or git clone) this repository.
2. Install Visual Studio Code (VS Code) and its **PlatformIO** extension.
3. In VS Code, open the `firmware` folder. PlatformIO reads `platformio.ini`, which pins the platform and libraries.
4. Click **PlatformIO: Build** (✓) in the status bar. The default `experimental` target is the release firmware.

The image is `firmware/.pio/build/experimental/firmware.bin`. Install it through [Firmware Updates](recovery.md#firmware-updates). From a terminal, `pio run -d firmware` builds the same image.

No secrets file is needed. Each controller generates its own Apple pairing code on first use, and the device key is chosen during setup.

## Making Changes

- The homepage is `prototype/settings.html`. It is embedded automatically at build time; rebuild after editing it.
- Keep the dependency pins. Build hooks patch the pinned libraries and fail the build if the pinned source changes.
- Release images come only from the `experimental` target. The other targets are bench prototypes that need private files not in this repository.

## Third-Party Components

See [third-party components](../VENDOR.md) for dependency revisions and notices. A binary release must include the notices and the corresponding source for the exact image.

## Contributing

Report bugs and working configurations as GitHub issues; see [Feedback](known-issues.md#feedback). For code changes, describe how you tested on hardware.
