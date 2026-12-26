#include "PullLever.hpp"
#include "RingBlast.hpp"
#include "../Drops.hpp"

namespace BotCore {

Facts PullLever::Changes() const
{
    Facts changes = mLever.mHidesHim ? Facts{CanVanish()} : Facts();
    if (mLever.mBroken)
    {
        return changes;
    }
    if (mLever.mSwitch > 1)
    {
        changes.push_back(SwitchIs(mLever.mSwitch, mLever.mValueAfterPull));
    }
    changes.insert(changes.end(), mLever.mFollow.begin(), mLever.mFollow.end());
    for (const u32 thing : mLever.mHangs)
    {
        changes.push_back(Changed(thing));
    }
    if (mLever.mGivesRing)
    {
        changes.push_back(HasRing());
    }
    if (mLever.mKind == Lever::Kind::eSpirit)
    {
        changes.push_back(Dead(mLever.mId));
    }
    std::transform(mLever.mLetsOut.begin(), mLever.mLetsOut.end(), std::back_inserter(changes), [](u32 hunter) { return Changed(hunter); });
    const Facts blown = mBlast ? RingBlast(0, mSetsGoing).Changes() : Facts();
    changes.insert(changes.end(), blown.begin(), blown.end());
    return changes;
}

Facts PullLever::ComesLater() const
{
    Facts later = mLever.mKind == Lever::Kind::eSpirit ? Facts{SwitchIs(mLever.mSwitch, 1)} : Facts();
    std::transform(mLever.mLetsOut.begin(), mLever.mLetsOut.end(), std::back_inserter(later), [](u32 hunter) { return Changed(hunter); });
    return later;
}

static const s32 kKennelAtMost = 1500; // search: turns a kennel may take to let out all it has

// It lets Slogs out at the Slig that pulls it, one after the other: it fires at where they come from until no more come
Line PullLever::ThenFire(Line pull, const View& view) const
{
    const Cell here = view.CellOf(mWho);
    pull.push_back(Step::Face(here >= 0 && mLever.mKennelX < view.Map().Nodes()[static_cast<std::size_t>(here)].mX));
    pull.push_back(Step::HoldUntil(Bot::Btn::eThrow, KennelsSpent(), kKennelAtMost));
    pull.push_back(Step::Until(SligOnFloorOf(mWho.mId, here)));
    return pull;
}

static const s32 kWaitsForThem = 20; // search: how long after the switch he chants, each a way of its own
static const s32 kWaitStep = 16;         // search: turns between those

Lines PullLever::ThenBlast(const Line& pull, const View& view) const
{
    Lines lines;
    const Line blast = RingBlast(0, mSetsGoing).Do(view)[0];
    for (s32 i = 0; i < kWaitsForThem; i++)
    {
        lines.push_back(pull);
        lines.back().push_back(Step::Hold(0, 1 + i * kWaitStep));
        lines.back().insert(lines.back().end(), blast.begin(), blast.end());
    }
    return lines;
}

// The pull opens the trap door he stands on or hangs over: it has done its work when he stands on the floor under it, and what is asked next is asked from there
bool PullLever::DropsHim(const View& view) const
{
    const Cell here = view.CellOf(mWho);
    const s32 at = here < 0 ? -1 : view.Map().Nodes()[static_cast<std::size_t>(here)].mTrapDoor;
    if (mWho.mKind != Who::Kind::eAbe || at < 0 || Drops::UnderDoor(view.Map(), mLever.mSwitch) < 0)
    {
        return false;
    }
    const Bot::NavFeature& door = view.Map().Input().mFeatures[static_cast<std::size_t>(at)];
    return door.mSwitch == mLever.mSwitch && !door.mCycles && mLever.mValueAfterPull == (door.mStartClosed ? 1 : 0);
}

// Face it from where he stands (the side the game lets him pull from), press the action key, and the switch has the value the lever sets
Lines PullLever::Do(const View& view) const
{
    Lines lines = Pull(view);
    // (a bell rung for the beast: it has done its work when the beast is there)
    const bool bell = mLever.mBell && !view.IsTrue(BeastCame());
    // (a lever or a Mudokon at one that sets a lift going: it has done its work when the lift has come to rest)
    const bool bySwitch = mLever.mKind == Lever::Kind::eLever || (mLever.mKind == Lever::Kind::eSinger && mLever.mSwitch > 1);
    const bool lift = bySwitch && view.SetsALiftGoing(mLever);
    for (Line& line : lines)
    {
        for (const Fact& other : mLever.mFollow)
        {
            line.push_back(Step::Until(other));
        }
        if (DropsHim(view))
        {
            line.push_back(Step::Until(Through(mLever.mId)));
        }
        if (bell)
        {
            line.push_back(Step::Until(BeastCame()));
        }
        if (lift)
        {
            line.push_back(Step::Until(LiftsRest(false)));
            line.push_back(Step::Until(LiftsRest()));
        }
    }
    if (mWho.mKind == Who::Kind::eSlig && mLever.mKennelX >= 0 && !lines.empty())
    {
        lines.insert(lines.begin(), ThenFire(lines[0], view));
    }
    return mBlast && !lines.empty() ? ThenBlast(lines[0], view) : lines;
}

Lines PullLever::Pull(const View& view) const
{
    const Fact pulled = SwitchIs(mLever.mSwitch, mLever.mValueAfterPull);
    const Cell here = view.CellOf(mWho);
    bool faceLeft = false;
    for (const Lever::Stand& stand : mLever.mStands)
    {
        if (stand.mCell == here)
        {
            faceLeft = stand.mFaceLeft;
        }
    }
    switch (mLever.mKind)
    {
        case Lever::Kind::eRope:
            return {{Step::Edge(mLever.mRide)}};
        case Lever::Kind::eSinger:
            return Sing(view, here, faceLeft);
        case Lever::Kind::eRing:
        case Lever::Kind::eWheel:
            return {{Step::HoldUntil(Bot::Btn::eUp, pulled)}};
        case Lever::Kind::eStone:
            return {{Step::Press(Bot::Btn::eUp), Step::Until(pulled)}};
        case Lever::Kind::eBells:
            return RingBells();
        case Lever::Kind::eSentry:
            return SayTheCode({}, Talk(mLever.mId, Talking::eGone));
        case Lever::Kind::eLock:
            return SayTheCode({Step::Until(Talk(mLever.mId, Talking::eWantsHello)), Step::Press(Bot::Btn::eSpeak1)}, pulled);
        // (the spirit takes its time and needs nobody: he stays for it, or is on his way as soon as the lock is broken)
        case Lever::Kind::eSpirit:
            return mLever.mBroken ? Lines{{Step::Until(CanVanish())}} : Lines{Slap(view, faceLeft)};
        case Lever::Kind::eLever:
            break;
    }
    return {{Step::Face(faceLeft), Step::Press(Bot::Btn::eAction), Step::Until(pulled)}};
}

// A hello face to face, its code said back, and it has done its part: the ring is his, its lever is pulled, or it has brought its lift and is gone.
// One that asks for nothing does it as he comes. While it says its code he need not stand where he said hello: the other ways go to another cell of
// its place on his floor meanwhile, at a run or by a roll (under what flies over the floor), and say the code back from there
Lines PullLever::Sing(const View& view, Cell here, bool faceLeft) const
{
    const Fact done = mLever.mGivesRing ? HasRing() : mLever.mSwitch > 1 ? SwitchIs(mLever.mSwitch, mLever.mValueAfterPull) : Talk(mLever.mId, Talking::eGone);
    if (mLever.mNotes.empty())
    {
        return {{Step::Until(done)}};
    }
    const Line hello = {Step::Face(faceLeft), Step::Until(Talk(mLever.mId, Talking::eWantsHello)), Step::Press(Bot::Btn::eSpeak1)};
    Lines lines = SayTheCode(hello, done);
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eRoll})
    {
        for (const Lever::Stand& stand : mLever.mStands)
        {
            if (here < 0 || stand.mCell == here || nodes[static_cast<std::size_t>(stand.mCell)].mLine != nodes[static_cast<std::size_t>(here)].mLine)
            {
                continue;
            }
            Line line = hello;
            line.push_back(Step::MoveTo(stand.mCell, gait));
            if (gait == Bot::Gait::eRoll)
            {
                line.push_back(Step::Press(Bot::Btn::eUp)); // (a roll ends crouched)
            }
            line.push_back(Step::Face(stand.mFaceLeft));
            lines.push_back(SayTheCode(line, done)[0]);
        }
    }
    return lines;
}

