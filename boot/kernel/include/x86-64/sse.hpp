#pragma once


#include "uint_definitions.h"


class SSE {
    public:
        bool found;

        SSE();
        __uint128__ SSE_add(__uint128_t a, __uint128_t b);
};