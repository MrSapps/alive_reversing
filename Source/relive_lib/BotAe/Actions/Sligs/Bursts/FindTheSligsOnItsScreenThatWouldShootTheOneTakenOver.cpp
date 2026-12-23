#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"

#include "OneSlig.hpp"

namespace BotAe {

// The other Sligs of its floor and screen: whether it is alone, which of them spare a Slig taken over (they do not
// shoot it), which are on a floor under it; a guess costs more.
std::optional<OneSligVerdict> Domain::Builder::FindTheSligsOnItsScreenThatWouldShootTheOneTakenOver(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const s32& cam = one.mCam;

    // (AO, saving them: not one that doesn't fire at a Slig taken over, shoot_possessed_sligs off with a shoot-on-sight delay:
    // seeing it, it turns or walks on (Slig::RespondToEnemyOrPatrol), and is shot by it as one alone's floor mates are. The
    // Rupture Farms return's path 15, the Sligs of 7597 and 7696 with #13011 between them: "chant to possess a Slig. WHAT'S
    // THIS?! The other Slig didn't kill him! Okay - yell look out and waste the other Slig". As a pair (the other to shoot the
    // one taken over) it was refused for the Mudokon in the line of that shot, and nothing took either over.)
    // (and only one seen facing away from it: the chant panics it (Slig::Brain_Idle, kEventAbeOhm), and one panicking
    // shoots whatever is taken over that it faces on its floor, spared or not (Brain_PanicRunning). RuptureFarms' path 16,
    // the pair of 7011 and 7012 by Mudokon#7006: the one taken over was shot before it fired, four times over, and the
    // Mudokon with it.)
    // (the map's facing for one not seen only with him on its screen or one next to it, corners too: from further off they
    // may face anywhere by the time he is there. RuptureFarms' path 16, the pair of 7011 and 7012 by #7006 planned so from
    // 2438,314, four screens off: #10011 went first, and the lever's door it needed was shut for good, 8 rescued down to 4.
    // The Rupture Farms return's path 15: the pair by #13011 is planned for from 8507,313, the screen over and to the right.)
    s32 abeCamX = -1000;
    s32 abeCamY = -1000;
    if (mAbeNode >= 0 && nav.Input().mCamW > 0 && nav.Input().mCamH > 0)
    {
        abeCamX = nav.Nodes()[mAbeNode].mX / nav.Input().mCamW;
        abeCamY = (nav.Nodes()[mAbeNode].mY - 5) / nav.Input().mCamH;
    }
    const bool abeNear = nav.Input().mCamW > 0 && nav.Input().mCamH > 0 &&
                         std::abs(sx / nav.Input().mCamW - abeCamX) <= 1 && std::abs((sy - 5) / nav.Input().mCamH - abeCamY) <= 1;
    const bool farGuess = world.mFarGuess;
    bool& farGuessed = d.mFarGuessed;
    one.mSpares = [&nav, &world, sx, abeNear, farGuess, &farGuessed](const Entity& other)
    {
        if (nav.Input().mIsAe || !nav.Input().mSaves || other.mInputs[kSligShootsPossessed] != 0 || other.mInputs[3] <= 0)
        {
            return false;
        }
        for (const SligAt& at : world.mSligs)
        {
            if (at.mId == other.mId && !at.mPossessed)
            {
                return at.mX != sx && at.mFacingLeft == (at.mX < sx);
            }
        }
        // (not seen: as the map has it face, for a plan from off its screen; looked at again there. The Rupture Farms
        // return's path 15: the pair of 7597 and 7696 by #13011, under the trap door of 7631, refused as a pair from the
        // floor above, so neither Mudokon under it could be had from the way in, and he never went down there.)
        // (from further off: only when planned as a guess, World::mFarGuess; said so in the domain, for the bot to ask for that)
        const bool mapSpares = !other.mLive && other.CentreX() != sx && (other.mOp == 1) == (other.CentreX() < sx);
        farGuessed = farGuessed || (mapSpares && !abeNear);
        return (abeNear || farGuess) && mapSpares;
    };
    const SparesFn& spares = one.mSpares;
    one.mAlone = true;
    bool& alone = one.mAlone;
    // (one not seen that spares it as the map has it face: a guess, so the take-over costs more than any other way there. The
    // facing is right as the plan is made only: RuptureFarms' path 16, the pair of 7011 and 7012 by #7006, planned so from
    // off their screen in place of the drop of #7011 through the trap door, and #10011 went first: 8 rescued of 10 down to 4.)
    bool guessed = false;
    // (AO, saving them: one on a ledge whose screen's other Slig, awake, walks the floor under it, off its level: that one
    // can't shoot it up there, but shoots it when it comes down onto that floor, and Abe as he chants from it. Taken over
    // with that one dead first, not refused as one of a pair. The Rupture Farms return's path 16, Slig#9018 on the ledge of
    // 695 over Slig#9010's floor of 797: "When he is gone and the Slig next to you has his back turned, drop down. Now you can
    // chant to take over the Slig up top. Have him drop down then drop down again until he is on the floor with two other
    // Sligs". Refused as the second of a pair, nothing had #9018 nor the two asleep two floors down. Only for one that would
    // be refused, below: a pair is taken over as before.)
    std::vector<Goap::Fact>& offFloorMates = one.mOffFloorMates;
    one.mOnlyOffFloor = true;
    bool& onlyOffFloor = one.mOnlyOffFloor;
    for (const Entity& other : world.mEntities)
    {
        const bool same = other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf && !d.mStart.Has({Key::Mud(other.mId), 2}) &&
                          nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam;
        const bool spared = same && spares(other);
        const s32 oy = other.mLive ? other.mLiveY : other.mY2;
        if (same && !spared && !nav.Input().mIsAe && mSaves && oy - sy > 40 && oy - sy <= 200 && other.mState != 1 && !d.mStart.Has({Key::Mud(other.mId), 2}))
        {
            offFloorMates.push_back({Key::Mud(other.mId), 2});
        }
        else if (same && !spared)
        {
            onlyOffFloor = false;
        }
        alone = alone && !(same && !spared);
        bool seen = false;
        for (const SligAt& at : world.mSligs)
        {
            seen = seen || at.mId == other.mId;
        }
        guessed = guessed || (spared && !seen);
    }
    // (and so every way of taking it over that only its being alone allows, burst and all, costs more: a guess. RuptureFarms'
    // path 16, Slig#10009 burst from 3362,1174 for #10011 went before #7006, and the lever's door after it was shut for good.)
    one.mGuessCost.Arm(d.mActions, d.mActions.size(), guessed);
    return std::nullopt;
}

} // namespace BotAe
