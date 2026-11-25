# OpenGarage HomeKit experimental firmware

The first experimental release is in preparation. This repository contains development source.

Control a 4 MB ESP8266 OpenGarage from Apple Home on your local Wi-Fi. One image supports relay-only boards and OpenGarage boards with Security+ hardware. The controller also has a local web page for door controls, sensor readings, settings and the last 100 door events.

## Install and join Wi-Fi

1. Save a copy of your stock firmware image and note your Wi-Fi, device key and opener settings. Use a board with the stock 1 MB SPIFFS layout.
2. On the stock controller homepage, open **Update Firmware → Manual Upload**. Enter the current device key, choose the experimental HomeKit application `.bin` and upload it. Allow the board to restart. The stock one-click updater serves stock releases only.
3. On your first HomeKit install, join **OG-HomeKit-XXXXXX** and open `http://192.168.4.1/`. Choose your home Wi-Fi, enter its password and set a HomeKit device key (10–64 printable ASCII characters, with no space at either end). Stock keeps its own Wi-Fi settings and device key for a return to stock. After the connection test, **note the displayed IP and hostname**, then select **Finish WiFi Setup**.
4. Rejoin the same home network on your phone or computer and open the controller at the address you noted. To reopen Wi-Fi setup, hold the board button for about five seconds and release at the two-beep cue. Wi-Fi setup closes after 30 minutes.

If you update HomeKit firmware or return from stock with your HomeKit settings intact, the controller rejoins its saved HomeKit network and keeps its device key and Apple pairing.

The buzzer plays C–E–G when setup Wi-Fi opens. Saving the verified network plays the stock setup-success melody. After a restart, E–G–C announces the first connection to home Wi-Fi.

## Configure and pair

1. On first install, HomeKit starts with its own opener type, thresholds and other options. Enter the device key on the homepage. Under **Options → Basic → Security+ Version**, select your opener type. Select **None (dry contact)** for a relay-only board. Check the mounting method and applicable door and vehicle thresholds, then select **Apply**. Security+ 1.0 has a wall-panel emulation option. Security+ 2.0 uses its own opener identity and may need enrollment using the opener’s accessory enrollment procedure.
2. Check the reported door state against the physical door. In **Advanced**, select **Add to Apple Home**. On your iPhone or iPad, choose **Add Accessory** in Home and scan the QR code on another screen. If using one screen, enter the displayed pairing code manually. Home may ask you to accept an uncertified accessory. Allow pairing to finish.
3. With the doorway clear and in view, try one open and close from Home. A close gives a five-second warning. Check that the homepage and Home both reach the observed endpoint. The homepage also offers door control and, on supported openers, light and remote lock controls. Remote Lock **On** blocks handheld remotes.

## Reading door and vehicle status

Relay mode uses distance to distinguish Open and Closed. It cannot tell whether a partly open door is moving or stopped and has no obstruction input. Allow 30 seconds between directional requests after a relay pulse. Security+ modes use opener feedback. Security+ 2.0 can resume a stopped door in either direction. Security+ 1.0 has only a toggle, so it declines directional requests from Stopped.

Apple Home can label a stopped door **Open** on its tile and **Opening** in the expanded view. The local page and Eve showed **Stopped** in the same test. Vehicle occupancy appears as Parking Space when enabled.

Consensus holds a distance for up to 10 seconds after its last contributing echo. Median tolerates misses for up to 60 seconds. The page shows the age of a held reading. Relay control requires seven consecutive fresh echoes within 1.5 seconds. Logs keep the last 100 observed endpoint changes. Events recorded before clock synchronization show time since boot.

## Recovery and return to stock

- To restart on the current network, enter the device key and select **Advanced → Reboot**. To change Wi-Fi, choose **Advanced → Reset Wi-Fi** or use the five-second button hold. Apple Home is offline until you finish setup on the OG-HomeKit network. Pairing and settings are preserved. If the 30-minute window expires, power-cycle the board or use the five-second hold to reopen setup. If a static address is unreachable, use **Restore DHCP** in setup.
- To pair with a different Apple home, remove the accessory in the current Home app. If the controller still shows Paired, use **Advanced → Reset Apple Home pairing** with the device key, then add the accessory again.
- If you forget the device key, hold the board button for at least ten seconds and release after the three-beep cue. This resets HomeKit Wi-Fi, pairing, settings and history. The Security+ 2.0 opener identity and rolling counter are preserved.
- For a temporary return to stock, leave the accessory in Apple Home to preserve pairing. Home shows No Response until HomeKit firmware returns. If leaving HomeKit permanently, remove the accessory in Home first. To install stock, open the controller homepage and enter the **current HomeKit device key**. Select **Firmware**, choose a trusted, uncompressed stock OpenGarage application `.bin` for your board (maximum 956 KiB), then select **Update firmware**. After restart use the stock homepage and stock device key. Existing stock settings are stored separately. On a board without saved stock Wi-Fi settings, complete stock Wi-Fi setup. Use an application-only update to preserve the filesystem and rolling counters.

In stock firmware 1.2.6 and 1.2.7, a normal factory reset deletes the stock config and log and preserves HomeKit’s files. Formatting the filesystem erases the HomeKit files too. After a format the next HomeKit install starts fresh and requires pairing and a new Security+ 2.0 identity if that protocol is used. Switching directly between HomeKit and ESPHome has not been tested.

## Build from source

Run `pio run -d firmware -e experimental` with PlatformIO. The application is `firmware/.pio/build/experimental/firmware.bin`. This target generates each accessory’s pairing credentials on the controller. For USB installation on the supported layout, write the application at address zero and preserve the remaining flash. Restoring an old whole-flash snapshot can rewind a Security+ rolling counter.
