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

#include "Stocking.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// The action to look at, and what it does.
std::optional<StockingVerdict> Bot::TakeTheStepOfTheStockUp(Replanning& re, Stocking& stocking)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const std::size_t& i = stocking.mI;

    stocking.mSt = &domain.mSteps[actions[i].mTag];
    return std::nullopt;
}

// A sack kept from giving by a rock in the air: thought again once it has come down or is gone.
std::optional<StockingVerdict> Bot::WaitForARockInTheAirToComeDown(Replanning& re, Stocking& stocking)
{
    const DomainStep& st = *stocking.mSt;

    // (a sack hopped into here, kept from giving by a rock in the air (Domain's RockSackThing offers no hop then):
    // thought again once it has come down or is gone. The Stock Yards' way back, path 4: the rock thrown down
    // for the sack was still falling as he set off for path 3 with none.)
    if (st.mKind == StepKind::eRocks && st.mOther == 2 && mWorld.mThrowablesOut > 0 && mWorld.mLooseRocks.empty())
    {
        mStockWaitOut = true;
    }
    return std::nullopt;
}

// A rock at rest, the sack's own or the one thrown down: picked up, up to what the sack gives at a time.
std::optional<StockingVerdict> Bot::PickUpTheRockThatCameToRest(Replanning& re, Stocking& stocking)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    const DomainStep& st = *stocking.mSt;

    // (and one come to rest, the sack's own or the one thrown down: picked up, up to what the sack gives at a
    // time. Its hop is not offered while one lies there, and he left path 4 with the sack's rock lying below.)
    if (st.mKind == StepKind::eRocks && st.mOther == 2 && mWorld.mThrowablesOut > 0 && !mWorld.mLooseRocks.empty())
    {
        const Entity* sack = mWorld.Find(st.mEntity);
        const s32 amount = sack && sack->mInputs[0] > 0 ? sack->mInputs[0] : 1;
        if (mWorld.mRocks < amount)
        {
            const std::vector<Goap::Fact> pick{{Key::kRocks, mWorld.mRocks + 1}};
            const Goap::Plan got = Goap::Planner::Find(domain.mStart, pick, actions);
            if (got.mFound && !got.mSteps.empty())
            {
                best = got;
                bestGoal = "Stock up on rocks before leaving";
                bestGoalId = GoalId{GoalKind::eStockUp, 0};
                bestFacts = pick;
                return StockingVerdict::eStopStockingUp;
            }
        }
    }
    return std::nullopt;
}

// Only the actions that give rocks or grenades are looked at.
std::optional<StockingVerdict> Bot::SkipAnActionThatStocksUpNothing(Replanning& re, Stocking& stocking)
{
    const DomainStep& st = *stocking.mSt;

    if (st.mKind != StepKind::eRocks || st.mOther == 2)
    {
        return StockingVerdict::eSkipThisStep;
    }
    return std::nullopt;
}

// How many the step gives.
std::optional<StockingVerdict> Bot::CountWhatTheStepGives(Replanning& re, Stocking& stocking)
{
    std::vector<Goap::Action>& actions = re.mActions;
    const std::size_t& i = stocking.mI;

    stocking.mGives = 0;
    s32& gives = stocking.mGives;
    for (const Goap::Fact& f : actions[i].mEffects)
    {
        gives = f.mKey == Key::kRocks ? f.mValue : gives;
    }
    return std::nullopt;
}

