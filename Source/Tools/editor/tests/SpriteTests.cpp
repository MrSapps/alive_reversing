// The editor's sprites: the loader against a tiny checked-in fixture (tests/fixtures/sprites), so
// no test depends on the game data of whoever runs it, and where a type's sprite is drawn.

#include "SpriteLoader.hpp"
#include "SpritePlacement.hpp"
#include "Model.hpp"
#include "LcdPreview.hpp"
#include "PlayFromHere.hpp"
#include "DrillPreview.hpp"
#include "ThemeProperty.hpp"
#include <QFile>
#include <QTemporaryDir>
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "../../relive_lib/Grid.hpp"
#include "../../relive_lib/ObjectInit/DisplayPlacement.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <cstdio>
#include <functional>
#include <vector>
#include "../../../relive_lib/data_conversion/file_system.hpp"
#include <QDir>

static QString Fixtures()
{
    return QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/sprites");
}

static QString FixtureDataRoot()
{
    return Fixtures() + QStringLiteral("/data/relive_data/ae");
}

static QString FixtureModRoot()
{
    return Fixtures() + QStringLiteral("/mod");
}

TEST(SpriteLoader, ReadsTheFirstFrameOutOfItsSheet)
{
    SpriteLoader loader({FixtureDataRoot()});
    const SpriteFrame& frame = loader.Get("slig", "Slig_Idle");
    ASSERT_TRUE(frame.mOk) << frame.mError.toStdString();
    // The sheet has two 16x8 frames side by side: red then green. The first is the red one.
    EXPECT_EQ(frame.mImage.width(), 16);
    EXPECT_EQ(frame.mImage.height(), 8);
    EXPECT_EQ(frame.mImage.pixelColor(0, 0), QColor(255, 0, 0));
    EXPECT_EQ(frame.mImage.pixelColor(15, 7), QColor(255, 0, 0));
    EXPECT_EQ(frame.mXOffset, -8);
    EXPECT_EQ(frame.mYOffset, -8);
    EXPECT_EQ(frame.mWidth, 16);
    EXPECT_EQ(frame.mHeight, 8);
}

TEST(SpriteLoader, ReadsAnAnimationFromDiskOnceHoweverOftenItIsAsked)
{
    SpriteLoader loader({FixtureDataRoot()});
    for (int i = 0; i < 500; i++)
    {
        ASSERT_TRUE(loader.Get("slig", "Slig_Idle").mOk);
    }
    EXPECT_EQ(loader.LoadAttempts(), 1);
}

TEST(SpriteLoader, AnAnimationThatCannotBeLoadedSaysWhatAndIsNotTriedAgain)
{
    SpriteLoader loader({FixtureDataRoot()});
    for (int i = 0; i < 3; i++)
    {
        const SpriteFrame& frame = loader.Get("slog", "Slog_Idle");
        EXPECT_FALSE(frame.mOk);
        EXPECT_TRUE(frame.mImage.isNull());
        EXPECT_TRUE(frame.mError.contains("animations/slog/Slog_Idle")) << frame.mError.toStdString();
        EXPECT_TRUE(frame.mError.contains(FixtureDataRoot())) << frame.mError.toStdString();
    }
    // Logged and tried once.
    EXPECT_EQ(loader.LoadAttempts(), 1);
}

TEST(SpriteLoader, NoDataAtAllIsReportedAsThat)
{
    SpriteLoader loader({});
    const SpriteFrame& frame = loader.Get("slig", "Slig_Idle");
    EXPECT_FALSE(frame.mOk);
    EXPECT_TRUE(frame.mError.contains("no converted game data")) << frame.mError.toStdString();
}

TEST(SpriteLoader, TheFirstRootWithTheAnimationWins)
{
    // A mod's own animation comes before the base game's.
    {
        SpriteLoader loader({FixtureModRoot(), FixtureDataRoot()});
        EXPECT_EQ(loader.Get("slig", "Slig_Idle").mImage.pixelColor(0, 0), QColor(0, 0, 255));
    }
    {
        SpriteLoader loader({FixtureDataRoot(), FixtureModRoot()});
        EXPECT_EQ(loader.Get("slig", "Slig_Idle").mImage.pixelColor(0, 0), QColor(255, 0, 0));
    }
}

TEST(SpriteDataLocator, FindsTheBaseGameNextToTheDataDirectoryAndTheOtherGameToo)
{
    const QString dataDir = Fixtures() + QStringLiteral("/data");
    const QStringList roots = SpriteDataLocator::FindRoots(true, FixtureModRoot(), dataDir);
    // The mod, then the game's own data. (The fixture has no AO data; a root that is not there is left out.)
    ASSERT_EQ(roots.size(), 2);
    EXPECT_EQ(roots[0], QDir(FixtureModRoot()).absolutePath());
    EXPECT_EQ(roots[1], QDir(FixtureDataRoot()).absolutePath());

    // A game the data does not have: nothing of its own, only the other game's.
    EXPECT_EQ(SpriteDataLocator::FindRoots(false, QString(), dataDir), QStringList({QDir(FixtureDataRoot()).absolutePath()}));
}

static std::unique_ptr<MapObjectBase> NewObject(ReliveTypes type, int x, int y, int w, int h)
{
    auto object = MapObjectBase::GetEditorFactoryRegistry().at(type).mNewFunc();
    object->mBaseTlv->mTopLeftX = static_cast<s16>(x);
    object->mBaseTlv->mTopLeftY = static_cast<s16>(y);
    object->mBaseTlv->mBottomRightX = static_cast<s16>(w);
    object->mBaseTlv->mBottomRightY = static_cast<s16>(h);
    return object;
}

TEST(SpritePlacement, ASligStandsAtTheBottomCentreOfItsRectangleFacingItsDirection)
{
    auto slig = NewObject(ReliveTypes::eSlig, 100, 200, 25, 50);
    static_cast<relive::Path_Slig&>(*slig->mBaseTlv).mFacing = relive::reliveXDirection::eLeft;
    static_cast<relive::Path_Slig&>(*slig->mBaseTlv).mScale = relive::reliveScale::eHalf;

    SpriteSpec spec;
    ASSERT_TRUE(SpritePlacement::SpecFor(*slig, GameType::eAe, spec));
    EXPECT_STREQ(spec.mGroup, "slig");
    EXPECT_STREQ(spec.mAnim, "Slig_Idle");
    EXPECT_EQ(spec.mObjX, 112);
    EXPECT_EQ(spec.mObjY, 250);
    EXPECT_EQ(spec.mScale, 0.5);
    EXPECT_TRUE(spec.mFlipX);
}

