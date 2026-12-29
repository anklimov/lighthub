#pragma once

// Include after Arduino.h so the selected core supplies the HAL definitions.
namespace pagedflash {
struct Device {
#if defined(NRF5)
    static constexpr unsigned unit = 4;
#if defined(NRF51)
    static constexpr unsigned pageSize = 1024;
#else
    static constexpr unsigned pageSize = 4096;
#endif
#elif defined(ARDUINO_ARCH_STM32) && defined(STM32F1xx)
    // Runtime geometry: 1 KiB pages on medium-density, 2 KiB on
    // high-density (256..512 KiB) and XL-density parts.
    static unsigned pageSize;
#if defined(FLASH_TYPEPROGRAM_HALFWORD)
    static constexpr unsigned unit = 2;
#else
#error "Unsupported STM32F1 flash programming unit"
#endif
#elif defined(ARDUINO_ARCH_STM32)
#if defined(FLASH_TYPEERASE_SECTORS) && defined(FLASH_SECTOR_SIZE)
    static constexpr unsigned pageSize = FLASH_SECTOR_SIZE;
#elif defined(FLASH_TYPEERASE_SECTORS)
    // F2/F4/F7: reserve only the equal-sized large sectors at the end.
#if defined(LH_FLASH_SECTOR_SIZE)
    static constexpr unsigned pageSize = LH_FLASH_SECTOR_SIZE;
#elif defined(STM32F7xx)
    static constexpr unsigned pageSize = 256 * 1024;
#else
    static constexpr unsigned pageSize = 128 * 1024;
#endif
#else
    static constexpr unsigned pageSize = FLASH_PAGE_SIZE;
#endif
#if defined(FLASH_TYPEPROGRAM_FLASHWORD)
    static constexpr unsigned unit = FLASH_NB_32BITWORD_IN_FLASHWORD * 4;
#elif defined(FLASH_TYPEPROGRAM_QUADWORD)
    static constexpr unsigned unit = 16;
#elif defined(FLASH_TYPEPROGRAM_HALFWORD) && !defined(FLASH_TYPEERASE_SECTORS)
    static constexpr unsigned unit = 2;
#elif defined(FLASH_TYPEPROGRAM_WORD)
    static constexpr unsigned unit = 4;
#elif defined(FLASH_TYPEPROGRAM_DOUBLEWORD)
    static constexpr unsigned unit = 8;
#else
#error "Unsupported STM32 flash programming unit"
#endif
#else
#error "LH_CONFIG_PAGES requires STM32duino or Nordic nRF5"
#endif
    static bool supported();
    static const uint8_t *address(uint32_t offset);
    static bool erasePage(uint32_t offset);
    static bool program(uint32_t offset, const uint8_t *bytes);
};
} // namespace pagedflash
