// GENERATED once from the original games' object tables (the tint tables that were in each object's .cpp), then kept here: the only place the original per-level tints live.
// See OriginalTints.hpp.
#include "OriginalTints.hpp"
#include "../../MapWrapper.hpp"
#include "nlohmann/json.hpp"

struct OriginalTintRow final
{
    EReliveLevelIds mLevel;
    u8 mR;
    u8 mG;
    u8 mB;
};

struct OriginalTintTable final
{
    const char* mClass;
    int mGame; // 0 AE, 1 AO, 2 both
    int mStyle; // 0: the level's row, else a terminator's or the last row; 1: only the level's own row
    const char* mPalette; // the .pal the objects of a level with a row load, or null
    const OriginalTintRow* mRows;
    size_t mCount;
};

static const OriginalTintRow kRows0[] = {
    {EReliveLevelIds::eMenu, 102, 102, 102},
    {EReliveLevelIds::eMines, 102, 102, 102},
    {EReliveLevelIds::eNecrum, 102, 102, 80},
    {EReliveLevelIds::eMudomoVault, 120, 90, 120},
    {EReliveLevelIds::eMudancheeVault, 102, 70, 90},
    {EReliveLevelIds::eFeeCoDepot, 120, 102, 82},
    {EReliveLevelIds::eBarracks, 102, 102, 102},
    {EReliveLevelIds::eMudancheeVault_Ender, 102, 70, 90},
    {EReliveLevelIds::eBonewerkz, 102, 102, 102},
    {EReliveLevelIds::eBrewery, 102, 102, 102},
    {EReliveLevelIds::eBrewery_Ender, 102, 102, 102},
    {EReliveLevelIds::eMudomoVault_Ender, 120, 90, 120},
    {EReliveLevelIds::eFeeCoDepot_Ender, 120, 102, 82},
    {EReliveLevelIds::eBarracks_Ender, 102, 102, 102},
    {EReliveLevelIds::eBonewerkz_Ender, 120, 90, 80},
    {EReliveLevelIds::eCredits, 102, 102, 102},
};
static const OriginalTintRow kRows1[] = {
    {EReliveLevelIds::eMenu, 105, 105, 105},
    {EReliveLevelIds::eMines, 105, 105, 105},
    {EReliveLevelIds::eNecrum, 105, 105, 105},
    {EReliveLevelIds::eMudomoVault, 105, 105, 105},
    {EReliveLevelIds::eMudancheeVault, 105, 105, 105},
    {EReliveLevelIds::eFeeCoDepot, 105, 105, 105},
    {EReliveLevelIds::eBarracks, 105, 105, 105},
    {EReliveLevelIds::eMudancheeVault_Ender, 105, 105, 105},
    {EReliveLevelIds::eBonewerkz, 105, 105, 105},
    {EReliveLevelIds::eBrewery, 105, 105, 105},
    {EReliveLevelIds::eBrewery_Ender, 105, 105, 105},
    {EReliveLevelIds::eMudomoVault_Ender, 105, 105, 105},
    {EReliveLevelIds::eFeeCoDepot_Ender, 105, 105, 105},
    {EReliveLevelIds::eBarracks_Ender, 105, 105, 105},
    {EReliveLevelIds::eBonewerkz_Ender, 105, 105, 105},
    {EReliveLevelIds::eCredits, 105, 105, 105},
};
static const OriginalTintRow kRows2[] = {
    {EReliveLevelIds::eMenu, 102, 127, 118},
    {EReliveLevelIds::eMines, 102, 127, 118},
    {EReliveLevelIds::eNecrum, 102, 127, 118},
    {EReliveLevelIds::eMudomoVault, 102, 127, 118},
    {EReliveLevelIds::eMudancheeVault, 102, 127, 118},
    {EReliveLevelIds::eFeeCoDepot, 102, 127, 118},
    {EReliveLevelIds::eBarracks, 102, 127, 118},
    {EReliveLevelIds::eMudancheeVault_Ender, 102, 127, 118},
    {EReliveLevelIds::eBonewerkz, 102, 127, 118},
    {EReliveLevelIds::eBrewery, 102, 127, 118},
    {EReliveLevelIds::eBrewery_Ender, 102, 127, 118},
    {EReliveLevelIds::eMudomoVault_Ender, 102, 127, 118},
    {EReliveLevelIds::eFeeCoDepot_Ender, 102, 127, 118},
    {EReliveLevelIds::eBarracks_Ender, 102, 127, 118},
    {EReliveLevelIds::eBonewerkz_Ender, 102, 127, 118},
    {EReliveLevelIds::eCredits, 102, 127, 118},
};
static const OriginalTintRow kRows3[] = {
    {EReliveLevelIds::eMenu, 102, 127, 118},
    {EReliveLevelIds::eMines, 102, 127, 118},
    {EReliveLevelIds::eNecrum, 102, 127, 118},
    {EReliveLevelIds::eMudomoVault, 102, 127, 118},
    {EReliveLevelIds::eMudancheeVault, 102, 127, 118},
    {EReliveLevelIds::eFeeCoDepot, 102, 127, 118},
    {EReliveLevelIds::eBarracks, 102, 127, 118},
    {EReliveLevelIds::eMudancheeVault_Ender, 102, 127, 118},
    {EReliveLevelIds::eBonewerkz, 102, 127, 118},
    {EReliveLevelIds::eBrewery, 102, 127, 118},
    {EReliveLevelIds::eBrewery_Ender, 102, 127, 118},
    {EReliveLevelIds::eMudomoVault_Ender, 102, 127, 118},
    {EReliveLevelIds::eFeeCoDepot_Ender, 102, 127, 118},
    {EReliveLevelIds::eBarracks_Ender, 102, 127, 118},
    {EReliveLevelIds::eBonewerkz_Ender, 102, 127, 118},
    {EReliveLevelIds::eCredits, 102, 127, 118},
};
static const OriginalTintRow kRows4[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows5[] = {
    {EReliveLevelIds::eMenu, 87, 103, 67},
    {EReliveLevelIds::eMines, 87, 103, 67},
    {EReliveLevelIds::eNecrum, 87, 103, 67},
    {EReliveLevelIds::eMudomoVault, 87, 103, 67},
    {EReliveLevelIds::eMudancheeVault, 87, 103, 67},
    {EReliveLevelIds::eFeeCoDepot, 87, 103, 67},
    {EReliveLevelIds::eBarracks, 87, 103, 67},
    {EReliveLevelIds::eMudancheeVault_Ender, 87, 103, 67},
    {EReliveLevelIds::eBonewerkz, 87, 103, 67},
    {EReliveLevelIds::eBrewery, 87, 103, 67},
    {EReliveLevelIds::eBrewery_Ender, 87, 103, 67},
    {EReliveLevelIds::eMudomoVault_Ender, 87, 103, 67},
    {EReliveLevelIds::eFeeCoDepot_Ender, 87, 103, 67},
    {EReliveLevelIds::eBarracks_Ender, 87, 103, 67},
    {EReliveLevelIds::eBonewerkz_Ender, 87, 103, 67},
    {EReliveLevelIds::eCredits, 87, 103, 67},
};
static const OriginalTintRow kRows6[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows7[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows8[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows9[] = {
    {EReliveLevelIds::eMenu, 102, 87, 118},
    {EReliveLevelIds::eMines, 102, 87, 118},
    {EReliveLevelIds::eNecrum, 102, 87, 118},
    {EReliveLevelIds::eMudomoVault, 102, 87, 118},
    {EReliveLevelIds::eMudancheeVault, 102, 87, 118},
    {EReliveLevelIds::eFeeCoDepot, 102, 87, 118},
    {EReliveLevelIds::eBarracks, 102, 87, 118},
    {EReliveLevelIds::eMudancheeVault_Ender, 102, 87, 118},
    {EReliveLevelIds::eBonewerkz, 102, 87, 118},
    {EReliveLevelIds::eBrewery, 102, 87, 118},
    {EReliveLevelIds::eBrewery_Ender, 102, 87, 118},
    {EReliveLevelIds::eMudomoVault_Ender, 102, 87, 118},
    {EReliveLevelIds::eFeeCoDepot_Ender, 102, 87, 118},
    {EReliveLevelIds::eBarracks_Ender, 102, 87, 118},
    {EReliveLevelIds::eBonewerkz_Ender, 102, 87, 118},
    {EReliveLevelIds::eCredits, 102, 87, 118},
};
static const OriginalTintRow kRows10[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows11[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows12[] = {
    {EReliveLevelIds::eMenu, 137, 137, 137},
    {EReliveLevelIds::eMines, 137, 137, 137},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 137, 137, 137},
    {EReliveLevelIds::eMudancheeVault, 137, 137, 137},
    {EReliveLevelIds::eFeeCoDepot, 137, 137, 137},
    {EReliveLevelIds::eBarracks, 137, 137, 137},
    {EReliveLevelIds::eMudancheeVault_Ender, 137, 137, 137},
    {EReliveLevelIds::eBonewerkz, 137, 137, 137},
    {EReliveLevelIds::eBrewery, 137, 137, 137},
    {EReliveLevelIds::eBrewery_Ender, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault_Ender, 137, 137, 137},
    {EReliveLevelIds::eFeeCoDepot_Ender, 137, 137, 137},
    {EReliveLevelIds::eBarracks_Ender, 137, 137, 137},
    {EReliveLevelIds::eBonewerkz_Ender, 137, 137, 137},
    {EReliveLevelIds::eCredits, 137, 137, 137},
};
static const OriginalTintRow kRows13[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows14[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows15[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 107, 107, 107},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows16[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 97, 97, 97},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows17[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows18[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows19[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows20[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows21[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows22[] = {
    {EReliveLevelIds::eMenu, 102, 102, 102},
    {EReliveLevelIds::eMines, 102, 102, 102},
    {EReliveLevelIds::eNecrum, 102, 102, 80},
    {EReliveLevelIds::eMudomoVault, 120, 90, 120},
    {EReliveLevelIds::eMudancheeVault, 102, 70, 90},
    {EReliveLevelIds::eFeeCoDepot, 120, 102, 82},
    {EReliveLevelIds::eBarracks, 102, 102, 102},
    {EReliveLevelIds::eMudancheeVault_Ender, 102, 70, 90},
    {EReliveLevelIds::eBonewerkz, 102, 102, 102},
    {EReliveLevelIds::eBrewery, 102, 102, 102},
    {EReliveLevelIds::eBrewery_Ender, 102, 102, 102},
    {EReliveLevelIds::eMudomoVault_Ender, 120, 90, 120},
    {EReliveLevelIds::eFeeCoDepot_Ender, 120, 102, 82},
    {EReliveLevelIds::eBarracks_Ender, 102, 102, 102},
    {EReliveLevelIds::eBonewerkz_Ender, 120, 90, 80},
    {EReliveLevelIds::eCredits, 102, 102, 102},
    {EReliveLevelIds::eStockYards, 25, 25, 25},
    {EReliveLevelIds::eStockYardsReturn, 25, 25, 25},
    {EReliveLevelIds::eDesert, 125, 125, 95},
    {EReliveLevelIds::eDesertTemple, 120, 120, 90},
    {EReliveLevelIds::eNone, 102, 102, 102},
};
static const OriginalTintRow kRows23[] = {
    {EReliveLevelIds::eMenu, 87, 103, 67},
    {EReliveLevelIds::eMines, 87, 103, 67},
    {EReliveLevelIds::eNecrum, 87, 103, 67},
    {EReliveLevelIds::eMudomoVault, 87, 103, 67},
    {EReliveLevelIds::eMudancheeVault, 87, 103, 67},
    {EReliveLevelIds::eFeeCoDepot, 87, 103, 67},
    {EReliveLevelIds::eBarracks, 87, 103, 67},
    {EReliveLevelIds::eMudancheeVault_Ender, 87, 103, 67},
    {EReliveLevelIds::eBonewerkz, 87, 103, 67},
    {EReliveLevelIds::eBrewery, 87, 103, 67},
    {EReliveLevelIds::eBrewery_Ender, 87, 103, 67},
    {EReliveLevelIds::eMudomoVault_Ender, 87, 103, 67},
    {EReliveLevelIds::eFeeCoDepot_Ender, 87, 103, 67},
    {EReliveLevelIds::eBarracks_Ender, 87, 103, 67},
    {EReliveLevelIds::eBonewerkz_Ender, 87, 103, 67},
    {EReliveLevelIds::eCredits, 87, 103, 67},
    {EReliveLevelIds::eStockYards, 25, 25, 25},
    {EReliveLevelIds::eStockYardsReturn, 25, 25, 25},
    {EReliveLevelIds::eNone, 87, 103, 67},
};
static const OriginalTintRow kRows24[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
    {EReliveLevelIds::eStockYards, 60, 60, 60},
    {EReliveLevelIds::eStockYardsReturn, 60, 60, 60},
    {EReliveLevelIds::eNone, 127, 127, 127},
};
static const OriginalTintRow kRows25[] = {
    {EReliveLevelIds::eStockYards, 25, 25, 25},
    {EReliveLevelIds::eStockYardsReturn, 25, 25, 25},
    {EReliveLevelIds::eDesert, 125, 125, 95},
    {EReliveLevelIds::eDesertTemple, 120, 120, 90},
    {EReliveLevelIds::eNone, 102, 102, 102},
};
static const OriginalTintRow kRows26[] = {
    {EReliveLevelIds::eStockYards, 127, 127, 127},
    {EReliveLevelIds::eStockYardsReturn, 127, 127, 127},
    {EReliveLevelIds::eNone, 102, 127, 118},
};
static const OriginalTintRow kRows27[] = {
    {EReliveLevelIds::eStockYards, 25, 25, 25},
    {EReliveLevelIds::eStockYardsReturn, 25, 25, 25},
    {EReliveLevelIds::eNone, 87, 103, 67},
};
static const OriginalTintRow kRows28[] = {
    {EReliveLevelIds::eStockYards, 105, 55, 55},
    {EReliveLevelIds::eStockYardsReturn, 105, 55, 55},
    {EReliveLevelIds::eNone, 127, 127, 127},
};
static const OriginalTintRow kRows29[] = {
    {EReliveLevelIds::eStockYards, 80, 55, 55},
    {EReliveLevelIds::eStockYardsReturn, 80, 55, 55},
    {EReliveLevelIds::eNone, 127, 127, 127},
};
static const OriginalTintRow kRows30[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 137, 137, 137},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
};
static const OriginalTintRow kRows31[] = {
    {EReliveLevelIds::eStockYards, 48, 48, 48},
    {EReliveLevelIds::eStockYardsReturn, 48, 48, 48},
    {EReliveLevelIds::eNone, 127, 127, 127},
};
static const OriginalTintRow kRows32[] = {
    {EReliveLevelIds::eStockYards, 30, 30, 55},
    {EReliveLevelIds::eStockYardsReturn, 30, 30, 55},
    {EReliveLevelIds::eNone, 127, 127, 127},
};
static const OriginalTintRow kRows33[] = {
    {EReliveLevelIds::eMenu, 127, 127, 127},
    {EReliveLevelIds::eMines, 127, 127, 127},
    {EReliveLevelIds::eNecrum, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot, 127, 127, 127},
    {EReliveLevelIds::eBarracks, 127, 127, 127},
    {EReliveLevelIds::eMudancheeVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz, 127, 127, 127},
    {EReliveLevelIds::eBrewery, 127, 127, 127},
    {EReliveLevelIds::eBrewery_Ender, 127, 127, 127},
    {EReliveLevelIds::eMudomoVault_Ender, 127, 127, 127},
    {EReliveLevelIds::eFeeCoDepot_Ender, 127, 127, 127},
    {EReliveLevelIds::eBarracks_Ender, 127, 127, 127},
    {EReliveLevelIds::eBonewerkz_Ender, 127, 127, 127},
    {EReliveLevelIds::eCredits, 127, 127, 127},
    {EReliveLevelIds::eStockYards, 60, 60, 60},
    {EReliveLevelIds::eStockYardsReturn, 60, 60, 60},
    {EReliveLevelIds::eNone, 127, 127, 127},
};

static const OriginalTintTable kTables[] = {
    {"abe", 0, 0, nullptr, kRows0, 16},
    {"paramite", 0, 0, nullptr, kRows1, 16},
    {"slurg", 0, 0, nullptr, kRows2, 16},
    {"slig", 0, 0, nullptr, kRows3, 16},
    {"drill", 0, 0, nullptr, kRows4, 16},
    {"mudokon", 0, 0, nullptr, kRows5, 16},
    {"foot_switch", 0, 0, nullptr, kRows6, 16},
    {"security_orb", 0, 0, nullptr, kRows7, 16},
    {"meat_sack", 0, 0, nullptr, kRows8, 16},
    {"slam_door", 0, 0, nullptr, kRows9, 16},
    {"uxb", 0, 0, nullptr, kRows10, 16},
    {"bone_bag", 0, 0, nullptr, kRows11, 16},
    {"glukkon", 0, 0, nullptr, kRows12, 16},
    {"fleech", 0, 0, nullptr, kRows13, 16},
    {"slog", 0, 0, nullptr, kRows14, 16},
    {"lift_point", 0, 0, nullptr, kRows15, 16},
    {"moving_bomb", 0, 0, nullptr, kRows16, 16},
    {"crawling_slig", 0, 0, nullptr, kRows17, 16},
    {"scrab", 0, 0, nullptr, kRows18, 16},
    {"lever", 0, 0, nullptr, kRows19, 16},
    {"pull_ring_rope", 0, 0, nullptr, kRows20, 16},
    {"trap_door", 0, 0, nullptr, kRows21, 16},
    {"abe_gib", 2, 0, nullptr, kRows22, 21},
    {"mud_gib", 2, 0, nullptr, kRows23, 19},
    {"timed_mine", 0, 0, nullptr, kRows24, 19},
    {"abe", 1, 0, nullptr, kRows25, 5},
    {"slig", 1, 1, "stock_yards_slig.pal", kRows26, 3},
    {"mudokon", 1, 0, nullptr, kRows27, 3},
    {"security_claw", 1, 0, nullptr, kRows28, 3},
    {"security_claw_arm", 1, 0, nullptr, kRows29, 3},
    {"uxb", 1, 0, nullptr, kRows30, 16},
    {"slog", 1, 0, nullptr, kRows31, 3},
    {"moving_bomb", 1, 0, nullptr, kRows32, 3},
    {"timed_mine", 1, 1, "bomb.pal", kRows33, 19},
};

static bool Lookup(const OriginalTintTable& table, EReliveLevelIds level, bool& found, const OriginalTintRow*& row)
{
    // The original's search: the level's row, or the terminator (an eNone row), or the last row if the table has no terminator
    for (size_t i = 0; i < table.mCount; i++)
    {
        const OriginalTintRow& candidate = table.mRows[i];
        if (candidate.mLevel == level)
        {
            row = &candidate;
            found = true;
            return true;
        }
        if (candidate.mLevel == EReliveLevelIds::eNone)
        {
            row = &candidate;
            found = false;
            return table.mStyle == 0;
        }
    }
    row = &table.mRows[table.mCount - 1];
    found = false;
    return table.mStyle == 0;
}

void OriginalTints::Write(nlohmann::json& levelInfo, bool isAo, EReliveLevelIds level)
{
    nlohmann::json tints = nlohmann::json::object();
    nlohmann::json palettes = nlohmann::json::object();
    for (const OriginalTintTable& table : kTables)
    {
        if (table.mGame != 2 && (table.mGame == 1) != isAo)
        {
            continue;
        }
        bool found = false;
        const OriginalTintRow* row = nullptr;
        if (!Lookup(table, level, found, row))
        {
            continue;
        }
        tints[table.mClass] = nlohmann::json::array({row->mR, row->mG, row->mB});
        if (table.mPalette && found)
        {
            palettes[table.mClass] = table.mPalette;
        }
    }

    // Objects of the two Stock Yards levels that have a look of their own there (Rock.cpp, RockSack.cpp, Gibs.cpp, Dove.cpp, ParticleBurst.cpp)
    if (isAo && (level == EReliveLevelIds::eStockYards || level == EReliveLevelIds::eStockYardsReturn))
    {
        palettes["rock"] = "blue_rock.pal";
        palettes["rock_sack"] = "blue_rock_sack.pal";
        palettes["abe_gib"] = "stock_yards_abe_gib.pal";
        palettes["mud_gib"] = "stock_yards_abe_gib.pal";
        palettes["slog_gib"] = "stock_yards_slog_gib.pal";
        tints["dove"] = nlohmann::json::array({30, 30, 30});
        tints["particle_burst"] = nlohmann::json::array({60, 60, 60});
    }

    levelInfo["tints"] = tints;
    levelInfo["palettes"] = palettes;
}
