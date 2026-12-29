// clang++ -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined protocol/tests/test_pagedflash.cpp -o check
#include "../../lighthub/pagedflash.h"
#include <assert.h>
#include <string>

namespace {
uint8_t memory[12 * 4096];
unsigned erases;
int remaining;

template<unsigned Page, unsigned Unit> struct Flash {
    static constexpr unsigned pageSize = Page, unit = Unit;
    static const uint8_t *address(unsigned at) {
        assert(at >= Page && at < 11 * Page);
        return memory + at;
    }
    static bool erasePage(unsigned at) {
        assert(at % Page == 0 && at >= Page && at < 11 * Page);
        if (!remaining--) return false;
        ++erases;
        memset(memory + at, 0xff, Page);
        return true;
    }
    static bool program(unsigned at, const uint8_t *p) {
        assert(at % Unit == 0 && at >= Page && at + Unit <= 11 * Page);
        if (!remaining--) return false;
        for (unsigned i = 0; i < Unit; ++i) assert(memory[at + i] == 0xff);
        memcpy(memory + at, p, Unit);
        return true;
    }
};

template<unsigned Page, unsigned Unit> void exercise() {
    using File = pagedflash::Record<Flash<Page, Unit>>;
    constexpr unsigned json = Page, sys = Page * 9;
    constexpr unsigned cap = 8 * Page - File::headerSize;
    constexpr unsigned magic = 0x314a484c, sysMagic = 0x3153484c;
    static_assert(sizeof(File) <= 80, "don't buffer pages");
    memset(memory, 0x51, sizeof(memory));
    remaining = -1;
    File f;
    f.open(sys, Page, sysMagic, true);
    assert(!f.data);
    for (unsigned i = 0; i < 132; ++i) assert(f.append(i));
    assert(f.commit());
    f.open(sys, Page, sysMagic, true);
    assert(f.patch(13, 13) && !f.changed());
    // At every possible failed erase/program, the old settings still boot.
    for (int i = 0; ; ++i) {
        remaining = i;
        f.open(sys, Page, sysMagic, true);
        assert(f.length == 132 && f.data[13] == 13);
        if (f.patch(13, 0xee) && f.copyTo(132) && f.commit()) break;
        assert(i < 200);
    }
    remaining = -1;
    f.open(sys, Page, sysMagic, true);
    for (unsigned i = 0; i < 132; ++i) assert(f.data[i] == (i == 13 ? 0xee : i));
    uint8_t saved[2 * Page];
    memcpy(saved, memory + sys, sizeof(saved));

    for (unsigned n : {cap, cap - 1, 1u, Page - File::headerSize - 1,
                       Page - File::headerSize, Page - File::headerSize + 1, 0u}) {
        erases = 0;
        f.begin(json, 8 * Page, magic);
        for (unsigned i = 0; i < n; ++i) assert(f.append(i));
        assert(f.commit());
        f.open(json, 8 * Page, magic, false);
        assert(f.data && f.length == n);
        for (unsigned i = 0; i < n; ++i) assert(f.data[i] == uint8_t(i));
        assert(erases == (n + File::headerSize + Page - 1) / Page);
    }
    f.begin(json, 8 * Page, magic);
    for (unsigned i = 0; i < cap; ++i) assert(f.append('x'));
    assert(!f.append('!') && !f.commit());
    f.open(json, 8 * Page, magic, false);
    assert(!f.data);
    // Interrupted JSON must not look complete, even during header commit.
    std::string body(Page + 1, 'b');
    for (int i = 0; ; ++i) {
        remaining = i;
        f.open(json, 8 * Page, magic, false);
        assert(!f.data);
        f.begin(json, 8 * Page, magic);
        for (char c : body) if (!f.append(c)) break;
        if (f.commit()) break;
        assert(i < int(Page));
    }
    f.open(json, 8 * Page, magic, false);
    assert(f.length == body.size() && !memcmp(f.data, body.data(), body.size()));
    memory[json + Page] ^= 1;
    f.open(json, 8 * Page, magic, false);
    assert(!f.data);
    assert(!memcmp(saved, memory + sys, sizeof(saved)));
    for (unsigned i = 0; i < Page; ++i) assert(memory[i] == 0x51);
}
} // namespace

int main() {
    exercise<1024, 2>(); // F103
    exercise<4096, 4>(); // nRF52
    exercise<2048, 8>();
    exercise<4096, 16>();
    exercise<4096, 32>();
}
