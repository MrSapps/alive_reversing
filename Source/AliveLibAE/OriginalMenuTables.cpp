#include "stdafx.h"
#include "OriginalMenuTables.hpp"

// The movie lists of the original game by level number (the lists of its level records, names only)
static const char_type* const kMovies0[] = {nullptr, "LOGO.DDV", "OPTION.DDV", "GTILOGO.DDV", "BACKSTRY.DDV", "INTRO.DDV", "DDLOGO.DDV"};
static const char_type* const kMovies1[] = {nullptr, "PROPHECY.DDV", "V1A4S01.DDV", "MP1C2C1.DDV", "MP1C1C2.DDV", "MIP01C03.DDV", "MIP01C3R.DDV", "MI122711.DDV", "MI218227.DDV", "MI227218.DDV", "MI313401.DDV", "MI410313.DDV", "MI420432.DDV", "MI404430.DDV", "MI227221.DDV", "MI422437.DDV", "MI222221.DDV", "MI426427.DDV", "MI221227.DDV", "MI430044.DDV", "MI221222.DDV", "MI437422.DDV", "MI122111.DDV", "GAMEBGN.DDV", "VISION.DDV", "ESCAPE.DDV", "BREW.DDV", "MI111122.DDV", "M1018310.DDV", "M1018517.DDV", "M5171018.DDV", "BREWCAMT.DDV", "MI422423.DDV", "MI711122.DDV", "MI419431.DDV", "MI431419.DDV", "NEBLK201.DDV"};
static const char_type* const kMovies2[] = {nullptr, "NEP1C7.DDV", "NEP1C11.DDV", "NEP1C12.DDV", "NEP1C13.DDV", "NE330309.DDV", "NE140601.DDV", "NE310033.DDV", "NEP01C08.DDV", "NEP01C09.DDV", "NEP01C10.DDV", "NEP01C8R.DDV", "NEP01C9R.DDV", "NEP1C10R.DDV", "NE140604.DDV", "NE410404.DDV", "NE440401.DDV", "NE610104.DDV", "NE610602.DDV", "NE620603.DDV", "NE630604.DDV", "NE640401.DDV", "REWARD.DDV", "NE640601.DDV", "PV131452.DDV", "S1102N58.DDV"};
static const char_type* const kMovies3[] = {nullptr, "PVP1C5.DDV", "PVP7P10.DDV", "PVP7P10R.DDV", "P1314139.DDV", "P1391314.DDV", "PV12181R.DDV", "PV111081.DDV", "PV112076.DDV", "PV114081.DDV", "PV121081.DDV", "PV131082.DDV", "PV310801.DDV", "PV370801.DDV", "PV410801.DDV", "PV470801.DDV", "PV510801.DDV", "PV550801.DDV", "PV760112.DDV", "PV810301.DDV", "PV810401.DDV", "PV810501.DDV", "PV810901.DDV", "PV811101.DDV", "PV811201.DDV", "NEP02C01.DDV", "PV821301.DDV", "PV910801.DDV", "PVP01C05.DDV", "PVP01C5R.DDV", "REWARD.DDV", "PV910801.DDV", "PV107071.DDV", "PV712101.DDV", "PV101712.DDV", "PV131452.DDV", "PV430402.DDV"};
static const char_type* const kMovies4[] = {nullptr, "SVP1C5.DDV", "SV22073L.DDV", "SV36073R.DDV", "SV110703.DDV", "SV140106.DDV", "SV160703.DDV", "SV220703.DDV", "SV360703.DDV", "SV410703.DDV", "SV420405.DDV", "SV430703.DDV", "SV520703.DDV", "SV550507.DDV", "SV590703.DDV", "SV730101.DDV", "SV730202.DDV", "SV730306.DDV", "SV730401.DDV", "SV730502.DDV", "SV730801.DDV", "SV740904.DDV", "SV810703.DDV", "SV830703.DDV", "SV940704.DDV", "SV630609.DDV", "SV101112.DDV", "SV624063.DDV", "SV616618.DDV", "SV619622.DDV", "SV690613.DDV", "SV520504.DDV", nullptr, nullptr, "NEP02C02.DDV", "SVP01C05.DDV", "SVP01C5R.DDV", "REWARD.DDV"};
static const char_type* const kMovies5[] = {nullptr, "ASLIKEXP.DDV", "ASLIKINF.DDV", "INFBOOTH.DDV", "FEECO.DDV"};
static const char_type* const kMovies6[] = {nullptr, "SBP01C01.DDV", "SBP01C1R.DDV", "DRIPEXP.DDV", "DRIPINF.DDV", "TRAIN1.DDV", "BA1114.DDV", "BA1114R.DDV"};
static const char_type* const kMovies7[] = {nullptr, "SVP1C5.DDV", "SV22073L.DDV", "SV36073R.DDV", "SV110703.DDV", "SV140106.DDV", "SV160703.DDV", "SV220703.DDV", "SV360703.DDV", "SV410703.DDV", "SV420405.DDV", "SV430703.DDV", "SV520703.DDV", "SV550507.DDV", "SV590703.DDV", "SV730101.DDV", "SV730202.DDV", "SV730306.DDV", "SV730401.DDV", "SV730502.DDV", "SV730801.DDV", "SV740904.DDV", "SV810703.DDV", "SV830703.DDV", "SV940704.DDV", "SV630609.DDV", "SV101112.DDV", "SV624063.DDV", "SV616618.DDV", "SV619622.DDV", "SV690613.DDV", "SV520504.DDV", nullptr, nullptr, "NEP02C02.DDV", "SVP01C05.DDV", "SVP01C5R.DDV", "REWARD.DDV"};
static const char_type* const kMovies8[] = {nullptr, "BWP1C2.DDV", "BWP3P4.DDV", "BWP3P4R.DDV", "PHLEGINF.DDV", "PHLEGEXP.DDV", "TRAIN3.DDV"};
static const char_type* const kMovies9[] = {nullptr, "BRP01C01.DDV", "BRP01C02.DDV", "BRP01C03.DDV", "BRP01C04.DDV", "BRP01C05.DDV", "BRP01C06.DDV", "BRP01C1R.DDV", "BRP01C2R.DDV", "BRP01C3R.DDV", "BRP01C4R.DDV", "BRP01C5R.DDV", "BRP01C6R.DDV", "CONFRNCE.DDV", "SSINFO.DDV", "TRAIN2.DDV", "INGRDNT.DDV", "GDENDING.DDV", "BDENDING.DDV"};
static const char_type* const kMovies10[] = {nullptr, "BRP01C01.DDV", "BRP01C02.DDV", "BRP01C03.DDV", "BRP01C04.DDV", "BRP01C05.DDV", "BRP01C06.DDV", "BRP01C1R.DDV", "BRP01C2R.DDV", "BRP01C3R.DDV", "BRP01C4R.DDV", "BRP01C5R.DDV", "BRP01C6R.DDV", "CONFRNCE.DDV", "SSINFO.DDV", "TRAIN2.DDV", "INGRDNT.DDV", "GDENDING.DDV", "BDENDING.DDV"};
static const char_type* const kMovies11[] = {nullptr, "PVP1C5.DDV", "PVP7P10.DDV", "PVP7P10R.DDV", "P1314139.DDV", "P1391314.DDV", "PV12181R.DDV", "PV111081.DDV", "PV112076.DDV", "PV114081.DDV", "PV121081.DDV", "PV131082.DDV", "PV310801.DDV", "PV370801.DDV", "PV410801.DDV", "PV470801.DDV", "PV510801.DDV", "PV550801.DDV", "PV760112.DDV", "PV810301.DDV", "PV810401.DDV", "PV810501.DDV", "PV810901.DDV", "PV811101.DDV", "PV811201.DDV", "NEP02C01.DDV", "PV821301.DDV", "PV910801.DDV", "PVP01C05.DDV", "PVP01C5R.DDV", "REWARD.DDV", "PV910801.DDV", "PV107071.DDV", "PV712101.DDV", "PV101712.DDV", "PV131452.DDV", "PV430402.DDV"};
static const char_type* const kMovies12[] = {nullptr, "ASLIKEXP.DDV", "ASLIKINF.DDV", "INFBOOTH.DDV", "FEECO.DDV"};
static const char_type* const kMovies13[] = {nullptr, "SBP01C01.DDV", "SBP01C1R.DDV", "DRIPEXP.DDV", "DRIPINF.DDV", "TRAIN1.DDV", "BA1114.DDV", "BA1114R.DDV"};
static const char_type* const kMovies14[] = {nullptr, "BWP1C2.DDV", "BWP3P4.DDV", "BWP3P4R.DDV", "PHLEGINF.DDV", "PHLEGEXP.DDV", "TRAIN3.DDV"};
static const char_type* const kMovies15[] = {nullptr};
static const char_type* const kMovies16[] = {nullptr, "LOGO.DDV"};

