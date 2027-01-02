# LightSpot Boot for STM32F103

**English** · [Русский](README.md) · [Choose an application](../README.en.md#lightspot-can-ota)

This directory contains signed bootloader binaries and public verification keys. The bootloader source is maintained separately. Version [v1.0.0](v1.0.0/SHA256SUMS) was tested on both boards below, including UART installation, discovery, CAN updates, boot confirmation, write protection and power-loss recovery.

## Select and verify the bootloader

| Board | CAN RX/TX | Bootloader | Application slot |
|---|---|---|---|
| OLIMEXINO-STM32, STM32F103RB, 128 KiB | PB8/PB9 | [boot-f103-olmexino.bin](v1.0.0/boot-f103-olmexino.bin) | `light`, 107,520 bytes |
| STM32F103 high-density, 512 KiB | PA11/PA12 | [boot-f103-default.bin](v1.0.0/boot-f103-default.bin) | `full`, 490,496 bytes |

From the repository root, run the following commands. For the release ZIP, open the extracted directory containing `SHA256SUMS` and skip the `cd` line.

```sh
cd compiled/lightspot-boot/v1.0.0
openssl dgst -sha256 -verify boot-release.pub -signature SHA256SUMS.sig SHA256SUMS
shasum -a 256 -c SHA256SUMS
```

Look for `Verified OK` and an `OK` for each file. The `.bin.sig` files are individual ECDSA P-256/SHA-256 signatures. `boot-release.pub` verifies the bootloader release; [firmware.pub](v1.0.0/firmware.pub) verifies signed applications.

## First installation

If LightSpot Boot is already installed, go directly to the [application update](#application-update).

1. Back up the configuration. Connect ST-Link over SWD, or use a **3.3 V TTL** USB-to-UART adapter with common ground. Connect adapter RX to PA9 and TX to PA10. On OLIMEXINO these are UEXT pins 3 and 4, with GND on pin 2. D0/D1 are a different UART.
2. For UART, hold **BUT** on OLIMEXINO during reset, then release it. On the 512 KiB board, reset with `BOOT0=1` and `BOOT1/PB2=0`.
3. In STM32CubeProgrammer select SWD or UART (115200 baud). Write and verify only the selected 12 KiB bootloader BIN at `0x08000000`. A full chip erase removes the configuration at the end of Flash.
4. Restore `BOOT0=0` and reset. With no valid application the board appears in recovery mode on CAN. The bootloader has no serial CLI.

## Application update

1. [Bind the node to its master](../../documentation/integrations/lighthub_studio.en.md#lightspot-and-can). In Studio, open CAN devices → CAN maintenance → Check node. Match its MAC, CAN pins and reported `max` to the table above.
2. Select the matching [signed `.lhfw`](../README.en.md#lightspot-can-ota), `firmware.pub` and your `operator.pem`. Start the transfer through the master. Never send `.lhfw` over UART or use a bootloader BIN as an application.
3. Check the same MAC again. Verify mode `app`, `confirmed=true` and the application hash. A `done` event alone does not confirm startup. After a power interruption, check the node and repeat the CAN transfer if needed. There is no automatic rollback.

Detailed guides in Russian: [wiring and write protection](../../documentation/integrations/lightspot_boot_flashing.md) · [CAN OTA and recovery](../../documentation/integrations/can_ota.md).