TEST(SpritePlacement, ThingsThatStandOnTheFloorUseTheirOwnAnchors)
{
    SpriteSpec spec;

    // AE: the Mudokon is drawn standing on the middle of the bottom of its rectangle.
    auto mud = NewObject(ReliveTypes::eMudokon, 100, 200, 40, 60);
    ASSERT_TRUE(SpritePlacement::SpecFor(*mud, GameType::eAe, spec));
    EXPECT_EQ(spec.mObjX, 120);
    EXPECT_EQ(spec.mObjY, 260);

    // Placed things (Placement.hpp) are all drawn at the bottom centre of their rectangle, in both games
    auto scrab = NewObject(ReliveTypes::eScrab, 100, 200, 40, 60);
    ASSERT_TRUE(SpritePlacement::SpecFor(*scrab, GameType::eAo, spec));
    // (a Scrab puts its x on the grid when it starts: the middle 120 becomes the AO grid position)
    EXPECT_EQ(spec.mObjX, SnapToXGrid_AO(FP_FromInteger(1), 120));
    EXPECT_EQ(spec.mObjY, 260);
    auto paramite = NewObject(ReliveTypes::eParamite, 100, 200, 40, 60);
    ASSERT_TRUE(SpritePlacement::SpecFor(*paramite, GameType::eAe, spec));
    EXPECT_EQ(spec.mObjX, 120);
    ASSERT_TRUE(SpritePlacement::SpecFor(*paramite, GameType::eAo, spec));
    EXPECT_EQ(spec.mObjX, 120);
    auto mine = NewObject(ReliveTypes::eMine, 100, 200, 25, 25);
    ASSERT_TRUE(SpritePlacement::SpecFor(*mine, GameType::eAe, spec));
    EXPECT_EQ(spec.mObjX, 112);
    EXPECT_EQ(spec.mObjY, 225);
    ASSERT_TRUE(SpritePlacement::SpecFor(*mine, GameType::eAo, spec));
    EXPECT_EQ(spec.mObjX, 112);
    EXPECT_EQ(spec.mObjY, 225);

    // A Glukkon has its own animation by type, and is AE only
    auto glukkon = NewObject(ReliveTypes::eGlukkon, 100, 200, 25, 25);
    static_cast<relive::Path_Glukkon&>(*glukkon->mBaseTlv).mGlukkonType = relive::Path_Glukkon::GlukkonTypes::eStoryPhleg;
    ASSERT_TRUE(SpritePlacement::SpecFor(*glukkon, GameType::eAe, spec));
    EXPECT_STREQ(spec.mAnim, "Glukkon_Phleg_Idle");
    EXPECT_EQ(spec.mObjY, 225);
    EXPECT_FALSE(SpritePlacement::SpecFor(*glukkon, GameType::eAo, spec));
}

TEST(SpritePlacement, ADoorIsDrawnWithItsThemeAtItsSnappedMiddleAndTheLevelsAdjustment)
{
    auto door = NewObject(ReliveTypes::eDoor, 1037, 400, 24, 60);
    auto& tlv = static_cast<relive::Path_Door&>(*door->mBaseTlv);
    tlv.mTheme = "Bonewerkz";
    tlv.mStartState = relive::Path_Door::DoorStates::eClosed;
    tlv.mDoorOffsetX = 2;
    SpriteSpec spec;
    // The theme's data is the model's to say (what the data directories have): the Bonewerkz doors sit 10 lower
    Model model;
    model.SetThemeFacts([](ThemedType, const std::string& theme)
    {
        ThemeFacts facts;
        facts.mImages = theme;
        facts.mYAdjust = theme == "Bonewerkz" ? 10 : 0;
        return facts;
    });
    ASSERT_TRUE(SpritePlacement::SpecFor(*door, GameType::eAe, spec, 0, &model));
    EXPECT_STREQ(spec.mGroup, "doors/Bonewerkz");
    EXPECT_STREQ(spec.mAnim, "Door_Closed");
    // The middle is 1049, which the AE grid puts at 1037; 12 above the bottom (460), 10 more for Bonewerkz
    EXPECT_EQ(spec.mObjX, 1037 + 2);
    EXPECT_EQ(spec.mObjY, 460 - 12 + 10);
}

TEST(SpritePlacement, TypesWithoutASpriteStayRectangles)
{
    SpriteSpec spec;
    EXPECT_FALSE(SpritePlacement::SpecFor(*NewObject(ReliveTypes::eDeathDrop, 0, 0, 25, 25), GameType::eAe, spec));
    // AE only types have no sprite in AO.
    EXPECT_FALSE(SpritePlacement::SpecFor(*NewObject(ReliveTypes::eGreeter, 0, 0, 25, 25), GameType::eAo, spec));
}

TEST(SpritePlacement, TheSpriteRectangleFollowsTheGamesDrawingCode)
{
    SpriteFrame frame;
    frame.mWidth = 80;
    frame.mHeight = 40;
    frame.mXOffset = -40;
    frame.mYOffset = -40;

    SpriteSpec spec;
    spec.mObjX = 1000;
    spec.mObjY = 500;

    // AE: x offsets and widths are picture pixels, 23 of 40 to a level unit (80 -> 46, -40 -> -23).
    QRectF r = SpritePlacement::SceneRect(spec, frame, GameType::eAe);
    EXPECT_DOUBLE_EQ(r.left(), 1000 - 23);
    EXPECT_DOUBLE_EQ(r.width(), 46);
    EXPECT_DOUBLE_EQ(r.top(), 500 - 40);
    EXPECT_DOUBLE_EQ(r.height(), 40);

    // AO: the offset is already in level units.
    r = SpritePlacement::SceneRect(spec, frame, GameType::eAo);
    EXPECT_DOUBLE_EQ(r.left(), 1000 - 40);
    EXPECT_DOUBLE_EQ(r.width(), 46);

    // Flipped: mirrored about the object's x.
    spec.mFlipX = true;
    r = SpritePlacement::SceneRect(spec, frame, GameType::eAe);
    EXPECT_DOUBLE_EQ(r.left(), 1000 - (-23 + 46));
    EXPECT_DOUBLE_EQ(r.right(), 1000 + 23);

    // Half scale: everything halves, and the top moves up one more.
    spec.mFlipX = false;
    spec.mScale = 0.5;
    r = SpritePlacement::SceneRect(spec, frame, GameType::eAe);
    EXPECT_DOUBLE_EQ(r.left(), 1000 - 11.5);
    EXPECT_DOUBLE_EQ(r.width(), 23);
    EXPECT_DOUBLE_EQ(r.top(), 500 - 20 - 1);
    EXPECT_DOUBLE_EQ(r.height(), 20);
}

// ---- where the game puts what the saved level does not place (DisplayPlacement.hpp); synthetic lines, no game data ----

static PathLine LineOf(eLineTypes type, s16 x1, s16 y1, s16 x2, s16 y2)
{
    PathLine line = {};
    line.mRect.x = x1;
    line.mRect.y = y1;
    line.mRect.w = x2;
    line.mRect.h = y2;
    line.mLineType = type;
    line.mPrevious = -1;
    line.mNext = -1;
    return line;
}

static DisplayPlacement::Object DisplayObject(const char* type, Placement::Game game, int x, int y, int w, int h)
{
    DisplayPlacement::Object o;
    o.mGame = game;
    o.mType = type;
    o.mKey = "{01010000-00000000-00000000-00000000}";
    o.mRect = {x, y, w, h};
    return o;
}

TEST(DisplayPlacement, AMovingBombIsOnTheTrackLineItsRayFindsAndErrorsWithoutOne)
{
    DisplayPlacement::Scene scene;
    scene.mLines.push_back(LineOf(eLineTypes::eTrackLine_8, 400, 370, 600, 370));
    const DisplayPlacement::Object bomb = DisplayObject("moving_bomb", Placement::Game::eAe, 411, 356, 24, 24);
    DisplayPlacement::Spot spot = DisplayPlacement::Where(bomb, scene);
    ASSERT_EQ(spot.mOutcome, DisplayPlacement::Outcome::eAt);
    // Both coordinates are the hit point of the (24, 24) ray (Collisions.cpp:252-259 cuts the y a little above the line)
    EXPECT_NEAR(spot.X(), 424.0, 1.0);
    EXPECT_NEAR(spot.Y(), 370.0, 1.0);

    // Another floor does not count: only track lines
    scene.mLines[0].mLineType = eLineTypes::eFloor_0;
    spot = DisplayPlacement::Where(bomb, scene);
    EXPECT_EQ(spot.mOutcome, DisplayPlacement::Outcome::eNoHit);
    EXPECT_FALSE(spot.mReason.empty());
    EXPECT_EQ(spot.X(), 411.0);
    EXPECT_EQ(spot.Y(), 356.0);
}

