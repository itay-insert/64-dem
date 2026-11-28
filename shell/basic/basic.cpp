#include "basic.hpp"


BasicTerminal::BasicTerminal() {
    Get(&rows, &coulmns, getshellsize());

    size = coulmns * rows;
    buffer = new char[size];

    buff_size = size;
    pos = 0;

}

extern "C" int main() {
    BasicTerminal terminal;
    if (terminal.WaitForInput())
        return 0;

    return 0;
}


void BasicTerminal::register_key(char ch) {
    if (pos >= (buff_size-1)) {
        buffer = (char *)realloc(buffer, buff_size, buff_size+size);
        buff_size += size;
    }

    buffer[pos] = ch;
    pos++;
    MoveCursor(1, 7);
}

void BasicTerminal::erase_key() {
    pos--;
    MoveCursor(-1, 7);
    buffer[pos] = ' ';
}


int BasicTerminal::WaitForInput() {
    u8 scancode = read_key(false, false);
    u8 key = read_key(true, false);

    while (scancode != 0x44) {
        if (key >= ' ' && key < 0x7f && key != '\n' && key != '\b') {
            printf("%c", key);
            register_key(key);
        } else if (key == '\n') {
            u64 remainder = pos % coulmns;
            pos -= remainder;
            pos += coulmns;
            u64 distance = -remainder + coulmns;
            MoveCursor(distance, 7);
        } else if (key == '\b' && pos > 0) {
            MoveCursor(-1, 7);
            printf(" ");
            erase_key();
        }

        if (scancode == 0x01)
            return 1;
    }

    return 0;
}


const char *commands[] = {
    "let",
            
};


BasicInterperter::BasicInterperter() {
    cmd_count = sizeof(commands) / sizeof(u64);


}