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

// Not where he talks from: a UXB right by the Mudokon is turned off first; else a walk to the cell for the hello, up
// to twelve times. Said from afar: not done.
std::optional<TaskStep> RecruitTask::GoNearTheMudokonWhereHeCanTalkToIt(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const NavGraph& nav = bot.Nav();
    const s32& cell = talking.mCell;
    const s32& mudNode = talking.mMudNode;
    const s32& dx = talking.mDx;
    const s32& abeNode = talking.mAbeNode;
    s32& altLine = talking.mAltLine;
    const bool& sameFloor = talking.mSameFloor;
    const bool& close = talking.mClose;
    s32& minHalf = talking.mMinHalf;
    s32& maxHalf = talking.mMaxHalf;
    const s32& side = talking.mSide;
    const bool& wrongSide = talking.mWrongSide;
    const bool& otherScreen = talking.mOtherScreen;
    std::vector<char>& got = talking.mGot;
    bool& fallerBy = talking.mFallerBy;
    bool& pastFaller = talking.mPastFaller;
    const bool& underFaller = talking.mUnderFaller;
    const bool& underSweep = talking.mUnderSweep;
    bool& byDoves = talking.mByDoves;
    const bool& inTunnel = talking.mInTunnel;
    bool& zOpen = talking.mZOpen;
    const bool& aoCell = talking.mAoCell;
    const bool& offDistance = talking.mOffDistance;

    if (!mRemote && ((!sameFloor && !pastFaller && !(aoCell && abeNode == mAoNode)) || offDistance || otherScreen || underSweep || (underFaller && mCloseIns < 6) || byDoves || inTunnel || zOpen))
    {
        mSweepMoves += underSweep ? 1 : 0;
        if (++mCloseIns > 12)
        {
            return TaskStep::Failed("can't get to the Mudokon");
        }
        // UXBs right by it: it would walk onto one coming over, so they are turned off first
        for (const UxbAt& uxb : bot.GetWorld().mUxbs)
        {
            const s32 mudX = mud->mLive ? mud->mLiveX : mud->CentreX();
            if (!uxb.mOff && mDisarms < 3 && uxb.mHalf == mud->mHalf && std::abs(uxb.mY - nav.Nodes()[mudNode].mY) <= 10 && std::abs(uxb.mX - mudX) <= 3 * cell)
            {
                mDisarms++;
                mCloseIns--;
                bot.Log("a UXB at " + std::to_string(uxb.mX) + " is right by the Mudokon: turning it off");
                mDisarm = std::make_unique<DisarmTask>(uxb.mX, uxb.mY, uxb.mHalf);
                return Next(bot, "");
            }
        }
        if (fallerBy && mCloseIns <= 3)
        {
            bot.Log("to Mudokon#" + std::to_string(mMud) + " by a thing that falls: same floor " + std::to_string(sameFloor) + ", past it " + std::to_string(pastFaller) + ", dx " + std::to_string(dx) + " of " +
                    std::to_string(minHalf * cell / 2) + ".." + std::to_string(maxHalf * cell / 2) + (wrongSide ? ", wrong side" : "") + (otherScreen ? ", other screen" : "") + (underFaller ? ", under it" : ""));
        }
        mGo = GoNearMud(nav, bot.GetWorld(), mudNode, minHalf, maxHalf, side, bot.SavesMudokons(), got.empty() ? nullptr : &got, fallerBy, altLine, !bot.IsAe() && mAoHalf != 0 && !close ? mAoNode : -1);
        mGo->SetPullGates(mPullGates);

        return Next(bot, "");
    }
    return std::nullopt;
}

} // namespace Bot
