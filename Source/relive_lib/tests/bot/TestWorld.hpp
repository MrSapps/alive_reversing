#pragma once
// A small world to run one Action in: a floor, Abe on it, a lever, a hand stone or a rock. Built on BotTestsShared.hpp's stand-in Abe;
// what the game would do with a button is said in Apply, in a few lines.
#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/Table.hpp"
#include "../../Bot/Actions/Use/Table.hpp"
#include "../../Bot/Actions/Items/Table.hpp"
#include "../../Bot/Actions/Mudokons/Table.hpp"
#include "../../Bot/Actions/Slogs/Table.hpp"
#include "../../Bot/Actions/Paramites/Table.hpp"
#include <functional>

namespace Bot {

class TestWorld final
{
public:
    TestWorld& Floor(s32 x1, s32 x2)
    {
        mIn.mLines.push_back(Line(x1, 100, x2, 100, 0));
        return *this;
    }
    TestWorld& Abe(s32 x)
    {
        mAbeX = x;
        return *this;
    }
    TestWorld& Lever(s32 x, s32 sw)
    {
        return Thing(EntityKind::eLever, x, sw);
    }
    TestWorld& HandStone(s32 x, s32 sw)
    {
        return Thing(EntityKind::eHandStone, x, sw);
    }
    // A Slog of the zone of switch `zoneSwitch` (0: of none); it stands in its stretch of floor, not yet after him
    TestWorld& Slog(s32 x, s32 zoneSwitch)
    {
        Thing(EntityKind::eSlog, x, 0);
        mThings.back().mInputs[5] = zoneSwitch;
        return *this;
    }
    // The honey a beast eats, whose switch is `sw`
    TestWorld& Honey(s32 x, s32 sw)
    {
        return Thing(EntityKind::eHoney, x, sw);
    }
    TestWorld& Mudokon(s32 x)
    {
        return Thing(EntityKind::eMudokon, x, 0);
    }
    TestWorld& BirdPortal(s32 x)
    {
        return Thing(EntityKind::eBirdPortal, x, 0);
    }
    TestWorld& Rock(s32 x)
    {
        RockAt rock;
        rock.mX = x;
        rock.mY = 100;
        mRocks.push_back(rock);
        return *this;
    }
    // A ceiling 40 over the floor from x1 to x2 with walls down to it: the cells under it are low (Oddysee only)
    TestWorld& LowCeiling(s32 x1, s32 x2)
    {
        mIn.mIsAe = false;
        mIn.mLines.push_back(Line(x1, 60, x2, 60, 3));
        mIn.mLines.push_back(Line(x1, 0, x1, 60, 2));
        mIn.mLines.push_back(Line(x2, 0, x2, 60, 1));
        return *this;
    }
    // A zone on the floor from x1 to x2 that sets switch `sw` while he stands in it (it does nothing where `works` is false)
    TestWorld& Zone(s32 sw, s32 x1, s32 x2, bool works = true)
    {
        NavFeature zone = Feature(FeatureKind::eSwitchZone, x1, 80, x2, 104);
        zone.mSwitch = sw;
        zone.mAnyScale = true;
        mIn.mFeatures.push_back(zone);
        if (works)
        {
            mZones.push_back(zone);
        }
        return *this;
    }
    TestWorld& Fleech() // one awake on the screen
    {
        mFleech = true;
        return *this;
    }

    // The map and the things of a world that the helpers above do not make: the test fills them in before the world is built
    NavInput& Map()
    {
        return mIn;
    }
    TestWorld& Add(const Entity& thing)
    {
        mThings.push_back(thing);
        return *this;
    }
    // What the game does in answer to an input, beside what TestWorld already does (a hello that is answered, a throw that lands)
    TestWorld& WhenPlayed(std::function<void(::Bot::World&, const AbeInput&)> react)
    {
        mReact = std::move(react);
        return *this;
    }
    // The game's world, to set what the test needs (sentries, bells, meat in his hand)
    ::Bot::World& Game()
    {
        Build();
        return BotTestAccess::TheWorld(mBot);
    }
    // The cell of the map nearest that place
    Cell CellNear(s32 x)
    {
        Build();
        return NodeNear(mBot.Nav(), x, 100);
    }
    // He is on top of the ledge (at y) as soon as he presses up beside x
    TestWorld& HoistUp(s32 x, s32 topY)
    {
        mHoists.push_back({x, topY});
        return *this;
    }

    // After a move to a cell he is crouched there (a roll's end): the walk goes on until he stands
    TestWorld& CrouchedAfterAMove()
    {
        mCrouchedAfterAMove = true;
        return *this;
    }

    // He is dropped `dy` lower once `prims` inputs have been played (off the end of a floor)
    TestWorld& DropsAfter(s32 prims, s32 dy)
    {
        mDropAfter = prims;
        mDropBy = dy;
        return *this;
    }

    using FindFn = void (*)(const WorldView&, PossibleActions&);

