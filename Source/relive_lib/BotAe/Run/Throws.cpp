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
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

void Bot::ThrowBegun(u32 mine, const ThrowSpot& spot)
{
    mThrowPending = true;
    mThrowFrame = mAbe.mFrame;
    mThrowMine = mine;
    mThrowSpot = spot;
    mThrowSeen.clear();
}

void Bot::ThrowMissed()
{
    if (mThrowPending && mKnow)
    {
        // What the table said and what the rock did: the first frame they part is where the table is wrong
        const Entity* mine = mWorld.Find(mThrowMine);
        if (mine && mThrowSpot.mNode >= 0 && mThrowSpot.mNode < static_cast<s32>(mKnow->mNav.Nodes().size()))
        {
            const NavNode& from = mKnow->mNav.Nodes()[mThrowSpot.mNode];
            const s32 mineNode = mKnow->mNav.NodeAt(mine->CentreX(), mine->mY2, mine->mHalf, 12);
            const ThrowArc::Point target{mineNode >= 0 ? mKnow->mNav.Nodes()[mineNode].mX : mine->CentreX(), mineNode >= 0 ? mKnow->mNav.Nodes()[mineNode].mY : mine->mY2};
            const ThrowArc::Flight flight = ThrowArc::Throw(mKnow->mNav, from.mX, from.mY, from.mHalf, target.mX < from.mX, mThrowSpot.mKind, &target);
            std::string text = "missed throw " + std::to_string(static_cast<s32>(mThrowSpot.mKind)) + " from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " at " + std::to_string(target.mX) + "," + std::to_string(target.mY) + ": to hit on frame " + std::to_string(flight.mHit) + (flight.mSure ? "" : " (not sure)") + "; table";
            for (std::size_t i = 0; i < flight.mPoints.size() && i < 45; i++)
            {
                text += " " + std::to_string(flight.mPoints[i].mX) + "," + std::to_string(flight.mPoints[i].mY);
            }
            text += "; game";
            for (const ThrowArc::Point& p : mThrowSeen)
            {
                text += " " + std::to_string(p.mX) + "," + std::to_string(p.mY);
            }
            Log(text);
        }
        mKnow->mBadThrows.insert(std::make_tuple(mThrowMine, mThrowSpot.mNode, static_cast<s32>(mThrowSpot.mKind)));
    }
    mThrowPending = false;
}

void Bot::ThrowHit()
{
    mThrowPending = false;
}

} // namespace BotAe
