#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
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
#include "../../DomainHelpers.hpp"

#include "Ways.hpp"

namespace Bot {

// Electric walls that are off, across a floor a Slig of the map walks: on, they get it as it walks its beat. An
// action that waits for it, or (the Brewery's path 5) pulses the lever that flashes the wall.
void Domain::Builder::WaitForAnElectricWallToGetASligOfItsFloor(Ways& ways)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::map<s32, std::vector<u32>>& zapLines = mZapLines;

    {
        std::set<std::pair<u32, s32>> done;
        for (const NavFeature& wall : nav.Input().mFeatures)
        {
            if (wall.mKind != FeatureKind::eBarrier || !wall.mBeam || wall.mSwitch <= 1)
            {
                continue;
            }
            // (on already, and the Slig not got yet: the wait for it is what there is to do)
            const s32 shut = wall.mStartClosed ? 0 : 1;
            const s32 at = nav.NodeAt((wall.mX1 + wall.mX2) / 2, wall.mY2, wall.mHalf, 30);
            if (at < 0)
            {
                continue;
            }
            for (const Entity& slig : world.mEntities)
            {
                // (one the map puts there awake, and not a spawner's)
                const s32 home = slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 ? nav.NodeAt(slig.CentreX(), slig.mY2, slig.mHalf, 30) : -1;
                if (home < 0 || nav.Nodes()[home].mLine != nav.Nodes()[at].mLine)
                {
                    continue;
                }
                // (with the wall on already: only a Slig whose beat has been seen to go through where it stands.
                // One that stops short of it is not waited for. FeeCo's path 9, the wall of switch 50: twelve
                // waits of two thousand frames.)
                if (world.Switch(wall.mSwitch) == shut)
                {
                    bool through = false;
                    const s32 wx = (wall.mX1 + wall.mX2) / 2;
                    for (const SligAt& live : world.mSligs)
                    {
                        through = through || (slig.mLive && std::abs(live.mX - slig.mLiveX) <= 8 && std::abs(live.mY - slig.mLiveY) <= 8 && live.mBeatMax > live.mBeatMin && wx >= live.mBeatMin - 12 && wx <= live.mBeatMax + 12);
                    }
                    if (!through)
                    {
                        continue;
                    }
                }
                if (!done.insert({slig.mId, wall.mSwitch}).second)
                {
                    continue;
                }
                std::vector<u32>& line = zapLines[nav.Nodes()[at].mLine];
                Goap::AddOnce(line, slig.mId);
                DomainStep wait;
                wait.mKind = StepKind::eZapWait;
                wait.mEntity = slig.mId;
                add("ElectricWall sw" + std::to_string(wall.mSwitch) + " gets Slig#" + std::to_string(slig.mId), {{Key::Switch(wall.mSwitch), shut}, {Key::Mud(slig.mId), 0}}, {{Key::Mud(slig.mId), 2}}, 50, wait);
            }
        }
    }
}

} // namespace Bot
