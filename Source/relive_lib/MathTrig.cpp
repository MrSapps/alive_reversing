#include "FixedPoint.hpp"

// The game's sine and cosine of an angle of 256 to the circle, from its table (moved here from AliveLibAE/Math.cpp so the editor, which shows where a bird portal's doves are, uses the same numbers)
FP Math_Cosine(u8 v);
FP Math_Sine(u8 v);

const u16 sSineTable_5466C4[64] = {
    0, 1633, 3266, 4897, 6525, 8148, 9767, 11380,
    12985, 14582, 16171, 17749, 19316, 20872, 22414, 23942,
    25456, 26953, 28434, 29897, 31342, 32767, 34172, 35555,
    36917, 38255, 39570, 40860, 42125, 43363, 44575, 45758,
    46914, 48040, 49136, 50202, 51237, 52240, 53210, 54147,
    55051, 55920, 56754, 57554, 58317, 59044, 59735, 60388,
    61004, 61582, 62122, 62623, 63085, 63508, 63891, 64235,
    64539, 64803, 65026, 65209, 65351, 65453, 65514, 65535};

FP Math_Cosine(u8 v)
{
    if (v < 64u)
    {
        return FP_FromRaw(-sSineTable_5466C4[v]);
    }

    if (v < 128u)
    {
        return FP_FromRaw(-sSineTable_5466C4[127 - v]);
    }

    if (v < 192u)
    {
        return FP_FromRaw(sSineTable_5466C4[v - 128]);
    }

    return FP_FromRaw(sSineTable_5466C4[255 - v]);
}

FP Math_Sine(u8 v)
{
    // TODO: Relies on underflow
    return Math_Cosine(v - 64);
}

