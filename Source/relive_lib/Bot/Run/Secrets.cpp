#include "../Bot.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Moves/GoTo.hpp"
#include "../Actions/Mudokons/Rescue.hpp"
#include "../Actions/Mudokons/SecretMuds.hpp"
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace Bot {

// AE, saving them: in a secret gone into past a Scrab (mSecretPortal), after a few deaths or failed tries in it, its
// Mudokons are given up on
void Bot::SecretFailed()
{
    // (gone back to before it: called and led again, SecretMudsStep)
    if (mSecretPortal >= 0)
    {
        mSecretCalled = false;
        mSecretLed = false;
        mSecretFetched = false;
    }
    mSecretDrawn = 0;
    // (a path gone into by a well: its count kept for the next time it is gone into, and the path itself given up)
    if (mSecretPortal == kSecretByWell)
    {
        mSecretPathDeaths[mSecretPath] = mSecretDeaths + 1;
        if (mSecretDeaths + 1 >= 3)
        {
            mSecretPathsGivenUp.insert(mSecretPath);
        }
    }
    if (mSecretPortal >= 0 && ++mSecretDeaths >= 3)
    {
        for (u32 id : mSecretMuds)
        {
            mSecretsGivenUp.insert({mSecretPath, id});
        }
        Log("giving up on the secret past the Scrab: " + std::to_string(mSecretDeaths) + " deaths in it");
        mSecretPortal = -1;
    }
}
// (a Mudokon's way on foot from one cell to another, as Domain's led one has it: walks, falls and lifts; whether a drill at
// work is on it)
static bool SecretMudWay(const NavGraph& nav, const World& world, s32 from, s32 to, std::vector<s32>& way, bool& drills, bool* mayRun = nullptr)
{
    const NavGraph::EdgeCost mudWalk = [](const NavEdge& e)
    {
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
    };
    way.clear();
    drills = false;
    if (mayRun)
    {
        *mayRun = false;
    }
    if (from < 0 || to < 0 || (from != to && !nav.FindPath(from, to, mudWalk, way)))
    {
        return false;
    }
    for (const s32 idx : way)
    {
        for (s32 high = 0; high < 2; high++)
        {
            const Entity* drill = Domain::DrillAt(nav, world, nav.Edges()[idx].mTo, high != 0);
            drills = drills || (drill && world.SweepRuns(*drill));
            // (one a switch turns on and off: at work when that is as it is wanted, as a lever he is to pull turns it)
            if (mayRun && drill && drill->mInputs[0] == 1)
            {
                *mayRun = true;
            }
        }
    }
    return true;
}
s32 Bot::SecretChantFrom(u32 mudId, u32 portalId) const
{
    return -1;
    const NavGraph& nav = mKnow->mNav;
    const Entity* mud = mWorld.Find(mudId);
    const Entity* portal = mWorld.Find(portalId);
    // (listening or not: one scrubbing goes for an open portal too, Brain_2_CrouchScrub's FindBirdPortal)
    if (!mud || !portal || mud->mGone)
    {
        return -1;
    }
    const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
    const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
    if (std::abs(my - portal->mY2) > 12 || std::abs(portal->CentreX() - mx) >= 368)
    {
        return -1;
    }
    const s32 pnode = Domain::UseNode(nav, *portal, nullptr);
    std::vector<s32> way;
    bool drills = false;
    if (!SecretMudWay(nav, mWorld, nav.NodeAt(mx, my, mud->mHalf, 30), pnode, way, drills) || drills || Domain::GateBetween(nav, mWorld, mx, portal->CentreX(), my, mud->mHalf))
    {
        return -1;
    }
    return pnode;
}

std::unique_ptr<Task> Bot::SecretMudsStep(bool waitOnly, bool fetchOnly)
{
    const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
    if (waitOnly)
    {
        mSecretWordPending = false;
    }
    return nullptr;
}

} // namespace Bot