    // Makes the first offer of an action (FindPullLever...) and plays it until it is done (true) or fails
    bool Run(FindFn find)
    {
        Build();
        WorldView world(mBot);
        PossibleActions offers(world);
        find(world, offers);
        if (offers.All().empty())
        {
            return false;
        }
        return Play(*offers.All().front().mMake());
    }
    size_t Offered(FindFn find)
    {
        Build();
        WorldView world(mBot);
        PossibleActions offers(world);
        find(world, offers);
        return offers.All().size();
    }

    // The first thing T offers
    PossibleAction FirstOffer(FindFn find)
    {
        Build();
        WorldView world(mBot);
        PossibleActions offers(world);
        find(world, offers);
        return offers.All().front();
    }
    // Plays the action until it is done (true), fails, or gives no end in 300 asks (false)
    bool Play(Action& action)
    {
        Build();
        const std::string none;
        for (s32 i = 0; i < 300; i++)
        {
            ActionContext ctx(mBot, none);
            const Step step = action.Next(ctx);
            if (!step.IsPlay())
            {
                mWhy = step.mText;
                return step.IsDone();
            }
            Apply(step.mMove);
        }
        return false;
    }

    // What it said when it gave up (empty: it did not)
    const std::string& Why() const
    {
        return mWhy;
    }
    s32 Switch(s32 id)
    {
        Build();
        return BotTestAccess::TheWorld(mBot).Switch(id);
    }
    s32 Rocks()
    {
        Build();
        return BotTestAccess::TheWorld(mBot).mRocks;
    }
    s32 Presses(u32 button) const
    {
        s32 count = 0;
        for (const AbeInput& p : mPlayed)
        {
            count += (p.mKind == AbeInput::Kind::ePress && p.mBits == button) ? 1 : 0;
        }
        return count;
    }
    const std::vector<AbeInput>& Moves() const
    {
        return mPlayed;
    }
    s32 Played() const
    {
        return static_cast<s32>(mPlayed.size());
    }
    ::Bot::Bot& Bot()
    {
        Build();
        return mBot;
    }

private:
    TestWorld& Thing(EntityKind kind, s32 x, s32 sw)
    {
        Entity e = MakeEntity(kind, 1000 + static_cast<u32>(mThings.size()), x - 38, 76, x + 38, 104);
        e.mSwitch = sw;
        e.mOp = 2;
        mThings.push_back(e);
        return *this;
    }
    void Build()
    {
        if (mBuilt)
        {
            return;
        }
        mBuilt = true;
        BotTestAccess::Set(mBot, mIn, false, mAbeX, 100);
        World& world = BotTestAccess::TheWorld(mBot);
        world.mEntities = mThings;
        world.mLooseRocks = mRocks;
        if (mFleech)
        {
            world.mFleechesAwake.push_back(RockAt());
        }
    }
public:
    // The twin helper: plays an old Task the same way (true: done), so that its buttons can be compared with the action's
    bool PlayTask(Task& task)
    {
        Build();
        for (s32 i = 0; i < 300; i++)
        {
            const TaskStep step = task.Next(mBot, "");
            if (step.mKind != TaskStep::Kind::ePrim)
            {
                mWhy = step.mWhy;
                return step.mKind == TaskStep::Kind::eDone;
            }
            Apply(step.mPrim);
        }
        return false;
    }
    // The buttons the two worlds played are the same, one for one
    static bool SameButtons(const TestWorld& old, const TestWorld& now)
    {
        if (old.mPlayed.size() != now.mPlayed.size())
        {
            return false;
        }
        for (std::size_t i = 0; i < old.mPlayed.size(); i++)
        {
            const AbeInput& a = old.mPlayed[i];
            const AbeInput& b = now.mPlayed[i];
            if (a.mKind != b.mKind || a.mX != b.mX || a.mFaceLeft != b.mFaceLeft || a.mBits != b.mBits || a.mFrames != b.mFrames || a.mGait != b.mGait)
            {
                return false;
            }
        }
        return true;
    }
    // What was played, one input as kind:x:bits:frames:gait, equal ones in a row as "input*n"
    std::string Signature() const
    {
        std::string text;
        for (std::size_t i = 0; i < mPlayed.size();)
        {
            std::size_t run = 1;
            while (i + run < mPlayed.size() && SameInput(mPlayed[i], mPlayed[i + run]))
            {
                run++;
            }
            const AbeInput& m = mPlayed[i];
            text += std::to_string(static_cast<int>(m.mKind)) + ":" + std::to_string(m.mX) + ":" + std::to_string(m.mBits) + ":" + std::to_string(m.mFrames) + ":" + std::to_string(static_cast<int>(m.mGait)) +
                    (m.mFaceLeft ? "L" : "") + (run > 1 ? "*" + std::to_string(run) : "") + " ";
            i += run;
        }
        return text;
    }
private:
    static bool SameInput(const AbeInput& a, const AbeInput& b)
    {
        return a.mKind == b.mKind && a.mX == b.mX && a.mBits == b.mBits && a.mFrames == b.mFrames && a.mGait == b.mGait && a.mFaceLeft == b.mFaceLeft;
    }
    // What the game does with a button
    void Apply(const AbeInput& prim)
    {
        mPlayed.push_back(prim);
        if (static_cast<s32>(mPlayed.size()) == mDropAfter)
        {
            BotTestAccess::Put(mBot, mBot.Abe().mX, mBot.Abe().mY + mDropBy);
        }
        const AbeState& abe = mBot.Abe();
        World& world = BotTestAccess::TheWorld(mBot);
        if (mReact)
        {
            mReact(world, prim);
        }
        if (prim.mKind == AbeInput::Kind::eFace)
        {
            BotTestAccess::FaceLeft(mBot, prim.mFaceLeft);
        }
        else if (prim.mKind == AbeInput::Kind::ePress && prim.mBits == static_cast<u32>(Btn::eAction))
        {
            ToggleNear(world, EntityKind::eLever, abe.mX);
        }
        else if (prim.mKind == AbeInput::Kind::ePress && prim.mBits == static_cast<u32>(Btn::eDown))
        {
            BotTestAccess::SetMove(mBot, Move::eCrouch);
            TakeRockUnder(world, abe.mX);
        }
        else if (prim.mKind == AbeInput::Kind::ePress && prim.mBits == static_cast<u32>(Btn::eUp))
        {
            BotTestAccess::SetMove(mBot, Move::eIdle);
            for (const auto& hoist : mHoists)
            {
                if (std::abs(abe.mX - hoist.first) <= 12 && abe.mY > hoist.second)
                {
                    BotTestAccess::Put(mBot, abe.mX, hoist.second);
                }
            }
        }
        else if (prim.mKind == AbeInput::Kind::eWait)
        {
            if ((prim.mBits & static_cast<u32>(Btn::eUp)) != 0)
            {
                ToggleNear(world, EntityKind::eHandStone, abe.mX);
                mBusy = 5; // reading
            }
            // A direction held moves him: 6 px a frame at a run, 3 at a walk
            const s32 way = (prim.mBits & static_cast<u32>(Btn::eRight)) != 0 ? 1 : (prim.mBits & static_cast<u32>(Btn::eLeft)) != 0 ? -1 : 0;
            if (way != 0)
            {
                BotTestAccess::Put(mBot, abe.mX + way * prim.mFrames * ((prim.mBits & static_cast<u32>(Btn::eRun)) != 0 ? 6 : 3), abe.mY);
            }
            mBusy = mBusy > 0 ? mBusy - 1 : 0;
            BotTestAccess::SetMove(mBot, mBusy > 0 ? Move::eBusy : Move::eIdle);
        }
        else
        {
            FakeAbe fake;
            fake.mState = abe;
            RunPrim(fake, prim);
            BotTestAccess::Put(mBot, fake.mState.mX, fake.mState.mY);
            BotTestAccess::FaceLeft(mBot, fake.mState.mFacingLeft);
            if (mCrouchedAfterAMove && prim.mKind == AbeInput::Kind::eMoveTo)
            {
                BotTestAccess::SetMove(mBot, Move::eCrouch);
            }
            for (const NavFeature& zone : mZones)
            {
                world.mSwitches[zone.mSwitch] = fake.mState.mX >= zone.mX1 && fake.mState.mX <= zone.mX2 ? 1 : world.mSwitches[zone.mSwitch];
            }
        }
    }
    static void ToggleNear(World& world, EntityKind kind, s32 x)
    {
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == kind && std::abs(e.CentreX() - x) <= 60)
            {
                world.mSwitches[e.mSwitch] = world.mSwitches[e.mSwitch] != 0 ? 0 : 1;
            }
        }
    }
    static void TakeRockUnder(World& world, s32 x)
    {
        for (std::size_t i = 0; i < world.mLooseRocks.size(); i++)
        {
            if (std::abs(world.mLooseRocks[i].mX - x) <= 12)
            {
                world.mRocks++;
                world.mLooseRocks.erase(world.mLooseRocks.begin() + static_cast<std::ptrdiff_t>(i));
                return;
            }
        }
    }

    ::Bot::Bot mBot;
    NavInput mIn;
    std::vector<Entity> mThings;
    std::vector<RockAt> mRocks;
    std::vector<NavFeature> mZones;
    std::vector<AbeInput> mPlayed;
    std::vector<std::pair<s32, s32>> mHoists;
    s32 mDropAfter = -1;
    s32 mDropBy = 0;
    std::string mWhy;
    s32 mAbeX = 12;
    s32 mBusy = 0;
    bool mCrouchedAfterAMove = false;
    bool mBuilt = false;
    bool mFleech = false;
    std::function<void(::Bot::World&, const AbeInput&)> mReact;
};

} // namespace Bot