// Whether the sack is a boom machine or a plain sack of rocks.
std::optional<StockingVerdict> Bot::FindWhatKindOfSackItIs(Replanning& re, Stocking& stocking)
{
    const DomainStep& st = *stocking.mSt;

    stocking.mMachine = false;
    bool& machine = stocking.mMachine;
    stocking.mPlainRocks = false;
    bool& plainRocks = stocking.mPlainRocks;
    for (std::size_t k = 0; k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
    {
        const bool it = mWorld.mEntities[k].mId == st.mEntity;
        machine = machine || (it && static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
        plainRocks = plainRocks || (it && static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType == ReliveTypes::eRockSack);
    }
    return std::nullopt;
}

// Whether the step is a hop into a sack.
std::optional<StockingVerdict> Bot::NoteWhetherTheStepHopsIntoASack(Replanning& re, Stocking& stocking)
{
    const DomainStep& st = *stocking.mSt;

    stocking.mHopSack = st.mOther == 1;
    return std::nullopt;
}

// He has enough already: grenades in hand and not too few, or the sack's rocks.
std::optional<StockingVerdict> Bot::SkipWhenHeHasEnoughAlready(Replanning& re, Stocking& stocking)
{
    s32& gives = stocking.mGives;
    bool& machine = stocking.mMachine;
    const bool& hopSack = stocking.mHopSack;

    // (AO: and with fewer grenades than kFewGrenades, where the boom machine gives more: the ones left spent
    // first where the plan has a use for them, for it gives only to one who has none (BoomMachine::VUpdate).
    // Zulag 3's Door #3, path 7: come in with three, the Slig asleep by the boom machine and the orb of 3000
    // took two, and he left for Door #2, path 5, with one. It went on the moving bomb #1008, and #1006 was
    // timed past instead, onto the floor of the Slig asleep at 1364 with no grenade for it: it woke, the way
    // on was shut, and the way back past #1006 killed him 800 times. "When both mines are gone, continue")
    const bool few = machine && mWorld.mRocks > 0 && mWorld.mRocks < kFewGrenades && gives > mWorld.mRocks;
    if ((!hopSack && mWorld.mRocks > 0 && !few) || (hopSack && mWorld.mRocks >= std::max(1, gives)))
    {
        return StockingVerdict::eSkipThisStep;
    }
    return std::nullopt;
}

// What the stock-up is to make true; the way out spends first what it needs, and a rock in hand is thrown down first.
std::optional<StockingVerdict> Bot::WorkOutWhatToStockUpFor(Replanning& re, Stocking& stocking)
{
    Leaving& leaving = *stocking.mLeaving;
    std::vector<Goap::Action>& actions = re.mActions;
    const Goap::Plan& plan = *leaving.mPlan;
    const std::size_t& i = stocking.mI;
    s32& gives = stocking.mGives;
    const bool& hopSack = stocking.mHopSack;

    stocking.mWant = actions[i].mEffects;
    std::vector<Goap::Fact>& want = stocking.mWant;
    stocking.mThrowDown = false;
    bool& throwDown = stocking.mThrowDown;
    if (hopSack)
    {
        // (what the way out spends first: stocked up after that. Stocked up first, the flying mines on the way
        // took them all, and he left with none)
        bool spends = false;
        for (const s32 a : plan.mSteps)
        {
            spends = spends || actions[static_cast<std::size_t>(a)].mSpend.mKey == Key::kRocks;
        }
        if (spends)
        {
            return StockingVerdict::eSkipThisStep;
        }
        // (none in hand and none out: the sack. One lying: picked up. One in the air: it comes to rest first.
        // Some in hand and none out: one thrown down for it to give again, which is no good unless it is lost.)
        const s32 lying = static_cast<s32>(mWorld.mLooseRocks.size());
        if (mWorld.mRocks == 0 && mWorld.mThrowablesOut == 0)
        {
            if (mSackHops >= kStockHops)
            {
                return StockingVerdict::eSkipThisStep;
            }
            want = {{Key::kRocks, gives}};
        }
        else if (lying > 0)
        {
            want = {{Key::kRocks, mWorld.mRocks + 1}};
        }
        else if (mWorld.mThrowablesOut > 0)
        {
            // (thought again once it is gone: the last flying mine's rock of the Stock Yards' way back, path 4,
            // was still in the air as he set off for path 3 with one)
            mStockWaitOut = true;
            return StockingVerdict::eSkipThisStep;
        }
        else
        {
            if (mStockRounds >= kStockRounds)
            {
                return StockingVerdict::eSkipThisStep;
            }
            mStockRounds++;
            want = {{Key::kRocks, mWorld.mRocks - 1}};
            throwDown = true;
        }
    }
    return std::nullopt;
}

// When a rock is thrown down first: the actions that spend a rock are left out, except for that one.
std::optional<StockingVerdict> Bot::LeaveOutTheActionsThatSpendARockWhenOneIsThrownDown(Replanning& re, Stocking& stocking)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const DomainStep& st = *stocking.mSt;
    bool& throwDown = stocking.mThrowDown;

    // (the one thrown down off the floor's end for this sack, not spent on whatever else takes a rock: the Stock
    // Yards' way back, path 4, it went at the mine by the alarm's flying mine, which killed him)
    std::vector<Goap::Action>& only = stocking.mOnly;
    if (throwDown)
    {
        only = actions;
        for (Goap::Action& a : only)
        {
            const DomainStep& other = domain.mSteps[a.mTag];
            if (a.mSpend.mKey == Key::kRocks && !(other.mKind == StepKind::eRocks && other.mOther == 2 && other.mEdge == st.mEdge))
            {
                a.mSpend = Goap::Fact{};
            }
        }
    }
    return std::nullopt;
}

// Looks for the plan that stocks up.
std::optional<StockingVerdict> Bot::FindThePlanToStockUp(Replanning& re, Stocking& stocking)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    bool& machine = stocking.mMachine;
    bool& plainRocks = stocking.mPlainRocks;
    const bool& hopSack = stocking.mHopSack;
    std::vector<Goap::Fact>& want = stocking.mWant;
    bool& throwDown = stocking.mThrowDown;
    std::vector<Goap::Action>& only = stocking.mOnly;

    stocking.mStock = machine || hopSack || plainRocks ? Goap::Planner::Find(domain.mStart, want, throwDown ? only : actions) : Goap::Plan{};
    return std::nullopt;
}

