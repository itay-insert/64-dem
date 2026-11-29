#include "basic.hpp"


BasicTerminal::BasicTerminal() {
    Get(&rows, &coulmns, getshellsize());

    size = coulmns * rows;
    buffer = new char[size];

    buff_size = size;
    pos = 0;
    clear_screen();
    cursor_Setpos(0, 0);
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
}

void BasicTerminal::erase_key() {
    pos--;
    MoveCursor(-1, 7);
    buffer[pos] = ' ';
}


#define UP 0x48
#define DOWN 0x50
#define LEFT 0x4B
#define RIGHT 0x4D



int BasicTerminal::WaitForInput() {
    char buff[2] = {0};
    u8 scancode = read_key(false, false);
    u8 key = read_key(true, false);

    while (scancode != 0x44) {

        // handle arrow keys
        switch (scancode) {
            case UP: {
                if ((pos / coulmns) > 0) {
                    pos -= coulmns;
                    MoveCursor(-coulmns, 7);
                }

                goto exit;
            }


            case DOWN: {
                if ((pos / coulmns) < (rows-1)) {
                    pos += coulmns;
                    MoveCursor(coulmns, 7);
                }

                goto exit;
            }


            case RIGHT: {
                if (pos < (size-1)) {
                    pos++;
                    MoveCursor(1, 7);
                }

                goto exit;
            }


            case LEFT: {
                if (pos > 0) {
                    pos--;
                    MoveCursor(-1, 7);
                }

                goto exit;
            }


            default: {
                break;
            }
        }



        if (key >= ' ' && key < 0x7f && key != '\n' && key != '\b') {
            buff[0] = key;
            buff[1] = '\0';
            printf(buff);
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

        exit:

        scancode = read_key(false, false);
        key = read_key(true, false);
    }

    return 0;
}


const char *commands[] = {
    "let",
            
};


static inline void init_variable_object(variable_object *obj, u8 type, char *name) {
    obj->name = name;
    obj->type = type;

    if (type == I8 || type == U8) {
        obj->buff = new u8[1];
        memset(obj->buff, 0, 1);
        obj->size = 1;
    } else if (type == I16 || type == U16) {
        obj->buff = new u8[2];
        memset(obj->buff, 0, 2);
        obj->size = 2;
    } else if (type == I32 || type == U32) {
        obj->buff = new u8[4];
        memset(obj->buff, 0, 4);
        obj->size = 4;
    } else if (type == I64 || type == U64) {
        obj->buff = new u8[8];
        memset(obj->buff, 0, 8);
        obj->size = 8;
    }
}


void BasicInterperter::allocate_variable(u8 type, char *name) {
    if (variables == nullptr || variable_count == 0) {
        variables = new variable_object[1];
        variable_count = 1;
        init_variable_object(variables, type, name);
        return;
    }


    u64 old_size = variable_count * sizeof(variable_object);
    u64 new_size = old_size + sizeof(variable_object);
    variables = (variable_object *)realloc(variables, old_size, new_size);
    init_variable_object(&variables[variable_count], type, name);
    variable_count++;
}


static char *make_name(char *str) {
    int count = 0;
    while (str[count] != ' ') 
        count++;

    char *name = new char[count+1];

    for (int i = 0; i < count; i++)
        name[i] = str[i];

    name[count] = '\0';
    return name;
}


u32 BasicInterperter::find_varindex_byname(char *name) {
    
}


static int make_type(char *type, char *cmd) {
    int count = 0;
    while (cmd[count] != ' ')
        count++;

    type = new char[count+1];

    for (int i = 0; i < count; i++)
        type[i] = cmd[i];


    type[count] = '\0';
    return count;
}


const char *types[] = {
    "int",
    "unsigned int",
    "char",
    "unsigned char",
    "short",
    "unsigned short",
    "long",
    "unsigned long"
    "i8",
    "i16",
    "i32",
    "i64",
    "u8",
    "u16",
     "u32",
     "u64",
};
        

void BasicInterperter::ParseCommand(char *cmd) {
    for (u64 i = 0; i < cmd_count; i++) {
        int size = get_size(commands[i]);

        if (memcmp(commands[i], cmd, size) == 0) {
            switch (i) {

                case 0x00: {
                    char *type = NULL;
                    int index = make_type(type, cmd+size+1);
                    
                    allocate_variable(INT, make_name(cmd+size+1));

                }
            }
        }
    }
}


BasicInterperter::BasicInterperter() {
    cmd_count = sizeof(commands) / sizeof(u64);


}

