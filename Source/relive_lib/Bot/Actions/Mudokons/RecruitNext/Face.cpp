#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

namespace Bot {

// AE, saving them: not from under a thing that falls over and over: out from under it first, the way he came if that
// is clear. Said from afar: not done.
std::optional<TaskStep> RecruitTask::GetOutFromUnderAThingThatFallsOverAndOver(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();

    // (AE, saving them: not from under a thing that falls over and over: out from under it first, the way he came if that
    // is clear. Bonewerkz' path 3, Annex 7: he stopped at 1623,149 under the bone drop of 1613..1623 to tell #12015 at 1649
    // hello and was crushed three times.)
    if (bot.IsAe() && bot.SavesMudokons() && !mRemote && mFallerSteps < 4)
    {
        const s32 cell = NavGraph::GridStep(abe.mHalfScale);
        const s32 scale = abe.mHalfScale ? 2 : 1;
        auto under = [&bot, &abe, scale](s32 x)
        {
            for (const RockAt& r : bot.GetWorld().mFallers)
            {
                if (r.mFallIn >= 0 && r.mHalf == abe.mHalfScale && x + 14 / scale >= r.mBoxX1 && x - 14 / scale <= r.mBoxX2 && r.mY < abe.mY - 60 / scale && abe.mY - r.mY < 700)
                {
                    return true;
                }
            }
            return false;
        };
        if (under(abe.mX))
        {
            const s32 away = mud->mLiveX < abe.mX ? 1 : -1;
            for (const s32 dir : {away, -away})
            {
                for (s32 k = 1; k <= 3; k++)
                {
                    const s32 x = abe.mX + dir * k * cell;
                    const s32 node = nav.NodeAt(x, abe.mY, abe.mHalfScale, 10);
                    if (node >= 0 && std::abs(nav.Nodes()[node].mY - abe.mY) <= 10 && !nav.Nodes()[node].mHazard && !under(nav.Nodes()[node].mX))
                    {
                        mFallerSteps++;
                        bot.Log("under a thing that falls over and over by Mudokon#" + std::to_string(mMud) + ": out from under it to " + std::to_string(nav.Nodes()[node].mX) + " first");
                        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[node].mX, Gait::eWalk));
                    }
                }
            }
        }
    }
    return std::nullopt;
}

// Level with it, the other way to it: he faces it. Else he faces the way he does.
std::optional<TaskStep> RecruitTask::FaceTheMudokonForTheHello(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();

    // (AE, saving them: level with it, the other way to it, as then he faces it, Domain::FaceForHello. The Mines' path 4:
    // the blind one of 3437,580 told hello from 3437,720 under it)
    const bool faceLeft = bot.IsAe() && bot.SavesMudokons() && mud->mLiveX == abe.mX ? Domain::FaceForHello(abe.mX, Domain::Hearer{mud->mLiveX, mud->mLiveY, mud->mLiveFacingLeft}) : mud->mLiveX < abe.mX;
    if (abe.mFacingLeft != faceLeft)
    {
        return TaskStep::Do(Prim::Face(faceLeft));
    }
    return std::nullopt;
}

// A sick one hears nothing until it is cured: chanted at with the power he has in Necrum (the chant's rings cure
// every sick one they reach).
std::optional<TaskStep> RecruitTask::ChantToCureASickMudokon(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;

    // A sick one hears nothing until it is cured: chanted at, with the power he has in Necrum once both trials
    // are done (the walkthrough: "Jump through the bird portal and chant to cure your friends"). The chant's rings
    // go out as long as it is held and cure every sick one they reach.
    if (mud->mMood == MudMood::eSick)
    {
        if (mTalks++ == 0)
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " is sick: chanting to cure it");
        }
        if (mTalks > 40)
        {
            return TaskStep::Failed("the Mudokon stayed sick");
        }
        return TaskStep::Do(Prim::Wait(60, Btn::eChant));
    }
    return std::nullopt;
}

} // namespace Bot
