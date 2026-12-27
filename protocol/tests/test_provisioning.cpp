// Host-side vectors: no Arduino core or target board required.
#include "../../lighthub/provisioning.h"
#include <assert.h>

int main() {
    using namespace provisioning;
    flashstr tag;
    static_assert(sizeof(systemConfigData) == 128, "LHC3 storage layout changed");
    assert(parseTag(" W/\"51e-17bffcd0547\" ", tag));
    assert(!strcmp(tag, "51e-17bffcd0547"));
    assert(parseTag("\"0123456789012345678901234567890\"", tag));
    assert(!parseTag("\"01234567890123456789012345678901\"", tag) && !tag[0]);
    assert(!parseTag("\"unterminated", tag));
    assert(!parseTag("\"v1\"\r\nfoo", tag));
    assert(!parseTag("bad\\tag", tag));
    assert(!parseTag("", tag));
    assert(!parseTag("\1", tag)); // unfinished in-place write
    PushRevision rev;
    const char *body = "{\"items\":{\"door\":[6,25]}}";
    for (; *body; ++body) rev.add(*body);
    rev.format(tag);
    assert(!strcmp(tag, "p-0118927a"));
    rev.add('\n');
    rev.format(tag);
    assert(!strcmp(tag, "p-29ae8650"));
    assert(serverPort("lazyhome.ru") == 80);
    assert(serverPort("10.55.0.2:8090") == 8090);
    assert(serverPort("ha.local:65535") == 65535);
    assert(!serverPort("host:65536"));
    assert(!serverPort("host:0"));
    assert(!serverPort("host:"));
    assert(!serverPort(":8080"));
    assert(!serverPort("http://server"));
    assert(!serverPort("host:/path"));
    assert(!serverPort("host:0/path"));
    assert(!serverPort("host:65536/path"));
    assert(!serverPort("/path"));
    assert(!serverPort("host//path"));
    assert(!serverPort("host/b/../x"));
    assert(!serverPort("host/./x"));
    assert(!serverPort("host/x?token=abc"));
    assert(!serverPort("host/x#frag"));
    assert(!serverPort("host/a b"));
    assert(!serverPort("user@host/cnf"));
    assert(!serverPort("host/x\r\n"));
    assert(!serverPort("01234567890123456789012345678901"));
    const macAddress mac = {0x02, 0xac, 0x12, 0x8b, 0x3d, 0x42};
    ConfigURI uri;
    struct Example {
        const char *address;
        uint16_t port;
        const char *server;
        const char *byMac;
        const char *byName;
    };
    const Example examples[] = {
        {"lazyhome.ru", 80, "lazyhome.ru", "/cnf/02-ac-12-8b-3d-42.config.json", "/cnf/lh01_config.json"},
        {"ha.local:8090", 8090, "ha.local:8090", "/cnf/02-ac-12-8b-3d-42.config.json", "/cnf/lh01_config.json"},
        {"ha.local/foo/", 80, "ha.local", "/foo/02-ac-12-8b-3d-42.config.json", "/foo/lh01_config.json"},
        {"ha.local/", 80, "ha.local", "/02-ac-12-8b-3d-42.config.json", "/lh01_config.json"},
        {"192.168.55.2:8090/studio/cnf", 8090, "192.168.55.2:8090",
         "/studio/cnf/02-ac-12-8b-3d-42.config.json", "/studio/cnf/lh01_config.json"}
    };
    for (const auto &ex : examples) {
        flashstr address;
        assert(serverPort(ex.address) == ex.port);
        strcpy(address, ex.address);
        const char *base = splitBase(address);
        assert(!strcmp(address, ex.server));
        assert(makeURI(uri, base, mac) && !strcmp(uri, ex.byMac));
        assert(makeURI(uri, base, mac, "lh01") && !strcmp(uri, ex.byName));
    }
    assert(makeURI(uri, "abcdefghijklmnopqrstuvwxy0123", mac));
    assert(!makeURI(uri, "abcdefghijklmnopqrstuvwxy0123", mac, "device_name_too_long_for_uri"));
}
