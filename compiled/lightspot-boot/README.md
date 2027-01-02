# Подписанные артефакты LightSpot Boot

[English](README.en.md) · **Русский** · [Выбор приложения](../README.md#lightspot-can-ota)

Здесь публикуются только подписанные бинарные артефакты независимого
загрузчика STM32F103 и открытые ключи для их проверки. Исходники загрузчика
находятся в отдельном приватном репозитории и в этот репозиторий не входят.

Текущая версия — [`v1.0.0`](v1.0.0/SHA256SUMS). Проверено на живых платах
STM32F103RB (OLIMEXINO-STM32, 128 КиБ) и STM32F103 high-density (512 КиБ):
первичная установка по UART, обнаружение, полный цикл OTA приложения через
LightHub Studio, подтверждение запуска, WRP и восстановление после потери
питания. Инструкции по первичной установке по UART/SWD, выбору образа для
платы, проверке подписи и установке приложения через LightHub Studio:

- [LightSpot Boot: первичная прошивка](../../documentation/integrations/lightspot_boot_flashing.md)
- [Обновление LightSpot через CAN](../../documentation/integrations/can_ota.md)

Кратко, из корня репозитория:

```sh
cd compiled/lightspot-boot/v1.0.0
openssl dgst -sha256 -verify boot-release.pub -signature SHA256SUMS.sig SHA256SUMS
shasum -a 256 -c SHA256SUMS
```

- `boot-f103-default.bin` — CAN PA11/PA12 (STM32F103 high-density 512 КиБ и другие платы с этой распиновкой).
- `boot-f103-olmexino.bin` — CAN PB8/PB9 (OLIMEXINO-STM32, CAN remap 2).
- `*.bin.sig` — отдельная подпись соответствующего BIN (ECDSA P-256/SHA-256).
- `boot-release.pub` — ключ проверки подписей выпуска загрузчика; в устройства не встраивается.
- `firmware.pub` — открытый ключ проверки `.lhfw`, встроенный в загрузчик. Закрытый `firmware.pem` не публикуется.

Не прошивайте `.lhfw` через UART и не используйте закрытые ключи, пользовательские
параметры сборки или дампы Flash из процесса подготовки.
