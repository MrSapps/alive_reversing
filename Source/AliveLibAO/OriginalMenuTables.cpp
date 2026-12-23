#include "stdafx_ao.h"
#include "OriginalMenuTables.hpp"

namespace AO {

// The movie lists of the original game by level number (the lists of its level records, names only; the removed levels have none)
static const char_type* const kMovies0[] = {nullptr, "LOGOINT.DDV", "XAOSOPEN.DDV", "GTDDLOGO.DDV", "PROPHECY.DDV"};
static const char_type* const kMovies1[] = {"", "BEGIN.DDV", "GAMEBGN.DDV", "R1P18P19.DDV", "R1P19P18.DDV", "DEMOOPEN.DDV", "R1P18P1.DDV", "R1P1P18.DDV", "BARRELS.DDV", ""};
static const char_type* const kMovies2[] = {"", "$L1P6C6.DDV", "E1P4C8.DDV", "PARSCAR.DDV", "SCRSCAR.DDV", "$L1P1C3.DDV", "$L1P1C4.DDV", "$L1P1C9.DDV", "L1P1P2.DDV", "L1P2P1.DDV", "L1P2P3.DDV", "L1P3P2.DDV", "L1P5P6.DDV", "L1P6P5.DDV", "MOON.DDV", "L1P1C14.DDV", "ABEMORPH.DDV", "L1P5C4.DDV", "PARAMITE.DDV", "SCRAB.DDV", "LP5C3C4.DDV", "LP5C4C3.DDV", "LP1C3C15.DDV", "LP1C15C3.DDV", "LP1C3C16.DDV", "LP1C16C3.DDV", "L1P6E2.DDV", ""};
static const char_type* const kMovies3[] = {"", "L1P6F1.DDV", "F1P2P1.DDV", "F1P2P5.DDV", "F1P5P2.DDV", "F1P5P6.DDV", "F1P6P5.DDV", "F1P8P9.DDV", "F1P9P8.DDV", "PARAMITE.DDV", "F1P1C1.DDV", "F1P1P2.DDV", "F1P9F2.DDV", ""};
static const char_type* const kMovies4[] = {"", "F2P1P8.DDV", "PARSCAR.DDV", "F2P2P8.DDV", "F2P8P2.DDV", "F2P3P8.DDV", "F2P8P3.DDV", "F2P4P8.DDV", "F2P8P4.DDV", "F2P5P8.DDV", "F2P8P5.DDV", "F2P6P8.DDV", "F2P8P6.DDV", "F2P7P8.DDV", "F2P8P7.DDV", "F2P8P8.DDV", "F2P8P8.DDV", "F2P9P8.DDV", "F2P8F4.DDV", "F2P1P8B.DDV", "F2P8P1B.DDV", "F2P2P8B.DDV", "F2P8P2B.DDV", "F2P3P8B.DDV", "F2P8P3B.DDV", "F2P4P8B.DDV", "F2P8P4B.DDV", "F2P5P8B.DDV", "F2P8P5B.DDV", "F2P6P8B.DDV", "F2P8P6B.DDV", "F2P7P8B.DDV", "F2P8P7B.DDV", "F2P8P8B.DDV", "F2P8P8B.DDV", "F2P9P8B.DDV", "F2P8P9B.DDV", "F1P9F2.DDV", "F2P8F4.DDV", "F4C11C13.DDV", "F4C13C11.DDV", "", "", "", "", "", "", "", "", "", "ABEMORPH.DDV", "L1P5C4.DDV", ""};
static const char_type* const kMovies5[] = {"", "E1P4C8.DDV", "MOON.DDV", "L1P1C14.DDV", "BARRELS.DDV", ""};
static const char_type* const kMovies6[] = {"", "E2P2R2.DDV", "L1P6E2.DDV", ""};
static const char_type* const kMovies7[] = {nullptr};
static const char_type* const kMovies8[] = {"", "L1P6D1.DDV", "D1P1P2.DDV", "D1P2P1.DDV", "D1P3P4.DDV", "D1P4P3.DDV", "D1P6P7.DDV", "D1P7P6.DDV", "SCRAB.DDV", "D1P1C1.DDV", "D1P9D2.DDV", ""};
static const char_type* const kMovies9[] = {"", "D2P1P10.DDV", "SCRSCAR.DDV", "D2P2P10.DDV", "D2P10P2.DDV", "D2P3P10.DDV", "D2P10P3.DDV", "D2P4P10.DDV", "D2P10P4.DDV", "D2P5P10.DDV", "D2P10P5.DDV", "D2P6P10.DDV", "D2P10P6.DDV", "D2P7P10.DDV", "D2P10P7.DDV", "D2P8P10.DDV", "D2P10P8.DDV", "D2P9P10.DDV", "D2P10P9.DDV", "D2P10P10.DDV", "D2P10P10.DDV", "D2P11P10.DDV", "D2P10D7.DDV", "D2P1P10B.DDV", "D2P10P1B.DDV", "D2P2P10B.DDV", "D2P10P2B.DDV", "D2P3P10B.DDV", "D2P10P3B.DDV", "D2P4P10B.DDV", "D2P10P4B.DDV", "D2P5P10B.DDV", "D2P10P5B.DDV", "D2P6P10B.DDV", "D2P10P6B.DDV", "D2P7P10B.DDV", "D2P10P7B.DDV", "D2P8P10B.DDV", "D2P10P8B.DDV", "D2P9P10B.DDV", "D2P10P9B.DDV", "D2P10P10B.DDV", "D2P10P10B.DDV", "D2P11P10B.DDV", "D2P10P11B.DDV", "D2P10D7.DDV", "D7C11C12.DDV", "D7C12C11.DDV", "SCRAB.DDV", "D1P9D2.DDV", "ABEMORPH.DDV", "L1P5C4.DDV", ""};
static const char_type* const kMovies10[] = {"", "DRAG.DDV", "GOODEND.DDV", "CREDITS.DDV", ""};
static const char_type* const kMovies11[] = {nullptr};
static const char_type* const kMovies12[] = {"", "HALTS.DDV", "MOLLOCK.DDV", "DRAG.DDV", "BADEND.DDV", "R1P18P19.DDV", "R1P19P18.DDV", "$R2P19C3.DDV", "R1P11P6.DDV", "R1P6P11.DDV", "R1P18P1.DDV", "R1P1P18.DDV", "R1P13P14.DDV", "R1P14P13.DDV", "R1P13P1.DDV", "R1P1P13.DDV", "GOODEND.DDV", "E2P2R2.DDV", "HALTS.DDV", "TVCOMM.DDV", ""};
static const char_type* const kMovies13[] = {"", "HALTS.DDV", "MOLLOCK.DDV", "DRAG.DDV", "BADEND.DDV", "R1P18P19.DDV", "R1P19P18.DDV", "$R2P19C3.DDV", "R1P11P6.DDV", "R1P6P11.DDV", "R1P18P1.DDV", "R1P1P18.DDV", "R1P13P14.DDV", "R1P14P13.DDV", "R1P13P1.DDV", "R1P1P13.DDV", "GOODEND.DDV", "E2P2R2.DDV", "HALTS.DDV", "TVCOMM.DDV", ""};
static const char_type* const kMovies14[] = {"", "F2P1P8.DDV", "PARSCAR.DDV", "F2P2P8.DDV", "F2P8P2.DDV", "F2P3P8.DDV", "F2P8P3.DDV", "F2P4P8.DDV", "F2P8P4.DDV", "F2P5P8.DDV", "F2P8P5.DDV", "F2P6P8.DDV", "F2P8P6.DDV", "F2P7P8.DDV", "F2P8P7.DDV", "F2P8P8.DDV", "F2P8P8.DDV", "F2P9P8.DDV", "F2P8F4.DDV", "F2P1P8B.DDV", "F2P8P1B.DDV", "F2P2P8B.DDV", "F2P8P2B.DDV", "F2P3P8B.DDV", "F2P8P3B.DDV", "F2P4P8B.DDV", "F2P8P4B.DDV", "F2P5P8B.DDV", "F2P8P5B.DDV", "F2P6P8B.DDV", "F2P8P6B.DDV", "F2P7P8B.DDV", "F2P8P7B.DDV", "F2P8P8B.DDV", "F2P8P8B.DDV", "F2P9P8B.DDV", "F2P8P9B.DDV", "F1P9F2.DDV", "F2P8F4.DDV", "F4C11C13.DDV", "F4C13C11.DDV", "", "", "", "", "", "", "", "", "", "ABEMORPH.DDV", "L1P5C4.DDV", ""};
static const char_type* const kMovies15[] = {"", "D2P1P10.DDV", "SCRSCAR.DDV", "D2P2P10.DDV", "D2P10P2.DDV", "D2P3P10.DDV", "D2P10P3.DDV", "D2P4P10.DDV", "D2P10P4.DDV", "D2P5P10.DDV", "D2P10P5.DDV", "D2P6P10.DDV", "D2P10P6.DDV", "D2P7P10.DDV", "D2P10P7.DDV", "D2P8P10.DDV", "D2P10P8.DDV", "D2P9P10.DDV", "D2P10P9.DDV", "D2P10P10.DDV", "D2P10P10.DDV", "D2P11P10.DDV", "D2P10D7.DDV", "D2P1P10B.DDV", "D2P10P1B.DDV", "D2P2P10B.DDV", "D2P10P2B.DDV", "D2P3P10B.DDV", "D2P10P3B.DDV", "D2P4P10B.DDV", "D2P10P4B.DDV", "D2P5P10B.DDV", "D2P10P5B.DDV", "D2P6P10B.DDV", "D2P10P6B.DDV", "D2P7P10B.DDV", "D2P10P7B.DDV", "D2P8P10B.DDV", "D2P10P8B.DDV", "D2P9P10B.DDV", "D2P10P9B.DDV", "D2P10P10B.DDV", "D2P10P10B.DDV", "D2P11P10B.DDV", "D2P10P11B.DDV", "D2P10D7.DDV", "D7C11C12.DDV", "D7C12C11.DDV", "SCRAB.DDV", "D1P9D2.DDV", "ABEMORPH.DDV", "L1P5C4.DDV", ""};

struct MovieList final
{
    const char_type* const* mNames;
    u16 mCount;
};

static const MovieList kMovieLists[16] = {
    {kMovies0, 5},
    {kMovies1, 10},
    {kMovies2, 28},
    {kMovies3, 14},
    {kMovies4, 53},
    {kMovies5, 6},
    {kMovies6, 4},
    {kMovies7, 0},
    {kMovies8, 12},
    {kMovies9, 53},
    {kMovies10, 5},
    {kMovies11, 0},
    {kMovies12, 21},
    {kMovies13, 21},
    {kMovies14, 53},
    {kMovies15, 53},
};

// The paths each level of the original game has (its level record's paths): the debug teleport only goes to these
static const u16 kPaths[16][19] = {
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {15, 16, 18, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 2, 3, 5, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 2, 5, 6, 7, 8, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 2, 3, 4, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {2, 3, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 2, 3, 4, 6, 7, 8, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 19, 20, 0},
    {9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};

bool MenuPathExists(EReliveLevelIds level, u16 path)
{
    for (u16 p : kPaths[static_cast<s32>(MapWrapper::ToAO(level))])
    {
        if (p != 0 && p == path)
        {
            return true;
        }
    }
    return false;
}

const char_type* MenuMovieName(EReliveLevelIds level, u16 index)
{
    const MovieList& list = kMovieLists[static_cast<s32>(MapWrapper::ToAO(level))];
    return index < list.mCount ? list.mNames[index] : nullptr;
}

} // namespace AO
