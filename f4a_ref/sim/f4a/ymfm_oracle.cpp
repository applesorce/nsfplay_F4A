// Test oracle only: ymfm's adpcm_b_engine (BSD-3, fetched into the build dir, not part
// of the design) driven by the same script as f4a_ref.cpp, to check the F4A model's
// edge behaviour (repeat, limit, restart). Script writes are translated to the
// chip's external-ROM mode (reg 0 | MEM DATA, reg 1 | ROM).
#include "ymfm_adpcm.h"
#include <cstdio>
#include <cstring>
#include <vector>
struct intf : ymfm::ymfm_interface {
    std::vector<uint8_t> d;
    uint8_t ymfm_external_read(ymfm::access_class, uint32_t a) override { return a < d.size() ? d[a] : 0; }
};
int main() {
    intf i;
    ymfm::adpcm_b_engine e(i);
    e.reset();
    e.write(1, 0x01);
    char op[8], path[512];
    while (scanf("%7s", op) == 1) {
        if (!strcmp(op, "d")) {
            if (scanf("%511s", path) != 1) return 1;
            FILE *fp = fopen(path, "rb"); if (!fp) return 1;
            i.d.clear(); int c; while ((c = fgetc(fp)) != EOF) i.d.push_back((uint8_t)c);
            fclose(fp);
        } else if (!strcmp(op, "w")) {
            unsigned r, v; if (scanf("%x %x", &r, &v) != 2) return 1;
            if (r == 0) v |= 0x20;
            if (r == 1) v |= 0x01;
            if ((r >= 6 && r <= 8) || r >= 14) continue;
            e.write(r, v);
        } else if (!strcmp(op, "t")) {
            unsigned n; if (scanf("%u", &n) != 1) return 1;
            for (unsigned k = 0; k < n; k++) {
                e.clock();
                ymfm::ymfm_output<1> o; o.clear();
                e.output(o, 0);
                printf("%d\n", o.data[0]);
            }
        }
    }
    return 0;
}
