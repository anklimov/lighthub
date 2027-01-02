#pragma once

#include "can_ota.h"

namespace lightspot {

/// Forward-only LHFW reader on the CAN master. Only the current CAN frame is
/// retained for retransmission. Timers use unsigned differences across millis() wrap.
struct Upload {
    enum Phase { Header, Authorizing, CRC, Waiting, Reading, Skipping, Verifying, Trial, Failed };
    Phase phase;
    uint16_t session, page, authIndex;
    uint32_t fileSize, length, consumed, verified, expected, checksum;
    uint32_t lastProgress, lastSend, lastData;
    uint8_t header[160], proof[64], have;
    Frame tx;
    const char *error;

    /// Reset the transfer, copy the operator proof and start reading the manifest.
    void start(uint16_t sid, uint32_t size, const uint8_t *signature, uint32_t now) {
        *this = {};
        session = sid;
        fileSize = size;
        memcpy(proof, signature, sizeof proof);
        lastProgress = now;
    }
    void fail(const char *why) { phase = Failed; error = why; }
    uint32_t pageEnd() const {
        uint32_t end = (page + 1u) * 1024;
        return end < length ? end : length;
    }
    /// Check the LHFW layout and length. This is not a signature check.
    bool valid() {
        using lighthub_protocol::readLe32;
        length = readLe32(header + 20);
        return !memcmp(header, "LHFW", 4) && header[4] == 1 && header[5] == 1 &&
            le16(header + 6) == 160 && le16(header + 8) == 1 && le16(header + 10) == 1 &&
            le16(header + 12) == 1 && le16(header + 14) == 1 && readLe32(header + 16) == 0x08003400 &&
            length >= 8 && length <= can_node::maxCapacity && readLe32(header + 24) == 1024 && !header[95] &&
            fileSize == 160 + length + 4 * ((length + 1023) / 1024);
    }
    void prepareAuth() {
        tx = {authIndex, auth, 8, false, {}};
        memcpy(tx.data, authIndex < 20 ? header + 8 * authIndex : proof + 8 * (authIndex - 20), 8);
    }
    void completePage(uint32_t now) {
        if (~checksum != expected) return fail("page_crc");
        verified = consumed;
        ++page;
        lastProgress = now;
        if (verified == length) {
            tx = reply(Finish, session);
            tx.len = 2;
            tx.response = false;
            phase = Verifying;
            lastSend = now - 500;
        } else phase = CRC;
    }
    void receive(const Frame &f, uint32_t now) {
        if (phase == Failed || phase == Trial || f.len < 2 || le16(f.data) != session) return;
        if (f.type == OTAFrame && f.response && f.subject == Nack && f.len == 4) {
            switch (le16(f.data + 2)) {
            case Denied: return fail("denied");
            case FlashError: return fail("flash");
            case PageCRC: return fail("page_crc");
            case ImageError: return fail("image");
            default: return fail("protocol");
            }
        }
        if (phase == Authorizing && f.type == auth && f.response && f.len == 2 && f.subject == authIndex) {
            lastProgress = now;
            if (++authIndex == 28) phase = CRC;
            else { prepareAuth(); lastSend = now - 500; }
            return;
        }
        if (f.type != OTAFrame) return;
        if (phase == Verifying && f.response && f.subject == Finish && f.len == 4) {
            phase = Trial;
            lastProgress = now;
            return;
        }
        if (phase != Waiting) return;
        if (f.response && f.subject == PageOK && f.len == 4 && le16(f.data + 2) == page) {
            if (consumed == pageEnd()) completePage(now);
            else if (consumed == page * 1024u) phase = Skipping;
            else fail("order");
        } else if (!f.response && f.len == 2 && f.subject < Begin) {
            if (tx.response && tx.subject == f.subject) lastSend = now - 500;
            else if (f.subject * 8u == consumed && consumed < pageEnd()) phase = Reading;
        }
    }

    // read() may return any number from zero to the requested count.
    // One bounded read or transmission per call; never wait for the socket.
    template<class Read, class Send>
    void tick(uint32_t now, Read read, Send send) {
        if (phase == Failed || phase == Trial) return;
        if (now - lastProgress >= 10000) {
            // FINISH ACK may have been lost during reset. Only a fresh
            // confirmed INFO with the full image hash can prove success.
            if (phase == Verifying) { phase = Trial; lastProgress = now; }
            else fail("timeout");
            return;
        }
        if (phase == Authorizing || phase == Waiting || phase == Verifying) {
            if (now - lastSend >= 500) {
                // Leave time for automation on the shared 50 kbit/s bus.
                if (tx.response && now - lastData < 18) return;
                if (tx.response) lastData = now;
                lastSend = now;
                send(tx);
            }
            return;
        }
        unsigned need = phase == Header ? 160 : phase == CRC ? 4 :
                        (pageEnd() - consumed < 8 ? pageEnd() - consumed : 8);
        uint8_t *dst = phase == Header ? header : tx.data;
        unsigned n = read(dst + have, need - have);
        if (!n) return;
        lastProgress = now;
        have += n;
        if (have < need) return;
        have = 0;
        if (phase == Header) {
            if (!valid()) return fail("manifest");
            prepareAuth();
            phase = Authorizing;
        } else if (phase == CRC) {
            expected = lighthub_protocol::readLe32(tx.data);
            checksum = ~0u;
            tx = reply(Page, session, page);
            tx.len = 8;
            tx.response = false;
            lighthub_protocol::writeLe32(tx.data + 4, expected);
            phase = Waiting;
        } else {
            for (unsigned i = 0; i < need; ++i) {
                checksum ^= tx.data[i];
                for (int bit = 0; bit < 8; ++bit)
                    checksum = (checksum >> 1) ^ ((checksum & 1) ? 0xEDB88320u : 0);
            }
            tx.subject = consumed / 8;
            tx.type = OTAFrame;
            tx.response = true;
            tx.len = need;
            consumed += need;
            if (phase == Skipping) {
                if (consumed == pageEnd()) completePage(now);
                return;
            }
            phase = Waiting;
        }
        lastSend = now - 500;
    }
};
} // namespace lightspot
