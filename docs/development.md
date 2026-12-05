# Build and Contribute

## Build

Install [PlatformIO](https://platformio.org/), then from the repository root run:

```sh
pio run -d firmware -e experimental
```

The application image is `firmware/.pio/build/experimental/firmware.bin`; use it for uploads, not the ELF. Running `pio run` from the `firmware/` directory also selects `experimental` by default.

No secrets file is needed. Each controller generates its own Apple pairing code and setup ID on first use, and the device key is chosen during setup.

To compare a local build with a release, build the matching source with the pinned dependencies and run `sha256sum firmware/.pio/build/experimental/firmware.bin` from the repository root. Compare the result with the checksum in the release assets.

## Pinned Dependencies

- **Platform:** espressif8266 4.2.1 (Arduino core 3.1.2), 160 MHz, `eagle.flash.4m1m.ld` (4 MB flash with the stock 1 MB SPIFFS layout).
- **Libraries:** [Arduino-HomeKit-ESP8266](https://github.com/Mixiaoxiao/Arduino-HomeKit-ESP8266) and [garagelib](https://github.com/OpenGarage/garagelib) (v0.1.5), both pinned by commit in `firmware/platformio.ini`.

Don't relax the pins without rechecking the build hooks: each hook fails the build if the pinned source no longer matches the text it expects.

## Architecture

The firmware is one PlatformIO project in `firmware/`, with its main loop in `firmware/src/main.cpp` and HomeKit services defined in `firmware/src/accessory.c`. The homepage source is `prototype/settings.html`, embedded gzipped at build time.

Build hooks in `firmware/` adapt the pinned dependencies:

| Hook | Purpose |
|---|---|
| `control_hooks.py` | Routes HomeKit door, light and lock writes through OG's command guards, adds deadline checks at transmit time in garagelib, fixes HomeKit client cleanup and the notification queue, and closes sessions after slow pairing work |
| `mdns_hook.py` | Keeps the HomeKit service advertised across Wi-Fi reconnects |
| `web_parser.py` | Builds a private copy of the core web server that limits request bodies and stops a response at its first failed write |
| `embed_page.py` | Embeds the homepage |
| `guard_size.py` | Rejects images over 956 KiB and checks the pairing-sector and filesystem layout |

**Flash layout:** the application uses the stock slot (at most 956 KiB so stock's updater can stage it). Apple pairing data lives in a reserved sector at `0x1fe000`, outside the supported update staging ranges. Wi-Fi, settings, the log, the pairing code and the Security+ 2.0 identity are files in the stock SPIFFS filesystem, alongside stock's own files.

**Development targets:** `simulated_door`, `sec2_monitor`, `sec2_query`, `sec2_control`, `sec2_soak` and `sensor_page` are earlier bench prototypes kept for testing. They use USB-only layouts and private bench pairing headers that aren't in the repository. Release images come only from `experimental`.

The experimental target persists the HomeKit configuration number (`c#`) in SPIFFS. A different firmware image or a change to the advertised services advances it so controllers can refresh their accessory information. An ordinary reboot keeps the same number. A factory reset clears the saved number, and the next setup starts at 34.

## Third-Party Components

See [third-party components](../VENDOR.md) for dependency revisions, notices and build hooks. When preparing a binary release, include the notices and provide the corresponding source for the exact image, including the dependency sources and changes made by the build hooks.

## Contributing

Report bugs and working configurations as GitHub issues; see [Feedback](known-issues.md#feedback). For code changes, build the `experimental` target, keep the dependency pins, and describe how you tested on hardware.
