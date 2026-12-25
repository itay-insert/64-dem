cd ..

g++ -O2 -march=x86-64 -Ilib/include -Ines/ppu/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c nes/main.cpp -o main.o



g++ -O2 -march=x86-64 -Ilib/include -Ines/ppu/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c nes/ppu/ppu.cpp -o ppu.o


g++ -O2 -march=x86-64 -Ilib/include -Ines/ppu/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c nes/ppu/palletes.cpp -o palletes.o


g++ -O2 -march=x86-64 -Ilib/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c lib/new.cpp -o new.o


ld -T lib/link.ld -o nes.elf *.o
rm *.o