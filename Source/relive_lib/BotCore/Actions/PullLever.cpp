#include "PullLever.hpp"

namespace BotCore {

Facts PullLever::Changes() const
{
    Facts changes;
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
    return changes;
}

// Face it from where he stands (the side the game lets him pull from), press the action key, and the switch has the value the lever sets
Lines PullLever::Do(const View& view) const
{
    Lines lines = Pull(view);
    for (const Fact& other : lines.empty() ? Facts() : mLever.mFollow)
    {
        lines.front().push_back(Step::Until(other));
    }
    // (a bell rung for the beast: it has done its work when the beast is there)
    if (mLever.mBell && !view.IsTrue(BeastCame()) && !lines.empty())
    {
        lines.front().push_back(Step::Until(BeastCame()));
    }
    // (a lever or a Mudokon at one that sets a lift going: it has done its work when the lift has come to rest)
    const bool bySwitch = mLever.mKind == Lever::Kind::eLever || (mLever.mKind == Lever::Kind::eSinger && mLever.mSwitch > 1);
    if (bySwitch && view.SetsALiftGoing(mLever) && !lines.empty())
    {
        lines.front().push_back(Step::Until(LiftsRest(false)));
        lines.front().push_back(Step::Until(LiftsRest()));
    }
    return lines;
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
            return Sing(faceLeft);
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
        case Lever::Kind::eLever:
            break;
    }
    return {{Step::Face(faceLeft), Step::Press(Bot::Btn::eAction), Step::Until(pulled)}};
}

// A hello face to face, its code said back, and it has done its part: the ring is his, its lever is pulled, or it has brought its lift and is gone.
// One that asks for nothing does it as he comes
Lines PullLever::Sing(bool faceLeft) const
{
    const Fact done = mLever.mGivesRing ? HasRing() : mLever.mSwitch > 1 ? SwitchIs(mLever.mSwitch, mLever.mValueAfterPull) : Talk(mLever.mId, Talking::eGone);
    if (mLever.mNotes.empty())
    {
        return {{Step::Until(done)}};
    }
    return SayTheCode({Step::Face(faceLeft), Step::Until(Talk(mLever.mId, Talking::eWantsHello)), Step::Press(Bot::Btn::eSpeak1)}, done);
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

static const s32 kNoteHeld = 20;  // search: a press is one note however long it is; two of them wait their turn at most (ChimeLock::UpdateBall)
static const s32 kBetweenTwo = 5; // search: the key is let go, or two of the same are one

// Chant until he is in the bells, ring their song, and chant himself out again
Lines PullLever::RingBells() const
{
    if (mLever.mNotes.empty())
    {
        return {}; // (the bells are made with their screen)
    }
    Line line = {Step::HoldUntil(Bot::Btn::eChant, InBells())};
    for (const u32 note : mLever.mNotes)
    {
        line.push_back(Step::Hold(note, kNoteHeld));
        line.push_back(Step::Hold(0, kBetweenTwo));
    }
    line.push_back(Step::Until(SwitchIs(mLever.mSwitch, mLever.mValueAfterPull)));
    line.push_back(Step::HoldUntil(Bot::Btn::eChant, InBells(false)));
    return {line};
}

std::string PullLever::Text() const
{
    static const char* const kNames[] = {"Pull lever#", "Pull ring#", "Read stone#", "Ring bells#", "Say the code to #", "Open lock#", "Ride the lift to stop#", "Sing to #", "Turn wheel#"}; // (as Lever::Kind)
    return kNames[static_cast<std::size_t>(mLever.mKind)] + std::to_string(mLever.mId);
}

void PullLever::Find(const View& view, Offers& offers)
{
    for (const Lever& lever : view.Levers())
    {
        // (not a lever that only sets its switch to what it is, nor a wheel that is on: pulled, it changes nothing)
        const bool isSet = (lever.mKind == Lever::Kind::eLever || lever.mKind == Lever::Kind::eWheel) && lever.mSwitch > 1 && view.IsTrue(SwitchIs(lever.mSwitch, lever.mValueAfterPull));
        if (lever.mKind != Lever::Kind::eLock && !isSet)
        {
            offers.Add<PullLever>(Who::Abe(), lever);
        }
        for (const Sligger& slig : view.Sligs())
        {
            if (slig.mDrivable && (lever.mKind == Lever::Kind::eLever || lever.mKind == Lever::Kind::eLock))
            {
                offers.Add<PullLever>(Who::Slig(slig.mId), lever);
            }
        }
    }
}

} // namespace BotCore
