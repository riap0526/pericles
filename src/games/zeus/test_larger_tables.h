// The second half of test_relocation: what the game needs besides the larger tables (games/zeus/larger_tables,
// games/zeus/people_room), on a copy of Zeus.exe's image whose tables have just been moved and enlarged.
#pragma once

void LargerTables(void (*check)(bool ok, const char *what));
