// Generated: the limit tables with more records (src/games/zeus/relocation.cpp, core/hook/relocate.h): what is
// added to the list's fields, and the numbers of the code that are a table's limit. Do not edit: it is made from
// the exe again. Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57;
// field list SHA-256 39c565f0fb5d189a5c74f745f5e9de8a9725520a3ad47856a001389bbd0fc453.
// Buildings 4000 -> 16000, figures 2000 -> 8000, routes 1000 -> 4000; the armies stay 100.

// Each table's size in bytes with the new counts, in the order of kTables.
constexpr DWORD kNewSizes[] = {
    32000, // building_list (was 8000)
    4480000, // buildings (was 1120000)
    108, // K1
    1728000, // M1 (was 432000)
    1728000, // M2 (was 432000)
    112, // K2
    64000, // A1 (was 16000)
    64000, // A2 (was 16000)
    64000, // A3 (was 16000)
    15600, // companies
    7996, // walker_queue
    3104000, // figures (was 776000)
    2000000, // paths (was 500000)
    8000, // path_owners (was 2000)
};

// A field's value is its table's new start plus its old offset, except these: the table counted from, what
// is added besides, and whether it is the limit itself (a loop's end) or only the layout.
constexpr core::relocate::Growth kGrowths[] = {
    {4, 0, false}, // 0: M2
    {3, 0, false}, // 1: M1
    {4, 912000, false}, // 2: M2
    {3, 912000, false}, // 3: M1
    {4, 720000, false}, // 4: M2
    {3, 720000, false}, // 5: M1
    {1, 3360000, true}, // 6: buildings
    {11, 2328000, true}, // 7: figures
    {8, 0, false}, // 8: A3
    {7, 0, false}, // 9: A2
    {13, 6000, true}, // 10: path_owners
};

// The fields those belong to, sorted.
constexpr core::relocate::GrownField kGrownFields[] = {
    {0x40e8ce, 0}, {0x40efa3, 1}, {0x40f21a, 2}, {0x40f237, 3}, {0x40f320, 4}, {0x40f33d, 5},
    {0x40f3ed, 0}, {0x40f7ce, 6}, {0x40f802, 6}, {0x413300, 7}, {0x420872, 7}, {0x42c51f, 7},
    {0x42d36d, 7}, {0x43394a, 7}, {0x467ae3, 7}, {0x475a39, 7}, {0x476dd2, 7}, {0x48208f, 7},
    {0x488a10, 6}, {0x489058, 8}, {0x48919e, 9}, {0x48b514, 8}, {0x48be20, 9}, {0x48be65, 8},
    {0x48c0f9, 9}, {0x48c139, 8}, {0x48c333, 9}, {0x48c371, 8}, {0x48cf02, 7}, {0x48d0d8, 7},
    {0x4917af, 8}, {0x493fcd, 6}, {0x4a6d39, 6}, {0x4a7c3e, 6}, {0x4a7cbd, 7}, {0x4a8a2f, 9},
    {0x4a8aa5, 8}, {0x4a8b7b, 9}, {0x4a8bf7, 8}, {0x4ac23b, 7}, {0x4ac3fc, 7}, {0x4ac65f, 7},
    {0x4c4d46, 7}, {0x4c4f16, 7}, {0x4c56df, 7}, {0x4c5828, 9}, {0x4c5861, 8}, {0x4c6a35, 7},
    {0x4cd419, 7}, {0x4cd82d, 7}, {0x4d0067, 7}, {0x4d06e9, 7}, {0x4d0741, 7}, {0x4d8a49, 10},
    {0x4d8a73, 10}, {0x4dcff2, 7}, {0x4ddd23, 7}, {0x4ddf15, 7}, {0x4de3ef, 7}, {0x4deab6, 7},
    {0x4ded45, 7}, {0x4df0a3, 7}, {0x4df3fa, 7}, {0x4e0e2e, 7}, {0x4e1276, 6}, {0x4e1304, 7},
    {0x4e13f7, 7}, {0x4e15f6, 7}, {0x4e1759, 7}, {0x4e1a4b, 7}, {0x4e32fd, 7}, {0x4e9da0, 7},
    {0x4e9e02, 7}, {0x4ec3a0, 7}, {0x4ec945, 7}, {0x4edf3f, 7}, {0x4edfb5, 7}, {0x4ef835, 7},
    {0x4efe24, 7}, {0x4f73d4, 7}, {0x4f768c, 7}, {0x4f7b7d, 7}, {0x4f7c17, 7}, {0x4f7d3f, 7},
    {0x4f8358, 7}, {0x4f83d2, 7}, {0x4f988e, 7}, {0x4fc851, 7}, {0x501743, 7}, {0x501794, 7},
    {0x50191a, 7}, {0x501bce, 7}, {0x501e1d, 7}, {0x50278b, 6}, {0x50e7ad, 6}, {0x50e804, 6},
    {0x50e84e, 6}, {0x50e87e, 7}, {0x50e8ae, 7}, {0x50e92e, 7}, {0x50e95d, 7}, {0x50ea28, 6},
    {0x50eb40, 6}, {0x50ed31, 6}, {0x50edb4, 6}, {0x50ffb2, 7}, {0x5109ce, 7}, {0x5109fe, 7},
    {0x510a62, 7}, {0x510b67, 7}, {0x510c7f, 7}, {0x510dec, 7}, {0x51122b, 7}, {0x5123bb, 6},
    {0x514a7e, 7}, {0x52631a, 6}, {0x53248f, 7}, {0x533a0a, 7}, {0x54230e, 6}, {0x542480, 6},
    {0x566ca3, 6}, {0x56861b, 7}, {0x568bd6, 7}, {0x56b7ec, 7}, {0x5b6cb4, 7}, {0x5c06c5, 9},
    {0x5c070b, 8},
};

