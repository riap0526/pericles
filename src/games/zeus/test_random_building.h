// The fourth part of test_relocation: the building a monster picks at random, the exe's own code run on its copy of
// Zeus.exe's image; first where the game has its tables, then with them moved and enlarged (the picks are compared).
#pragma once

void RandomBuilding(void (*check)(bool ok, const char *what), bool larger);
