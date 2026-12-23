#include "MudokonListens.hpp"

namespace AO {

bool MudokonListens::Listens(bool facingHim, bool nearEnough, bool blockedByAWall, bool atTheEndOfTheFloor)
{
    return facingHim && (nearEnough || blockedByAWall || atTheEndOfTheFloor);
}

bool MudokonListens::StillWaits(s32 idleFrames, bool betweenCameras)
{
    return idleFrames <= kIdleFramesBeforeItGivesUp || betweenCameras;
}

} // namespace AO
