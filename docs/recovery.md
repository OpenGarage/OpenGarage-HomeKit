# Updates and Recovery

Keep your device key private and somewhere you can find it. Updates need running firmware and a reachable OG; if OG can't boot, USB serial access may be necessary.

## Firmware Updates

1. On OG's homepage, enter the device key and open **Options → Firmware**.
2. Choose a trusted, uncompressed ESP8266 application `.bin` for your board, either a newer HomeKit firmware or stock OpenGarage firmware, at most 956 KiB. Don't upload an ELF file or a full-flash backup.
3. Select **Update firmware** and wait for OG to restart. OG checks the file's length and checksum before installing it. The checksum detects a damaged file; it doesn't verify who published it.

Updating the HomeKit firmware keeps its Wi-Fi, device key, settings, log and Apple pairing.

## Physical Button

Press or hold the onboard button, then release:

| Press/Hold | Cue while holding | Action on release |
|---|---|---|
| Short press (under 0.8 s) | — | Toggle the door, like a wall button |
| 0.8–4.5 s | One beep | Audible IP report |
| 4.5–9.5 s | Two beeps | Reopen Wi-Fi setup |
| Over 9.5 s | Three beeps | Factory reset |

Releasing during the cue selects that action; holding past it moves to the next one. A hold that starts before power-up is ignored. Don't hold the button while powering OG on: that starts the ESP8266 bootloader.

### Audible IP Discovery

OG plays its IP address as notes: each digit is a run of rising notes (ten for 0), each dot is a single higher note, and a final high note marks the end. In setup mode it plays the setup address.

### Change Wi-Fi Settings

Use **Options → Advanced → Reset Wi-Fi** (with the device key) or the 4.5–9.5 s button hold. OG leaves your Wi-Fi and opens **OG-HomeKit-XXXXXX** for 30 minutes. Join it, open **http://192.168.4.1/**, enter your existing device key and choose the new network. Apple Home shows OG as not responding until you finish. Pairing, settings and the log are kept.

If the 30 minutes pass without finishing, the setup network closes and OG stays offline; power-cycle OG or repeat the button hold to reopen setup. If OG has a static IP that no longer works, use **Restore DHCP** on the setup page.

**Options → Advanced → Reboot** restarts OG on its current network.

### Apple Home Pairing

To move OG to a different Apple home, remove it in the current home's Home app first. If OG's homepage still shows **Paired**, enter the device key and use **Options → Advanced → Reset Apple Home pairing**, then add OG again. A pairing reset keeps Wi-Fi, settings, the log and the Security+ 2.0 client ID, and creates a new pairing code.

### Factory Reset / Forgotten Device Key

Hold the button for more than 9.5 seconds and release after the three-beep cue. This clears the HomeKit firmware's Wi-Fi, device key, settings, log and Apple pairing, then opens first-use setup. Remove OG from Apple Home as well, then add it again after setup. The Security+ 2.0 client ID and its rolling counter are kept, so the opener doesn't need enrolling again. Stock firmware's settings are not affected.

## Return to Stock Firmware

- **Temporary:** leave OG in Apple Home. Home shows it as not responding while stock runs, and the pairing still works when you switch back.
- **Permanent:** remove OG from Apple Home first.

To install stock, follow [Firmware Updates](#firmware-updates) with a stock OpenGarage application `.bin`, entering the **current HomeKit device key**. After the restart, use the stock homepage and your **stock** device key. Stock's own settings were kept, so it rejoins its saved Wi-Fi; on a unit that never had stock Wi-Fi settings, complete stock setup.

Coming back to HomeKit later works the same way, from stock's **Manual Upload**. OG rejoins its saved HomeKit network with its device key, settings and pairing.

What survives what:

- **Stock factory reset** (stock 1.2.6 and 1.2.7) deletes stock's settings and log only. The HomeKit files are kept.
- **Formatting the filesystem** erases the HomeKit files too. The next HomeKit install starts fresh: new setup, new Apple pairing and, on Security+ 2.0, a new client ID.
- **Switching directly between HomeKit and OpenGarage-ESPHome** has not been tested.

## USB Recovery

If OG can't be updated over Wi-Fi, write the application `.bin` at address 0 with a USB serial adapter and leave the rest of the flash alone. Don't restore an old full-flash backup on a Security+ unit: it can rewind the opener's rolling counter, after which the opener may ignore commands.
