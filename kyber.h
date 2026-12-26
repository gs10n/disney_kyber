#pragma once

#include <stddef.h>
#include <lfrfid/tools/em4305.h>

bool kyber_decode(const EM4305RxCapture* rx, uint32_t* word);
const char* kyber_name(uint32_t word);
