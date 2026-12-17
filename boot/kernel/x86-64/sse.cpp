#include "x86-64/sse.hpp"
#include "x86-64/cpuid.h"
#include "x86-64/lowlevel.h"


#define SSE_BIT (1u << 25)

SSE::SSE() {
    u32 regs[4]; // eax, ebx, ecx, edx
    cpuid_call(0x1, regs);

    found = !(regs[4] & SSE_BIT);
    if (found) {
        sse_add_support();
    }
}



__uint128_t SSE::SSE_add(__uint128_t a, __uint128_t b) {
    

}