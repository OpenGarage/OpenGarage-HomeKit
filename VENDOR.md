# Third-party components

OpenGarage's original code uses GPL-3.0-or-later. Imported files retain their own notices and licenses. The release target is `experimental` in [platformio.ini](firmware/platformio.ini).

| Component | License and provenance |
| --- | --- |
| [garagelib v0.1.5](https://github.com/OpenGarage/garagelib/tree/f5ce4f55f4344cc28641b800afde32ab78ce5939) | GPL v3 license text. The bundled secplus codec carries Clayton Smith's 2022 GPL-3.0-or-later notice. |
| [Arduino-HomeKit-ESP8266](https://github.com/Mixiaoxiao/Arduino-HomeKit-ESP8266/tree/8a8e1a065005e9252d728b24f96f6d0b29993f67) | MIT, copyright 2020 Mixiaoxiao. Based on [esp-homekit](https://github.com/maximkulkin/esp-homekit), MIT, copyright 2017 Maxim Kulkin. The port includes components with separate terms. |
| [Bundled wolfCrypt](https://github.com/Mixiaoxiao/Arduino-HomeKit-ESP8266/tree/8a8e1a065005e9252d728b24f96f6d0b29993f67/src/wolfcrypt/src) | The bundled C sources grant GPL-2.0-or-later, copyright 2006–2017 wolfSSL Inc. |
| cJSON, cQueue and HTTP parser | cJSON carries the MIT notice of Dave Gamble and cJSON contributors. cQueue carries SMFSW's 2017–2019 BSD-3-Clause notice. The HTTP parser includes the permission notice naming Igor Sysoev, Joyent and Node contributors. See the pinned HomeKit port's source headers. |
| [QR Code generator](firmware/src/qrcodegen.c) | MIT, Project Nayuki. Both the C source and header carry the notice. |
| [ESP8266 Arduino core 3.1.2](https://github.com/esp8266/Arduino/tree/3.1.2) | Built with PlatformIO espressif8266 4.2.1. The core carries the LGPL v2.1 text. Bundled libraries, the bootloader, and Espressif SDK components have their own terms. The [SDK license](https://github.com/esp8266/Arduino/blob/3.1.2/tools/sdk/License) limits its grant to use on Espressif ESP8266 hardware. |

The Python build hooks in [firmware/](firmware/) modify dependency sources during the build. [firmware/patches/](firmware/patches/) holds two upstream security fixes for the HomeKit port (CVE-2019-15605 in the HTTP parser and CVE-2023-36328 in wolfCrypt), applied the same way. Retain those scripts with the matching dependency sources. Retain upstream copyright, permission and warranty notices when redistributing.
