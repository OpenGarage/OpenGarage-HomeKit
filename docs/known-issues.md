# Known Issues and Safety

**This firmware is experimental.** Basic operation has been tested, but compatibility across opener models and long-term reliability are not established.

## Apple Home

- **Stopped door.** Apple Home has no label for a stopped door. When a Security+ door stops partway, OG reports **Stopped**, but Home shows **Open** on the tile and some devices show **Opening** in the expanded control. iPhone, iPad and Mac can differ, depending on their Home app version. OG's homepage and third-party HomeKit apps such as Eve show **Stopped**. From Stopped, Security+ 2.0 accepts a direction from Home. On Security+ 1.0, use the wall button or remote.
- **Missing door alerts.** During testing, some door events appeared in Apple's Activity History without a push alert. Open and close alerts later reached both iPad and iPhone through a HomePod mini. If alerts are missing, check the [door notification settings](operation.md#door-notifications) on each device and confirm the hub can reach OG.
- **Uncertified accessory.** Home warns during pairing that OG isn't certified. Choose **Add Anyway**.
- **Pairing needs an iPhone or iPad.** A Mac can control OG once it's in your home, but can't add it.

## Compatibility Notes

- **Dry contact:** the door state comes from the distance sensor, so Home shows only Open or Closed. OG can't tell a moving door from a stopped one, and always reports no obstruction because it has no obstruction input.
- **Security+ 1.0:** the special `0x37` panel is unsupported for control. With some smart panels, commands may wait for a gap in panel traffic and can expire unsent; see [Controls and Settings](operation.md#hardware-and-protocol). Directional requests from Stopped are refused, because the protocol can only toggle.
- **Security+ 2.0:** the HomeKit firmware uses its own opener client ID, separate from stock's and ESPHome's. Some openers need accessory enrollment for a new ID.
- **Firmware switching:** HomeKit ↔ stock has been tested in both directions. Switching directly between HomeKit and OpenGarage-ESPHome has not.

## Device Key

The first HomeKit setup asks for a new device key. A unit returning from stock reuses its saved HomeKit key if its HomeKit settings are intact. Keep the key private: it protects OG's settings, firmware updates and the Apple pairing code while OG is unpaired. The setup network is open for 30 minutes after it starts, so complete setup in a trusted location.

## Safety

Keep the opener's original controls and safety devices working; never bypass photo-eyes. Supervise trials, keep the travel area clear, and don't rely on OG as an emergency stop. A close requested from Apple Home or OG's homepage sounds a five-second buzzer warning first; plan any Apple Home automation that closes the door with that in mind, and only with the travel area visible or known to be clear.

Stop using the affected setup if movement is unexpected or the opener's own controls are disrupted. Never expose OG directly to the internet.

## Feedback

Report problems or working configurations as GitHub issues. Include your OpenGarage version, opener and wall-panel model, firmware version, and the output of `http://OG-ADDRESS/diagnostics`. Redact network and device identifiers; never share your device key, the Apple pairing code or flash backups.
