// The walkers the six buildings of learning of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) send out, our own implementation (core/reimpl).
// Without the environment variables core/reimpl reads, none of this runs.
//
// Each takes a building, whose number is not checked. A building with a road beside it and enough workers counts its
// +0x32 up; past a limit that is the lower the more of the workers it needs are there, it starts again from 0 and a
// figure is made on the road. +0xa8 counts the figures that are out.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x432960: the Bibliotheke's scholar (kind 0x48), sent roaming before he is told his building: 0x4d6630 then takes
// the building 0 for it and, when it finds a way to go, writes its +0x34 and sends him to its +0x26, +0x28 (kept on
// the map).
int __cdecl BibliothekeSendScholar(int building);
// 0x432b00, 0x432e60, 0x433170: the Observatory's astronomer (0x49), the Laboratory's inventor (0x4a) and the Museum's
// curator (0x4b), only while the building's +0xa9 is not 0.
int __cdecl ObservatorySendAstronomer(int building);
int __cdecl LaboratorySendInventor(int building);
int __cdecl MuseumSendCurator(int building);
// 0x432cb0: two of the University's trainees (0x4b, 0x49). Only the second is noted in +0x2a and counted.
int __cdecl UniversitySendTrainees(int building);
// 0x433010: the Inventors' Workshop's trainee (0x4a). 0xef6163 and the type's byte are asked after the
// count, which then runs on; +0xda before it.
int __cdecl InventorsWorkshopSendTrainee(int building);

extern const core::reimpl::Replaced kBibliothekeSendScholar;
extern const core::reimpl::Replaced kObservatorySendAstronomer;
extern const core::reimpl::Replaced kUniversitySendTrainees;
extern const core::reimpl::Replaced kLaboratorySendInventor;
extern const core::reimpl::Replaced kInventorsWorkshopSendTrainee;
extern const core::reimpl::Replaced kMuseumSendCurator;

} // namespace zeus::reimpl
