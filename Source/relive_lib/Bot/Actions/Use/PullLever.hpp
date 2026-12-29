#pragma once

#include "../Action.hpp"

// Pull a lever so that its switch changes, and with it everything of the path that hangs on that switch (a saw, a barrier, a trap door): by Abe,
// or by the Slig he holds (the same action, the pilot behind it differs).
// May know: the lever, its stand cells and what hangs on its switch (WorldView).
namespace BotCore {

static const s32 kTimesToBeOff = 2; // search: dearer than to stay by the lock: that is tried first
static const s32 kTimesForWhatGoes = 4; // search: a mine that goes about is worse than one that lies there: to do away with it (a ring fetched, and the blast) is tried first

class PullLever final : public Action
{
public:
    // setsGoing: what it sets going that the ring can blow up; blast: he has the ring and does so in the same breath, when they are far from him (off their screen
    // they are made anew, and come at him as he comes back); leaves: a lock with a Scrab about, which he slaps and is off from as soon as it is broken
    PullLever(Who who, const Lever& lever, const std::vector<RingTarget>& setsGoing = {}, bool blast = false, bool leaves = false) : mWho(who), mLever(lever), mSetsGoing(setsGoing), mBlast(blast), mLeaves(leaves) {}
    Who WhoDoes() const override
    {
        return mWho;
    }
    Facts Preconditions() const override
    {
        Facts needs = mLever.mNeeds;
        needs.push_back(In(mWho, {PlaceKind::eLeverStand, mLever.mId}));
        if (mWho.mKind == Who::Kind::eSlig)
        {
            needs.push_back(Holds(mWho.mId));
        }
        if (mBlast)
        {
            needs.push_back(HasRing());
        }
        return needs;
    }
    Facts ExpectedResult() const override;
    Facts ComesLater() const override; // (the spirit on its way; who comes out through the gate it opens)
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return (mSetsGoing.empty() || mBlast ? 1 : kTimesForWhatGoes) * (mLeaves ? kTimesToBeOff : 1) * kRoughCost; }
    std::string Text() const override;
    How DoneBy() const override { return mWho.mKind == Who::Kind::eSlig ? How::eTake : How::eAny; }
    bool MayBeItsEnd() const override { return mLever.mKind == Lever::Kind::eLever; }
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    static void Find(const WorldView& view, PossibleActions& offers); // every lever

private:
    static const Hunter* ScrabBy(const WorldView& view, Cell cell);
    Cell AwayTo(const WorldView& view) const;
    Lines Slap(const WorldView& view, bool faceLeft) const;
    static void FindSlapAndLeave(const WorldView& view, const Lever& lever, PossibleActions& offers);
    Lines RingBells() const;
    Lines SayTheCode(Line line, const Fact& done) const;
    Lines Pull(const WorldView& view) const;
    bool DropsHim(const WorldView& view) const;
    Line ThenFire(Line pull, const WorldView& view) const;
    Lines ThenBlast(const Line& pull, const WorldView& view) const;
    static Lines ReadStone(const Fact& pulled, Cell here);
    Lines Sing(const WorldView& view, Cell here, bool faceLeft) const;
    Who mWho;
    Lever mLever;
    std::vector<RingTarget> mSetsGoing;
    bool mBlast;
    bool mLeaves;
};

} // namespace BotCore
