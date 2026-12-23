#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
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

namespace BotAe {

// AO: with one Scrab seen on a floor of several screens, the race along it decides: the go when the frames to the
// landing leave him ahead of the Scrab; the word to a Mudokon by the race's clock.
std::optional<TaskStep> ScrabWaryTask::FollowTheScrabAlongAFloorOfSeveralScreensByARace(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const std::vector<char>& hot = waiting.mHot;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    bool& moment = waiting.mMoment;
    const NavEdge& dropEdge = nav.Edges()[stint.mPath[0]];
    const bool& drops = waiting.mDrops;
    bool& chase = waiting.mChase;

    {
        const NavNode& landing = nav.Nodes()[dropEdge.mTo];
        const s32 far = FloorEnd(nav, landing, hot, nav.Nodes()[stint.mTarget].mX < landing.mX ? -1 : 1);
        const s32 near = FloorEnd(nav, landing, hot, nav.Nodes()[stint.mTarget].mX < landing.mX ? 1 : -1);
        const ScrabAt* seen = nullptr;
        s32 seenCount = 0;
        for (const ScrabAt& scrab : world.mScrabs)
        {
            if (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == landing.mHalf && std::abs(scrab.mY - landing.mY) <= 30)
            {
                seen = &scrab;
                seenCount++;
            }
        }
        s32 screenChanges = 0;
        for (const s32 edge : stint.mPath)
        {
            screenChanges += nav.CameraOf(nav.Nodes()[nav.Edges()[edge].mFrom].mX, nav.Nodes()[nav.Edges()[edge].mFrom].mY - 5) != nav.CameraOf(nav.Nodes()[nav.Edges()[edge].mTo].mX, nav.Nodes()[nav.Edges()[edge].mTo].mY - 5) ? 1 : 0;
        }
        if (drops && seenCount == 1 && UsesChase(screenChanges, stint.mFrames, true))
        {
            chase = true;
            // (the end of its beat it walks toward: as seen, else the end of its floor)
            s32 beatLo = 0;
            s32 beatHi = 0;
            const bool beatSeen = bot.ScrabBeat(seen->mId, beatLo, beatHi);
            const s32 wall = seen->mFacesLeft ? (beatSeen ? beatLo : std::min(far, near)) : (beatSeen ? beatHi : std::max(far, near));
            // (the frames from the go to the landing: the stint's first place, and the drop before it)
            s32 gap = 0;
            const bool runsRight = nav.Nodes()[stint.mTarget].mX > landing.mX;
            moment = RaceGo(seen->mX, seen->mFacesLeft, runsRight, Patrols(seen->mMotion), wall, landing.mX, stint.mAt.front().second + kRaceDrop, &gap);
            // (the word to a Mudokon that is to follow: by the race's clock, begun when the go is not more than kWordLead frames off)
            const s32 toGo = FramesToGo(seen->mX, seen->mFacesLeft, runsRight, Patrols(seen->mMotion), wall, landing.mX, stint.mAt.front().second + kRaceDrop, kWordLead);
            mWordNow = toGo >= 0;
            if (static_cast<s32>(abe.mFrame) - mChaseLoggedAt >= 100)
            {
                mChaseLoggedAt = static_cast<s32>(abe.mFrame);
                bot.Log("the race along the floor of several screens: the Scrab at " + std::to_string(seen->mX) + (seen->mFacesLeft ? " facing left" : " facing right") + (seen->mMotion != 0 ? " walking" : " standing") + ", " +
                        std::to_string(gap) + " px past the landing as he lands" + (moment ? ": go" : ": wait"));
            }
        }
    }
    return std::nullopt;
}

// Notes whether the race decides, and says so as the moment's note.
std::optional<TaskStep> ScrabWaryTask::NoteWhenTheRaceDecides(Waiting& waiting)
{
    std::string& momentNote = waiting.mMomentNote;
    bool& chase = waiting.mChase;

    mChaseDecides = chase;
    if (chase)
    {
        momentNote = " (the race along the floor)";
    }
    return std::nullopt;
}

} // namespace BotAe
