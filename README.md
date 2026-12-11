# OpenGarage for Apple HomeKit

HomeKit firmware for OpenGarage (OG) that adds it directly to Apple Home over your local Wi-Fi. No bridge, cloud account or Home Assistant is needed. Supports **OpenGarage v2.0–v2.2 and v2.3+ boards with 4 MB flash**.

**Experimental firmware for user testing.** Basic operation has been tested on dry-contact, Security+ 1.0 and Security+ 2.0 openers, but broad opener compatibility and long-term reliability have not been established. Read the [known issues and safety limits](docs/known-issues.md).

<p align="center"><img src="docs/images/homepage.jpg" alt="OpenGarage HomeKit homepage showing door, distance and vehicle readings, light and lock switches, door controls and options" height="714"> <img src="docs/images/apple-home.jpg" alt="Apple Home app showing two OpenGarage units: one as separate Door, Light and Remote Lock tiles, the other as a single garage door tile" height="714"></p>

## Start Here

To install: upload the HomeKit `.bin` from OpenGarage's firmware update page, join OG's setup Wi-Fi to choose your network and set a device key, select your opener type on OG's homepage, then add OG to Apple Home with the pairing code it shows. Pairing needs an iPhone or iPad.

- [Installation and Apple Home Pairing](docs/install.md)
- [Controls and Settings](docs/operation.md)
- [Updates and Recovery](docs/recovery.md)
- [Known Issues](docs/known-issues.md)
- [Building and Contributing](docs/development.md)

## Features and Hardware

OpenGarage v2.0–v2.2 supports dry-contact control only. OpenGarage v2.3+ supports **Dry Contact**, **Security+ 1.0** or **Security+ 2.0** protocols, configurable on the homepage.

In Apple Home app, OG appears as a garage door opener, with an optional **Parking Space** vehicle sensor and, on Security+ openers, **Opener Light** and **Remote Lock**. Other features are door control and status from OG's own web page, distance-based vehicle sensing, a 100-event door log, stock-style buzzer warnings and startup sounds, audible IP reporting, and Wi-Fi and factory reset gestures. For home automations or to control OG and receive door alerts away from home, set up a HomePod or compatible Apple TV as your home hub.

Keep the opener's original controls and safety devices working. OG is not an emergency stop.

## Alternative Firmware

The [OpenGarage stock firmware](https://github.com/OpenGarage/OpenGarage-Firmware) supports standalone operation through its built-in web interface or the OpenGarage app.

The [OpenGarage-ESPHome](https://github.com/OpenGarage/OpenGarage-ESPHome) firmware provides native support for Home Assistant.

## Source and License

OpenGarage's original code is licensed under the GNU General Public License, version 3 or later (SPDX: `GPL-3.0-or-later`). See [LICENSE](LICENSE) for the license text and [VENDOR.md](VENDOR.md) for third-party components and their terms.
