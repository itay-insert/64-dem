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




class BasicInterperter {
    public:
        u64 cmd_count;


        
        BasicInterperter();
};