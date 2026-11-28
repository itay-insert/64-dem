cd ..

g++ -O2 -march=x86-64 -Ilib/include -Ibasic/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c basic/basic.cpp -o basic.o

g++ -O2 -march=x86-64 -Ilib/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c lib/new.cpp -o new.o


ld -T lib/link.ld -o basic.elf *.o
rm *.o