TEST(DisplayPlacement, ABatAndAFlyingSligStandOnTheFirstEndOfTheLineAcrossTheirRectangle)
{
    DisplayPlacement::Scene scene;
    scene.mLines.push_back(LineOf(eLineTypes::eTrackLine_8, 300, 250, 400, 260));
    const DisplayPlacement::Spot bat = DisplayPlacement::Where(DisplayObject("bat", Placement::Game::eAo, 280, 200, 100, 100), scene);
    ASSERT_EQ(bat.mOutcome, DisplayPlacement::Outcome::eAt);
    EXPECT_EQ(bat.X(), 300.0);
    EXPECT_EQ(bat.Y(), 250.0);
    const DisplayPlacement::Spot slig = DisplayPlacement::Where(DisplayObject("flying_slig", Placement::Game::eAe, 280, 200, 100, 100), scene);
    ASSERT_EQ(slig.mOutcome, DisplayPlacement::Outcome::eAt);
    EXPECT_EQ(slig.X(), 300.0);
    EXPECT_EQ(slig.Y(), 250.0);
    // Without the line: the flying Slig is left at the middle of the top, and says so
    const DisplayPlacement::Spot lost = DisplayPlacement::Where(DisplayObject("flying_slig", Placement::Game::eAe, 280, 200, 100, 100), DisplayPlacement::Scene());
    EXPECT_EQ(lost.mOutcome, DisplayPlacement::Outcome::eNoHit);
    EXPECT_EQ(lost.X(), 330.0);
    EXPECT_EQ(lost.Y(), 200.0);
}

TEST(DisplayPlacement, ATrapDoorIsTheMiddleOfItsTopAndDropsByItsPictureLikeTheGameDoes)
{
    const DisplayPlacement::Scene scene;
    DisplayPlacement::Object door = DisplayObject("trap_door", Placement::Game::eAe, 100, 200, 50, 24);
    door.mFacts["bound_min_y"] = "83";
    DisplayPlacement::Spot spot = DisplayPlacement::Where(door, scene);
    EXPECT_EQ(spot.X(), 125.0);
    EXPECT_EQ(spot.Y(), 283.0);
    door.mHalfScale = true;
    EXPECT_EQ(DisplayPlacement::Where(door, scene).Y(), 241.0);
    // AO: the picture is by level
    // The picture is the theme's: its bound is a fact of the object
    door = DisplayObject("trap_door", Placement::Game::eAo, 100, 200, 50, 24);
    door.mFacts["bound_min_y"] = "81";
    EXPECT_EQ(DisplayPlacement::Where(door, scene).Y(), 281.0);
    door.mFacts["bound_min_y"] = "1";
    EXPECT_EQ(DisplayPlacement::Where(door, scene).Y(), 201.0);
    door.mFacts["bound_min_y"] = "23";
    EXPECT_EQ(DisplayPlacement::Where(door, scene).Y(), 223.0);
}

TEST(DisplayPlacement, ALiftThatIsNotAStartPointStandsAtTheStartPointOfItsId)
{
    DisplayPlacement::Scene scene;
    auto lift = [](const char* key, int x, int y, bool start, int camY)
    {
        DisplayPlacement::PlatformTlv p;
        p.mTlv.mKey = key;
        p.mTlv.mRect = {x, y, 50, 24};
        p.mTlv.mIsLift = true;
        p.mTlv.mLiftId = 7;
        p.mTlv.mIsStartPoint = start;
        p.mTlv.mCameraX = 1;
        p.mTlv.mCameraY = camY;
        p.mBoundMinY = 66;
        return p;
    };
    scene.mPlatforms.push_back(lift("{01010000-0-0-0}", 400, 300, false, 1));
    scene.mPlatforms.push_back(lift("{02010000-0-0-0}", 402, 600, true, 2));
    DisplayPlacement::Object o = DisplayObject("lift_point", Placement::Game::eAe, 400, 300, 50, 24);
    o.mCameraX = 1;
    o.mCameraY = 1;
    o.mFacts["lift_point_id"] = "7";
    const DisplayPlacement::Spot spot = DisplayPlacement::Where(o, scene);
    ASSERT_EQ(spot.mOutcome, DisplayPlacement::Outcome::eAt);
    // The start point's middle (427) on the grid, its top plus the platform picture's 66
    EXPECT_EQ(spot.Y(), 666.0);
    EXPECT_EQ(spot.X(), SnapToXGrid_AE(FP_FromInteger(1), 427));
}

TEST(DisplayPlacement, WhatTheGameDecidesAtRunTimeSaysSoAndStaysAtTheRectangle)
{
    const DisplayPlacement::Spot item = DisplayPlacement::Where(DisplayObject("falling_item", Placement::Game::eAe, 10, 20, 24, 24), DisplayPlacement::Scene());
    EXPECT_EQ(item.mOutcome, DisplayPlacement::Outcome::eRuntime);
    EXPECT_FALSE(item.mReason.empty());
    EXPECT_EQ(item.X(), 10.0);
    DisplayPlacement::Object dove = DisplayObject("dove", Placement::Game::eAo, 10, 20, 24, 24);
    EXPECT_EQ(DisplayPlacement::Where(dove, DisplayPlacement::Scene()).mOutcome, DisplayPlacement::Outcome::eRuntime);
    dove.mFacts["pixel_perfect"] = "true";
    const DisplayPlacement::Spot perfect = DisplayPlacement::Where(dove, DisplayPlacement::Scene());
    EXPECT_EQ(perfect.mOutcome, DisplayPlacement::Outcome::eAt);
    EXPECT_EQ(perfect.Y(), 30.0);
}

TEST(SpritePlacement, NewTypesStandAtTheBottomCentreOrTheTopLeftOfTheirRectangle)
{
    SpriteSpec spec;
    auto lever = NewObject(ReliveTypes::eLever, 100, 200, 40, 24);
    ASSERT_TRUE(SpritePlacement::SpecFor(*lever, GameType::eAe, spec));
    EXPECT_STREQ(spec.mAnim, "Lever_Idle");
    EXPECT_EQ(spec.mObjX, 120);
    EXPECT_EQ(spec.mObjY, 224);
    ASSERT_TRUE(SpritePlacement::SpecFor(*lever, GameType::eAo, spec));
    EXPECT_STREQ(spec.mAnim, "Lever_Idle");
    auto wall = NewObject(ReliveTypes::eElectricWall, 100, 200, 24, 24);
    ASSERT_TRUE(SpritePlacement::SpecFor(*wall, GameType::eAo, spec));
    EXPECT_STREQ(spec.mAnim, "Electric_Wall");
    EXPECT_EQ(spec.mObjX, 100);
    EXPECT_EQ(spec.mObjY, 200);
    // A type that needs the level data has no sprite without a model
    auto trapDoor = NewObject(ReliveTypes::eTrapDoor, 100, 200, 50, 24);
    EXPECT_FALSE(SpritePlacement::SpecFor(*trapDoor, GameType::eAe, spec));
}

TEST(SpritePlacement, ObjectsWithTheirOwnAnchorsAndTheLevelsDefaultAnimations)
{
    SpriteSpec spec;
    // Without a model there is no theme data: the TLV's theme as it is
    auto slam = NewObject(ReliveTypes::eSlamDoor, 100, 200, 24, 24);
    static_cast<relive::Path_SlamDoor&>(*slam->mBaseTlv).mStartClosed = true;
    ASSERT_TRUE(SpritePlacement::SpecFor(*slam, GameType::eAe, spec));
    EXPECT_STREQ(spec.mAnim, "SlamDoor_Closed");
    EXPECT_EQ(spec.mObjX, 112);
    EXPECT_EQ(spec.mObjY, 224);
    auto foot = NewObject(ReliveTypes::eFootSwitch, 100, 200, 24, 24);
    ASSERT_TRUE(SpritePlacement::SpecFor(*foot, GameType::eAe, spec));
    EXPECT_STREQ(spec.mAnim, "FootSwitch_Idle");
    // AO's pull ring is the Desert one in every level but the three Rupture Farms ones
    auto ring = NewObject(ReliveTypes::ePullRingRope, 100, 200, 24, 24);
    // (needs the model's level; without one the display rule is not asked and there is no sprite)
    EXPECT_FALSE(SpritePlacement::SpecFor(*ring, GameType::eAo, spec));
    auto orb = NewObject(ReliveTypes::eSecurityOrb, 100, 200, 24, 24);
    ASSERT_TRUE(SpritePlacement::SpecFor(*orb, GameType::eAe, spec));
    EXPECT_EQ(spec.mObjX, 100);
    EXPECT_EQ(spec.mObjY, 200);
    auto mine = NewObject(ReliveTypes::eTimedMine, 100, 200, 24, 44);
    ASSERT_TRUE(SpritePlacement::SpecFor(*mine, GameType::eAo, spec));
    EXPECT_EQ(spec.mObjX, 112);
    EXPECT_EQ(spec.mObjY, 224);
}

