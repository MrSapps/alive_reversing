// The editor's sprites: the loader against a tiny checked-in fixture (tests/fixtures/sprites), so
// no test depends on the game data of whoever runs it, and where a type's sprite is drawn.

#include "SpriteLoader.hpp"
#include "SpritePlacement.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <gtest/gtest.h>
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
    EXPECT_EQ(spec.mObjX, 120);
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
    ASSERT_TRUE(SpritePlacement::SpecFor(*door, GameType::eAe, spec));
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