struct MovieList final
{
    const char_type* const* mNames;
    u16 mCount;
};

static const MovieList kMovieLists[17] = {
    {kMovies0, 7},
    {kMovies1, 37},
    {kMovies2, 26},
    {kMovies3, 37},
    {kMovies4, 38},
    {kMovies5, 5},
    {kMovies6, 8},
    {kMovies7, 38},
    {kMovies8, 7},
    {kMovies9, 19},
    {kMovies10, 19},
    {kMovies11, 37},
    {kMovies12, 5},
    {kMovies13, 8},
    {kMovies14, 7},
    {kMovies15, 1},
    {kMovies16, 2},
};

struct AbeStart final
{
    EReliveLevelIds mLevel;
    u16 mPath;
    s16 mX;
    s16 mY;
};

// The level select's paths
static const AbeStart kAbeStarts[] = {
    {EReliveLevelIds::eMines, 1, 1875, 0},
    {EReliveLevelIds::eMines, 6, 375, 1300},
    {EReliveLevelIds::eNecrum, 2, 1875, 520},
    {EReliveLevelIds::eMudomoVault, 1, 0, 520},
    {EReliveLevelIds::eMudomoVault_Ender, 13, 0, 0},
    {EReliveLevelIds::eMudancheeVault, 6, 0, 260},
    {EReliveLevelIds::eMudancheeVault_Ender, 9, 375, 260},
    {EReliveLevelIds::eFeeCoDepot, 1, 3375, 520},
    {EReliveLevelIds::eFeeCoDepot_Ender, 11, 375, 260},
    {EReliveLevelIds::eBarracks, 1, 375, 0},
    {EReliveLevelIds::eBarracks_Ender, 11, 0, 0},
    {EReliveLevelIds::eBonewerkz, 1, 0, 0},
    {EReliveLevelIds::eBonewerkz_Ender, 14, 750, 520},
    {EReliveLevelIds::eBrewery, 16, 1125, 780},
    {EReliveLevelIds::eBrewery_Ender, 1, 375, 0},
    {EReliveLevelIds::eCredits, 1, 375, 520},
    {EReliveLevelIds::eMenu, 1, 375, 260},
};

const char_type* MenuMovieName(EReliveLevelIds level, u16 index)
{
    const MovieList& list = kMovieLists[static_cast<s32>(MapWrapper::ToAE(level))];
    return index < list.mCount ? list.mNames[index] : nullptr;
}

u16 MenuMovieCount(EReliveLevelIds level)
{
    return kMovieLists[static_cast<s32>(MapWrapper::ToAE(level))].mCount;
}

bool MenuAbeStart(EReliveLevelIds level, u16 path, s16* pX, s16* pY)
{
    for (const AbeStart& s : kAbeStarts)
    {
        if (s.mLevel == level && s.mPath == path)
        {
            *pX = s.mX;
            *pY = s.mY;
            return true;
        }
    }
    return false;
}