// ---- the LCD text (LcdPreview.hpp), laid out by relive_lib/LcdLayout ----

TEST(LcdPreview, AScreenShowsItsMessageFromTheFirstWordClippedToItsWindow)
{
    auto screen = NewObject(ReliveTypes::eLCDScreen, 400, 300, 120, 22);
    static_cast<relive::Path_LCDScreen&>(*screen->mBaseTlv).mMessageId1 = 2; // "Work! Do it!"
    LcdPreview preview;
    ASSERT_TRUE(LcdPreview::For(*screen, GameType::eAe, preview));
    EXPECT_EQ(preview.mSheet, QString("ledfont_1"));
    // "Work! Do it!" is 10 glyphs (the blanks make none), the first at the left of the window
    EXPECT_EQ(preview.mQuads.size(), 10u);
    EXPECT_NEAR(preview.mQuads.front().mDest.left(), 400.0, 1.0);
    ASSERT_TRUE(preview.mHasClip);
    EXPECT_NEAR(preview.mClip.left(), 400.0, 1.0);
    EXPECT_NEAR(preview.mClip.width(), 120.0, 2.0);
    EXPECT_TRUE(preview.mTooltip.contains("Work! Do it!"));
    EXPECT_TRUE(preview.mTooltip.contains("message 2"));

    // Another message id, another text
    static_cast<relive::Path_LCDScreen&>(*screen->mBaseTlv).mMessageId1 = 1;
    LcdPreview other;
    ASSERT_TRUE(LcdPreview::For(*screen, GameType::eAe, other));
    EXPECT_TRUE(other.mTooltip.contains("equal opportunity"));
    EXPECT_NE(other.mQuads.size(), preview.mQuads.size());
}

TEST(LcdPreview, ABoardAndTheCountersShowDigitsAndSayTheGameFillsThemInWhileItRuns)
{
    SpriteSpec unused;
    auto board = NewObject(ReliveTypes::eLCDStatusBoard, 100, 100, 100, 60);
    static_cast<relive::Path_LCDStatusBoard&>(*board->mBaseTlv).mNumberOfMuds = 12;
    LcdPreview preview;
    ASSERT_TRUE(LcdPreview::For(*board, GameType::eAe, preview));
    EXPECT_EQ(preview.mSheet, QString("ledfont_red"));
    EXPECT_FALSE(preview.mQuads.empty());
    EXPECT_FALSE(preview.mHasClip);
    EXPECT_TRUE(preview.mTooltip.contains("while it runs"));
    ASSERT_TRUE(LcdPreview::For(*board, GameType::eAo, preview));
    EXPECT_FALSE(preview.mQuads.empty());

    auto gas = NewObject(ReliveTypes::eGasCountDown, 100, 100, 50, 20);
    static_cast<relive::Path_GasCountDown&>(*gas->mBaseTlv).mGasCountdownTimer = 75;
    ASSERT_TRUE(LcdPreview::For(*gas, GameType::eAe, preview));
    EXPECT_EQ(preview.mQuads.size(), 5u); // "01:15": four digits and the colon
    auto meter = NewObject(ReliveTypes::eColourfulMeter, 100, 100, 50, 20);
    ASSERT_TRUE(LcdPreview::For(*meter, GameType::eAe, preview));
    auto& meterTlv = static_cast<relive::Path_ColourfulMeter&>(*meter->mBaseTlv);
    meterTlv.mStartFilled = false;
    meterTlv.mNumberOfMeterBars = 5;
    ASSERT_TRUE(LcdPreview::For(*meter, GameType::eAe, preview));
    EXPECT_EQ(preview.mSheet, QString("ledfont_colourful_meter"));
    EXPECT_FALSE(preview.mQuads.empty()); // all meters on: the countdown can show
    EXPECT_EQ(preview.mPolys.size(), 19u); // and the gauge, capped at its 19 bars
    // A start-filled meter: the gauge but never the countdown
    meterTlv.mStartFilled = true;
    ASSERT_TRUE(LcdPreview::For(*meter, GameType::eAe, preview));
    EXPECT_TRUE(preview.mQuads.empty());
    EXPECT_EQ(preview.mPolys.size(), 19u);
    EXPECT_TRUE(preview.mTooltip.contains("never shows the countdown"));

    // A type with no text
    auto mine = NewObject(ReliveTypes::eMine, 0, 0, 25, 25);
    EXPECT_FALSE(LcdPreview::For(*mine, GameType::eAe, preview));
}


// ---- Play from here: the temporary mod, and what is left alone ----

static void WriteFile(const QString& path, const QByteArray& content)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(content);
}

static QByteArray ReadFile(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<missing>");
}

struct PlayFixture final
{
    QTemporaryDir mDir;
    QString mData, mEngine, mPathDir;
    PlayFixture()
    {
        mData = mDir.path() + "/data";
        mEngine = mDir.path() + "/relive";
        mPathDir = mData + "/relive_data/ae/levels/mines/6";
        WriteFile(mEngine, "#!/bin/sh\n");
        WriteFile(mPathDir + "/path.json", "SAVED");
        WriteFile(mPathDir + "/2.png", "picture");
    }
    PlayFromHere::Request Request() const
    {
        PlayFromHere::Request r;
        r.mEngine = mEngine;
        r.mDataDir = mData;
        r.mLevel = "mines";
        r.mPath = 6;
        r.mCamera = "2";
        r.mPathDirectory = mPathDir;
        r.mPathJson = "UNSAVED EDIT";
        return r;
    }
};

TEST(PlayFromHere, TheEditorsPathGoesInATemporaryModAndTheSavedFileIsNotTouched)
{
    PlayFixture fixture;
    auto request = fixture.Request();
    request.mPosition = std::make_pair(1684, 840);
    const PlayFromHere::Prepared p = PlayFromHere::Prepare(request);
    ASSERT_TRUE(p.mOk) << p.mError.toStdString();
    ASSERT_EQ(p.mArguments.size(), 3);
    EXPECT_EQ(p.mArguments[0], "-AE");
    EXPECT_TRUE(p.mArguments[1].startsWith("-mod=_editor_play_"));
    EXPECT_EQ(p.mArguments[2], "-start=mines,6,2,1684,840");
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/levels/mines/6/path.json"), QByteArray("UNSAVED EDIT"));
    // The picture beside the path file comes along
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/levels/mines/6/2.png"), QByteArray("picture"));
    EXPECT_TRUE(ReadFile(p.mOverlayDirectory + "/modinfo.json").contains("AE"));
    // What the user saved is as it was
    EXPECT_EQ(ReadFile(fixture.mPathDir + "/path.json"), QByteArray("SAVED"));

    // Removing the temporary mod removes it and nothing it links to
    PlayFromHere::RemoveOverlay(p.mOverlayDirectory);
    EXPECT_FALSE(QFileInfo(p.mOverlayDirectory).exists());
    EXPECT_EQ(ReadFile(fixture.mPathDir + "/2.png"), QByteArray("picture"));
    EXPECT_EQ(ReadFile(fixture.mPathDir + "/path.json"), QByteArray("SAVED"));
}

