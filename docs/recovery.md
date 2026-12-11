# Updates and Recovery

Keep your OG's device key private. Updates need a running and reachable OG; if OG can't boot, USB serial access may be necessary.

## Firmware Updates

1. On OG's homepage, enter the device key and open **Options → Firmware**.
2. Choose a verified firmware (`.bin` file), either a newer HomeKit firmware or stock OpenGarage firmware, at most 956 KiB.
3. Select **Update firmware** and wait for OG to restart. OG checks the file's length and checksum before installing it. The checksum detects a damaged file.

<p align="center"><img src="images/firmware-update.jpg" alt="Firmware tab on the OpenGarage HomeKit homepage with the firmware file picker and Update firmware button" width="320"></p>

Updating the HomeKit firmware keeps its Wi-Fi, device key, settings, log and Apple pairing.

## Physical Button

Press or hold the onboard button, then release:

| Press/Hold | Audible Cue | Action on release |
|---|---|---|
| Short click (under 0.8 s) | — | Toggle the door, like a wall button |
| 0.8–4.5 s | One beep | Audible IP report |
| 4.5–9.5 s | Two beeps | Enter Wi-Fi setup |
| Over 9.5 s | Three beeps | Factory reset |

During Wi-Fi setup, a single tap pulses the relay in dry-contact mode. The IP gesture reports the setup network address (normally 192.168.4.1). While a first-use firmware recovery request is pending, the button is reserved for approval: double-click it within half a second.

Releasing immediately after hearing the audible cue selects that action; holding past it moves to the next one. A hold that starts before power-up is ignored.

### Audible IP Discovery

OG plays its current IP address as musical notes: each digit is a run of rising notes (ten for 0), each dot is a single higher note, and a final high note marks the end.

### Change Wi-Fi Settings

Use **Options → Advanced → Reset Wi-Fi** (with the device key). Alternatively, press the onboard button for 4.5–9.5 s (two beeps) and release. OG reboots into AP mode and opens **OG-HomeKit-XXXXXX** Wi-Fi network for 30 minutes. Join it, open **http://192.168.4.1/**, enter your existing device key and choose the new network. Existing settings, log, and Apple pairing are preserved.

If the 30 minutes pass without finishing, the setup network closes and OG stays offline; power-cycle OG or repeat the button hold to reopen setup. If OG has a static IP that no longer works, use **Restore DHCP** on the setup page.

**Options → Advanced → Reboot** restarts OG on its current network.

### Apple Home Pairing

To move OG to a different Apple home, remove it in the current home's Home app first. If OG's homepage still shows **Paired**, enter the device key and use **Options → Advanced → Reset Apple Home pairing**, then pair OG again. A pairing reset keeps Wi-Fi, settings, the log and the Security+ 2.0 client ID, and creates a new pairing code.

### Factory Reset / Forgotten Device Key

Hold the button for more than 9.5 seconds (three beeps) and release. This triggers a factory reset. The Security+ 2.0 client ID and its rolling counter are preserved. Everything else (settings, device key, log, Apple pairing) is reset.

## Return to OG Stock Firmware

To upload the OG stock firmware, follow [Firmware Updates](#firmware-updates). After the restart, use the stock homepage and your **stock** device key. Stock's own settings were kept, so it rejoins its saved Wi-Fi; on a unit that never had stock Wi-Fi settings, complete stock setup.

Coming back to HomeKit later works the same way, from stock's **Manual Upload**. OG rejoins its saved HomeKit network with its device key, settings and pairing.

- **Stock factory reset** (stock 1.2.6 and 1.2.7) deletes stock's settings and log only. The HomeKit files are kept.
- **Formatting the filesystem** erases the HomeKit files too. The next HomeKit install starts fresh: new setup, new Apple pairing and, on Security+ 2.0, a new client ID.

## Firmware Recovery in Setup Mode

If OG can't join your router, start Wi-Fi setup with the onboard button (4.5–9.5 s, two beeps); during first-time setup it is already in setup mode. Join its **OG-HomeKit-XXXXXX** Wi-Fi network, open **http://192.168.4.1/**, then select **Firmware recovery** below Connect and choose an OpenGarage firmware `.bin`. On a configured controller, enter the existing HomeKit device key. During first-time setup, select **Request button approval**, double-click OG’s onboard button, then click **Install firmware**, all within one minute of the request. Keep OG powered until the upload completes and it restarts.

## USB Recovery

If OG can't be updated over Wi-Fi, or the firmware is corrupted, you can purchase a [USB-Serial programmer](https://opensprinkler.com/product/usb-programmer/) to upload firmware via USB.
