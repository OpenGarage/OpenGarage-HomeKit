# Build and Contribute

## Build

Install [PlatformIO](https://platformio.org/), then from the repository root run:

```sh
pio run -d firmware -e experimental
```

The application image is `firmware/.pio/build/experimental/firmware.bin`; use it for uploads, not the ELF. Plain `pio run` also builds the earlier development targets listed below.

No secrets file is needed. Each controller generates its own Apple pairing code and setup ID on first use, and the device key is chosen during setup.

The release build is reproducible: building the published source with the same PlatformIO platform and toolchain produces a byte-identical `firmware.bin`. Compare it with the published SHA-256 checksum.

## Pinned Dependencies

- **Platform:** espressif8266 4.2.1 (Arduino core 3.1.2), 160 MHz, `eagle.flash.4m1m.ld` (4 MB flash with the stock 1 MB SPIFFS layout).
- **Libraries:** [Arduino-HomeKit-ESP8266](https://github.com/Mixiaoxiao/Arduino-HomeKit-ESP8266) and [garagelib](https://github.com/OpenGarage/garagelib) (v0.1.5), both pinned by commit in `firmware/platformio.ini`.

Don't relax the pins without rechecking the build hooks: each hook fails the build if the pinned source no longer matches the text it expects.

## Architecture

The firmware is one PlatformIO project in `firmware/`, with all application code compiled as a single unit from `firmware/src/main.cpp`. The homepage source is `prototype/settings.html`, embedded gzipped at build time.

Build hooks in `firmware/` adapt the pinned dependencies:

| Hook | Purpose |
|---|---|
| `control_hooks.py` | Routes HomeKit door, light and lock writes through OG's command guards, adds deadline checks at transmit time in garagelib, fixes HomeKit client cleanup and the notification queue, and closes sessions after slow pairing work |
| `mdns_hook.py` | Keeps the HomeKit service advertised across Wi-Fi reconnects |
| `web_parser.py` | Builds a private copy of the core web server that limits request bodies and stops a response at its first failed write |
| `embed_page.py` | Embeds the homepage |
| `guard_size.py` | Rejects images over 956 KiB and checks the pairing-sector and filesystem layout |

**Flash layout:** the application uses the stock slot (at most 956 KiB so stock's updater can stage it). Apple pairing data lives in a reserved sector at `0x1fe000`, below where either firmware's updater stages images. Wi-Fi, settings, the log, the pairing code and the Security+ 2.0 identity are files in the stock SPIFFS filesystem, alongside stock's own files.

**Development targets:** `simulated_door`, `sec2_monitor`, `sec2_query`, `sec2_control`, `sec2_soak` and `sensor_page` are earlier bench prototypes kept for testing. They use USB-only layouts and private bench pairing headers that aren't in the repository. Release images come only from `experimental`.

## Third-Party Components

The firmware image links, among others:

- [garagelib](https://github.com/OpenGarage/garagelib) and its bundled secplus codec: GPL-3.0
- [Arduino-HomeKit-ESP8266](https://github.com/Mixiaoxiao/Arduino-HomeKit-ESP8266): MIT, with bundled wolfCrypt (GPL-2.0-or-later), cJSON, cQueue and an HTTP parser under their own notices
- [QR Code generator](https://www.nayuki.io/page/qr-code-generator-library) by Project Nayuki: MIT
- The ESP8266 Arduino core and Espressif SDK, under their own licenses

Licensing for this project's own code, and the release's notice and corresponding-source files, will be published with the first release.

## Contributing

Report bugs and working configurations as GitHub issues; see [Feedback](known-issues.md#feedback). For code changes, build the `experimental` target, keep the dependency pins, and describe how you tested on hardware.
