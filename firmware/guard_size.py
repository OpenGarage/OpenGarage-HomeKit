from pathlib import Path
import subprocess

Import("env")


def verify_image(source, target, env):
    image = Path(str(target[0]))
    if image.stat().st_size > 0xef000:
        raise RuntimeError("Application exceeds the supported HomeKit manual-update size")
    if env.subst("$PIOENV") == "experimental":
        toolchain = Path(env.PioPlatform().get_package_dir("toolchain-xtensa"))
        symbols = subprocess.check_output(
            [str(toolchain / "bin/xtensa-lx106-elf-nm"), str(image.with_suffix(".elf"))],
            text=True,
        )
        addresses = {parts[2]: int(parts[0],16) for line in symbols.splitlines()
                     if len(parts := line.split()) == 3}
        expected = {"_EEPROM_start": 0x403fe000, "_FS_start": 0x40500000, "_FS_end": 0x405fa000}
        if any(addresses.get(name) != addr for name, addr in expected.items()):
            raise RuntimeError("Experimental image has an incompatible pairing or filesystem layout")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", verify_image)
