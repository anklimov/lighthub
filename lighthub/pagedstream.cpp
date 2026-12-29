#ifdef LH_CONFIG_PAGES
#include "flashstream.h"
#include "options.h"

#if defined(ARDUINO_ARCH_STM32)
#include "stm32yyxx_ll_utils.h"
#elif defined(SOFTDEVICE_PRESENT) || defined(S132) || defined(S130) || defined(S110)
#error "Direct NVMC access requires a bare nRF5 target"
#endif

// Absolute linker symbol: STM32duino's board_upload.maximum_size or the
// Nordic linker script. Never guess where the running application ends.
extern "C" uint8_t LD_MAX_SIZE;

namespace pagedflash {
using File = Record<Device>;
#if defined(ARDUINO_ARCH_STM32) && defined(STM32F1xx)
unsigned Device::pageSize = 1024;
#endif
constexpr uint32_t systemMagic = 0x3153484c; // LHS1
#ifdef NOIP
constexpr uint32_t jsonMagic = 0x314a484c; // LHJ1
constexpr unsigned tagBytes = 0;
#else
constexpr uint32_t jsonMagic = 0x3154484c; // LHT1: JSON followed by its portal ETag
constexpr unsigned tagBytes = sizeof(flashstr);
#endif

static unsigned jsonSlotBytes() { return LH_CONFIG_PAGES * Device::pageSize; }
static unsigned systemSlotBytes() {
    return ((SYSCONF_SIZE) + File::headerSize + Device::pageSize - 1) /
           Device::pageSize * Device::pageSize;
}
static unsigned reservedBytes() { return jsonSlotBytes() + 2 * systemSlotBytes(); }

// Absolute linker symbol: STM32duino's board_upload.maximum_size or the
// Nordic linker script. On F103 high-density parts the linker keeps the
// first 128 KiB layout, but the configuration store uses the real end of
// Flash so the larger physical pages stay aligned and isolated.
static uint32_t jsonBase() {
#if defined(ARDUINO_ARCH_STM32) && defined(STM32F1xx)
    const uint32_t size = LL_GetFlashSize() * 1024u;
    if (size > 128u * 1024u) return size - reservedBytes();
#endif
    return reinterpret_cast<uintptr_t>(&LD_MAX_SIZE);
}

bool Device::supported() {
#ifdef NRF5
    if (NRF_FICR->CODEPAGESIZE != Device::pageSize) return false;
    const uint32_t size = NRF_FICR->CODESIZE * Device::pageSize;
#else
    const uint32_t size = LL_GetFlashSize() * 1024u;
#if defined(ARDUINO_ARCH_STM32) && defined(STM32F1xx)
    Device::pageSize = size > 128u * 1024u ? 2048u : 1024u;
#endif
    // An option-byte change can remap an erase to the application bank.
#if defined(SYSCFG_MEMRMP_FB_MODE)
    if (SYSCFG->MEMRMP & SYSCFG_MEMRMP_FB_MODE) return false;
#endif
#if defined(FLASH_OPTR_SWAP_BANK)
    if (FLASH->OPTR & FLASH_OPTR_SWAP_BANK) return false;
#elif defined(FLASH_OPTSR_SWAP_BANK)
    if (FLASH->OPTSR_CUR & FLASH_OPTSR_SWAP_BANK) return false;
#endif
#if defined(FLASH_OPTR_DBANK) && defined(FLASH_PAGE_SIZE_128_BITS)
    if (!(FLASH->OPTR & FLASH_OPTR_DBANK)) return false;
#endif
#if defined(FLASH_OPTR_DUALBANK) && defined(FLASH_BANK_2)
    if (size <= 512 * 1024 && !(FLASH->OPTR & FLASH_OPTR_DUALBANK)) return false;
#endif
#if defined(FLASH_TYPEERASE_SECTORS) && !defined(FLASH_SECTOR_SIZE)
    // Each bank starts with four small sectors and one medium sector.
    // Together they occupy the same space as one large sector.
#if defined(FLASH_OPTCR_nDBANK)
    if (size != 2048 * 1024 || Device::pageSize != ((FLASH->OPTCR & FLASH_OPTCR_nDBANK) ?
                                           256u * 1024 : 128u * 1024)) return false;
#elif defined(STM32F7xx)
    if (size != 4 * Device::pageSize) return false;
#else
    if (Device::pageSize != 128 * 1024) return false;
#if defined(FLASH_OPTCR_DB1M)
    if (size == 1024 * 1024 && (FLASH->OPTCR & FLASH_OPTCR_DB1M)) return false;
#endif
#endif
    if (size / Device::pageSize > 8 &&
        (size / Device::pageSize != 16 || reservedBytes() > 7 * Device::pageSize))
        return false;
#endif
#endif
    if (LH_CONFIG_PAGES == 0 || Device::pageSize % Device::unit ||
        jsonSlotBytes() <= File::headerSize + tagBytes)
        return false;
    return size > reservedBytes() && jsonBase() % Device::pageSize == 0 &&
           jsonBase() == size - reservedBytes();
}

const uint8_t *Device::address(uint32_t offset) {
#ifdef NRF5
    return reinterpret_cast<const uint8_t *>(offset);
#else
    return reinterpret_cast<const uint8_t *>(FLASH_BASE + offset);
#endif
}

#ifdef NRF5
static void nvmcMode(uint32_t mode) {
    while (!NRF_NVMC->READY) {}
    NRF_NVMC->CONFIG = mode << NVMC_CONFIG_WEN_Pos;
    while (!NRF_NVMC->READY) {}
}
#endif

bool Device::erasePage(uint32_t offset) {
    if (offset - jsonBase() >= reservedBytes() || offset % Device::pageSize) return false;
#ifdef NRF5
    nvmcMode(NVMC_CONFIG_WEN_Een);
    NRF_NVMC->ERASEPAGE = offset;
    nvmcMode(NVMC_CONFIG_WEN_Ren);
    return *reinterpret_cast<volatile const uint32_t *>(offset) == 0xffffffffu;
#else
    FLASH_EraseInitTypeDef erase = {};
#if defined(FLASH_TYPEERASE_SECTORS)
    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
#if defined(FLASH_SECTOR_SIZE)
    erase.Sector = offset / Device::pageSize;
#if defined(FLASH_BANK_2) && defined(FLASH_BANK_SIZE)
    erase.Banks = offset < FLASH_BANK_SIZE ? FLASH_BANK_1 : FLASH_BANK_2;
    erase.Sector = (offset % FLASH_BANK_SIZE) / Device::pageSize;
#elif defined(FLASH_BANK_1)
    erase.Banks = FLASH_BANK_1;
#endif
#else
    const unsigned index = offset / Device::pageSize;
    erase.Sector = index + (index >= 8 ? 8 : 4);
#endif
    erase.NbSectors = 1;
#if defined(FLASH_VOLTAGE_RANGE_3)
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;
#endif
#else
    erase.TypeErase = FLASH_TYPEERASE_PAGES;
#if defined(STM32F0xx) || defined(STM32F1xx) || defined(STM32F3xx) || defined(STM32L0xx) || defined(STM32L1xx)
    erase.PageAddress = FLASH_BASE + offset;
#else
    erase.Page = offset / Device::pageSize;
#if defined(FLASH_BANK_2) && defined(FLASH_BANK_SIZE)
    erase.Banks = offset < FLASH_BANK_SIZE ? FLASH_BANK_1 : FLASH_BANK_2;
    erase.Page = (offset % FLASH_BANK_SIZE) / Device::pageSize;
#elif defined(FLASH_BANK_1) && !defined(STM32WBAxx)
    erase.Banks = FLASH_BANK_1;
#endif
#endif
    erase.NbPages = 1;
#endif
    uint32_t pageError;
    if (HAL_FLASH_Unlock() != HAL_OK) return false;
#ifdef FLASH_FLAG_ALL_ERRORS
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
#elif defined(FLASH_FLAG_PGERR) && defined(FLASH_FLAG_WRPERR)
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);
#endif
    const auto status = HAL_FLASHEx_Erase(&erase, &pageError);
    return HAL_FLASH_Lock() == HAL_OK && status == HAL_OK;
#endif
}

