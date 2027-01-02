#pragma once

/**
 * @file lighthub_protocol.h
 * @brief LightHub protocol 1.1 — transport-neutral wire definitions.
 *
 * This header is the single source of truth shared by LightHub firmware and
 * the ESPHome component. It uses fixed-width types only and does not depend
 * on Arduino, ESPHome or C++ bitfield layout.
 *
 * Protocol 1.1 keeps the 29-bit CAN identifier and the legacy itemCommand
 * payload byte-for-byte compatible with protocol 1.0. It adds:
 *   - itemQuery (9): a data-frame status request replacing unused RTR use;
 *   - capabilities (10): protocol version and feature discovery.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/** Payload type carried in CAN ID bits 24..27. */
enum payloadType {
  unknown = 0,
  itemCommand = 1,   /**< Item command (status=0) or status report (status=1). */
  lookupMAC = 2,     /**< MAC lookup request / assigned ID response. */
  configFrame = 3,   /**< Legacy streaming JSON config transfer. */
  OTAFrame = 4,      /**< LightSpot node information and application transfer. */
  auth = 5,          /**< LightSpot session authorization. */
  metric = 6,        /**< Metric value, e.g. uptime. */
  sysCmd = 7,        /**< System command. */
  rawPinCtrl = 8,    /**< Raw GPIO control. */
  itemQuery = 9,     /**< Protocol 1.1: item status query (data frame). */
  capabilities = 10  /**< Protocol 1.1: capabilities request / response. */
};

/** Metric identifiers used in metric frames. */
enum metricType {
  MAC = 1,
  IP = 2,
  NetMask = 3,
  GW = 4,
  DNS = 5,
  UpTime = 6,
  Salt = 7,
  FreeHeap = 8
};

/** System commands accepted in sysCmd frames. */
enum commandType {
  reboot = 1,
  get = 2,
  save = 3,
  load = 4
};

