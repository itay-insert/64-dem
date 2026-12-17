cd ..

g++ -O2 -march=x86-64 -Ilib/include -Ibasic/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c inlineasm/asm.cpp -o asm.o

g++ -O2 -march=x86-64 -Ilib/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c lib/new.cpp -o new.o


ld -T lib/link.ld -o asm.elf *.o
rm *.o