TEST(PlayFromHere, AnOpenModsFilesAreLinkedInAndItsPathFileIsReplacedOnlyInTheOverlay)
{
    PlayFixture fixture;
    const QString mod = fixture.mData + "/relive_data/mods/mine";
    WriteFile(mod + "/modinfo.json", "{}");
    WriteFile(mod + "/animations/x/y.json", "anim");
    WriteFile(mod + "/levels/mines/6/path.json", "MOD SAVED");
    WriteFile(mod + "/levels/mines/5/path.json", "OTHER PATH");
    WriteFile(mod + "/levels/rupture_farms/1/path.json", "OTHER LEVEL");
    auto request = fixture.Request();
    request.mModDirectory = mod;
    request.mPathDirectory = mod + "/levels/mines/6";
    const PlayFromHere::Prepared p = PlayFromHere::Prepare(request);
    ASSERT_TRUE(p.mOk) << p.mError.toStdString();
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/animations/x/y.json"), QByteArray("anim"));
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/levels/mines/5/path.json"), QByteArray("OTHER PATH"));
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/levels/rupture_farms/1/path.json"), QByteArray("OTHER LEVEL"));
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/levels/mines/6/path.json"), QByteArray("UNSAVED EDIT"));
    EXPECT_EQ(ReadFile(mod + "/levels/mines/6/path.json"), QByteArray("MOD SAVED"));
    EXPECT_EQ(p.mArguments.last(), "-start=mines,6,2");
    PlayFromHere::RemoveOverlay(p.mOverlayDirectory);
    EXPECT_EQ(ReadFile(mod + "/animations/x/y.json"), QByteArray("anim"));
    EXPECT_EQ(ReadFile(mod + "/levels/mines/5/path.json"), QByteArray("OTHER PATH"));
}

TEST(PlayFromHere, TheLevelsUnsavedValuesAreWrittenIntoTheTemporaryModNotOverTheUsersFile)
{
    PlayFixture fixture;
    const QString mod = fixture.mData + "/relive_data/mods/mine";
    WriteFile(mod + "/modinfo.json", "{}");
    WriteFile(mod + "/levels/mines/6/path.json", "MOD SAVED");
    WriteFile(mod + "/levels/mines/level_info.json", "{\"reverb\":1}");
    auto request = fixture.Request();
    request.mModDirectory = mod;
    request.mPathDirectory = mod + "/levels/mines/6";
    request.mLevelInfoJson = "{\"reverb\":9}";
    const PlayFromHere::Prepared p = PlayFromHere::Prepare(request);
    ASSERT_TRUE(p.mOk) << p.mError.toStdString();
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/levels/mines/level_info.json"), QByteArray("{\"reverb\":9}"));
    EXPECT_EQ(ReadFile(mod + "/levels/mines/level_info.json"), QByteArray("{\"reverb\":1}")) << "the user's file is not written through the link";
    PlayFromHere::RemoveOverlay(p.mOverlayDirectory);
    EXPECT_EQ(ReadFile(mod + "/levels/mines/level_info.json"), QByteArray("{\"reverb\":1}"));
}

TEST(PlayFromHere, AClearErrorWhenTheGameOrItsDataOrTheLevelIsMissing)
{
    PlayFixture fixture;
    auto noEngine = fixture.Request();
    noEngine.mEngine = fixture.mDir.path() + "/nope";
    EXPECT_FALSE(PlayFromHere::Prepare(noEngine).mOk);
    EXPECT_TRUE(PlayFromHere::Prepare(noEngine).mError.contains("not found"));
    auto noData = fixture.Request();
    noData.mDataDir = fixture.mDir.path() + "/empty";
    EXPECT_TRUE(PlayFromHere::Prepare(noData).mError.contains("data directory"));
    auto noLevel = fixture.Request();
    noLevel.mLevel.clear();
    EXPECT_TRUE(PlayFromHere::Prepare(noLevel).mError.contains("level"));
    // Nothing was left behind by the refusals
    EXPECT_FALSE(QDir(fixture.mData + "/relive_data/mods").exists());
}

TEST(PlayFromHere, FindsTheEngineBesideTheEditorAndTheDataFromTheModOrTheEngine)
{
    PlayFixture fixture;
    EXPECT_EQ(PlayFromHere::FindEngine(fixture.mEngine, "/nowhere"), fixture.mEngine);
    EXPECT_EQ(PlayFromHere::FindEngine("", fixture.mDir.path()), fixture.mDir.path() + "/relive");
    EXPECT_EQ(PlayFromHere::FindEngine("/not/there", "/nowhere"), QString());
    EXPECT_EQ(PlayFromHere::FindDataDir("", "", fixture.mData + "/relive_data/mods/m", ""), QString());
    QDir().mkpath(fixture.mData + "/relive_data/mods/m");
    EXPECT_EQ(PlayFromHere::FindDataDir("", "", fixture.mData + "/relive_data/mods/m", ""), fixture.mData);
    EXPECT_EQ(PlayFromHere::FindDataDir("", "", "", fixture.mData + "/relive"), fixture.mData);
    EXPECT_EQ(PlayFromHere::FindDataDir("", fixture.mData, "/x", ""), fixture.mData);
}

TEST(PlayFromHere, APictureChangedInTheEditorReachesTheTemporaryModAndTheFileOnDiskDoesNot)
{
    PlayFixture fixture;
    QImage onDisk(4, 4, QImage::Format_ARGB32);
    onDisk.fill(Qt::red);
    ASSERT_TRUE(onDisk.save(fixture.mPathDir + "/3.png", "PNG"));
    QImage changed(4, 4, QImage::Format_ARGB32);
    changed.fill(Qt::blue);
    QImage fresh(4, 4, QImage::Format_ARGB32);
    fresh.fill(Qt::green);
    auto request = fixture.Request();
    request.mImages = {{"3.png", changed}, {"4.png", fresh}};
    request.mTexts = {{"4.json", QByteArray("{\"layers\":[]}")}};
    const PlayFromHere::Prepared p = PlayFromHere::Prepare(request);
    ASSERT_TRUE(p.mOk) << p.mError.toStdString();
    EXPECT_EQ(QImage(p.mOverlayDirectory + "/levels/mines/6/3.png").pixelColor(0, 0), QColor(Qt::blue));
    EXPECT_EQ(QImage(p.mOverlayDirectory + "/levels/mines/6/4.png").pixelColor(0, 0), QColor(Qt::green));
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/levels/mines/6/4.json"), QByteArray("{\"layers\":[]}"));
    // The user's file is still the red one, and an unchanged picture is the linked file
    EXPECT_EQ(QImage(fixture.mPathDir + "/3.png").pixelColor(0, 0), QColor(Qt::red));
    EXPECT_EQ(ReadFile(p.mOverlayDirectory + "/levels/mines/6/2.png"), QByteArray("picture"));
}

