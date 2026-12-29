# LightHub protocol v1.1

Действующий контракт CAN — [protocol/README.md](../../protocol/README.md),
реализация — [общий кодек](../components/lighthub/lighthub_protocol.h).
Концепция 1.2 не меняет идентификатор или ABI `itemCommand`.

- `itemQuery=9`: адресный запрос данных DLC 1, байт suffix, ответ обычным
  `itemCommand(status=1)`. У текущей прошивки только сохранённый корневой
  item, subitem 63, suffix 0/1/2. Без RTR и без запуска измерений.
- `capabilities=10`: subjId 0, запрос DLC 1 (`00`), ответ DLC 8:
  major, minor, flags uint32LE, два нулевых байта. Для запроса item нужны
  совместимый major и `CAP_ITEM_QUERY`. `CAP_OTA_BOOT` — признак загрузчика.
- `metric(status=1)`: `UpTime=6` в секундах, `FreeHeap=8` в байтах, uint32LE.
- `lookupMAC`: старый запрос DLC 6 либо DLC 8 (MAC, тип платы, версия/флаги
  режима). Нераспознанное расширение не подтверждает `app`. Ответ DLC 6.
## SOURCE: CAN ID
`candriver.h` описывает 29-bit ID: subItemId [5:0], itemId [15:6], deviceId [23:16], payloadType [27:24], status [28]. Bits 31:29 must be zero. Low 16 bits also form subjId, not always an item address. Type values: unknown=0, itemCommand=1, lookupMAC=2, configFrame=3, OTAFrame=4, auth=5, metric=6, sysCmd=7, rawPinCtrl=8. NO_SUBITEM=63 according to protocol documentation. CAN 50 kbit/s, extended classic CAN. Audit exact build-specific packing before release.

```cpp
// validate ranges before encoding; do not silently truncate
uint32_t encode_id(uint16_t subj, uint8_t device, uint8_t type, bool status) {
  return uint32_t(subj) | (uint32_t(device)<<16) |
      (uint32_t(type)<<24) | (uint32_t(status)<<28);
}
```
For item addresses only: subj=(item<<6)|subitem. Preserve all 16 bits for sequence/CRC. No native bitfield/union serialization. Application payload remains opaque in forwarding. For locally generated commands, audit itemCmdStore/itemArgStore width, enum, signedness, endian, float representation and actual DLC on each target. Do not infer native packing from size 8.

## SOURCE: packet semantics
- itemCommand status=0: addressed command, dev 0 broadcast. status=1 in sendStatus: reporting controller ID, not destination. Other status-producing call sites require audit.
- lookupMAC request includes MAC; response in sendRemoteID has status=1, deviceId assigned ID, subjId config CRC, six MAC bytes. Match response by logical MAC, not merely devID; radio MAC may differ from LightHub logical MAC.
- configFrame: startup subjId=0xffff; deviceId is configuration client identity, not server destination for request. Transfer sequence, final chunk, retry/timeout, exact DLC and read/write handshake to be audited; preserve bytes and ordering. One owner per client.
- OTAFrame/auth/metric/sysCmd/rawPinCtrl: enum known, detailed direction and payload schemas OPEN; do not assume same as itemCommand. CAN legacy untouched; radio forwarding gated on explicit classification and authorization.

## PROPOSED logical transport model
```cpp
struct Frame { uint32_t id; uint8_t dlc; uint8_t data_len; bool rtr; uint8_t bytes[8]; };
```
Extended-only; id<=0x1fffffff; DLC 0..8; for data frames data_len=dlc; RTR data_len=0 even when DLC>0. Do not synthesize payload bytes. Adapter reports capabilities; unsupported RTR send fails explicitly. Poll() currently calls processPacket without explicit RTR. Establish actual driver-specific behavior; don't silently change legacy interpretation. Status refresh is capability dependent.

## PROPOSED radio application envelope (above Packet Interface)
Version 1 candidate: bytes 0..1 ASCII LH (4c 48), byte 2 version=1, byte 3 flags bit0 RTR and bits1..7 zero, bytes4..7 logical ID little-endian, byte8 DLC, byte9 hop_remaining (0 or 1), bytes10.. data (0 for RTR else DLC). Exact length=10+data_len. Reject bad magic/version/flags/reserved ID/DLC/hop/length. One logical frame per PI message; no batching or fragmentation in initial profile. Origin inferred from configured ingress, not embedded and not derived from destination ID. Hop=1 for origin; gateway decrements to 0 on radio egress. Receiver may consume hop=0 but must not forward it. CAN frames have no hop; no topology spanning multiple gateways. This is a proposed freeze candidate, not an already deployed wire format. See tests/reference_codec.py for executable candidate vectors.
