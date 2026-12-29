#pragma once

#include <stdint.h>

// Keep the deployed LightHub MAC mapping available to the bootloader without
// Arduino or the configuration store. These are four little-endian words,
// not the contiguous twelve bytes of the F103 factory UID.
namespace chip_identity {

inline void readF103(uint32_t words[4]) {
    const uintptr_t base = 0x1FFFF7E8UL;
    words[0] = *reinterpret_cast<const volatile uint16_t *>(base);
    words[1] = *reinterpret_cast<const volatile uint16_t *>(base + 2);
    words[2] = *reinterpret_cast<const volatile uint32_t *>(base + 4);
    words[3] = *reinterpret_cast<const volatile uint32_t *>(base + 8);
}

inline void makeMac(const uint32_t words[4], uint8_t mac[6]) {
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(words);
    mac[0] = 0xDE;
    for (uint8_t i = 1; i < 6; ++i, bytes += 3)
        mac[i] = static_cast<uint8_t>(bytes[0] + bytes[1] + bytes[2]);
}

} // namespace chip_identity
