#include "kyber.h"
#include <assert.h>
#include <string.h>

static void check_frame(uint32_t word, bool manchester, int corrupt) {
    uint8_t bits[53] = {0, 0, 0, 0, 1, 0, 1, 0};
    for(int i = 0; i < 32; i++) {
        int row = 8 + 9 * (i / 8);
        uint8_t bit = (word >> i) & 1;
        bits[row + i % 8] = bit;
        bits[row + 8] ^= bit;
        bits[44 + i % 8] ^= bit;
    }
    if(corrupt >= 0) bits[corrupt] ^= 1;

    // Generate half-bit levels and convert rising edges to high/period pairs.
    bool levels[110] = {0};
    bool level = false;
    for(int i = 0; i < 53; i++) {
        levels[2 * i] = manchester ? bits[i] : !level;
        level = manchester ? !bits[i] : levels[2 * i] ^ !bits[i];
        levels[2 * i + 1] = level;
    }
    levels[106] = !level;
    levels[107] = level;
    levels[108] = !level;
    EM4305RxCapture rx = {.count = 1};
    unsigned unit = manchester ? 256 : 128;
    for(int i = manchester ? 1 : 0; i < 106;) {
        int start = i;
        while(levels[i])
            i++;
        unsigned high = (i - start) * unit + 40;
        while(!levels[i])
            i++;
        rx.samples[rx.count++] = (EM4305RxSample){true, high};
        rx.samples[rx.count++] = (EM4305RxSample){false, (i - start) * unit};
    }
    uint32_t result;
    assert(kyber_decode(&rx, &result) == (corrupt < 0));
    if(corrupt < 0) assert(result == word);
    rx.count /= 2;
    assert(!kyber_decode(&rx, &result));
}

int main(void) {
    for(int mode = 0; mode <= 1; mode++) {
        for(int bit = -1; bit < 53; bit++)
            check_frame(0x050D0000, mode, bit);
        check_frame(0, mode, -1);
        check_frame(0xFFFFFFFF, mode, -1);
        check_frame(0x180D0000, mode, -1);
    }
    assert(!strcmp(kyber_name(0x050D0000), "Luke Skywalker"));
    assert(!strcmp(kyber_name(0x180D0000), "Luminara Unduli"));
    assert(!strcmp(kyber_name(0x050D0001), "Unknown crystal"));
}