// A rock lying where it cannot be got to: the sack again, not nothing.
std::optional<StockingVerdict> Bot::HopIntoTheSackAgainWhereTheRockLiesOutOfReach(Replanning& re, Stocking& stocking)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    s32& gives = stocking.mGives;
    const bool& hopSack = stocking.mHopSack;
    std::vector<Goap::Fact>& want = stocking.mWant;
    Goap::Plan& stock = stocking.mStock;

    // (one lying where it can't be got to, the one thrown down for the sack: the sack again, not nothing. The
    // Stock Yards' way back, path 4: it fell past the floor below, and he left for path 3 with none)
    if (hopSack && !stock.mFound && mWorld.mRocks == 0 && mSackHops < kStockHops)
    {
        want = {{Key::kRocks, gives}};
        stock = Goap::Planner::Find(domain.mStart, want, actions);
    }
    return std::nullopt;
}

// AO: a boom machine or plain sack, which is only a hedge, is not gone for if its way crosses the floor of a Slig
// that is awake.
std::optional<StockingVerdict> Bot::SkipAStockUpWhoseWayCrossesTheFloorOfAnAwakeSlig(Replanning& re, Stocking& stocking)
{
    Leaving& leaving = *stocking.mLeaving;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const s32& pathKey = leaving.mPathKey;
    const DomainStep& st = *stocking.mSt;
    const bool& hopSack = stocking.mHopSack;
    Goap::Plan& stock = stocking.mStock;

    // (AO: a boom machine or plain sack, which is only a hedge, not one whose way crosses the floor of a Slig
    // that is awake: done without. The Rupture Farms return's path 16, come in at 6759,214 with its way out to
    // path 18 right there: the way to the boom machine of RockSack#10004 went down onto the floor of the Slig
    // walking its beat at 6509,314, which woke and kept him from that way out for good, 492 deaths and stuck.)
    if (!hopSack && stock.mFound && mKnow)
    {
        const NavGraph& nav = mKnow->mNav;
        // (and the ones whose camera is not loaded yet, where they start)
        const std::vector<SligAt> threats = mWorld.Threats();
        const SligAt* past = nullptr;
        for (const s32 a : stock.mSteps)
        {
            const DomainStep& step = domain.mSteps[actions[static_cast<std::size_t>(a)].mTag];
            if (step.mKind != StepKind::eCross || step.mEdge < 0)
            {
                continue;
            }
            const NavEdge& edge = nav.Edges()[step.mEdge];
            for (const s32 n : {edge.mFrom, edge.mTo})
            {
                const NavNode& at = nav.Nodes()[n];
                for (const SligAt& slig : threats)
                {
                    const bool beat = slig.mBeatMax > slig.mBeatMin;
                    const bool onBeat = beat ? at.mX >= slig.mBeatMin - 100 && at.mX <= slig.mBeatMax + 100 : std::abs(at.mX - slig.mX) <= 400;
                    if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == at.mHalf && std::abs(slig.mY - at.mY) <= 30 && onBeat)
                    {
                        past = past ? past : &slig;
                    }
                }
            }
        }
        if (past)
        {
            if (mStockPastSligs.insert({pathKey, st.mEntity}).second)
            {
                Log("not stocking up from #" + std::to_string(st.mEntity) + ": its way crosses the floor of the Slig awake at " + std::to_string(past->mX) + "," + std::to_string(past->mY));
            }
            return StockingVerdict::eSkipThisStep;
        }
    }
    return std::nullopt;
}

