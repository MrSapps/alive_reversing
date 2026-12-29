#include "BotTestsShared.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/World.hpp"
#include <set>

// What a wait or a keep of a line reads from the game: is this fact at this value? A read that knows only "it is so" makes every wait for "it is not so" run out
// (a Mudokon told to wait was never seen to stop following). So every kind of fact is here, and each has to be able to say both.

static const u32 kMud = 7;
static const u32 kSlig = 5;
static const u32 kSlog = 8;
static const u32 kPortal = 9;
static const u32 kLever = 11;

struct LiveScene final
{
    NavGraph mMap;
    World mWorld;
    AbeState mAbe;
    // so: everything the facts below say is so in it; else nothing of it is
    explicit LiveScene(bool so)
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 260, 610, 260, 0));
        mMap.Build(in);
        mWorld.mEntities = {MakeEntity(EntityKind::eMudokon, kMud, 300, 240, 324, 260), MakeEntity(EntityKind::eSlig, kSlig, 500, 240, 524, 260), MakeEntity(EntityKind::eBirdPortal, kPortal, 400, 240, 424, 260), MakeEntity(EntityKind::eMine, 6, 550, 240, 574, 260)};
        for (Entity& e : mWorld.mEntities)
        {
            e.mGuid = Guid::NewGuid();
            e.mCamera = 0;
        }
        Entity& mud = mWorld.mEntities[0];
        mud.mLive = true;
        mud.mLiveX = 312;
        mud.mLiveY = 260;
        mud.mAlerted = mud.mComesWithHim = mud.mDucks = mud.mOnHisPlatform = mud.mWaitsForAWord = so;
        SligAt slig;
        slig.mId = kSlig;
        slig.mX = 512;
        slig.mY = 260;
        slig.mPossessed = so;
        slig.mKnowsOfAbe = !so;
        mWorld.mSligs.push_back(slig);
        mWorld.mEntities[3].mGone = so;
        mWorld.mRing = mWorld.mInvisible = mWorld.mInvisCharge = so;
        mWorld.mBeesAfterHim = !so;
        if (so)
        {
            mWorld.mPortalsWithBirds.push_back(mWorld.mEntities[2].mGuid);
            mWorld.mOpenPortals.push_back(mWorld.mEntities[2].mGuid);
        }
        mAbe.mValid = true;
        mAbe.mOnGround = so;
        mAbe.mMove = so ? Move::eIdle : Move::eAir;
        mAbe.mX = 350;
        mAbe.mY = 260;
        mAbe.mCamera = 0;
        mAbe.mChanting = !so;
    }
    bool Is(const BotCore::Fact& fact) const { return BotCore::WorldView::Live(mWorld, mAbe, mMap, fact); }
};

static BotCore::Fact Not(const BotCore::Fact& fact)
{
    return {fact.mKey, 0};
}

// Facts that are so or not and that a table of the world can turn
static BotCore::Facts OfTheTable()
{
    return {BotCore::Holds(kSlig), BotCore::Answered(kMud), BotCore::BirdsAt(kPortal), BotCore::Following(kMud), BotCore::Dead(6), BotCore::Calm(kSlig), BotCore::Ducks(kMud), BotCore::PortalOpen(kPortal), BotCore::RidesWith(kMud), BotCore::HasRing(), BotCore::NoBees(), BotCore::CanVanish(),
            BotCore::Unseen(), BotCore::WaitsForAWord(kMud), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eSligScreen, kSlig})};
}

// Those that hang on the game's own objects, or on more than one thing of the world: with no game each is one of the two all the same
static BotCore::Facts OfTheGame()
{
    BotCore::Facts facts = {BotCore::Rescued(kMud), BotCore::HoldsNobody(), BotCore::NobodyListens(), BotCore::Dead(kSlig), BotCore::Through(kLever), BotCore::ChantOver(), BotCore::InWell(), BotCore::LiftsRest(), BotCore::KennelsSpent(), BotCore::InBells()};
    for (const BotCore::Throwing what : {BotCore::Throwing::eCarries, BotCore::Throwing::eGiven, BotCore::Throwing::eLies, BotCore::Throwing::eLetsGo, BotCore::Throwing::eBusy, BotCore::Throwing::eShrykull})
    {
        facts.push_back(BotCore::Thrown(what));
    }
    return facts;
}

