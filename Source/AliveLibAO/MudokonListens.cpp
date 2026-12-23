#include "MudokonListens.hpp"

namespace AO {

bool MudokonListens::Listens(bool facingHim, bool nearEnough, bool blockedByAWall, bool atTheEndOfTheFloor)
{
    return facingHim && (nearEnough || blockedByAWall || atTheEndOfTheFloor);
}

bool MudokonListens::HearsSpeech(bool inCurrentCamera, bool deaf)
{
    return inCurrentCamera && !deaf;
}

bool MudokonListens::AnswersAHello(s32 alertedMudokons, bool nearestToAbe)
{
    return alertedMudokons == 0 && nearestToAbe;
}

bool MudokonListens::WaitsForAWord(s16 brain, s16 sub, bool idle, bool facingHim)
{
    return brain == kBrain && (sub == eWaitsForAWord || sub == eStandsByHim) && idle && facingHim;
}

bool MudokonListens::ComesWithHim(s16 brain, s16 sub, s16 goesOnTo)
{
    if (brain == kEscapeBrain)
    {
        return true;
    }
    if (brain != kBrain)
    {
        return false;
    }
    switch (sub)
    {
        case eWalksToHim:
        case eStandsByHim:
        case eWalksAfterHim:
        case eRunsAfterHim:
        case eTurnsRunning:
            return true;
        case eAnswersOkay:
            return goesOnTo == eWalksToHim || goesOnTo == eStandsByHim;
        default:
            return false;
    }
}

bool MudokonListens::StillWaits(s32 idleFrames, bool betweenCameras)
{
    return idleFrames <= kIdleFramesBeforeItGivesUp || betweenCameras;
}

} // namespace AO
