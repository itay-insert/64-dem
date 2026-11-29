#pragma once

#include "uint_definitions.h"
#include "sys.h"
#include "stdio.h"


class BasicTerminal {
    private:
        int rows;
        int coulmns;
        u64 size;
        u64 buff_size;
        char *buffer;
        u64 pos;     
        void register_key(char ch);
        void erase_key();


    public:
        int WaitForInput();
        BasicTerminal();
};


#define INT 0

typedef struct {
    char *name;
    u8 type;
    u8 *buff;
    u8 size;
} variable_object;



class BasicInterperter {
    private:
        u64 cmd_count;
        variable_object *variables;
        u32 variable_count;


        void allocate_variable(u8 type, char *name);
        u32 find_varindex_byname(char *name);
        
        void ParseCommand(char *cmd);
        
    
    public:
       


        BasicInterperter();
};