// AO's lights are drawn from LightLayout, the call the game's DoorLight makes: centred on the corner at the TLV's size, blended; the star is not drawn.
TEST(SpritePlacement, ALightIsDrawnFromLightLayoutStretchedToItsSizeAndBlended)
{
    auto glow = NewObject(ReliveTypes::eLightEffect, 573, 168, 24, 24);
    static_cast<relive::Path_LightEffect&>(*glow->mBaseTlv).mType = relive::Path_LightEffect::Type::GoldGlow;
    static_cast<relive::Path_LightEffect&>(*glow->mBaseTlv).mSize = 24;
    SpriteSpec spec;
    ASSERT_TRUE(SpritePlacement::SpecFor(*glow, GameType::eAo, spec));
    EXPECT_STREQ(spec.mGroup, "ungrouped");
    EXPECT_EQ(spec.mAnim, std::string("GoldGlow"));
    EXPECT_EQ(spec.mStretchW, 24.0);
    EXPECT_EQ(spec.mObjX, 573 - 12);
    EXPECT_EQ(spec.mObjY, 168 - 12);
    EXPECT_TRUE(spec.mIgnoreOffset);
    EXPECT_EQ(spec.mBlend, 3);
    SpriteFrame frame;
    frame.mWidth = 19;
    frame.mHeight = 15;
    const QRectF rect = SpritePlacement::SceneRect(spec, frame, GameType::eAo);
    EXPECT_EQ(rect, QRectF(561, 156, 24, 24));

    static_cast<relive::Path_LightEffect&>(*glow->mBaseTlv).mType = relive::Path_LightEffect::Type::Star;
    SpriteSpec star;
    EXPECT_FALSE(SpritePlacement::SpecFor(*glow, GameType::eAo, star));
    // A background animation takes the TLV's blend
    auto bg = NewObject(ReliveTypes::eBackgroundAnimation, 10, 10, 40, 40);
    static_cast<relive::Path_BackgroundAnimation&>(*bg->mBaseTlv).mIsSemiTrans = true;
    static_cast<relive::Path_BackgroundAnimation&>(*bg->mBaseTlv).mSemiTransMode = relive::TBlendModes::eBlend_1;
    SpriteSpec bgSpec;
    ASSERT_TRUE(SpritePlacement::SpecFor(*bg, GameType::eAe, bgSpec));
    EXPECT_EQ(bgSpec.mBlend, 1);
}


// ---- The drill motion preview: the game's DrillMotion, stepped from the TLV ----

static relive::Path_Drill TestDrill()
{
    relive::Path_Drill tlv;
    tlv.mTopLeftX = 100;
    tlv.mTopLeftY = 100;
    // The editor's TLV: the bottom right fields are the size
    tlv.mBottomRightX = 24;
    tlv.mBottomRightY = 100;
    tlv.mDrillDirection = relive::Path_Drill::DrillDirection::eDown;
    tlv.mDrillBehavior = relive::Path_Drill::DrillBehavior::eNotInteractable;
    tlv.mOnSpeed = 5;
    tlv.mOnMinPauseTime = 20;
    tlv.mOnMaxPauseTime = 40;
    tlv.mStartStateOn = true;
    return tlv;
}

TEST(DrillPreview, ThePeriodIsTheStrokeOutAndBackPlusThePauseAndFollowsTheSpeed)
{
    relive::Path_Drill tlv = TestDrill();
    const DrillPreview::Result slow = DrillPreview::Compute(tlv, false, DrillPreview::Pause::eMinimum);
    // 100 units at 5 a frame: 20 frames out and 20 back, a pause of 20 and one more frame to start
    EXPECT_EQ(slow.mStrokeFrames, 40);
    EXPECT_EQ(slow.mPeriodFrames, 40 + 20 + 1);
    // Travel: the bottom is at the rectangle's bottom, the top 100 above it
    EXPECT_DOUBLE_EQ(slow.mY0, 200.0);
    EXPECT_DOUBLE_EQ(slow.mY1, 100.0);
    EXPECT_DOUBLE_EQ(slow.mX0, 112.0);
    tlv.mOnSpeed = 10;
    const DrillPreview::Result fast = DrillPreview::Compute(tlv, false, DrillPreview::Pause::eMinimum);
    EXPECT_EQ(fast.mStrokeFrames, 20);
    EXPECT_EQ(fast.mPeriodFrames, 20 + 20 + 1);
    EXPECT_LT(fast.mPeriodFrames, slow.mPeriodFrames);
    // The longest pause
    EXPECT_EQ(DrillPreview::Compute(tlv, false, DrillPreview::Pause::eMaximum).mPeriodFrames, 20 + 40 + 1);
}

TEST(DrillPreview, ADrillOnASwitchDoesNotMoveUntilTheSwitchIsOn)
{
    relive::Path_Drill tlv = TestDrill();
    tlv.mDrillBehavior = relive::Path_Drill::DrillBehavior::eToggle;
    tlv.mStartStateOn = false;
    EXPECT_EQ(DrillPreview::Compute(tlv, false, DrillPreview::Pause::eMinimum).mFirstStart, -1);
    EXPECT_GT(DrillPreview::Compute(tlv, true, DrillPreview::Pause::eMinimum).mFirstStart, 0);
}

// The themes the editor offers (SpriteContext::ThemeNames: Themes::List over the data roots, the mod's first). Needs converted data and a mod with a lift theme of its own:
//   RELIVE_EDITOR_GAME_DATA = the directory with relive_data in it, RELIVE_EDITOR_THEME_MOD = a mod directory under relive_data/mods with animations/lifts/<Name>/
// Skipped when either is not set.
TEST(SpriteContext, TheEditorsThemeListHasTheModsThemeBesideTheGames)
{
    const QString data = qEnvironmentVariable("RELIVE_EDITOR_GAME_DATA");
    const QString mod = qEnvironmentVariable("RELIVE_EDITOR_THEME_MOD");
    if (data.isEmpty() || mod.isEmpty())
    {
        std::printf("skipped: RELIVE_EDITOR_GAME_DATA and RELIVE_EDITOR_THEME_MOD are not both set\n");
        return;
    }
    auto fs = std::make_shared<FileSystem>();
    SpriteContext sprites(fs);
    sprites.SetLocation(mod, data);
    const std::vector<std::string> names = sprites.ThemeNames(GameType::eAe, ThemedType::eLiftPoint);
    std::string all;
    for (const std::string& n : names)
    {
        all += n + " ";
    }
    std::printf("AE lifts with the mod: %s\n", all.c_str());
    EXPECT_NE(std::find(names.begin(), names.end(), "Neon"), names.end());
    EXPECT_NE(std::find(names.begin(), names.end(), "Mines"), names.end());
    // Without the mod, no Neon
    sprites.SetLocation(QString(), data);
    const std::vector<std::string> plain = sprites.ThemeNames(GameType::eAe, ThemedType::eLiftPoint);
    EXPECT_EQ(std::find(plain.begin(), plain.end(), "Neon"), plain.end());
}


// ---- The theme row: a drop-down of what is on disk, the value kept when it is not ----

TEST(ThemeProperty, TheListIsWhatTheDiskHasAndAVanishedValueStaysAsAnError)
{
    bool missing = false;
    auto entries = ThemeProperty::Entries({"Feeco", "Mines"}, "Mines", missing);
    EXPECT_FALSE(missing);
    EXPECT_EQ(entries, (std::vector<std::string>{"Feeco", "Mines"}));
    // A value the disk does not have (a mod that was removed) is not dropped: it is in the list, last, as missing
    entries = ThemeProperty::Entries({"Feeco", "Mines"}, "Neon", missing);
    EXPECT_TRUE(missing);
    EXPECT_EQ(entries, (std::vector<std::string>{"Feeco", "Mines", "Neon"}));
    // An empty value is not an error (the type's default)
    ThemeProperty::Entries({"Feeco"}, "", missing);
    EXPECT_FALSE(missing);
}

TEST(SpriteContext, TheFixtureHasThreeDoorThemesAndTheListIsScannedOnEveryCall)
{
    auto fs = std::make_shared<FileSystem>();
    SpriteContext sprites(fs);
    sprites.SetLocation(QString(), Fixtures() + QStringLiteral("/theme_data"));
    const auto names = sprites.ThemeNames(GameType::eAe, ThemedType::eDoor);
    EXPECT_EQ(names, (std::vector<std::string>{"BarracksMetal", "Feeco", "Mines"}));
}

// ---- which pictures follow a direction property (fb1 item 7) ----
//
// For each type that has a direction, side or facing property, the property is set to its two values and the picture's flip is asked for. FOLLOWS: the flip differs. A type that has no
// picture without a level (SpecFor false) or whose picture has no side is named in the output and is not an error. The list is the survey the answer to the user is made from.

