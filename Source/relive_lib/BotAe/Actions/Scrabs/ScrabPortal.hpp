#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, a run that saves Mudokons: into a bird portal on the floor of a loose Scrab that strikes at once, with two wells
// that loop between its floor and one over it. Down onto its floors, then from floor to floor at a run back and forth
// (it is left behind at each drop) and into the well of the portal's floor, which throws him up where it can't get at
// him; the portal chanted open from there; down to the other well, where he waits for the Scrab to be far off on
// the side away from the portal; through that well onto the portal's floor and into the portal at a running jump.
// The Mudanchee vault's path 2, Secret 15: "Run right, left, right, left and jump into the bottom well. Chant to open
// the bird portal. Jump into the upper well when the Scrab is on the right and run and jump into the portal as he
// chases you."
class ScrabPortalTask final : public Task
{
public:
    struct Dash final
    {
        u32 mScrab = 0;
        // The portal's edge, the cell he lets himself down from onto the Scrab's floors, and the edge he does
        s32 mPortal = -1;
        s32 mTop = -1;
        s32 mDown = -1;
        // The well on the portal's floor out to where the Scrab can't get at him, and the one back onto that floor
        s32 mOut = -1;
        s32 mBack = -1;
        // Which way to run on each floor (a line) on the way down to the first well: -1 left, 1 right
        std::map<s32, s32> mDirs;
    };
    explicit ScrabPortalTask(Dash dash)
        : mDash(std::move(dash))
    {
    }
    ~ScrabPortalTask() override;
    std::string Name() const override
    {
        return "Into the bird portal past the Scrab by the wells";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // One for the portal edge, if he is off the Scrab's floors and there are two such wells
    static bool Find(const Bot& bot, s32 portalEdge, Dash& dash, std::string& why);

private:
    Dash mDash;
    // 0 to the top, 1 down, 2 floor to floor, 3 into the first well, 4 out of it, 5 chant, 6 to the other well,
    // 7 until the Scrab is far off, 8 through it, 9 to the portal and in
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mGoes = 0;
    u32 mHeld = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AE, saving them: into a bird portal of his on the floor of a loose Scrab that walks a beat, from a ledge over that
// floor. The portal is chanted open from the ledge, and as the Scrab walks off the other way under the ledge he hops
// down behind it and runs and jumps into the portal (VIntoBirdPortal takes a running jump from three cells off). The
// Mudanchee hub's Secret 13 (path 7, camera 7): "When the Scrab is all the way to the left, jump over him and run to the
// portal and jump in". The way the plan has (on foot to the portal, stopped and hopped in from two cells) was too slow
// for every timing ScrabWaryTask knows, and refused. Measured (build-bot/nec/w5/y3): the hop from 462,620 with the
// Scrab at 557 walking left lands at 562 23 frames later, the run takes off at 612 ten frames after, and the Scrab
// only turned at the end of its beat (487) as he was in the portal.
class ScrabPortalDashTask final : public Task
{
public:
    struct Dash final
    {
        // The portal's crossing, the ledge he waits on, the hop down from it and where it lands
        s32 mEdge = -1;
        s32 mPerch = -1;
        s32 mHop = -1;
        s32 mLand = -1;
        // Where the running jump takes off, and the way he runs
        s32 mTakeoff = 0;
        bool mLeft = false;
        s32 mPortalX = 0;
        s32 mPortalY = 0;
    };
    // Whether the crossing is one for this, and how
    static bool Find(const Bot& bot, s32 edge, Dash& dash);
    ScrabPortalDashTask(std::string name, const Dash& dash)
        : mName(std::move(name))
        , mDash(dash)
    {
    }
    ~ScrabPortalDashTask() override;
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::string mName;
    Dash mDash;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the ledge, 1 there (face, chant, wait for the moment), 2 hopped down, 3 at the running jump
    s32 mPhase = 0;
    s32 mChants = 0;
    s32 mWaits = 0;
};

} // namespace BotAe
