# Install and Pair with Apple Home

## Hardware Setup

Follow the stock OpenGarage User Manual's [Hardware Setup section](https://opengarage.github.io/OpenGarage-Firmware/manual/#hardware-setup) for wiring and mounting. The HomeKit firmware uses the same wiring.

You need an iPhone or iPad to add OG to Apple Home. A Mac can control OG once it's in your home, but can't add it. For remote control, home automations and alerts while away, add a HomePod or compatible Apple TV to the same Apple home. Keep the hub and OG on the same local network for setup.

## Install

1. Download the HomeKit firmware (`.bin` file) from **Assets** on the [release page](https://github.com/OpenGarage/OpenGarage-HomeKit/releases). The SHA-256 checksum is also available to verify the download. On the stock firmware homepage, open **Firmware Update**. Under **Manual Firmware Update**, enter the current device key, choose the HomeKit firmware `.bin`, upload it, and let OG restart.
2. Join the **OG-HomeKit-XXXXXX** Wi-Fi network and open **http://192.168.4.1/**. The setup network is open for 30 minutes after it starts; work in a trusted location. While it's open, OG's LED blinks quickly. It blinks slowly while OG joins your network and goes off once OG is connected.
3. Choose your 2.4 GHz home Wi-Fi network from the list and enter its password. If it isn't listed, tap **↻** to scan again, or choose **Enter manually** to type its name. Under **Set device key**, set a device key of 10–64 printable characters, with no space at either end. Keep it private: it protects OG's homepage settings, firmware updates and the Apple pairing code.

   <p align="center"><img src="images/wifi-setup.jpg" alt="OpenGarage Wi-Fi setup page with the detected network list, refresh button, Wi-Fi password and device key fields" width="320"></p>

4. After it joins your home Wi-Fi, **note the displayed IP address and hostname**, then tap **Finish WiFi Setup**. OG restarts to complete the setup.
5. Rejoin your home network and open OG's homepage at the address (using either IP or hostname) you noted. If you can't find it, use the [audible IP report](recovery.md#physical-button) or your router's client list.

## Configure

1. On OG's homepage, enter the device key.
2. Under **Options → Basic → Security+ Version**, select your opener type: **None (dry contact)**, **Security+ 1.0** or **Security+ 2.0**. On v2.0–v2.2 this is fixed to dry contact. A protocol change restarts OG.
3. Choose **Sensor mounting**. In dry-contact mode, set **Door threshold**. For a ceiling mount, enable **Show vehicle occupancy in Home** if desired, then set **Vehicle threshold**. Select **Apply**.
4. Check that the homepage's door state matches the physical door.

See [Controls and Settings](operation.md) for what each setting does.

## Add to Apple Home

1. On OG's homepage, enter the device key and select **Options → Advanced → Add to Apple Home**. A QR code is displayed, alongside an 8-digit pairing code.

   <p align="center"><img src="images/add-to-apple-home.jpg" alt="Advanced options with the Add to Apple Home QR code and an example pairing code" width="320"></p>

2. In the Home app on your iPhone or iPad, tap **Add Accessory** and scan the QR code from another screen, or enter the pairing code manually.
3. Home may warn that the accessory is uncertified. Choose **Add Anyway** and let pairing finish. Home lists OG as **OpenGarage-XXXXXX**; you can rename it in Home.
4. Once added, try one open and one close from Home. Check that Home and OG's homepage both reach the observed position.

<p align="center"><img src="images/apple-home.jpg" alt="Apple Home app showing two OpenGarage units: one as separate Door, Light and Remote Lock tiles, the other as a single garage door tile" width="320"></p>

The pairing code is shown only while OG is unpaired. To move OG to a different Apple home, see [Updates and Recovery](recovery.md#apple-home-pairing).

## Device Web Interface

<p align="center"><img src="images/homepage.jpg" alt="OpenGarage HomeKit homepage with door status, light and lock switches, door controls and basic options" width="320"></p>

OG's homepage shows the door state, distance and vehicle status, door and (on Security+) light and lock controls, settings, the door log and diagnostics. Reading status needs no key; changing settings, controlling the door and opening maintenance actions need the device key. The page shows the last reading marked "not refreshed" if OG briefly stops responding.