namespace
{
    struct DirectionCase
    {
        const char* mName;
        ReliveTypes mType;
        GameType mGame;
        std::function<void(MapObjectBase&, bool)> mSet;
        // The picture is expected to flip with the property (the others are listed, not checked: some need the model, a drill's picture flips with its direction in SpritePlacement.cpp:448)
        bool mExpectFlip;
    };

    template <class T>
    static T& Tlv(MapObjectBase& object)
    {
        return static_cast<T&>(*object.mBaseTlv);
    }
}

TEST(SpritePlacement, EveryPictureWhoseTypeHasADirectionFollowsItOrIsListed)
{
    using relive::reliveXDirection;
    const std::vector<DirectionCase> cases = {
        {"slig facing", ReliveTypes::eSlig, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Slig>(o).mFacing = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"slog facing", ReliveTypes::eSlog, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Slog>(o).mFacing = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"mudokon facing", ReliveTypes::eMudokon, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Mudokon>(o).mFacing = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"fleech facing", ReliveTypes::eFleech, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Fleech>(o).mFacing = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"glukkon facing", ReliveTypes::eGlukkon, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Glukkon>(o).mFacing = l ? relive::Path_Glukkon::Facing::eLeft : relive::Path_Glukkon::Facing::eRight; }, true},
        {"greeter facing", ReliveTypes::eGreeter, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Greeter>(o).mFacing = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"flying slig facing", ReliveTypes::eFlyingSlig, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_FlyingSlig>(o).mFacing = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"drill direction", ReliveTypes::eDrill, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Drill>(o).mDrillDirection = l ? relive::Path_Drill::DrillDirection::eLeft : relive::Path_Drill::DrillDirection::eRight; }, false},
        {"train door direction", ReliveTypes::eTrainDoor, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_TrainDoor>(o).mDirection = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"rolling ball stopper direction", ReliveTypes::eRollingBallStopper, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_RollingBallStopper>(o).mStopDirection = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"bell hammer direction (AO)", ReliveTypes::eBellHammer, GameType::eAo, [](MapObjectBase& o, bool l) { Tlv<relive::Path_BellHammer>(o).mDirection = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, true},
        {"slurg facing", ReliveTypes::eSlurg, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Slurg>(o).mFacing = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, false},
        {"crawling slig direction", ReliveTypes::eCrawlingSlig, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_CrawlingSlig>(o).mCrawlDirection = l ? relive::Path_CrawlingSlig::CrawlDirection::eLeft : relive::Path_CrawlingSlig::CrawlDirection::eRight; }, false},
        {"motion detector initial direction", ReliveTypes::eMotionDetector, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_MotionDetector>(o).mInitialMoveDirection = l ? relive::Path_MotionDetector::InitialMoveDirection::eLeft : relive::Path_MotionDetector::InitialMoveDirection::eRight; }, false},
        {"boom machine pipe side", ReliveTypes::eBoomMachine, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_BoomMachine>(o).mPipeSide = l ? relive::Path_BoomMachine::PipeSide::eLeft : relive::Path_BoomMachine::PipeSide::eRight; }, false},
        {"explosion set start direction", ReliveTypes::eExplosionSet, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_ExplosionSet>(o).mStartDirection = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, false},
        {"meat sack fall direction", ReliveTypes::eMeatSack, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_MeatSack>(o).mMeatFallDirection = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, false},
        {"rolling ball direction", ReliveTypes::eRollingBall, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_RollingBall>(o).mRollDirection = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, false},
        {"door exit direction", ReliveTypes::eDoor, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_Door>(o).mExitDirection = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, false},
        {"trap door direction", ReliveTypes::eTrapDoor, GameType::eAe, [](MapObjectBase& o, bool l) { Tlv<relive::Path_TrapDoor>(o).mDirection = l ? reliveXDirection::eLeft : reliveXDirection::eRight; }, false},
    };
    for (const DirectionCase& c : cases)
    {
        auto object = NewObject(c.mType, 100, 200, 40, 60);
        SpriteSpec left;
        SpriteSpec right;
        c.mSet(*object, true);
        const bool hasLeft = SpritePlacement::SpecFor(*object, c.mGame, left);
        c.mSet(*object, false);
        const bool hasRight = SpritePlacement::SpecFor(*object, c.mGame, right);
        const bool follows = hasLeft && hasRight && (left.mFlipX != right.mFlipX || left.mObjX != right.mObjX || std::string(left.mAnim) != right.mAnim);
        std::printf("DIRECTION %-34s %s\n", c.mName, !hasLeft ? "no picture without a model or level" : (follows ? "FOLLOWS" : "picture does not change"));
        if (c.mExpectFlip)
        {
            EXPECT_TRUE(follows) << c.mName << " has a picture that should follow its direction";
        }
    }
}

#include "../../../relive_lib/ObjectInit/DisplayPlacement.hpp"
TEST(DisplayPlacementStatusLight, AStatusLightHasARuleAndIsPlacedByStatusLightInit)
{
    EXPECT_TRUE(DisplayPlacement::HasRule(Placement::Game::eAe, "status_light"));
    DisplayPlacement::Object o;
    o.mGame = Placement::Game::eAe;
    o.mType = "status_light";
    o.mRect = {100, 200, 25, 20};
    o.mFacts["ignore_grid_snapping"] = "true";
    DisplayPlacement::Scene scene;
    const DisplayPlacement::Spot spot = DisplayPlacement::Where(o, scene);
    EXPECT_NE(spot.mOutcome, DisplayPlacement::Outcome::eNone) << "the light is drawn where the game puts it, not left to its rectangle";
    EXPECT_EQ(spot.X(), 112.0) << "ignoring the grid: the middle of the rectangle";
    EXPECT_EQ(spot.Y(), 210.0);
}

#include "SpriteLoader.hpp"
TEST(SpriteOpaque, AMostlyEmptyFrameIsSparseAndAnEndIsAimedAtTheNearestOpaquePixel)
{
    // an open trap door: a 40 by 40 frame with a 4 by 4 opaque corner pixel block on the left and on the right edge
    QImage image(40, 40, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    for (int y = 18; y < 22; ++y)
    {
        for (int x = 0; x < 4; ++x)
        {
            image.setPixel(x, y, qRgba(200, 100, 50, 255));
            image.setPixel(39 - x, y, qRgba(200, 100, 50, 255));
        }
    }
    EXPECT_TRUE(SpriteOpaque::Sparse(image));
    QImage solid(40, 40, QImage::Format_ARGB32);
    solid.fill(qRgba(1, 2, 3, 255));
    EXPECT_FALSE(SpriteOpaque::Sparse(solid));
    const QRectF rect(100, 100, 40, 40); // drawn 1 to 1
    // from the far left: the left block, not the middle of the frame
    const QPointF left = SpriteOpaque::NearestPoint(image, rect, false, QPointF(0, 120));
    EXPECT_LT(left.x(), 105.0);
    const QPointF right = SpriteOpaque::NearestPoint(image, rect, false, QPointF(300, 120));
    EXPECT_GT(right.x(), 135.0);
    // mirrored: the blocks swap sides of a lopsided frame
    QImage lop = image;
    for (int y = 18; y < 22; ++y)
    {
        for (int x = 36; x < 40; ++x)
        {
            lop.setPixel(x, y, qRgba(0, 0, 0, 0));
        }
    }
    EXPECT_LT(SpriteOpaque::NearestPoint(lop, rect, false, QPointF(300, 120)).x(), 105.0) << "only the left block is left: even a far right start ends there";
    EXPECT_GT(SpriteOpaque::NearestPoint(lop, rect, true, QPointF(0, 120)).x(), 135.0) << "mirrored it is on the right";
}

TEST(SpriteShading, TheColourChangeIsAppliedBeforeTheTintAndTheGlowMaskLeavesAPixelUntinted)
{
    QImage image(2, 1, QImage::Format_ARGB32);
    image.setPixel(0, 0, qRgba(255, 0, 0, 255));
    image.setPixel(1, 0, qRgba(255, 0, 0, 255));
    // a matrix that turns red into green (green = red)
    const float swap[3][4] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}};
    // tint 64 on each channel is about half (64 / 127.5)
    const QImage plain = SpriteShading::Apply(image, QImage(), swap, 64, 64, 64).convertToFormat(QImage::Format_ARGB32);
    EXPECT_EQ(qRed(plain.pixel(0, 0)), 0);
    EXPECT_NEAR(qGreen(plain.pixel(0, 0)), 128, 2) << "the matrix first (red became green), then half of it by the tint";
    // the second pixel glows: the mask's green byte is 255, so the tint leaves it at the matrix's colour
    QImage mask(2, 1, QImage::Format_RGBA8888);
    mask.fill(QColor(0, 0, 0, 255));
    mask.setPixelColor(1, 0, QColor(0, 255, 0, 255));
    const QImage glow = SpriteShading::Apply(image, mask, swap, 64, 64, 64).convertToFormat(QImage::Format_ARGB32);
    EXPECT_NEAR(qGreen(glow.pixel(0, 0)), 128, 2);
    EXPECT_EQ(qGreen(glow.pixel(1, 0)), 255);
    // no matrix and white tint: unchanged
    const QImage same = SpriteShading::Apply(image, QImage(), nullptr, 127, 127, 127).convertToFormat(QImage::Format_ARGB32);
    EXPECT_NEAR(qRed(same.pixel(0, 0)), 255, 2);
}

