#include "../lighthub_protocol.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace lighthub_protocol;

static void testIdentifiers() {
  uint32_t raw = 0;
  CanIdentifier out = {};

  assert(encodeCanIdentifier(0x00FF, 12, itemCommand, true, raw));
  assert(raw == 0x110C00FFUL);
  assert(decodeCanIdentifier(raw, out));
  assert(out.subj == 0x00FF && out.device == 12 && out.type == itemCommand && out.status);

  // Protocol 1.1 query and capabilities identifiers.
  assert(encodeCanIdentifier(0x00FF, 12, itemQuery, false, raw));
  assert(raw == 0x090C00FFUL);
  assert(encodeCanIdentifier(0, 12, capabilities, false, raw));
  assert(raw == 0x0A0C0000UL);
  assert(encodeCanIdentifier(0, 12, capabilities, true, raw));
  assert(raw == 0x1A0C0000UL);

  assert(encodeCanIdentifier(0xFFFF, 255, 15, true, raw));
  assert(raw == 0x1FFFFFFFUL);
  assert(decodeCanIdentifier(raw, out));
  assert(out.subj == 0xFFFF && out.device == 255 && out.type == 15 && out.status);

  // Never truncate input or accept reserved identifier bits.
  assert(!encodeCanIdentifier(0, 0, 16, false, raw));
  assert(!decodeCanIdentifier(0x20000000UL, out));
  assert(!decodeCanIdentifier(0xFFFFFFFFUL, out));

  uint16_t subj = 0;
  uint16_t item = 0;
  uint8_t subItem = 0;
  assert(encodeItemAddress(3, 63, subj));
  assert(subj == 0x00FF);
  assert(decodeItemAddress(subj, item, subItem));
  assert(item == 3 && subItem == 63);
  assert(encodeItemAddress(1023, 63, subj) && subj == 0xFFFF);
  assert(!encodeItemAddress(1024, 63, subj));
  assert(!encodeItemAddress(0, 64, subj));

  // Full 16-bit subjId remains available for CRC and sequence values.
  CanIdentifier seq = {};
  assert(decodeCanIdentifier(0x130C1234UL, seq));
  assert(seq.subj == 0x1234);
}

static void testItemCommand() {
  uint8_t data[8] = {};
  ItemCommandPayload in = {};
  in.cmdCode = 4;    // TOGGLE
  in.argType = 0;    // ST_VOID
  in.cmdEffect = 0;
  in.suffixCode = 1; // S_CMD
  in.cmdParam = 0;
  in.parameter = 0;
  assert(encodeItemCommand(in, data));
  const uint8_t expectedOn[] = {0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00};
  assert(memcmp(data, expectedOn, sizeof(data)) == 0);

  ItemCommandPayload out = {};
  assert(decodeItemCommand(data, sizeof(data), out));
  assert(out.cmdCode == 4 && out.argType == 0 && out.suffixCode == 1 && out.parameter == 0);

  // Reserved fields retain their legacy bit positions without interpretation.
  in.cmdCode = 0;
  in.argType = 7;    // ST_FLOAT
  in.cmdEffect = 2;  // reserved
  in.suffixCode = 3; // S_VAL
  in.cmdParam = 1;   // reserved
  in.parameter = floatToBits(-12.5f);
  assert(in.parameter == 0xC1480000UL);
  assert(encodeItemCommand(in, data));
  const uint8_t expectedFloat[] = {0x00, 0x27, 0x03, 0x01, 0x00, 0x00, 0x48, 0xC1};
  assert(memcmp(data, expectedFloat, sizeof(data)) == 0);
  assert(decodeItemCommand(data, sizeof(data), out));
  assert(out.argType == 7 && out.cmdEffect == 2 && out.suffixCode == 3 && out.cmdParam == 1);
  assert(bitsToFloat(out.parameter) == -12.5f);

  // Bounds are checked before encoding.
  in.argType = 16;
  assert(!encodeItemCommand(in, data));
  in.argType = 0;
  in.cmdEffect = 16;
  assert(!encodeItemCommand(in, data));
  assert(!decodeItemCommand(data, 7, out));
}

static void testScalarDecoding() {
  float value = 0.0f;
  assert(decodeScalarParameter(STORAGE_TENS, int32ToBits(-1250), value));
  assert(value == -12.5f);
  assert(decodeScalarParameter(STORAGE_FLOAT, floatToBits(21.25f), value));
  assert(value == 21.25f);
  assert(decodeScalarParameter(STORAGE_FLOAT_CELSIUS, floatToBits(-4.0f), value));
  assert(value == -4.0f);
  assert(decodeScalarParameter(STORAGE_INT32, int32ToBits(-300), value));
  assert(value == -300.0f);
  assert(decodeScalarParameter(STORAGE_UINT32, 4000000000UL, value));
  assert(value == 4000000000.0f);
  assert(decodeScalarParameter(STORAGE_PERCENTS255, 0x1234, value));
  assert(value == 0x34);

  assert(!decodeScalarParameter(STORAGE_VOID, 0, value));
  assert(!decodeScalarParameter(STORAGE_RGB, 0, value));
  assert(!decodeScalarParameter(STORAGE_STRING, 0, value));

  // Scalar command codes and suffixes remain wire-compatible.
  assert(COMMAND_ON == 1 && COMMAND_TOGGLE == 4 && COMMAND_RESET == 25);
  assert(SUFFIX_CMD == 1 && SUFFIX_SET == 2 && SUFFIX_VAL == 3 && SUFFIX_RAW == 13);
}

static void testItemQuery() {
  uint8_t data[ITEM_QUERY_DLC] = {};
  uint8_t suffix = 0xFF;
  assert(encodeItemQuery(0, data));
  assert(data[0] == 0);
  assert(decodeItemQuery(data, sizeof(data), suffix) && suffix == 0);
  assert(encodeItemQuery(3, data));
  assert(decodeItemQuery(data, sizeof(data), suffix) && suffix == 3);
  assert(!decodeItemQuery(data, 0, suffix));
  assert(!decodeItemQuery(data, 2, suffix));
}

static void testCapabilities() {
  uint8_t request[CAPABILITIES_REQUEST_DLC] = {0};
  assert(isValidCapabilitiesRequest(request, sizeof(request)));
  request[0] = 1;
  assert(!isValidCapabilitiesRequest(request, sizeof(request)));
  assert(!isValidCapabilitiesRequest(request, 2));

  Capabilities caps = {};
  caps.major = VERSION_MAJOR;
  caps.minor = VERSION_MINOR;
  caps.flags = CAP_ITEM_QUERY | CAP_UPTIME | CAP_LOOKUP_CLIENT | CAP_LOOKUP_SERVER |
               CAP_CONFIG_CLIENT | CAP_CONFIG_SERVER;
  uint8_t response[CAPABILITIES_RESPONSE_DLC] = {};
  assert(encodeCapabilities(caps, response));
  const uint8_t expected[] = {0x01, 0x01, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00};
  assert(memcmp(response, expected, sizeof(response)) == 0);

  Capabilities decoded = {};
  assert(decodeCapabilities(response, sizeof(response), decoded));
  assert(decoded.major == 1 && decoded.minor == 1 && decoded.flags == 0x3F);

  response[6] = 1;
  assert(!decodeCapabilities(response, sizeof(response), decoded));
  response[6] = 0;
  assert(!decodeCapabilities(response, 7, decoded));
}

int main() {
  testIdentifiers();
  testItemCommand();
  testScalarDecoding();
  testItemQuery();
  testCapabilities();
  printf("PASS: LightHub protocol 1.1 host vectors\n");
  return 0;
}