bool Device::program(uint32_t offset, const uint8_t *bytes) {
    if (offset - jsonBase() >= reservedBytes() || offset % unit) return false;
#ifdef NRF5
    uint32_t word;
    memcpy(&word, bytes, sizeof(word));
    nvmcMode(NVMC_CONFIG_WEN_Wen);
    *reinterpret_cast<volatile uint32_t *>(offset) = word;
    nvmcMode(NVMC_CONFIG_WEN_Ren);
    return true;
#else
#if defined(FLASH_TYPEPROGRAM_FLASHWORD)
    const auto type = FLASH_TYPEPROGRAM_FLASHWORD;
    const auto value = reinterpret_cast<uintptr_t>(bytes);
#elif defined(FLASH_TYPEPROGRAM_QUADWORD)
    const auto type = FLASH_TYPEPROGRAM_QUADWORD;
    const auto value = reinterpret_cast<uintptr_t>(bytes);
#else
#if defined(FLASH_TYPEPROGRAM_HALFWORD) && !defined(FLASH_TYPEERASE_SECTORS)
    const auto type = FLASH_TYPEPROGRAM_HALFWORD;
#elif defined(FLASH_TYPEPROGRAM_WORD)
    const auto type = FLASH_TYPEPROGRAM_WORD;
#else
    const auto type = FLASH_TYPEPROGRAM_DOUBLEWORD;
#endif
    uint64_t value = 0;
    memcpy(&value, bytes, unit);
#endif
    if (HAL_FLASH_Unlock() != HAL_OK) return false;
    const auto status = HAL_FLASH_Program(type, FLASH_BASE + offset, value);
    return HAL_FLASH_Lock() == HAL_OK && status == HAL_OK;
#endif
}
} // namespace pagedflash

