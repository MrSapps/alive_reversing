#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

class ShrykullTask final : public Task
{
public:
    // ring: the ring's power (World::mRing) chanted with, not the Shrykull's
    explicit ShrykullTask(s32 node, bool ring = false)
        : mNode(node)
        , mRing(ring)
    {
    }
    ~ShrykullTask() override;
    std::string Name() const override
    {
        return std::string(mRing ? "Chant with the ring" : "Chant as the Shrykull") + " from cell " + std::to_string(mNode);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    bool CutsIn(Bot& bot) override;
    // (AO, saving them) Whether the reflex that zaps a Slig facing him on his floor from where he is may cut in on task:
    // not on a chant where he already is, nor one with the ring; on one still on its way to its cell, yes (Bot::Reflex)
    static bool ZapCutsIn(const Task* task, s32 abeNode)
    {
        const ShrykullTask* shrykull = dynamic_cast<const ShrykullTask*>(task);
        return !shrykull || (!shrykull->mRing && shrykull->mNode != abeNode);
    }

private:
    // Chanted, once he stands
    TaskStep Chant(Bot& bot);
    // With the ring, the moving bombs on his floor near him: none, the chant's time, or one would go up too near him
    // (looked at once a frame)
    enum class BombTime
    {
        eNone,
        eNow,
        eWait
    };
    BombTime Bombs(Bot& bot);
    bool Has(const World& world) const
    {
        return mRing ? world.mRing : world.mShrykull;
    }
    s32 mNode;
    bool mRing;
    std::unique_ptr<GoToTask> mGo;
    bool mChanted = false;
    s32 mWaits = 0;
    s32 mTries = 0;
    s32 mBombsBefore = 0;
    s32 mBombWaits = 0;
    // where the moving bombs were the frame before, to see which are coming
    std::vector<RockAt> mBombsSeen;
    u32 mBombsFrame = 0;
    BombTime mBombTime = BombTime::eNone;
};

} // namespace Bot
