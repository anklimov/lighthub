#pragma once

#include "stm32f1xx.h"
#include "lightspot_abi.h"
#include "chipidentity.h"

namespace lightspot {

inline void enableBackup() {
    RCC->APB1ENR |= RCC_APB1ENR_PWREN | RCC_APB1ENR_BKPEN;
    PWR->CR |= PWR_CR_DBP;
}

inline void identify(uint8_t mac[6]) {
    if (keys().mac[0] != 0xFF) memcpy(mac, keys().mac, 6);
    else {
        uint32_t words[4];
        chip_identity::readF103(words);
        chip_identity::makeMac(words, mac);
    }
}

// Use LSI synchronization timing and a backup-domain sequence for the challenge.
inline void newChallenge(Authorization &permit, uint16_t session) {
    enableBackup();
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    uint32_t timing[33];
    timing[0] = ++BKP->DR3;
    IWDG->KR = 0x5555;
    for (unsigned i = 1; i < 33; ++i) {
        IWDG->PR = 6;
        while (IWDG->SR) {}
        timing[i] = DWT->CYCCNT;
    }
    uint8_t digest[32];
    sha256(timing, sizeof(timing), digest);
    permit = {};
    permit.session = session;
    memcpy(permit.nonce, digest, sizeof(permit.nonce));
}

inline uint32_t applicationCapacity() {
    const uint16_t kib = *reinterpret_cast<const volatile uint16_t *>(FLASHSIZE_BASE);
    if (kib != 128 && kib != 256 && kib != 384 && kib != 512) return 0;
    return capacityFor(uint32_t(kib) * 1024, kib == 128 ? 1024 : 2048);
}

// Application confirmation requires one halfword, never an erase.
inline bool confirmApplication() {
    constexpr uint32_t address = meta + offsetof(Record, accepted);
    auto marker = reinterpret_cast<volatile const uint16_t *>(address);
    if (*marker != 0xFFFF || HAL_FLASH_Unlock() != HAL_OK) return false;
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);
    const auto status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, address, confirmed);
    return HAL_FLASH_Lock() == HAL_OK && status == HAL_OK && *marker == confirmed;
}

} // namespace lightspot
