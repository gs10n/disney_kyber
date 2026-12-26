#include "kyber.h"

// Adapted from gs10n/flipperzero-firmware 8cbca0c, lfrfid_cli.c.
// RF/32 bi-phase at 125 kHz. A zero has two short runs, a one has one long run.
// Each H is included in the following P. The detector stretches high pulses
// and shortens low pulses, so use separate thresholds for the two polarities.
static bool kyber_biphase(const EM4305RxSample* samples, size_t count, uint8_t* bits) {
    size_t n = 0;
    bool half = false;
    for(size_t i = 0; i + 1 < count && n < 53; i += 2) {
        if(!samples[i].level || samples[i + 1].level) return false;
        uint32_t high = samples[i].duration;
        uint32_t period = samples[i + 1].duration;
        if(high < 100 || high > 410 || period <= high || period > 560) return false;
        uint32_t low = period - high;
        if(low > 300) return false;

        const bool long_run[2] = {high > 250, low > 128};
        uint32_t nominal = 128U * (2U + long_run[0] + long_run[1]);
        if(period < nominal - 48 || period > nominal + 48) return false;

        for(size_t j = 0; j < 2 && n < 53; j++) {
            if(long_run[j]) {
                if(half) return false;
                bits[n++] = 1;
            } else {
                half = !half;
                if(!half) bits[n++] = 0;
            }
        }
    }

    return n == 53;
}

// RF/64 Manchester at 125 kHz. The first rising edge occurs in the middle
// of the first zero of the OK preamble. Its preceding low is part of the
// turnaround interval, so only its level is known.
static bool kyber_manchester(const EM4305RxSample* samples, size_t count, uint8_t* bits) {
    uint8_t levels[106] = {0};
    size_t n = 1;
    for(size_t i = 0; i + 1 < count && n < sizeof(levels); i += 2) {
        if(!samples[i].level || samples[i + 1].level) return false;
        uint32_t high = samples[i].duration;
        uint32_t period = samples[i + 1].duration;
        if(period <= high || period > 1104 || high < 160 || high > 720) return false;
        uint32_t low = period - high;
        if(low < 32 || low > 600) return false;

        // Round each rising-to-rising period to 2, 3 or 4 half bits.
        // Use the high width to disambiguate the two 3-half-bit patterns.
        size_t units = (period + 128) / 256;
        if(units < 2 || units > 4) return false;
        uint32_t nominal = units * 256;
        if(period < nominal - 80 || period > nominal + 80) return false;
        size_t high_units = (units == 4 || (units == 3 && high > 480)) ? 2 : 1;
        for(size_t j = 0; j < units && n < sizeof(levels); j++) {
            levels[n++] = j < high_units;
        }
    }
    if(n != sizeof(levels)) return false;
    for(size_t i = 0; i < 53; i++) {
        if(levels[2 * i] == levels[2 * i + 1]) return false;
        bits[i] = levels[2 * i];
    }
    return true;
}

// 8 OK, 4 x (8 data + parity), 8 column parity, 1 stop.
static bool kyber_validate(const uint8_t* bits, uint32_t* word) {
    if(bits[52]) return false;
    uint8_t preamble = 0;
    for(size_t i = 0; i < 8; i++) {
        preamble = (preamble << 1) | bits[i];
    }
    if(preamble != 0x0A) return false;

    uint32_t value = 0;
    uint8_t columns = 0;
    for(size_t row = 0; row < 4; row++) {
        const uint8_t* data = &bits[8 + 9 * row];
        uint8_t byte = 0;
        uint8_t parity = data[8];
        for(size_t col = 0; col < 8; col++) {
            byte |= data[col] << col;
            parity ^= data[col];
        }
        if(parity) return false;
        columns ^= byte;
        value |= (uint32_t)byte << (8 * row);
    }
    for(size_t col = 0; col < 8; col++) {
        if(bits[44 + col] != ((columns >> col) & 1U)) return false;
    }
    *word = value;
    return true;
}

bool kyber_decode(const EM4305RxCapture* rx, uint32_t* word) {
    // Skip startup edges without searching the repeating tag data for replies.
    const size_t count = rx->count;
    for(size_t start = 0; start < 8 && start < count; start++) {
        uint8_t bits[53];
        const EM4305RxSample* samples = &rx->samples[start];
        if((kyber_biphase(samples, count - start, bits) && kyber_validate(bits, word)) ||
           (kyber_manchester(samples, count - start, bits) && kyber_validate(bits, word))) {
            return true;
        }
    }
    return false;
}

// Galaxy's Edge Research, Kyber Crystals (Series 2), Address 9.
const char* kyber_name(uint32_t word) {
    switch(word) {
    case 0x010D0000:
        return "Darth Sidious";
    case 0x020D0000:
        return "Ben Solo";
    case 0x030D0000:
        return "Cal Kestis";
    case 0x040D0000:
        return "Plo Koon";
    case 0x050D0000:
        return "Luke Skywalker";
    case 0x060D0000:
        return "General Grievous";
    case 0x070D0000:
        return "Mace Windu";
    case 0x080D0000:
        return "Asajj Ventress";
    case 0x090D0000:
        return "Kylo Ren";
    case 0x100D0000:
        return "Darth Bane";
    case 0x110D0000:
        return "Maul";
    case 0x120D0000:
        return "Second Sister";
    case 0x130D0000:
        return "Grand Inquisitor";
    case 0x140D0000:
        return "Krin Dagbard";
    case 0x150D0000:
        return "Orla Jareni";
    case 0x160D0000:
        return "Indeera Stokes";
    case 0x170D0000:
        return "Rey Skywalker";
    case 0x180D0000:
        return "Luminara Unduli";
    default:
        return "Unknown crystal";
    }
}
