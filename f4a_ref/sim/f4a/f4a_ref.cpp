// Script driver for NES_F4A. Lines: "d FILE" (load the data window), "w REG DATA"
// (hex register 0-F, data), "t N" (N sample clocks; one line each: Render() left,
// the raw decoder output, status), "r REG" (print a register read).
#include "nes_f4a.h"
#include <cstdio>
#include <cstring>
#include <vector>
int main() {
    xgm::NES_F4A f;
    std::vector<xgm::UINT8> data;
    f.Reset();
    char op[8], path[512];
    while (scanf("%7s", op) == 1) {
        if (!strcmp(op, "d")) {
            if (scanf("%511s", path) != 1) return 1;
            FILE *fp = fopen(path, "rb");
            if (!fp) { fprintf(stderr, "cannot open %s\n", path); return 1; }
            data.clear();
            int c;
            while ((c = fgetc(fp)) != EOF) data.push_back((xgm::UINT8)c);
            fclose(fp);
            f.SetData(data.data(), (xgm::UINT32)data.size());
        } else if (!strcmp(op, "w")) {
            unsigned r, v;
            if (scanf("%x %x", &r, &v) != 2) return 1;
            f.Write(xgm::NES_F4A::BASE + r, v);
        } else if (!strcmp(op, "r")) {
            unsigned r; xgm::UINT32 v = 0;
            if (scanf("%x", &r) != 1) return 1;
            f.Read(xgm::NES_F4A::BASE + r, v);
            printf("r %02X %02X\n", r, v);
        } else if (!strcmp(op, "t")) {
            unsigned n;
            if (scanf("%u", &n) != 1) return 1;
            for (unsigned i = 0; i < n; i++) {
                f.Step();
                xgm::INT32 b[2];
                f.Render(b);
                printf("%d %d %02X\n", b[0], f.RawOutput(), f.Status());
            }
        }
    }
    return 0;
}
