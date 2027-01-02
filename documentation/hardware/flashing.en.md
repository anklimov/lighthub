# Install or update LightHub firmware

**English** · [Русский](flashing.md) · [Documentation](../README.en.md)

**Save the working JSON off the board and record the network and portal settings.** Select the [image for your board](../../compiled/README.en.md) and check its SHA-256. A LightHub rev. 2.1+ with W5500 on CS 53 needs `lighthub21`. A standard Arduino Due with Ethernet Shield on CS 10 needs `due`, even though both use the same processor.

## Update a running controller

1. [Connect in Studio](../integrations/lighthub_studio.en.md#connect-a-controller), verify the MAC and import a snapshot. Check that the saved file is present.
2. On supported Due, ESP32 and ESP32-C3 controllers with HTTP API v1, select the application `.bin` for the board. Studio sends it to `/sketch`. The accepted range is 16–256 KiB for Due and 16 KiB–3 MiB for ESP32 and ESP32-C3. Do not select a bootloader, a full Flash dump or a HEX file.
3. After restart, check the MAC, `fw` (`3ad2343_2027-01-01` for the v5.1.0 release images) and active configuration revision. Verify that inputs and outputs respond as expected.

For **LightSpot** with LightSpot Boot, use the [signed application over CAN](../../compiled/lightspot-boot/README.en.md#application-update). The standard `stm32-noip` image overwrites the bootloader. The `*-packaging-only.bin` images are not direct uploads. For an **ESPHome** node use ESPHome.

## First installation

| Board | Method |
|---|---|
| LightHub 2.1+ or Arduino Due | Use the programming USB port and the matching BIN with BOSSA, or use PlatformIO. |
| Arduino Mega | Use the HEX for the installed bootloader with AVRDUDE over USB. `mega2560-optiboot` requires Optiboot. |
| ESP8266, ESP32, ESP32-C3 or M5Stack | Use PlatformIO to install the bootloader and partition layout as required. The release BIN contains only the application. |
| STM32 or nRF52840 | Check the upload protocol in [platformio.ini](../../platformio.ini). Use the matching serial connection or debug probe. For LightSpot CAN OTA, [install the bootloader first](../../compiled/lightspot-boot/README.en.md#first-installation). |

Some directories under `compiled/` contain example `upload.bat` or `upload.sh` scripts. Check the tool path, port and image filename before running a script from its own directory. GitHub release assets have longer names than the files in the repository.

## Build and upload with PlatformIO

Install Git and [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) or the PlatformIO extension for VS Code. Replace `lighthub21` in both commands with the [environment for your board](../../compiled/README.en.md).

```sh
git clone https://github.com/anklimov/lighthub.git
cd lighthub
pio run -e lighthub21
```

The output is in `.pio/build/lighthub21/`. Local builds report the current Git commit in `fw`. The [stock flags](../../build-flags/) are loaded first; files in `custom-build-flags/` add local options. For a stock build use a clean checkout without that directory.

Connect the board, identify the serial port with `pio device list`, then run:

```sh
pio run -e lighthub21 -t upload
```

If needed, specify the port explicitly, for example `--upload-port COM3` on Windows. In VS Code, open the repository root, select the environment, then use **Build** and **Upload**. On Due, if the linker reports a duplicate `USART0_Handler`, check the Arduino SAM framework's `variants/arduino_due_x/variant.cpp` for the weak declaration `void USART0_Handler(void) __attribute__((weak));`.

Once the board is reachable, [import a snapshot in Studio](../integrations/lighthub_studio.en.md#connect-a-controller) on builds with HTTP API v1.
