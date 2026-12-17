#include "sys.h"
#include "stdio.h"



int main() {
    printf("inline assembly!\n");

    __asm__ volatile (
        "xor eax, eax",
        "pause"
    ); // moved 0 to eax!


    return 0;
}