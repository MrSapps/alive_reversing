#include "Rooms.hpp"
#include "Bot/Actions/Mudokons/Lead.hpp"
#include "Bot/Actions/Mudokons/LeadApart.hpp"

// A Mudokon and its portal are on one ledge (y 160) that he has no way on to; he stands on the floor far below it (y 420), from where the portal hears him.
struct LedgeOverAFloor final
{
    NavGraph mMap;
    BotCore::Cell mMud = -1;
    BotCore::Cell mHis = -1;
    LedgeOverAFloor()
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 160, 610, 160, 0));
        in.mLines.push_back(Line(250, 420, 610, 420, 0));
        mMap.Build(in);
        mMud = mMap.NodeAt(575, 160, false);
        mHis = mMap.NodeAt(600, 420, false);
    }
    BotCore::WorldView Look() const
    {
        BotCore::WorldView view(mMap);
        BotCore::Mudokon mud = MudokonAt(7, mMud);
        mud.mTalkCells = {mHis};
        view.Add(mud);
        BotCore::Portal portal;
        portal.mId = 9;
        portal.mChantCells = {mMap.NodeAt(400, 160, false)};
        portal.mFarChantCells = {mMap.NodeAt(350, 420, false), mMap.NodeAt(375, 420, false)};
        view.Add(portal);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), mHis));
        view.SetTrue(BotCore::BirdsAt(9));
        view.NoteDrops();
        view.Refresh();
        return view;
    }
};

TEST(BotCoreLeadApart, AMudokonOnALedgeHeCanNotGetOnToIsLedAlongItWhileHeGoesBelow)
{
    const LedgeOverAFloor room;
    ASSERT_GE(room.mMud, 0);
    ASSERT_GE(room.mHis, 0);
    const BotCore::WorldView view = room.Look();
    ASSERT_LT(view.WalkFrames(room.mHis, room.mMud), 0);
    // (with him it has no line: the Runner has found that out)
    EXPECT_EQ(PlanText(view, BotCore::Rescued(7), {"Lead Mudokon#7 to portal#9", "Go to place 1#9"}), "Lead Mudokon#7 to portal#9 from another floor > Rescue Mudokon#7 via portal#9 from another floor");
}

TEST(BotCoreLeadApart, HeGoesHisOwnWayAndWaitsUntilItStandsByThePortal)
{
    const LedgeOverAFloor room;
    const BotCore::WorldView view = room.Look();
    const BotCore::PossibleActions offers = OffersOf<BotCore::LeadApart>(view);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Action& lead = *offers.All()[0];
    EXPECT_TRUE(HasFact(lead.Preconditions(), BotCore::StandsOn(7, view.StretchOf(room.mMud))));
    EXPECT_TRUE(lead.Keeps(view).empty());
    const BotCore::Lines lines = lead.InputToPerform(view);
    ASSERT_EQ(lines.size(), lead.GaitsPerWay()); // (one floor hears him: its nearest cell, by a run and by a walk)
    EXPECT_EQ(lines[0][3].mFact, BotCore::Following(7));
    EXPECT_EQ(lines[0][4].mKind, BotCore::Step::Kind::eMoveTo);
    EXPECT_EQ(lines[0][4].mCell, room.mMap.NodeAt(375, 420, false));
    EXPECT_EQ(lines[0].back().mFact, BotCore::StandsBy(7, 9));
}

TEST(BotCoreLeadApart, APortalNoOtherFloorHearsIsNoOffer)
{
    const LedgeOverAFloor room;
    BotCore::WorldView view(room.mMap);
    view.Add(MudokonAt(7, room.mMud));
    BotCore::Portal portal;
    portal.mId = 9;
    portal.mChantCells = {room.mMap.NodeAt(400, 160, false)};
    view.Add(portal);
    view.NoteDrops();
    view.Refresh();
    EXPECT_TRUE(OffersOf<BotCore::LeadApart>(view).All().empty());
}

// The portal's ledge is so short that its doves mind him everywhere on it: he chants from the next one, over a gap. The Mudokon is on the portal's own and has to be led along that, not
// along his (Scrabania's temple, paths 6 and 8, where nobody was ever gone for). A ledge the portal takes nobody from is no offer. The same for a lead beside him
TEST(BotCoreLeadApart, ItIsLedAlongItsOwnLedgeWhenHeChantsFromTheNext)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 160, 330, 160, 0));
    in.mLines.push_back(Line(480, 160, 610, 160, 0));
    in.mLines.push_back(Line(250, 420, 610, 420, 0));
    NavGraph map;
    map.Build(in);
    const BotCore::Cell mudAt = map.NodeAt(575, 160, false);
    ASSERT_GE(mudAt, 0);
    for (const bool takes : {true, false})
    {
        BotCore::WorldView view(map);
        view.Add(MudokonAt(7, mudAt));
        BotCore::Portal portal;
        portal.mId = 9;
        portal.mChantCells = {map.NodeAt(275, 160, false)};
        portal.mFarChantCells = {map.NodeAt(375, 420, false)};
        portal.mTakesFrom = portal.mChantCells;
        if (takes)
        {
            portal.mTakesFrom.push_back(map.NodeAt(500, 160, false));
        }
        view.Add(portal);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(600, 420, false)));
        view.NoteDrops();
        view.Refresh();
        ASSERT_NE(view.StretchOf(mudAt), view.StretchOf(portal.mChantCells[0]));
        const auto fromItsOwn = [&](const std::unique_ptr<BotCore::Action>& lead) { return HasFact(lead->Preconditions(), BotCore::StandsOn(7, view.StretchOf(mudAt))); };
        const BotCore::PossibleActions apart = OffersOf<BotCore::LeadApart>(view);
        const BotCore::PossibleActions beside = OffersOf<BotCore::Lead>(view);
        EXPECT_EQ(std::any_of(apart.All().begin(), apart.All().end(), fromItsOwn), takes);
        EXPECT_EQ(std::any_of(beside.All().begin(), beside.All().end(), fromItsOwn), takes);
    }
}

// It is for a ledge he has no way on to. Where he can go to the Mudokon himself he leads it beside him, and what lies on that way is dealt with first: led from another floor it was
// killed by a mine each time, and the ring that blows the mine up was not fetched (the way back through Rupture Farms, path 18, where two of three were lost to it)
TEST(BotCoreLeadApart, WhereHeCanGoToItHimselfItIsNoOffer)
{
    for (const bool hoist : {true, false})
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 160, 610, 160, 0));
        in.mLines.push_back(Line(250, 260, 610, 260, 0));
        if (hoist)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eHoist, 251, 160, 275, 260));
        }
        NavGraph map;
        map.Build(in);
        BotCore::WorldView view(map);
        view.Add(MudokonAt(7, map.NodeAt(575, 160, false)));
        BotCore::Portal portal;
        portal.mId = 9;
        portal.mChantCells = {map.NodeAt(400, 160, false)};
        portal.mFarChantCells = {map.NodeAt(375, 260, false)};
        portal.mTakesFrom = portal.mChantCells;
        view.Add(portal);
        view.SetTrue(BotCore::At(BotCore::Who::Abe(), map.NodeAt(600, 260, false)));
        view.NoteDrops();
        view.Refresh();
        EXPECT_EQ(OffersOf<BotCore::LeadApart>(view).All().empty(), hoist);
    }
}
