// What the game sets after it has read a save, whether or not anything was read (0x4019bb..0x401afa,
// 0x4fe0eb..0x4fe12b): the screen, the sidebar's open dialog, the tutorial's group, number and kind, the last saved
// game's name. Taken before the read and put back when our reader refused the file: the game goes on to the city as
// if it had read it.
#pragma once

namespace zeus {

struct BeforeRead {
    BeforeRead();
    void PutBack() const;

    unsigned char screen;
    char sidebarDialog;
    int group, number, kind; // the tutorial's
    char lastName[65];       // current_save_name 0xf2a324
};

} // namespace zeus