// With a Scrab about on the lock's floor he is off to the nearest floor it does not come to as soon as the lock is broken (-1: there is none, or no such floor)
Cell PullLever::AwayTo(const View& view) const
{
    const Cell here = view.CellOf(mWho);
    const bool slaps = mLever.mKind == Lever::Kind::eSpirit && !mLever.mBroken && here >= 0;
    const auto by = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return slaps && hunter.mCanBeTaken && !hunter.mEatsMeat && hunter.mCell >= 0 && view.StretchOf(hunter.mCell) == view.StretchOf(here); });
    const std::vector<Cell> floors = by == view.Hunters().end() ? std::vector<Cell>() : view.Rests(by->mCell, here, false, 1);
    return floors.empty() ? -1 : floors[0];
}

Line PullLever::Slap(const View& view, bool faceLeft) const
{
    Line line = {Step::Face(faceLeft), Step::HoldUntil(Bot::Btn::eSpeak5, Dead(mLever.mId))};
    const Cell away = AwayTo(view);
    if (away >= 0)
    {
        // (it throws him back a cell or so as it breaks)
        line.push_back(Step::Until(HeStands()));
        const Line up = WayLine(view.Map(), view.WayEdges(view.CellOf(mWho), away, true), Bot::Gait::eRun);
        line.insert(line.end(), up.begin(), up.end());
    }
    return line;
}

