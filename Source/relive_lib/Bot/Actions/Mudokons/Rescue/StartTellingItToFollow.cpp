#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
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

#include "Talking.hpp"

namespace Bot {

// Starts the Follow me that brings it along: said from where he is, or from under its ledge.
std::optional<TaskStep> RescueTask::StartTellingItToFollow(Rescuing& r, Talking& talking)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;

    if (!mRecruit)
    {
        if (++mRecruits > 3)
        {
            return TaskStep::Failed("the Mudokon keeps wandering off");
        }
        mRecruit = std::make_unique<RecruitTask>(mMud);
        mGo.reset();
        // (the Brewery: and the way up beside it too, if it was half gone. Taken up again once it followed, from wherever he
        // was by then: Zulag 9's path 17, up the well at 412,1920 for #2011, which came down by itself and was told again;
        // at 487,1920 the well "led to 487,1920, not 512,1660" was learnt, the well up was lost and #1005 was "can't be
        // had", stuck at 462,2020, s22/brew/z9h85)
        
        // (AE, saving them, the Barracks: on a ledge he has no way onto, on his screen: told from where he is, and it comes
        // down to him as it follows. Domain's askFrom, Block 1's #4018.)
        // (and the Brewery: Zulag 9's second executive office, Domain's askFrom)
        // (AO: one on a floor he has no way onto at all, as above)
        if (bot.SavesMudokons() && (AoNoWayOnto(bot, *mud) || mUnderFar) && mud->mLive && bot.AbeNode() >= 0)
        {
            const NavGraph& g = bot.Nav();
            const s32 mudNode = Domain::UseNode(g, *mud, nullptr);
            std::vector<s32> way;
            const bool far = mUnderFar && Domain::AoFarOnto(g, bot.AbeNode(), g.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 30));
            if (mudNode >= 0 && g.CameraOf(abe.mX, abe.mY - 5) == g.CameraOf(mud->mLiveX, mud->mLiveY - 5) && (far || !g.FindPath(bot.AbeNode(), mudNode, bot.EdgeCostFn(), way)))
            {
                bot.Log("Mudokon#" + std::to_string(mMud) + " is on a ledge with no way up onto it: told from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " under it");
                mRecruit->SetRemote(true);
            }
        }
        // (AE, saving them: with a thing that falls over and over by it, from the side its way to the portal goes: a follow
        // me from the other side brings it under that to him, and it can't come on past him there. Bonewerkz' path 3,
        // #12015 at 1649,149 between the crates of 1618 and 1671: told from 1597, a hop from the way on, it came to him
        // under the crates and was crushed as he waited for a way it could follow; its way is right, to the lift.)
        
        // (and led to the portal again from the start once it follows: not taken to be there, chanted for from
        // where he was. The Rupture Farms return's first Mudokon, lost on the way and chanted for a screen short.)
        mPhase = RescuePhase::eLeadItToThePortal;
        // A drill on its way to it, on his screen: no time to go over to it. Told from where he is (it hears him
        // anywhere on its screen), all of them there at once. The final Zulag: "Quickly have 'All o' ya' 'Follow
        // me' to the lift on the right", the drill of 91 coming along the floor of wheels 21 and 22 behind them.
        const NavGraph& nav = bot.Nav();
        const s32 cam = nav.CameraOf(mud->mLiveX, mud->mLiveY - 5);
        if (mud->mLive && mud->mMood == MudMood::eNormal && nav.CameraOf(abe.mX, abe.mY - 5) == cam && DrilledSoon(world, mud->mLiveX, mud->mLiveY, mud->mHalf, 240))
        {
            bool others = false;
            for (const Entity& e : world.mEntities)
            {
                others = others || (e.mKind == EntityKind::eMudokon && e.mId != mMud && e.mLive && !e.mFollowing && nav.CameraOf(e.mLiveX, e.mLiveY - 5) == cam);
            }
            bot.Log("a drill is on its way to Mudokon#" + std::to_string(mMud) + ": told from here" + (others ? ", all of them" : ""));
            mRecruit->SetRemote(true);
            mRecruit->SetAll(others);
        }
        // (AE, saving them: another Mudokon by it on its floor, not with him, that a drill comes down on later: all o' ya,
        // and the two of them follow. The Mudanchee vault's path 2, camera 6: #6001, by #6000 in the cell, was left
        // there under its drill with only #6000 said hello to, x/w7c/c3.)
        
    }
    return std::nullopt;
}

} // namespace Bot
