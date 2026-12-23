#include <cmath>
#include "../TaskBase.hpp"
#include "AlarmHang.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

AlarmHangTask::~AlarmHangTask() = default;

bool AlarmHangTask::BeamComing(const World& world, s32 x, bool half)
{
    for (const BeamAt& beam : world.mBeams)
    {
        if (beam.mHalf != half)
        {
            continue;
        }
        // (where its middle is over the next few frames, as it goes: some 16 frames are his being let down)
        for (s32 t = 2; t <= 10; t++)
        {
            const s32 move = beam.mPause > t ? 0 : beam.mVel256 * (t - std::max(0, beam.mPause)) / 256;
            const s32 mid = (beam.mX1 + beam.mX2) / 2 + move;
            if (std::abs(mid - x) <= 12)
            {
                return true;
            }
        }
    }
    return false;
}

TaskStep AlarmHangTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (mNode < 0 || mNode >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such cell");
    }
    mFrames += 2;
    if (mFrames > 3000)
    {
        return TaskStep::Failed("the alarm never went, or its Slig never went");
    }
    mTripped = mTripped || world.Switch(mAlarm, true) != 0;
    const Entity* spawner = world.Find(mSpawner);
    const bool made = !spawner || world.Switch(World::HazardSwitch(spawner->mId)) != 0;
    // (its Slig about on his screen, alive and not his: waited out hung)
    bool slig = false;
    for (const SligAt& s : world.mSligs)
    {
        slig = slig || (!s.mPossessed && s.mHalf == abe.mHalfScale && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5));
    }
    mQuiet = mTripped && made && !slig ? mQuiet + 2 : 0;
    if (mQuiet >= 30)
    {
        if (abe.mMove == Move::eHang)
        {
            bot.Log("the alarm's Slig is gone: up again");
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (abe.Settled())
        {
            return TaskStep::Done();
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    if (abe.mMove == Move::eHang)
    {
        // (hung, not yet tripped: up and down again as the beam comes by, which trips it as well)
        if (!mTripped && BeamComing(world, abe.mX, abe.mHalfScale))
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    if (bot.AbeNode() != mNode)
    {
        if (++mGoes > 6)
        {
            return TaskStep::Failed("can't get to the top of the hoist");
        }
        mGo = GoToNode(mNode);
        return Next(bot, "");
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (tripped already: down out of sight at once; else as the beam comes by, stood still till then, which it doesn't see)
    if (mTripped || BeamComing(world, abe.mX, abe.mHalfScale))
    {
        if (!mTripped)
        {
            bot.Log("the beam comes by: let down to hang in it, which sets its alarm off");
        }
        return TaskStep::Do(Prim::Press(Btn::eDown));
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe
