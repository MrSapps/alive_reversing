#include "Table.hpp"
#include "../../Moves/Say.hpp"

namespace BotAe {

// Say a sentry's password back to it (AO's sentries): from out of its reach on its floor, a word at a time, as it gives it. It is
// gone then.
class Password final : public Action
{
public:
    static constexpr s32 kMostAsks = 1500;    // he waits that long for the sentry to take it
    static constexpr s32 kMostTimesSaid = 4;  // and says it that often (it asks again if it did not take it)

    Password(u32 sentry, Cell standAt)
        : mSentry(sentry)
        , mStandAt(standAt)
    {
    }

    std::string Name() const override
    {
        return "Say the password to Sentry #" + std::to_string(mSentry);
    }
    u32 Subject() const
    {
        return mSentry;
    }
    Facts Preconditions(const WorldView&) const
    {
        return {AbeIsAt(mStandAt)};
    }
    Facts ExpectedResult(const WorldView&) const
    {
        return {Gone(mSentry)};
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const Entity* sentry = world.Find(mSentry);
        if (!sentry || sentry->mGone)
        {
            return Step::Done();
        }
        if (!mThere)
        {
            const Step arrived = context.WalkToCell(mWalk, mStandAt, "not at the cell the password is said from");
            if (!arrived.IsDone())
            {
                return arrived;
            }
            mThere = true;
        }
        const World::SentryAt* live = world.LiveSentry(*sentry);
        if (!world.Abe().Settled())
        {
            return Step::Play(AbeInput::Wait(1));
        }
        // Each word once he is still again
        if (!mWordsToSay.empty())
        {
            const u32 word = mWordsToSay.front();
            mWordsToSay.erase(mWordsToSay.begin());
            return Step::Play(Say::CodeWord(word));
        }
        if (++mAsks > kMostAsks)
        {
            return Step::Failed(FailWhy::eOther, "the sentry didn't take the password");
        }
        if (live && live->mListens && (!mSaid || mHeard))
        {
            return SayItAgain(context, *live);
        }
        // It stops listening once it has the password: it took it
        mHeard = mHeard || (mSaid && live && !live->mListens);
        return Step::Play(AbeInput::Wait(2));
    }

private:
    // It listens (and is not still deciding on what it heard): the password it gives is said back, from its first word
    Step SayItAgain(ActionContext& context, const World::SentryAt& live)
    {
        if (++mTimesSaid > kMostTimesSaid)
        {
            return Step::Failed(FailWhy::eOther, "the sentry wouldn't take the password");
        }
        context.Log("the sentry listens: the password, " + std::to_string(live.mSay.size()) + " words");
        mWordsToSay = live.mSay;
        mSaid = true;
        mHeard = false;
        return Next(context);
    }

    u32 mSentry;
    Cell mStandAt;
    Walk mWalk;
    bool mThere = false;
    // The words still to say, and whether it has stopped listening since they were said (then it gives the password again,
    // and it is said again)
    std::vector<u32> mWordsToSay;
    bool mSaid = false;
    bool mHeard = false;
    s32 mAsks = 0;
    s32 mTimesSaid = 0;
};

// Every sentry still there, from each cell of its floor out of its reach
void FindPassword(const WorldView& world, PossibleActions& actions)
{
    for (const Entity* sentry : world.Things(EntityKind::eSentry))
    {
        for (const Cell cell : world.CellsToSayThePasswordFrom(*sentry))
        {
            actions.Add<Password>(sentry->mId, cell);
        }
    }
}

std::unique_ptr<Action> MakePassword(u32 sentry, Cell standAt)
{
    return std::make_unique<Password>(sentry, standAt);
}

} // namespace BotAe