// The numbers: where, how many bytes, whether it is a limit (else a matrix's layout or the length of a
// clear), the number in the exe, the new one.
constexpr core::relocate::Number kNumbers[] = {
    {0x40e2d9, 4, false, 108000, 432000}, // mov ecx, 0x1a5e0: clear, M1, dwords
    {0x40e2e5, 4, false, 108000, 432000}, // mov ecx, 0x1a5e0: clear, M2, dwords
    {0x40e530, 1, false, 5, 7}, // shl ecx, 5: layout, a row number times 125
    {0x40e71a, 1, false, 5, 7}, // shl eax, 5: layout, a row number times 125
    {0x40e839, 1, false, 5, 7}, // shl eax, 5: layout, a row number times 125
    {0x40e919, 4, false, 16000, 64000}, // add edi, 0x3e80: layout, the next row of a matrix, bytes
    {0x40e91f, 4, false, 4000, 16000}, // add ebx, 0xfa0: layout, the next row of a matrix, elements
    {0x40eb0a, 4, false, 108000, 432000}, // mov ecx, 0x1a5e0: clear, M1, dwords
    {0x40eb16, 4, false, 108000, 432000}, // mov ecx, 0x1a5e0: clear, M2, dwords
    {0x40f0b1, 1, false, 5, 7}, // shl eax, 5: layout, a row number times 125
    {0x40f44d, 4, false, 16000, 64000}, // add eax, 0x3e80: layout, the next row of a matrix, bytes
    {0x40f453, 4, false, 4000, 16000}, // add esi, 0xfa0: layout, the next row of a matrix, elements
    {0x459de7, 4, true, 2000, 8000}, // cmp esi, 0x7d0: bound, is it a figure number
    {0x459ef6, 4, true, 2000, 8000}, // cmp esi, 0x7d0: bound, is it a figure number
    {0x45a5cb, 4, true, 2000, 8000}, // cmp esi, 0x7d0: bound, is it a figure number
    {0x486f1c, 4, true, 4000, 16000}, // cmp ebp, 0xfa0: bound, a walk over every building starts again at 1 after the last one
    {0x486ffc, 4, true, 4000, 16000}, // cmp eax, 0xfa0: bound, a walk over every building starts again at 1 after the last one (the steps of one walk)
    {0x487045, 4, true, 4000, 16000}, // cmp ebp, 0xfa0: bound, a walk over every building starts again at 1 after the last one
    {0x4870f2, 4, true, 16000, 64000}, // cmp eax, 0x3e80: bound, at most four walks over every building
    {0x489c17, 4, true, 4000, 16000}, // cmp esi, 0xfa0: bound, a walk over every building starts again at 1 after the last one
    {0x489c91, 4, true, 4000, 16000}, // cmp ebp, 0xfa0: bound, a walk over every building starts again at 1 after the last one (the steps)
    {0x48b7d3, 4, true, 4000, 16000}, // cmp esi, 0xfa0: bound, a walk over every building starts again at 1 after the last one
    {0x48b818, 4, true, 4000, 16000}, // cmp ebp, 0xfa0: bound, a walk over every building starts again at 1 after the last one (the steps)
    {0x493e52, 4, false, 280000, 1120000}, // mov ecx, 0x445c0: clear, the buildings, dwords
    {0x4ac279, 4, true, 2000, 8000}, // cmp eax, 0x7d0: bound, the loop over every figure
    {0x4cc3b3, 4, true, 2000, 8000}, // cmp ecx, 0x7d0: bound, the loop over every figure
    {0x4cc6c0, 4, true, 2000, 8000}, // cmp ecx, 0x7d0: bound, the loop over every figure
    {0x4cc6e9, 4, true, 1000, 4000}, // cmp ecx, 0x3e8: bound, the search for a free route
    {0x4cca14, 4, true, 2000, 8000}, // cmp edx, 0x7d0: bound, the loop over every figure
    {0x4cdc85, 4, true, 4000, 16000}, // cmp esi, 0xfa0: bound, a walk over every building starts again at 1 after the last one
    {0x4cdd9a, 4, true, 4000, 16000}, // cmp ebp, 0xfa0: bound, a walk over every building starts again at 1 after the last one (the steps)
    {0x4d06f0, 4, true, 2000, 8000}, // push 0x7d0: bound, the loop variable after the last figure, used as a figure number
    {0x4d89e2, 4, false, 125000, 500000}, // mov ecx, 0x1e848: clear, the routes, dwords
    {0x4d89f0, 4, false, 500, 2000}, // mov ecx, 0x1f4: clear, the route owners, dwords
    {0x4d8a14, 4, true, 2000, 8000}, // cmp ecx, 0x7d0: bound, is it a figure number
    {0x4d9ed2, 4, false, 194000, 776000}, // mov ecx, 0x2f5d0: clear, the figures, dwords
    {0x4ded07, 4, true, 2000, 8000}, // mov dword ptr [0xef57ec], 0x7d0: bound, the loop variable after the last figure, written to 0xef57ec
    {0x4df320, 4, true, 2000, 8000}, // cmp edi, 0x7d0: bound, the loop over every figure
    {0x4efe2c, 4, true, 2000, 8000}, // cmp edx, 0x7d0: bound, the loop over every figure
    {0x4f7d47, 4, true, 2000, 8000}, // cmp edx, 0x7d0: bound, the loop over every figure
    {0x4f838b, 4, true, 2000, 8000}, // cmp eax, 0x7d0: bound, is it a figure number
    {0x4f8393, 4, true, 2000, 8000}, // cmp eax, 0x7d0: bound, is it a figure number
    {0x4fe32d, 4, true, 4000, 16000}, // cmp ecx, 0xfa0: bound, the loop over every building (0x91ec78)
    {0x51d76f, 4, true, 4000, 16000}, // cmp eax, 0xfa0: bound, is it a building number
    {0x52f270, 4, true, 2000, 8000}, // cmp edx, 0x7d0: bound, the loop over every figure
    {0x533a12, 4, true, 2000, 8000}, // cmp edi, 0x7d0: bound, the loop over every figure
    {0x53ec85, 4, true, 4000, 16000}, // cmp esi, 0xfa0: bound, the loop over every building
    {0x5422c6, 4, true, 4000, 16000}, // cmp esi, 0xfa0: bound, the same
    {0x5423a6, 4, true, 3999, 15999}, // mov esi, 0xf9f: bound, the loop from the last building down
    {0x542477, 4, true, 3999, 15999}, // mov esi, 0xf9f: bound, the same (with the address of the last building, 0x54247f)
    {0x5468c4, 4, true, 4000, 16000}, // cmp esi, 0xfa0: bound, the same
};

// The matrices whose rows grow: the table, its rows, a row's bytes in the exe and now.
constexpr core::relocate::Rows kRows[] = {
    {3, 27, 16000, 64000}, // M1
    {4, 27, 16000, 64000}, // M2
};

// How many records the tables counted by a record number have now.
constexpr core::site::EnlargedTable kCounts[] = {
    {0x91f5b8, 16000}, // building_list
    {0x92e658, 16000}, // buildings
    {0xdbd788, 8000}, // figures
    {0xe7aec8, 4000}, // paths
    {0xef4fe8, 4000}, // path_owners
};
