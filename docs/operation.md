# Controls and Settings

## Hardware and Protocol

OG v2.0–v2.2 supports dry contact only. On v2.3+, select your opener type under **Options → Basic → Security+ Version**: **None (dry contact)**, **Security+ 1.0** or **Security+ 2.0**. OG restarts to apply a change, and Apple Home keeps OG's tile; services that no longer apply disappear.

**Security+ 1.0:** OG emulates a smart wall panel unless it finds one at startup. **Disable wall-panel emulation** turns emulation off. With a smart panel attached, commands may wait for a gap in panel traffic and can expire unsent.

**Security+ 2.0:** OG uses its own opener client ID, separate from stock's and ESPHome's, kept across updates and factory resets. Some openers need their accessory-enrollment procedure for a new ID. **Regenerate opener client ID** creates a new one and restarts OG.

## Apple Home

| In Apple Home | What it shows or does | Available |
|---|---|---|
| Garage door | Door state, open and close | All modes |
| Obstruction | Obstruction reported by the opener | Security+ (dry contact always reports none) |
| Parking Space | Vehicle present, from the distance sensor | Ceiling mount with **Show vehicle occupancy in Home** |
| Opener Light | Light on/off | Security+ |
| Remote Lock | The opener's remote-lockout mode | Security+ |

Apple Home has no label for a stopped door: it shows a partly open door as **Open**, and some devices show **Opening** in the expanded control. OG's homepage, and third-party HomeKit apps such as Eve, show **Stopped**. See [Known Issues](known-issues.md).

### Door Notifications

On each iPhone or iPad that should receive door alerts, open the garage door's settings in Home and enable **Status and Notifications → Activity Notifications**. For alerts on every open and close, set **Time** to **Any** and **People** to **Off**. See [Apple's notification guide](https://support.apple.com/en-us/105042).

## Door Actions

Apple Home and OG's homepage request a direction: Open or Close.

- **Close** sounds a five-second buzzer warning first; Open starts immediately.
- A request for the position the door is in or heading to does nothing. Requests against the direction of travel, or with an unknown door state, are refused, and so is Close while the opener reports an obstruction.
- **From Stopped:** Security+ 2.0 accepts Open or Close. Security+ 1.0 can only toggle; use the wall button or a remote.
- **Dry contact:** after a relay pulse, Open and Close are refused for 30 seconds while the distance sensor catches up.
- If the door moves before the command is sent, the request is cancelled. A late command is reported as failed, never sent.

**Toggle** on the homepage sends one wall-button press, and works during the 30-second cooldown. It sounds the five-second warning unless a Security+ opener reports the door already moving. The opener decides whether a press starts, stops or reverses travel.

**The onboard button** works like a wall button, without a warning. See [Physical Button](recovery.md#physical-button) for the hold gestures.

## Light, Lock and Obstruction

**Opener Light** and **Remote Lock** work on Security+ only. Their state in Home follows what the opener reports, so a switch may take a moment to settle after a request.

**Remote Lock** is the opener's remote-control lockout: when on, handheld remotes stop working. It is not a mechanical lock and doesn't block Apple Home or OG.

**Obstruction** is read-only information from the opener, not a replacement for photo-eyes. Dry contact has no obstruction input.

## Distance and Vehicle Sensing

The distance sensor has two jobs:

1. **Door state, in dry-contact mode only.** It decides whether the door is Open or Closed, but can't tell whether a partly open door is moving or stopped. On Security+, the opener reports the door state instead.
2. **Vehicle presence, in all modes.** This needs a ceiling mount.

The distance at each door event is also recorded in the log.

- **Sensor mounting:** Ceiling or Side.
- **Door threshold:** distances at or below it mean the door is open (ceiling mount).
- **Vehicle threshold:** distances at or below it mean a vehicle is present. Security+ updates occupancy at any door position. Dry-contact mode updates it while the door is closed and keeps the last known result while open.
- **Show vehicle occupancy in Home** adds or removes the Parking Space sensor; changing it restarts OG.

Under **Options → Advanced → Sensor filter**:

- **Consensus** (the strict filter) needs five of the last seven echoes to agree within the **Consensus margin**. The last distance is kept for up to 10 seconds after the last agreeing echo.
- **Median** (the lenient filter) uses the middle of the recent echoes and keeps the last distance for up to 60 seconds without a valid echo. Try it if Consensus often shows the distance as unavailable.

The homepage shows how old a held distance is. After the hold time, the distance shows **Unavailable** and the vehicle **Unknown**. For a directional dry-contact command, OG needs seven consecutive valid, on-time echoes that pass the selected filter. The resulting door reading expires after 1.5 seconds.

## Log and Diagnostics

**Logs** keeps the last 100 door open/close events with the distance at the time. Events recorded before OG's clock synchronizes show the time since boot. **Clear Log** empties it.

**Diagnostics** shows the clock, Apple Home pairing, the door status source and the reading's age. `http://OG-ADDRESS/diagnostics` adds memory, HomeKit connections, loop timing and opener health.

## Network Settings

Under **Options → Network**: static IP, hostname, HTTP port, **Wi-Fi AP selection** (roaming between access points with the same name), **802.11g compatibility mode** and an NTP server. Address, hostname, port and radio changes restart OG.

## Startup Sounds

The buzzer plays C–E–G notes when the setup network opens and the stock setup-success tune when setup completes. After a restart, E–G–C announces the first connection to your home Wi-Fi.
