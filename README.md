# OpenGarage for Apple HomeKit

HomeKit firmware for OpenGarage (OG) that adds it directly to Apple Home over your local Wi-Fi. No bridge, cloud account or Home Assistant is needed. Supports **OpenGarage v2.0–v2.2 and v2.3+ boards with 4 MB flash**. Older 2 MB boards are not supported.

**Experimental firmware for user testing.** Basic operation has been tested on dry-contact, Security+ 1.0 and Security+ 2.0 openers, but broad opener compatibility and long-term reliability have not been established. Read the [known issues and safety limits](docs/known-issues.md).

## Start Here

To install: upload the HomeKit `.bin` from the stock firmware's update page, join OG's setup Wi-Fi to choose your network and a device key, select your opener type on OG's homepage, then add OG to Apple Home with the pairing code it shows. Pairing needs an iPhone or iPad. This firmware replaces the stock UI and the stock cloud, MQTT and email features. You can return to stock at any time.

- [Installation and Apple Home Pairing](docs/install.md)
- [Controls and Settings](docs/operation.md)
- [Updates and Recovery](docs/recovery.md)
- [Known Issues](docs/known-issues.md)
- [Building and Contributing](docs/development.md)

## Features and Hardware

OpenGarage v2.0–v2.2 uses dry-contact control. On v2.3+, select **None (dry contact)**, **Security+ 1.0** or **Security+ 2.0** on OG's homepage. The firmware detects the board version but not the opener protocol.

In Apple Home, OG appears as a garage door opener, with an optional **Parking Space** vehicle sensor and, on Security+ openers, **Opener Light** and **Remote Lock**. Other features are door control and status from OG's own web page, distance-based vehicle sensing, a 100-event door log, stock-style buzzer warnings and startup sounds, audible IP reporting, and Wi-Fi and factory reset gestures. For home automations or to control OG and receive door alerts away from home, set up a HomePod or compatible Apple TV as your home hub.

Keep the opener's original controls and safety devices working. OG is not an emergency stop.

## Alternative Firmware

The [OpenGarage stock firmware](https://github.com/OpenGarage/OpenGarage-Firmware) supports standalone operation through its built-in web interface or the OpenGarage app.

The [OpenGarage-ESPHome](https://github.com/OpenGarage/OpenGarage-ESPHome) firmware provides native support for Home Assistant.

## Source and License

OpenGarage's original code is licensed under the GNU General Public License, version 3 or later (SPDX: `GPL-3.0-or-later`). See [LICENSE](LICENSE) for the license text and [VENDOR.md](VENDOR.md) for third-party components and their terms.
