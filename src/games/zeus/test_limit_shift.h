// The third part of test_relocation: the shift test of the larger tables (games/zeus/limit_shift), on the copy of
// Zeus.exe's image whose tables were moved and enlarged.
#pragma once

void LimitShift(void (*check)(bool ok, const char *what));
