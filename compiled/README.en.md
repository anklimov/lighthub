# LightHub v5.1.0 — choose your firmware

**English** · [Русский](README.md) · [Documentation](../documentation/README.en.md)

**Back up your working JSON outside the board before updating.** For a new board, see [installation](../documentation/hardware/flashing.en.md). After the update, check the MAC address and `fw` (`3ad2343_2027-01-01`), then [import a read-only snapshot in Studio](../documentation/integrations/lighthub_studio.en.md#connect-a-controller).

The release contains **18 PlatformIO environments**: 15 standard targets and three applications linked at an offset for LightSpot Boot. All use the [stock flags](../build-flags/) without `custom-build-flags`.

## With HTTP API v1 for Studio

| Environment | Image | Board |
|---|---|---|
| `lighthub21` | [BIN](lighthub21/firmware.bin) | Due-based LightHub rev. 2.1 or later, W5500 on CS 53 |
| `due` | [BIN](due/firmware.bin) | Standard Arduino Due with Ethernet Shield on CS 10 |
| `esp32-wifi` | [BIN](esp32-wifi/firmware.bin) | ESP32, Wi-Fi |
| `esp32c3-wifi` | [BIN](esp32c3-wifi/firmware.bin) | ESP32-C3, Wi-Fi |
| `m5stack` | [BIN](m5stack/firmware.bin) | M5Stack Core ESP32 |
| `esp8266-wifi` | [BIN](esp8266-wifi/firmware.bin) | D1 mini, 4 MB |
| `mega2560` | [HEX](mega2560/firmware.hex) | Mega with Wiznet 5x00 |
| `mega2560slim` | [HEX](mega2560slim/firmware.hex) · [BIN](mega2560slim/firmware.bin) | Compact Mega build without mDNS; enter the IP address |
| `mega2560-optiboot` | [HEX](Mega2560-optiboot/firmware.hex) · [BIN](Mega2560-optiboot/firmware.bin) | Mega with Optiboot, no mDNS; enter the IP address |

HTTP API v1 lets Studio manage the configuration. **Firmware updates in Studio** require a supported Due, ESP32 or ESP32-C3 controller and its application `.bin`. For a first ESP installation, use PlatformIO: the application file omits the bootloader and partition table. For Mega over USB, use `.hex`.

## Without HTTP API v1

| Environment | Image | Board |
|---|---|---|
| `mega2560-5100` | [HEX](mega2560-5100/firmware.hex) | Mega with Wiznet 5100 |
| `controllino` | [HEX](controllino/firmware.hex) | Controllino |
| `nrf52840` | [HEX](nrf52840/firmware.hex) | nRF52840 DK |
| `stm32` | [BIN](stm32/firmware.bin) | STM32 with Wiznet |
| `stm32-enc2860` | [BIN](stm32-enc2860/firmware.bin) | STM32 with ENC28J60 |
| `stm32-noip` | [BIN](stm32-noip/firmware.bin) | Standalone LightSpot over CAN, no IP or LightSpot Boot |

## LightSpot CAN OTA

Install the [bootloader](lightspot-boot/README.en.md) once over UART or SWD. Then send the signed `.lhfw` application through the CAN master in Studio. **Flashing the standard `stm32-noip/firmware.bin` at the start of Flash overwrites LightSpot Boot.**

| Board | CAN RX/TX | Bootloader | Signed application and BIN size / slot (bytes) |
|---|---|---|---|
| OLIMEXINO-STM32, 128 KiB | PB8/PB9 | [boot-f103-olmexino.bin](lightspot-boot/v1.0.0/boot-f103-olmexino.bin) | [light.lhfw](stm32-noip-canota-light/firmware.lhfw), 97,812 / 107,520 |
| STM32F103 high-density, 512 KiB | PA11/PA12 | [boot-f103-default.bin](lightspot-boot/v1.0.0/boot-f103-default.bin) | [full.lhfw](stm32-noip-canota-full/firmware.lhfw), 163,244 / 490,496 |

Check `can_events`, `can_node` and `can_ota` on the [master](../documentation/integrations/lighthub_studio.en.md#lightspot-and-can). Studio uses [firmware.pub](lightspot-boot/v1.0.0/firmware.pub) to verify the application and your `operator.pem` to authorize the session. `boot-release.pub` verifies the bootloader release.

**Packaging only:** [`stm32-noip-canota` BIN, PA11/PA12](stm32-noip-canota/firmware.bin), [`stm32-noip-canota-light` BIN, PB8/PB9](stm32-noip-canota-light/firmware.bin), [`stm32-noip-canota-full` BIN, PA11/PA12](stm32-noip-canota-full/firmware.bin). These images start at `0x08003400`. Do not flash them directly or upload them to Studio.

## Verify the files

From `compiled/`, run `shasum -a 256 -c SHA256SUMS` (Linux: `sha256sum -c SHA256SUMS`). The [repository manifest](SHA256SUMS) covers 20 BIN/HEX files and two LHFW packages. For GitHub release assets use the `SHA256SUMS` from the same release: those filenames include the version and board. LightSpot Boot has a [separate signed manifest](lightspot-boot/v1.0.0/SHA256SUMS).

To prepare a release, build all 18 environments in a clean checkout without `custom-build-flags/`. The release maintainer puts verified `firmware.lhfw` files beside `firmware.bin` in the `stm32-noip-canota-light` and `stm32-noip-canota-full` build directories. From the repository root, run `python3 compiled/firmware.py update`, then `python3 compiled/firmware.py check`. For an external build, pass `--build-dir /path/to/.pio/build` to both commands. `check` compares package contents with the images; Studio verifies the signatures.
