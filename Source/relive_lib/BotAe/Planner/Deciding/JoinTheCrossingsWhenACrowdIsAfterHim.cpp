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
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AE, in every profile (the power and the Slig's sight are the game's): the power held or on, and the action is one that wants him unseen
bool Bot::UnseenRunWanted(const Goap::Action& first) const
{
    return mIsAe && (mWorld.mInvisible || mWorld.mInvisCharge) && std::find(first.mPre.begin(), first.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != first.mPre.end();
}

// With a crowd after him (three Fleeches, Paramites on the hunt) or a run of crossings that want him unseen: every
// crossing that follows is gone in the same go (fills doing).
std::optional<bool> Bot::JoinTheCrossingsWhenACrowdIsAfterHim(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    const Goap::Action& first = *re.mFirst;

    // And with a crowd after him (three Fleeches or more, or Paramites on the hunt) every crossing that follows is
    // gone in the same go, whatever kind: a stop to think at the end of each is where they have him (the Mudomo
    // trial: 120 frames lost that way over its first three screens)
    re.mDoing = &first;
    const Goap::Action*& doing = re.mDoing;
    // (not a crossing that is timed against a Scrab, nor with one loose: those are waited at)
    bool scrabs = false;
    for (const ScrabAt& scrab : mWorld.mScrabs)
    {
        scrabs = scrabs || !scrab.mPossessed;
    }
    mUnseenMerged = false;
    if (mTask && domain.mSteps[first.mTag].mKind == StepKind::eCross && domain.mSteps[first.mTag].mOther == 0 && !scrabs)
    {
        s32 fleeches = 0;
        bool hunted = false;
        for (const RockAt& f : mWorld.mFleechesAwake)
        {
            fleeches += f.mChasing && f.mHalf == mAbe.mHalfScale && std::abs(f.mX - mAbe.mX) < 600 && std::abs(f.mY - mAbe.mY) < 250 && !Domain::ParamiteWall(mKnow->mNav, f.mX, mAbe.mX, mAbe.mY, mAbe.mHalfScale) ? 1 : 0;
        }
        for (const ParamiteAt& p : mWorld.mParamites)
        {
            hunted = hunted || (!p.mPossessed && p.mBrain == 2 && p.mHalf == mAbe.mHalfScale);
        }
        // (AE: and a run of crossings that want him unseen, with the power held or on: all of them in the
        // one go, with no stop to think at the end of each. The power of a tomb's lock is short: FeeCo's path 3, the lock
        // of 1087,1880 gives 95 frames and the 140 of the fade; chanted for at 1912,1940 (off the orb's screen), walked to
        // the edge, stopped, walked off, stopped, and there were 143 left at 1787,2020 for the run under the Sligs to the
        // electric wall at 912: too few, back to the lock, for good. The walkthrough's "chant to become invisible and
        // start running left. Quickly roll under ...")
        const auto wantsUnseen = [](const Goap::Action& a)
        {
            return std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end();
        };
        const bool unseenRun = UnseenRunWanted(first);
        if (fleeches >= 3 || hunted || RecentlyChased() || unseenRun)
        {
            const NavGraph& nav = mKnow->mNav;
            s32 to = nav.Edges()[domain.mSteps[first.mTag].mEdge].mTo;
            s32 merged = 0;
            bool outOfSight = false;
            for (std::size_t i = 1; i < best.mSteps.size(); i++)
            {
                const DomainStep& next = domain.mSteps[actions[best.mSteps[i]].mTag];
                if (next.mKind == StepKind::eLogic)
                {
                    continue;
                }
                // (that run: crossings on foot that want him unseen, and the one on foot after them that takes him out of
                // sight, on up off the floor as the power fades: FeeCo's path 3, out of the roll under the fence at 887,2020
                // the hoist up at 837 to the ledge of 1960, the walkthrough's "jump up the small platforms as your
                // invisibility fades". Stopped to think at 837 with the power gone, the Slig of 1037 shot him there.)
                if (unseenRun && !(fleeches >= 3 || hunted || RecentlyChased()))
                {
                    if (next.mKind != StepKind::eCross || next.mOther != 0 || outOfSight)
                    {
                        break;
                    }
                    outOfSight = !wantsUnseen(actions[best.mSteps[i]]);
                }
                // (a thing to use or the way out at the end of them: that step itself, which goes there by the
                // same way and does not stop where the last crossing ends)
                if ((next.mKind == StepKind::eUse || next.mKind == StepKind::eExit) && doing == &first)
                {
                    doing = &actions[best.mSteps[i]];
                    break;
                }
                if (next.mKind != StepKind::eCross || next.mOther != 0)
                {
                    break;
                }
                // (AE: not on into a crossing that wants him unseen: that one is a step of its own, to be
                // thought about with the power as it is by then. The Mudomo vault's path 12: from the Fleeches of 1500
                // straight on to the way out, past the lock of 612,1160 that gives the power again, the power used on
                // the Fleeches ran out before the cornered Paramites above)
                const std::vector<Goap::Fact>& nextPre = actions[best.mSteps[i]].mPre;
                if (mIsAe && !unseenRun && std::find(nextPre.begin(), nextPre.end(), Goap::Fact{Key::kInvisNow, 1}) != nextPre.end())
                {
                    break;
                }
                to = nav.Edges()[next.mEdge].mTo;
                merged++;
            }
            if (doing != &first)
            {
                Log("a crowd after him: straight on to " + doing->mName);
                mTask = MakeTask(domain, *doing);
            }
            else if (merged > 0)
            {
                mUnseenMerged = unseenRun;
                to = PastRunningDrills(to, nav.Nodes()[nav.Edges()[domain.mSteps[first.mTag].mEdge].mFrom].mX);
                Log("a crowd after him: the next " + std::to_string(merged + 1) + " crossings in one go, to " + std::to_string(nav.Nodes()[to].mX) + "," + std::to_string(nav.Nodes()[to].mY));
                to = PastScreenGap(to, true);
                mTask = std::make_unique<GoToTask>(first.mName, [to](s32 node)
                                                   { return node == to; });
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
