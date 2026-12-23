#include "Table.hpp"
#include "../../Moves/Say.hpp"

namespace BotAe {

// Ring the bells (a ChimeLock): chant until he is in them, ring the notes of their code one by one, and wait for their switch. He
// does it from any cell on their screen.
class Bells final : public Action
{
public:
    static constexpr s32 kMostAsks = 1500; // he waits that long for them to open
    static constexpr s32 kMostChants = 12;

    Bells(u32 lock, Cell standAt)
        : mLock(lock)
        , mStandAt(standAt)
    {
    }

    std::string Name() const override
    {
        return "Ring the bells of ChimeLock #" + std::to_string(mLock);
    }
    u32 Subject() const
    {
        return mLock;
    }
    Facts Preconditions(const WorldView&) const
    {
        return {AbeIsAt(mStandAt)};
    }
    Facts ExpectedResult(const WorldView& world) const
    {
        const Entity* lock = world.Find(mLock);
        return {SwitchIs(lock ? lock->mSwitch : 0, 1)};
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const Entity* lock = world.Find(mLock);
        if (!lock || world.Switch(lock->mSwitch) != 0)
        {
            return Step::Done();
        }
        if (!mThere)
        {
            const Step arrived = context.WalkToCell(mWalk, mStandAt, "not at the cell the bells are rung from");
            if (!arrived.IsDone())
            {
                return arrived;
            }
            mThere = true;
        }
        if (++mAsks > kMostAsks)
        {
            return Step::Failed(FailWhy::eOther, "the bells didn't open");
        }
        const World::ChimeAt* chime = world.LiveChime(*lock);
        if (!chime)
        {
            return Step::Play(AbeInput::Wait(2));
        }
        // That came in before the song was learned: no notes count (ChimeLock::DoNote)
        if (!chime->mKnowsSong)
        {
            return Step::Failed(FailWhy::eOther, "the bells came in before their song was learned");
        }
        return chime->mPossessed ? Ring(context, *chime) : TakeOver();
    }

private:
    // Chant, and once he has chanted wait for the bells to take him over
    Step TakeOver()
    {
        if (mRung)
        {
            return Step::Play(AbeInput::Wait(5));
        }
        if (++mChants > kMostChants)
        {
            return Step::Failed(FailWhy::eOther, "the bells weren't taken over");
        }
        return Step::Play(Say::Chant());
    }

    // In the bells: their code a note at a time, then wait for the lock to open
    Step Ring(ActionContext& context, const World::ChimeAt& chime)
    {
        if (!mRung)
        {
            mRung = true;
            mNotesToRing = chime.mRing;
            context.Log("in the bells: their code, " + std::to_string(mNotesToRing.size()) + " notes");
        }
        if (mNotesToRing.empty())
        {
            return Step::Play(AbeInput::Wait(30));
        }
        const u32 note = mNotesToRing.front();
        mNotesToRing.erase(mNotesToRing.begin());
        return Step::Play(Say::BellNote(note));
    }

    u32 mLock;
    Cell mStandAt;
    Walk mWalk;
    bool mThere = false;
    s32 mChants = 0;
    // The notes still to ring, and whether they have been started on
    std::vector<u32> mNotesToRing;
    bool mRung = false;
    s32 mAsks = 0;
};

// Every pair of bells that is not open, from each cell on their screen
void FindBells(const WorldView& world, PossibleActions& actions)
{
    for (const Entity* lock : world.Things(EntityKind::eChimeLock))
    {
        for (const Cell cell : world.CellsToRingBellsFrom(*lock))
        {
            actions.Add<Bells>(lock->mId, cell);
        }
    }
}

std::unique_ptr<Action> MakeBells(u32 lock, Cell standAt)
{
    return std::make_unique<Bells>(lock, standAt);
}

} // namespace BotAe
