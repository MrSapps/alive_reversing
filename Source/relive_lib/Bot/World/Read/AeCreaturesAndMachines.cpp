#include "../GameViewHelpers.hpp"

namespace Bot {

// Clears what the last read had of the Paramites, Slurgs, Fleeches, slap locks and Glukkons (and keeps the Slurgs, to
// tell which way each goes).
void GameView::ForgetWhatTheLastReadHadOfTheCreatures(Reading& reading)
{
    World& world = reading.mWorld;

    world.mParamites.clear();
    world.mLocksIntact.clear();
}

// AO: the box of the security claw as it swings.
void GameView::ReadAoSecurityClaws(Reading& reading)
{
    World& world = reading.mWorld;

    // (AO: the claw's box, as it swings, about where the map has it: what is thrown comes back off it as off AE's orb)
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSecurityClaw)
        {
            const AO::SecurityClaw* pClaw = static_cast<const AO::SecurityClaw*>(pObj);
            const PSX_RECT rect = pObj->VGetBoundingRect();
            const s32 scale = pObj->GetSpriteScale() != FP_FromInteger(1) ? 2 : 1;
            const s32 about[4] = {(rect.x - FP_GetExponent(pClaw->mClawX)) * scale, (rect.y - FP_GetExponent(pClaw->mClawY)) * scale, (rect.w - FP_GetExponent(pClaw->mClawX)) * scale, (rect.h - FP_GetExponent(pClaw->mClawY)) * scale};
            if (about[0] < world.mClawBox[0] || about[1] < world.mClawBox[1] || about[2] > world.mClawBox[2] || about[3] > world.mClawBox[3])
            {
                world.mClawBox[0] = std::min(world.mClawBox[0], about[0]);
                world.mClawBox[1] = std::min(world.mClawBox[1], about[1]);
                world.mClawBox[2] = std::max(world.mClawBox[2], about[2]);
                world.mClawBox[3] = std::max(world.mClawBox[3], about[3]);
                LOG_INFO("bot: a security claw's box is %d,%d to %d,%d about it", world.mClawBox[0], world.mClawBox[1], world.mClawBox[2], world.mClawBox[3]);
            }
        }
    }
}

} // namespace Bot
