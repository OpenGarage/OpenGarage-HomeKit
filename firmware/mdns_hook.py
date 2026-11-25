"""Keep the HAP advertisement across station reconnects on ESP8266 core 3.1.2."""
from pathlib import Path

Import("env")
source = Path(env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV")) / "HomeKit-ESP8266/src/arduino_homekit_server.cpp"
text = source.read_text()
# MDNS.begin() restarts probing on the new interface. MDNS.close() also
# deletes the registered HAP service and its dynamic pairing TXT callback.
before = "\t\tMDNS.close();\n\t\tMDNS.begin("
after = "\t\t// Preserve the registered HAP service while restarting mDNS.\n\t\tMDNS.begin("
if after not in text:
    if text.count(before) != 1:
        raise RuntimeError("Unexpected HomeKit mDNS reconnect path in the pinned library")
    source.write_text(text.replace(before, after))
