cd ..

g++ -O2 -march=x86-64 -Ilib/include -Itetris/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c tetris/tetris.cpp -o tetris.o

g++ -O2 -march=x86-64 -Ilib/include -Itetris/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c tetris/pieces.cpp -o pieces.o

g++ -O2 -march=x86-64 -Ilib/include -Itetris/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c tetris/graphics.cpp -o graphics.o

g++ -O2 -march=x86-64 -Ilib/include -Itetris/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c tetris/fonts.cpp -o fonts.o


g++ -O2 -march=x86-64 -Ilib/include -Itetris/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c tetris/collision.cpp -o collision.o


g++ -O2 -march=x86-64 -Ilib/include -fpie -ffreestanding -nostdlib -mno-red-zone \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -c lib/new.cpp -o new.o


ld -T lib/link.ld -o tetris.elf *.o
rm *.o