static BotCore::Facts OfSeveralValues()
{
    return {BotCore::At(BotCore::Who::Abe(), 0), BotCore::SwitchIs(3, 1), BotCore::StandsOn(kMud, 1), BotCore::WaitsAt(kMud, 1), BotCore::OnFloorOf(1), BotCore::ComesUpOn(1), BotCore::HangsBy(1), BotCore::Hunts(kSlog), BotCore::Talk(4, BotCore::Talking::eGone), BotCore::RidesStill(),
            BotCore::StandsBy(kMud, kPortal), BotCore::ComesBy(kMud, kLever), BotCore::WaitsBy(kMud, kLever)};
}

static BotCore::Facts NotRead()
{
    return {BotCore::Changed(kSlig), BotCore::Left(0), BotCore::First(kSlig)};
}

TEST(BotCoreLive, EveryKindOfFactIsReadAsOneThatIsSoOrNotOrByItsValueOrSaidToBeReadByNothing)
{
    std::set<BotCore::FactKind> kinds;
    const auto all = [&kinds](const BotCore::Facts& facts, BotCore::Reading reading) {
        for (const BotCore::Fact& fact : facts)
        {
            kinds.insert(BotCore::KindOf(fact));
            EXPECT_EQ(static_cast<s32>(BotCore::ReadingOf(fact)), static_cast<s32>(reading)) << BotCore::FactText(fact);
        }
    };
    all(OfTheTable(), BotCore::Reading::eYesOrNo);
    all(OfTheGame(), BotCore::Reading::eYesOrNo);
    all(OfSeveralValues(), BotCore::Reading::eByValue);
    all(NotRead(), BotCore::Reading::eNot);
    for (u32 kind = 1; kind < static_cast<u32>(BotCore::FactKind::eCount); kind++)
    {
        EXPECT_EQ(kinds.count(static_cast<BotCore::FactKind>(kind)), 1u) << "kind " << kind << " is in no list of this test";
    }
    // (by which portal, by which lever is read; that it is by none is not, and is said to be read by nothing)
    for (const BotCore::Fact& by : {BotCore::StandsBy(kMud, kPortal), BotCore::ComesBy(kMud, kLever), BotCore::WaitsBy(kMud, kLever)})
    {
        EXPECT_EQ(static_cast<s32>(BotCore::ReadingOf(Not(by))), static_cast<s32>(BotCore::Reading::eNot)) << BotCore::FactText(by);
    }
}

TEST(BotCoreLive, AFactThatIsSoOrNotCanSayBoth)
{
    const LiveScene so(true);
    const LiveScene not_(false);
    for (const BotCore::Fact& fact : OfTheTable())
    {
        EXPECT_TRUE(so.Is(fact)) << BotCore::FactText(fact);
        EXPECT_FALSE(so.Is(Not(fact))) << BotCore::FactText(fact);
        EXPECT_FALSE(not_.Is(fact)) << BotCore::FactText(fact);
        EXPECT_TRUE(not_.Is(Not(fact))) << BotCore::FactText(fact);
    }
    for (const BotCore::Fact& fact : OfTheGame())
    {
        EXPECT_NE(so.Is(fact), so.Is(Not(fact))) << BotCore::FactText(fact);
        EXPECT_NE(not_.Is(fact), not_.Is(Not(fact))) << BotCore::FactText(fact);
    }
}

TEST(BotCoreLive, AFactOfSeveralValuesIsSoAtItsOwnOnly)
{
    LiveScene scene(true);
    const BotCore::Cell abe = scene.mMap.NodeAt(350, 260, false);
    const BotCore::Cell mud = scene.mMap.NodeAt(312, 260, false);
    ASSERT_GE(abe, 0);
    ASSERT_GE(mud, 0);
    EXPECT_TRUE(scene.Is(BotCore::At(BotCore::Who::Abe(), abe)));
    EXPECT_FALSE(scene.Is(BotCore::At(BotCore::Who::Abe(), abe + 1)));
    EXPECT_TRUE(scene.Is(BotCore::WaitsAt(kMud, mud)));
    EXPECT_FALSE(scene.Is(BotCore::WaitsAt(kMud, mud + 1)));
    const s32 stretch = BotCore::Drops::StretchOf(scene.mMap, mud);
    EXPECT_TRUE(scene.Is(BotCore::StandsOn(kMud, stretch)));
    EXPECT_FALSE(scene.Is(BotCore::StandsOn(kMud, stretch + 1)));
    EXPECT_NE(scene.Is(BotCore::SwitchIs(3, 0)), scene.Is(BotCore::SwitchIs(3, 1)));
    EXPECT_NE(scene.Is(BotCore::Hunts(kSlog, true)), scene.Is(BotCore::Hunts(kSlog, false)));
    EXPECT_TRUE(scene.Is(BotCore::HoldsBeast(0)));
    EXPECT_FALSE(scene.Is(BotCore::HoldsBeast(kSlog)));
}
