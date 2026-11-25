import gzip
from pathlib import Path

Import("env")
project = Path(env.subst("$PROJECT_DIR"))
data = gzip.compress((project.parent / "prototype/settings.html").read_bytes(), mtime=0)
folder = Path(env.subst("$BUILD_DIR")) / "generated"
folder.mkdir(parents=True, exist_ok=True)
header = folder / "settings_page.h"
body = "static const uint8_t settingsPage[] PROGMEM = {" + ",".join(map(str, data)) + "};\n"
if not header.exists() or header.read_text() != body:
    header.write_text(body)
env.Append(CPPPATH=[str(folder)])