Cell PullLever::EndCell(const View& view, std::size_t) const
{
    const Cell away = AwayTo(view);
    return away >= 0 ? away : view.CellOf(mWho);
}

// Said back word for word once it has said its own
Lines PullLever::SayTheCode(Line line, const Fact& done) const
{
    line.push_back(Step::Until(Talk(mLever.mId, Talking::eWantsCode)));
    for (const u32 word : mLever.mNotes)
    {
        line.push_back(Step::Press(word));
    }
    line.push_back(Step::Until(done));
    return {line};
}

// Chant until he is in the bells. With their song known (the lever's need) the lock rings it by itself, hears no key, sets its switch at the
// last note and lets him go (ChimeLock::VUpdate, VUnPosses); without it no note counts (ChimeLock::DoNote). So no note is pressed: a key
// pressed after the song would move him
Lines PullLever::RingBells() const
{
    if (mLever.mNotes.empty())
    {
        return {}; // (the bells are made with their screen)
    }
    return {{Step::HoldUntil(Bot::Btn::eChant, InBells()), Step::Until(SwitchIs(mLever.mSwitch, mLever.mValueAfterPull)), Step::Until(InBells(false))}};
}

std::string PullLever::Text() const
{
    static const char* const kNames[] = {"Pull lever#", "Pull ring#", "Read stone#", "Ring bells#", "Say the code to #", "Open lock#", "Ride the lift to stop#", "Sing to #", "Turn wheel#", "Slap lock#"}; // (as Lever::Kind)
    return kNames[static_cast<std::size_t>(mLever.mKind)] + std::to_string(mLever.mId) + (mBlast ? " and blow up what goes" : "");
}

void PullLever::Find(const View& view, Offers& offers)
{
    for (const Lever& lever : view.Levers())
    {
        // (a broken lock has nothing to slap: only what it still gives him)
        if (lever.mBroken && (!lever.mHidesHim || view.IsTrue(CanVanish())))
        {
            continue;
        }
        // (not a lever that only sets its switch to what it is, nor a wheel that is on: pulled, it changes nothing)
        const bool isSet = (lever.mKind == Lever::Kind::eLever || lever.mKind == Lever::Kind::eWheel) && lever.mSwitch > 1 && view.IsTrue(SwitchIs(lever.mSwitch, lever.mValueAfterPull));
        std::vector<RingTarget> setsGoing;
        std::copy_if(view.RingTargets().begin(), view.RingTargets().end(), std::back_inserter(setsGoing), [&lever](const RingTarget& mine) { return std::find(lever.mHangs.begin(), lever.mHangs.end(), mine.mStopKey) != lever.mHangs.end(); });
        const bool blast = !setsGoing.empty() && view.IsTrue(HasRing()) && !lever.mStands.empty() && static_cast<u32>(view.ScreenOfCell(lever.mStands[0].mCell)) == setsGoing[0].mScreen;
        if (lever.mKind != Lever::Kind::eLock && !isSet)
        {
            offers.Add<PullLever>(Who::Abe(), lever, setsGoing, blast);
        }
        for (const Sligger& slig : view.Sligs())
        {
            // (it rides a lift as he does: Slig::OperateLift)
            if (slig.mDrivable && (lever.mKind == Lever::Kind::eLever || lever.mKind == Lever::Kind::eLock || lever.mKind == Lever::Kind::eRope))
            {
                offers.Add<PullLever>(Who::Slig(slig.mId), lever);
            }
        }
    }
}

} // namespace BotCore
