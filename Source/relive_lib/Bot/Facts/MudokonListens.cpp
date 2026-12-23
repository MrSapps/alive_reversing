#include "MudokonListens.hpp"
#include "../../../AliveLibAO/MudokonListens.hpp"
#include "../../Nearness.hpp"
#include <cstdlib>

namespace Bot {

bool MudokonListens::Listens(bool facingHim, s32 distanceAcross, s32 gridCell, bool blockedByAWall, bool atTheEndOfTheFloor)
{
    const FP cell = FP_FromInteger(gridCell);
    const bool nearEnough = Nearness::IsWithin(true, FP_FromInteger(std::abs(distanceAcross)), cell * FP_FromInteger(AO::MudokonListens::kCellsNearEnoughToListen), cell);
    return AO::MudokonListens::Listens(facingHim, nearEnough, blockedByAWall, atTheEndOfTheFloor);
}

s32 MudokonListens::LeastFramesBeforeItAnswers(MudokonWord word)
{
    switch (word)
    {
        case MudokonWord::eFart:
            return AO::MudokonListens::kFramesBeforeItAnswersAFart + 1;
        case MudokonWord::eComfort:
            return AO::MudokonListens::kLeastFramesBeforeItAnswersAComfort + 1;
        default:
            return AO::MudokonListens::kFramesBeforeItAnswers + 1;
    }
}

s32 MudokonListens::MostFramesBeforeItAnswers(MudokonWord word)
{
    return word == MudokonWord::eComfort ? AO::MudokonListens::kMostFramesBeforeItAnswersAComfort + 1 : LeastFramesBeforeItAnswers(word);
}

bool MudokonListens::StillWaits(s32 idleFrames, bool betweenCameras)
{
    return AO::MudokonListens::StillWaits(idleFrames, betweenCameras);
}

} // namespace Bot