unsigned int configCapacity() {
    const unsigned payload = pagedflash::jsonSlotBytes() -
                             pagedflash::File::headerSize - pagedflash::tagBytes;
    return payload < MAX_JSON_CONF_SIZE ? payload : MAX_JSON_CONF_SIZE;
}

int flashStream::open(short file, char mode) {
    using namespace pagedflash;
    openmode = 0;
    if (!Device::supported() || (file != FN_CONFIG_JSON && file != FN_CONFIG_BIN)) return 0;
    clearWriteError();
    pos = 0;
    textMode = file == FN_CONFIG_JSON;
    if (textMode) {
        if (mode == 'w') {
            record.begin(jsonBase(), jsonSlotBytes(), jsonMagic);
            streamSize = configCapacity();
        } else {
            record.open(jsonBase(), jsonSlotBytes(), jsonMagic, false);
            if (!record.length) streamSize = 0;
            else if (record.length < tagBytes) return 0;
            else streamSize = record.length - tagBytes;
        }
    } else {
        record.open(jsonBase() + jsonSlotBytes(), systemSlotBytes(), systemMagic, true);
        streamSize = SYSCONF_SIZE;
        if (mode != 'w' && record.length != streamSize) return 0;
    }
    openmode = mode == 'w' ? 'w' : 'r';
    return 1;
}

unsigned int flashStream::seek(unsigned int offset) {
    if (openmode == 'w' && offset != pos) {
        setWriteError();
        return pos;
    }
    pos = min(offset, streamSize);
    return pos;
}

int flashStream::available() {
    return openmode == 'r' && record.data && pos < streamSize;
}

int flashStream::peek() {
    return available() ? record.data[pos] : -1;
}

int flashStream::read() {
    return available() ? record.data[pos++] : -1;
}

size_t flashStream::write(uint8_t byte) {
    // System settings use 'r' + seek + write for individual field updates.
    if (openmode && !getWriteError() && pos < streamSize) {
        const bool ok = openmode == 'w' ? record.append(byte)
                                       : !textMode && record.patch(pos, byte);
        if (ok) {
            ++pos;
            return 1;
        }
    }
    setWriteError();
    return 0;
}

bool flashStream::readConfigTag(flashstr &tag) {
    tag[0] = 0;
#ifndef NOIP
    if (!openConfig('r')) return false;
    if (record.length) {
        memcpy(tag, record.data + streamSize, pagedflash::tagBytes);
        tag[pagedflash::tagBytes - 1] = 0;
    }
    close();
#endif
    return true;
}

bool flashStream::finishConfig(const char *tag, bool complete) {
    bool ok = textMode && openmode == 'w' && complete && !getWriteError();
#ifndef NOIP
    // Commit the validator and JSON together.
    const size_t n = strlen(tag);
    if (n >= pagedflash::tagBytes) ok = false;
    for (unsigned i = 0; ok && i < pagedflash::tagBytes; ++i)
        ok = record.append(i < n ? tag[i] : 0);
#endif
    openmode = 0;
    if (!ok || !record.commit()) setWriteError();
    return !getWriteError();
}

// Length replaces the EOF byte. Only a completed transaction may publish
// the last (possibly odd) byte and the record header.
void flashStream::putEOF() {}
void flashStream::flush() {}

void flashStream::close() {
    if (!openmode) return;
    if (textMode && openmode == 'w') {
        // Empty open/close is the explicit clear command. A nonempty stream
        // closed without finishConfig (e.g. a short transfer) is aborted.
        finishConfig("", pos == 0);
    } else if (!textMode && record.changed() && !getWriteError()) {
        const bool full = openmode == 'w' ? pos == streamSize : record.copyTo(streamSize);
        if (!full || !record.commit()) setWriteError();
    }
    openmode = 0;
}
#endif
