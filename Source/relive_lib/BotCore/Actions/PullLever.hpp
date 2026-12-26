#pragma once

#include "../Action.hpp"

// Pull a lever so that its switch changes, and with it everything of the path that hangs on that switch (a saw, a barrier, a trap door): by Abe,
// or by the Slig he holds (the same action, the pilot behind it differs).
// May know: the lever, its stand cells and what hangs on its switch (View).
namespace BotCore {

class PullLever final : public Action
{
public:
    PullLever(Who who, const Lever& lever) : mWho(who), mLever(lever) {}
    Who WhoDoes() const override
    {
        return mWho;
    }
    Facts Needs() const override
    {
        Facts needs = mLever.mNeeds;
        needs.push_back(In(mWho, {PlaceKind::eLeverStand, mLever.mId}));
        if (mWho.mKind == Who::Kind::eSlig)
        {
            needs.push_back(Holds(mWho.mId));
        }
        return needs;
    }
    Facts Changes() const override;
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override
    {
        return kRoughCost;
    }
    std::string Text() const override;
    How DoneBy() const override { return mWho.mKind == Who::Kind::eSlig ? How::eTake : How::eAny; }
    bool MayBeItsEnd() const override { return mLever.mKind == Lever::Kind::eLever; }
    static void Find(const View& view, Offers& offers); // every lever

private:
    Lines RingBells() const;
    Lines SayTheCode(Line line, const Fact& done) const;
    Lines Pull(const View& view) const;
    Lines Sing(const View& view, Cell here, bool faceLeft) const;
    Who mWho;
    Lever mLever;
};

} // namespace BotCore