// AO: nor one whose way is a run from a Slog it wakes.
std::optional<StockingVerdict> Bot::SkipAStockUpWhoseWayRunsFromASlog(Replanning& re, Stocking& stocking)
{
    Leaving& leaving = *stocking.mLeaving;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const s32& pathKey = leaving.mPathKey;
    const DomainStep& st = *stocking.mSt;
    const bool& hopSack = stocking.mHopSack;
    Goap::Plan& stock = stocking.mStock;

    // (AO: nor one whose way is a run from a Slog it wakes (Domain's ZoneSlogRunIns): a hedge is not worth a way in that
    // is one way. The Rupture Farms return's path 15 with no grenade: the boom machine of RockSack#17013 was gone for by the
    // run to the ledge of 6509,214, its Slig spent with the Sligs of 5560 alive, and he was shut in there, stuck.)
    if (!hopSack && stock.mFound && Domain::PlanRunsFromSlog(domain, actions, stock))
    {
        if (mStockPastSligs.insert({pathKey, st.mEntity}).second)
        {
            Log("not stocking up from #" + std::to_string(st.mEntity) + ": its way runs from a Slog it wakes");
        }
        return StockingVerdict::eSkipThisStep;
    }
    return std::nullopt;
}

// AO: nor a plain sack of rocks whose way goes on foot over the screen of a Slig in the background that shoots into
// the foreground.
std::optional<StockingVerdict> Bot::SkipARockSackWhoseWayGoesOverTheScreenOfABackgroundSlig(Replanning& re, Stocking& stocking)
{
    Leaving& leaving = *stocking.mLeaving;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const s32& pathKey = leaving.mPathKey;
    const DomainStep& st = *stocking.mSt;
    bool& machine = stocking.mMachine;
    bool& plainRocks = stocking.mPlainRocks;
    Goap::Plan& stock = stocking.mStock;

    // (AO: nor a plain sack of rocks whose way goes on foot over the screen of a Slig in the background that
    // shoots into the foreground (Domain::ZShotScreen), from off it: there and back again past it for a hedge.
    // Scrabania's path 6, the UXB of 2539 off and the beast ready at 2313 for path 7: sent back over the
    // screen of the two Sligs at 1690 to the sack of 4511,797, he hopped in, had the lift away from 1757, saw no
    // way out to path 7 and went back to path 4, stuck going to and fro. The guide takes no rock there.)
    if (plainRocks && !machine && stock.mFound && mKnow && !mAbe.mRiding && AbeNode() >= 0 && !Domain::ZShotScreen(mKnow->mNav, mWorld, AbeNode()))
    {
        const NavGraph& nav = mKnow->mNav;
        s32 at = AbeNode();
        s32 shotAt = -1;
        for (const s32 a : stock.mSteps)
        {
            const DomainStep& step = domain.mSteps[actions[static_cast<std::size_t>(a)].mTag];
            if (step.mKind != StepKind::eCross || step.mEdge < 0)
            {
                continue;
            }
            const NavEdge& edge = nav.Edges()[step.mEdge];
            std::vector<s32> way;
            if (at >= 0 && shotAt < 0 && nav.FindPath(at, edge.mFrom, EdgeCostFn(), way))
            {
                for (const s32 w : way)
                {
                    const s32 n = nav.Edges()[w].mTo;
                    shotAt = shotAt < 0 && !nav.Nodes()[n].mRide && Domain::ZShotScreen(nav, mWorld, n) ? n : shotAt;
                }
            }
            at = edge.mTo;
        }
        if (shotAt >= 0)
        {
            if (mStockPastSligs.insert({pathKey, st.mEntity}).second)
            {
                Log("not stocking up from #" + std::to_string(st.mEntity) + ": its way goes on foot over the screen of the Slig in the background at " +
                    std::to_string(nav.Nodes()[shotAt].mX) + "," + std::to_string(nav.Nodes()[shotAt].mY));
            }
            return StockingVerdict::eSkipThisStep;
        }
    }
    return std::nullopt;
}

// The stock-up is the plan: grenades before leaving, or rocks.
std::optional<StockingVerdict> Bot::TakeTheStockUpAsThePlan(Replanning& re, Stocking& stocking)
{
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    bool& machine = stocking.mMachine;
    std::vector<Goap::Fact>& want = stocking.mWant;
    Goap::Plan& stock = stocking.mStock;

    if (stock.mFound && !stock.mSteps.empty())
    {
        best = stock;
        bestGoal = machine ? "Stock up on grenades before leaving" : "Stock up on rocks before leaving";
        bestGoalId = GoalId{GoalKind::eStockUp, 0};
        bestFacts = want;
        return StockingVerdict::eStopStockingUp;
    }
    return std::nullopt;
}

} // namespace BotAe
