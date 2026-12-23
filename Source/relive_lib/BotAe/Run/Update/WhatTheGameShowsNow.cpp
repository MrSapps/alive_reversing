#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Sligs/Hide.hpp"
#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../BotHelpers.hpp"
#include "../../World/NavGraphHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "UpdateNotes.hpp"

namespace BotAe {

// Which game it is, what the path knows, and what the world looks like now.
void Bot::LookAtTheGame(BaseMap& map)
{
    mIsAe = GetGameType() == GameType::eAe;
    EnsureKnowledge(map);
    mWorld.mOpenGatesPen = mIsAe && SavesMudokons() && (mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) || mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery_Ender));
    GameView::ReadWorld(map, mWorld);
}

// Note, for each Slig, which way it has been seen to turn.
void Bot::NoteWhichWayEachSligTurns()
{
    for (SligAt& slig : mWorld.mSligs)
    {
        if (slig.mId == 0)
        {
            continue;
        }
        s32& bits = mSligsTurn[{mAbe.mLevel * 1000 + mAbe.mPath, slig.mId}];
        NoteSligTurn(bits, slig);
    }
}

// The brewery's first Zulag has been tried for too many frames: give it up (the frame is over).
bool Bot::GiveUpZulagOneWhenItTakesTooLong(BaseMap& map)
{
    if (ZulagOneTrying() && ZulagOneSpent(mZulagOneTries, ++mZulagOneFrames) && GiveUpZulagOne(map, std::to_string(mZulagOneFrames) + " frames"))
    {
        return true;
    }

    return false;
}

} // namespace BotAe