#include "../../../relive_lib/ObjectInit/PulleyInit.hpp"
#include "../../../relive_lib/FixedPoint.hpp"
TEST(PulleyInit, ALiftFindsThePulleyOverItsPlatformInItsRowOrAboveAndDrawsItsRopesFromIt)
{
    const s32 liftX = FP_FromInteger(500).fpValue;
    // a pulley in the row above (row 0, the lift is in row 1), over the platform (480 to 520)
    std::vector<PulleyInit::Candidate> candidates = {{300, 20, 0}, {500, 40, 0}};
    PulleyInit::Found f = PulleyInit::Find(Placement::Game::eAe, liftX, false, 480, 520, 1, candidates);
    ASSERT_TRUE(f.mFound);
    EXPECT_EQ(f.mIndex, 1);
    EXPECT_EQ(f.mWheelX, 501) << "between the two ropes: x + (13 - 10) / 2";
    EXPECT_EQ(f.mWheelY, 40);
    // AE: a pulley must be a half grid cell inside the platform's ends (492.5 to 507.5 here)
    EXPECT_FALSE(PulleyInit::Find(Placement::Game::eAe, liftX, false, 480, 520, 1, {{485, 40, 0}}).mFound);
    EXPECT_TRUE(PulleyInit::Find(Placement::Game::eAe, liftX, false, 480, 520, 1, {{493, 40, 0}}).mFound);
    // the row of the lift is looked at before the rows above it
    EXPECT_EQ(PulleyInit::Find(Placement::Game::eAe, liftX, false, 480, 520, 1, {{500, 40, 0}, {505, 300, 1}}).mIndex, 1);
    // AO: its own row only, no inset
    EXPECT_FALSE(PulleyInit::Find(Placement::Game::eAo, liftX, false, 480, 520, 1, {{500, 40, 0}}).mFound);
    EXPECT_TRUE(PulleyInit::Find(Placement::Game::eAo, liftX, false, 480, 520, 1, {{485, 300, 1}}).mFound);
    // the ropes: x + 13 and x - 10, from the pulley's top less 19 to the line plus 25; none: from the top of the screen
    const PulleyInit::Ropes r = PulleyInit::RopesAtRest(liftX, false, 400, true, 40);
    EXPECT_EQ(r.mX1, 513);
    EXPECT_EQ(r.mX2, 490);
    EXPECT_EQ(r.mTop, 21);
    EXPECT_EQ(r.mBottom, 425);
    EXPECT_EQ(PulleyInit::RopesAtRest(liftX, false, 400, false, 0).mTop, 0);
}

TEST(SpriteFrame, TheFrameShownStepsEveryFrameRateGameFramesAndLoopsBackToItsLoopStartLikeTheGame)
{
    SpriteFrame frame;
    frame.mFrameCount = 8;
    frame.mFrameDelay = 2;
    frame.mLoop = true;
    frame.mLoopStartFrame = 6;
    EXPECT_EQ(frame.FrameAfter(0), 0);
    EXPECT_EQ(frame.FrameAfter(1), 0);
    EXPECT_EQ(frame.FrameAfter(2), 1);
    EXPECT_EQ(frame.FrameAfter(15), 7);
    // past the last frame: back to the loop start (6), then 7, 6, 7 ...
    EXPECT_EQ(frame.FrameAfter(16), 6);
    EXPECT_EQ(frame.FrameAfter(18), 7);
    EXPECT_EQ(frame.FrameAfter(20), 6);
    frame.mLoop = false;
    EXPECT_EQ(frame.FrameAfter(100), 7) << "one that does not loop stays on its last frame";
    frame.mFrameDelay = 0;
    EXPECT_EQ(frame.FrameAfter(100), 0) << "a frame rate of 0 never steps";
    frame.mFrameCount = 1;
    frame.mFrameDelay = 1;
    EXPECT_EQ(frame.FrameAfter(100), 0);
}

TEST(SpritePlacement, ABirdPortalsDovesFlyRoundTheirRingWhenAnimated)
{
    // (the portal stands where its ray meets the floor: a model with the path's lines)
    Model model;
    model.LoadJsonFromFile((QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/sprites/bird_portal_path.json")).toStdString());
    MapObjectBase* found = nullptr;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            if (object->mBaseTlv->mTlvType == ReliveTypes::eBirdPortal && static_cast<const relive::Path_BirdPortal&>(*object->mBaseTlv).mPortalType != relive::Path_BirdPortal::PortalType::eAbe)
            {
                found = object.get();
            }
        }
    }
    ASSERT_NE(found, nullptr) << "the fixture has a portal that is not Abe's (an Abe portal's ring also widens and narrows)";
    const MapObjectBase& portal = *found;
    SpriteSpec still;
    ASSERT_TRUE(SpritePlacement::SpecFor(portal, GameType::eAe, still, 0, &model));
    ASSERT_EQ(still.mExtra.size(), 5u);
    SpriteSpec again;
    ASSERT_TRUE(SpritePlacement::SpecFor(portal, GameType::eAe, again, 0, &model, 0));
    EXPECT_EQ(again.mObjX, still.mObjX) << "frame 0 is the still picture";
    EXPECT_EQ(again.mObjY, still.mObjY);

    // A quarter of the circle is 64 of 256, 16 game frames at 4 a frame: every dove is somewhere else and stays on the same ring (same centre)
    SpriteSpec turned;
    ASSERT_TRUE(SpritePlacement::SpecFor(portal, GameType::eAe, turned, 0, &model, 16));
    ASSERT_EQ(turned.mExtra.size(), 5u);
    EXPECT_NE(std::make_pair(turned.mObjX, turned.mObjY), std::make_pair(still.mObjX, still.mObjY));
    for (size_t i = 0; i < still.mExtra.size(); ++i)
    {
        EXPECT_NE(turned.mExtra[i], still.mExtra[i]) << "dove " << i + 1;
    }
    // A whole turn (64 game frames) is the still picture again
    SpriteSpec round;
    ASSERT_TRUE(SpritePlacement::SpecFor(portal, GameType::eAe, round, 0, &model, 64));
    EXPECT_EQ(round.mObjX, still.mObjX);
    EXPECT_EQ(round.mObjY, still.mObjY);
    EXPECT_EQ(round.mExtra, still.mExtra);
}
