#pragma once


class FrameCounter {
    private:
        u64 duration;
        u64 start;
        u64 tick_freq;

    
    public:
        void (*Callback)(void);
        u32 fps;
        void frame(void);
        FrameCounter();
}