// Part of test_relocation: a larger city saved as .svx and read back (games/zeus/save_svx), on a copy of Zeus.exe's
// image whose tables have just been moved and enlarged. The game's save_game_write, save_game_load and
// city_warning_show are models written from the disassembly. Makes and removes test_save_svx_tmp\ and parent.dat in
// the current folder.
#pragma once

void SvxFiles(void (*check)(bool ok, const char *what));