/// Shared frame codecs and capability flags used by LightHub and ESPHome.
namespace lighthub_protocol {

static const uint8_t VERSION_MAJOR = 1;
static const uint8_t VERSION_MINOR = 1;

/* subItemId 63 means "no subitem"; bit 5 (0x20) marks a command subitem. */

/** Feature flags reported by the capabilities response, little-endian uint32. */
enum CapabilityFlag : uint32_t {
  CAP_ITEM_QUERY = 1UL << 0,
  CAP_UPTIME = 1UL << 1,
  CAP_LOOKUP_CLIENT = 1UL << 2,
  CAP_LOOKUP_SERVER = 1UL << 3,
  CAP_CONFIG_CLIENT = 1UL << 4,
  CAP_CONFIG_SERVER = 1UL << 5,
  CAP_OTA_ENTER = 1UL << 6,
  CAP_OTA_BOOT = 1UL << 8
};

/** itemCmd storage types (legacy ST_* values). */
enum StorageType : uint8_t {
  STORAGE_VOID = 0,
  STORAGE_PERCENTS255 = 1,
  STORAGE_HSV255 = 2,
  STORAGE_HS = 3,
  STORAGE_RGB = 4,
  STORAGE_RGBW = 5,
  STORAGE_TENS = 6,
  STORAGE_FLOAT = 7,
  STORAGE_FLOAT_CELSIUS = 8,
  STORAGE_FLOAT_FARENHEIT = 9,
  STORAGE_INT32 = 10,
  STORAGE_UINT32 = 11,
  STORAGE_STRING = 12
};

/** Command codes (legacy CMD_* values). */
enum CommandCode : uint8_t {
  COMMAND_VOID = 0,
  COMMAND_ON = 1,
  COMMAND_OFF = 2,
  COMMAND_REST = 3,
  COMMAND_TOGGLE = 4,
  COMMAND_HALT = 5,
  COMMAND_XON = 6,
  COMMAND_XOFF = 7,
  COMMAND_INCREASE = 8,
  COMMAND_DECREASE = 9,
  COMMAND_ENABLE = 10,
  COMMAND_DISABLE = 11,
  COMMAND_UNFREEZE = 12,
  COMMAND_FREEZE = 13,
  COMMAND_AUTO = 14,
  COMMAND_FAN_ONLY = 15,
  COMMAND_HIGH = 16,
  COMMAND_MEDIUM = 17,
  COMMAND_LOW = 18,
  COMMAND_HEAT_COOL = 19,
  COMMAND_HEAT = 20,
  COMMAND_COOL = 21,
  COMMAND_DRY = 22,
  COMMAND_RGB = 23,
  COMMAND_HSV = 24,
  COMMAND_RESET = 25
};

/** Suffix codes (legacy S_* values); higher values are device-specific. */
enum SuffixCode : uint8_t {
  SUFFIX_NONE = 0,
  SUFFIX_CMD = 1,
  SUFFIX_SET = 2,
  SUFFIX_VAL = 3,
  SUFFIX_DELAYED = 4,
  SUFFIX_HSV = 5,
  SUFFIX_RGB = 6,
  SUFFIX_FAN = 7,
  SUFFIX_MODE = 8,
  SUFFIX_CTRL = 9,
  SUFFIX_HUE = 10,
  SUFFIX_SAT = 11,
  SUFFIX_TEMP = 12,
  SUFFIX_RAW = 13
};

/** Legacy TENS fixed-point scale. */
static const uint32_t TENS_SCALE = 100;

static const uint8_t CAPABILITIES_REQUEST_DLC = 1;
static const uint8_t CAPABILITIES_RESPONSE_DLC = 8;
static const uint8_t ITEM_QUERY_DLC = 1;

/** Decoded 29-bit identifier. Reserved bits 31..29 are never exposed. */
struct CanIdentifier {
  uint16_t subj;
  uint8_t device;
  uint8_t type;
  bool status;
};

/**
 * Encode the validated fields into an extended CAN identifier.
 * Rejects values that would be truncated; never silently masks input.
 */
inline bool encodeCanIdentifier(uint16_t subj, uint8_t device, uint8_t type, bool status, uint32_t &out) {
  if (type > 15) {
    return false;
  }
  out = static_cast<uint32_t>(subj) | (static_cast<uint32_t>(device) << 16) |
        (static_cast<uint32_t>(type) << 24) | (status ? (1UL << 28) : 0UL);
  return out <= 0x1FFFFFFFUL;
}

/** Decode an extended CAN identifier; values with non-zero reserved bits fail. */
inline bool decodeCanIdentifier(uint32_t raw, CanIdentifier &out) {
  if (raw > 0x1FFFFFFFUL) {
    return false;
  }
  out.subj = static_cast<uint16_t>(raw & 0xFFFFUL);
  out.device = static_cast<uint8_t>((raw >> 16) & 0xFFUL);
  out.type = static_cast<uint8_t>((raw >> 24) & 0x0FUL);
  out.status = ((raw >> 28) & 0x01UL) != 0;
  return true;
}

/**
 * Convert an item address (10-bit item, 6-bit subitem) to subjId.
 * Rejects ranges that do not fit. This helper is not for sequence numbers
 * or CRCs, which legitimately use all 16 bits.
 */
inline bool encodeItemAddress(uint16_t item, uint8_t subItem, uint16_t &subj) {
  if (item > 1023 || subItem > 63) {
    return false;
  }
  subj = static_cast<uint16_t>((item << 6) | subItem);
  return true;
}

inline bool decodeItemAddress(uint16_t subj, uint16_t &item, uint8_t &subItem) {
  item = static_cast<uint16_t>((subj >> 6) & 0x03FFU);
  subItem = static_cast<uint8_t>(subj & 0x3FU);
  return true;
}

// Optional lookupMAC request extension. Replies always carry just the MAC;
// their configuration CRC lives in the identifier, not in bytes 6 and 7.
static const uint8_t LOOKUP_MAC_DLC = 6;
static const uint8_t LOOKUP_EXTENDED_DLC = 8;
enum class LookupMode : uint8_t { App = 0, Boot = 1, Recovery = 2 };

struct LookupInfo {
  uint8_t target;
  LookupMode mode;
  bool otaCapable;
};

inline bool encodeLookupRequest(const uint8_t mac[6], const LookupInfo &info, uint8_t out[8]) {
  const uint8_t mode = static_cast<uint8_t>(info.mode);
  if (mode > 2) return false;
  memcpy(out, mac, LOOKUP_MAC_DLC);
  out[6] = info.target;
  out[7] = static_cast<uint8_t>(0x10 | (info.otaCapable ? 4 : 0) | mode);
  return true;
}

// False means no usable extension. The MAC may still be a valid legacy lookup.
inline bool decodeLookupInfo(const uint8_t *data, size_t len, LookupInfo &info) {
  if (len != LOOKUP_EXTENDED_DLC || (data[7] & 0xF8) != 0x10 || (data[7] & 3) == 3)
    return false;
  info.target = data[6];
  info.mode = static_cast<LookupMode>(data[7] & 3);
  info.otaCapable = (data[7] & 4) != 0;
  return true;
}

/** Explicit byte layout of the legacy 8-byte itemCommand payload. */
struct ItemCommandPayload {
  uint8_t cmdCode;    /**< Byte 0. */
  uint8_t argType;    /**< Byte 1 bits 0..3 (ST_*). */
  uint8_t cmdEffect;  /**< Byte 1 bits 4..7, reserved for future use. */
  uint8_t suffixCode; /**< Byte 2 (S_*). */
  uint8_t cmdParam;   /**< Byte 3, reserved for future use. */
  uint32_t parameter; /**< Bytes 4..7, raw little-endian value bits. */
};

inline void writeLe32(uint8_t *out, uint32_t value) {
  out[0] = static_cast<uint8_t>(value & 0xFFUL);
  out[1] = static_cast<uint8_t>((value >> 8) & 0xFFUL);
  out[2] = static_cast<uint8_t>((value >> 16) & 0xFFUL);
  out[3] = static_cast<uint8_t>((value >> 24) & 0xFFUL);
}

inline uint32_t readLe32(const uint8_t *in) {
  return static_cast<uint32_t>(in[0]) | (static_cast<uint32_t>(in[1]) << 8) |
         (static_cast<uint32_t>(in[2]) << 16) | (static_cast<uint32_t>(in[3]) << 24);
}

inline bool encodeItemCommand(const ItemCommandPayload &in, uint8_t out[8]) {
  if (in.argType > 0x0F || in.cmdEffect > 0x0F) {
    return false;
  }
  out[0] = in.cmdCode;
  out[1] = static_cast<uint8_t>(in.argType | (in.cmdEffect << 4));
  out[2] = in.suffixCode;
  out[3] = in.cmdParam;
  writeLe32(out + 4, in.parameter);
  return true;
}

inline bool decodeItemCommand(const uint8_t *data, size_t dataLen, ItemCommandPayload &out) {
  if (dataLen != 8) {
    return false;
  }
  out.cmdCode = data[0];
  out.argType = static_cast<uint8_t>(data[1] & 0x0F);
  out.cmdEffect = static_cast<uint8_t>((data[1] >> 4) & 0x0F);
  out.suffixCode = data[2];
  out.cmdParam = data[3];
  out.parameter = readLe32(data + 4);
  return true;
}

/** IEEE-754 binary32 representation helpers; protocol requires little-endian bytes. */
static_assert(sizeof(float) == 4, "LightHub itemCommand requires 32-bit float");
inline uint32_t floatToBits(float value) {
  uint32_t bits = 0;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

inline float bitsToFloat(uint32_t bits) {
  float value = 0;
  memcpy(&value, &bits, sizeof(value));
  return value;
}

inline uint32_t int32ToBits(int32_t value) {
  uint32_t bits = 0;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

inline int32_t bitsToInt32(uint32_t bits) {
  int32_t value = 0;
  memcpy(&value, &bits, sizeof(value));
  return value;
}

/**
 * Decode a scalar itemCmd parameter according to its wire storage type.
 * Returns false for non-scalar types (colors, strings) and void.
 * PERCENTS255 is returned as raw 0..255; TENS is divided by TENS_SCALE.
 */
inline bool decodeScalarParameter(uint8_t argType, uint32_t parameterBits, float &out) {
  switch (argType) {
    case STORAGE_PERCENTS255:
      out = static_cast<float>(parameterBits & 0xFFUL);
      return true;
    case STORAGE_TENS:
      out = static_cast<float>(bitsToInt32(parameterBits)) / static_cast<float>(TENS_SCALE);
      return true;
    case STORAGE_FLOAT:
    case STORAGE_FLOAT_CELSIUS:
    case STORAGE_FLOAT_FARENHEIT:
      out = bitsToFloat(parameterBits);
      return true;
    case STORAGE_INT32:
      out = static_cast<float>(bitsToInt32(parameterBits));
      return true;
    case STORAGE_UINT32:
      out = static_cast<float>(parameterBits);
      return true;
    default:
      return false;
  }
}

/**
 * Protocol 1.1 itemQuery request payload (DLC=1).
 * Destination deviceId, itemId and subItemId are carried in the identifier.
 * Suffix 0 requests the default item status.
 */
inline bool decodeItemQuery(const uint8_t *data, size_t dataLen, uint8_t &suffix) {
  if (dataLen != ITEM_QUERY_DLC) {
    return false;
  }
  suffix = data[0];
  return true;
}

inline bool encodeItemQuery(uint8_t suffix, uint8_t out[ITEM_QUERY_DLC]) {
  out[0] = suffix;
  return true;
}

/** Protocol 1.1 capabilities payloads. */
struct Capabilities {
  uint8_t major;
  uint8_t minor;
  uint32_t flags;
};

/** Request: DLC=1, byte 0 must be zero. */
inline bool isValidCapabilitiesRequest(const uint8_t *data, size_t dataLen) {
  return dataLen == CAPABILITIES_REQUEST_DLC && data[0] == 0;
}

/** Response: 8 bytes, reserved bytes must be zero. */
inline bool encodeCapabilities(const Capabilities &in, uint8_t out[CAPABILITIES_RESPONSE_DLC]) {
  out[0] = in.major;
  out[1] = in.minor;
  writeLe32(out + 2, in.flags);
  out[6] = 0;
  out[7] = 0;
  return true;
}

inline bool decodeCapabilities(const uint8_t *data, size_t dataLen, Capabilities &out) {
  if (dataLen != CAPABILITIES_RESPONSE_DLC || data[6] != 0 || data[7] != 0) {
    return false;
  }
  out.major = data[0];
  out.minor = data[1];
  out.flags = readLe32(data + 2);
  return true;
}

}  // namespace lighthub_protocol
