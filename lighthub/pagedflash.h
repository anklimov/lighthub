#pragma once

#include <stdint.h>
#include <string.h>

/// One contiguous JSON file and two alternating slots for partial LHC3 updates.
/// Offsets are relative to the device's flash base.
namespace pagedflash {
struct Header {
    uint32_t magic, generation, length, crc;
};
static_assert(sizeof(Header) == 16, "Unexpected flash record layout");

template<class Flash> class Record {
    static constexpr unsigned unit = Flash::unit;
    uint32_t target, capacity;
    Header header;
    alignas(8) uint8_t pending[unit];
    bool failed;

    bool fail() { failed = true; return false; }

    static uint32_t checksum(const Header &h, const uint8_t *data) {
        uint32_t crc = ~0u;
        // Cover generation and length as well as the payload.
        const uint8_t *meta = reinterpret_cast<const uint8_t *>(&h) + 4;
        for (uint32_t i = 0; i < h.length + 8; ++i) {
            crc ^= i < 8 ? meta[i] : data[i - 8];
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
        }
        return ~crc;
    }

    bool valid(uint32_t slot, Header &h) const {
        memcpy(&h, Flash::address(slot), sizeof(h));
        return h.magic == header.magic && h.length <= capacity &&
               h.crc == checksum(h, Flash::address(slot + headerSize));
    }

    bool put(uint32_t offset) {
        return Flash::program(offset, pending) &&
               !memcmp(Flash::address(offset), pending, unit);
    }

public:
    static constexpr unsigned headerSize = (sizeof(Header) + unit - 1) / unit * unit;
    const uint8_t *data = nullptr;
    uint32_t length = 0;

    void begin(uint32_t first, uint32_t slotBytes, uint32_t magic) {
        capacity = slotBytes - headerSize;
        header = {magic, 1, 0, 0};
        failed = false;
        data = nullptr;
        length = 0;
        target = first;
    }

    void open(uint32_t first, uint32_t slotBytes, uint32_t magic, bool paired) {
        begin(first, slotBytes, magic);
        Header a, b;
        const bool hasA = valid(first, a);
        const bool hasB = paired && valid(first + slotBytes, b);
        if (!hasA && !hasB) return;
        const bool useB = hasB && (!hasA || int32_t(b.generation - a.generation) > 0);
        const Header &current = useB ? b : a;
        data = Flash::address(first + (useB ? slotBytes : 0) + headerSize);
        length = current.length;
        header.generation = current.generation + 1;
        if (paired && !useB) target += slotBytes;
    }

    bool append(uint8_t byte) {
        if (failed || header.length >= capacity) return fail();
        const uint32_t offset = target + headerSize + header.length;
        if ((!header.length || offset % Flash::pageSize == 0) &&
            !Flash::erasePage(header.length ? offset : target)) return fail();
        pending[header.length % unit] = byte;
        ++header.length;
        if (header.length % unit == 0 && !put(offset + 1 - unit)) return fail();
        return true;
    }

    // LHC3 setters seek to a field and overwrite it. Stream untouched bytes
    // from the live slot, never buffering the system block or a flash page.
    bool copyTo(uint32_t pos) {
        if (!data || pos > length || pos < header.length) return false;
        while (header.length < pos)
            if (!append(data[header.length])) return false;
        return true;
    }

    bool patch(uint32_t pos, uint8_t byte) {
        if (!header.length && pos < length && data[pos] == byte) return true;
        return copyTo(pos) && append(byte);
    }

    bool changed() const { return header.length != 0; }

    bool commit() {
        if (failed) return false;
        failed = true; // require a new open before another write
        if (!header.length && !Flash::erasePage(target)) return false;
        const uint32_t start = target + headerSize;
        const unsigned tail = header.length % unit;
        if (tail) {
            memset(pending + tail, 0xff, unit - tail);
            if (!put(start + header.length - tail)) return false;
        }
        header.crc = checksum(header, Flash::address(start));
        // Write the unit containing the magic last. Until then an interrupted
        // JSON is absent and an interrupted settings update keeps the old slot.
        const uint8_t *p = reinterpret_cast<const uint8_t *>(&header);
        for (unsigned end = headerSize; end; end -= unit) {
            const unsigned i = end - unit;
            memset(pending, 0xff, unit);
            memcpy(pending, p + i, end > sizeof(Header) ? sizeof(Header) - i : unit);
            if (!put(target + i)) return false;
        }
        Header check;
        return valid(target, check);
    }
};
} // namespace pagedflash
