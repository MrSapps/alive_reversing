// The placement rules (ObjectInit/Placement.hpp) and a whole path json's upgrade (PathPlacement.hpp).

#include "ObjectInit/Placement.hpp"
#include "ObjectInit/SligInit.hpp"
#include "data_conversion/PathPlacement.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

using namespace Placement;

static PathLine Line(s16 x1, s16 y1, s16 x2, s16 y2, eLineTypes type)
{
    PathLine line;
    line.mRect.x = x1;
    line.mRect.y = y1;
    line.mRect.w = x2;
    line.mRect.h = y2;
    line.mLineType = type;
    line.mPrevious = -1;
    line.mNext = -1;
    line.mLineLength = 0;
    return line;
}

TEST(Placement, AnOriginalKeepsItsRectangleWhateverItSaysAndTheStandingPositionIsWhereTheGameWillPutIt)
{
    const std::vector<PathLine> lines = {Line(0, 460, 2000, 460, eFloor_0)};
    // The original rectangle: top left (1962, 440), 24 x 24; the floor is 20 below its top
    const Result r = PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, lines);
    ASSERT_TRUE(r.mPlaced);
    // Nothing of an original is rewritten: the game finds the floor from it as it always did, and puts x on the grid itself
    EXPECT_EQ(r.mRect, (Rect{1962, 440, 24, 24}));
    const Standing standing = StandingOf(Game::eAe, SligInit::Rule(), false, r.mRect, 0, lines);
    EXPECT_TRUE(standing.mFound);
    EXPECT_EQ(standing.mX, 1962);
    EXPECT_EQ(standing.mY, 460);
}

TEST(Placement, APlacedRectangleHasItsXOnTheGridInAeButOnlyInsideTheCameraInAo)
{
    const std::vector<PathLine> lines = {Line(0, 460, 5000, 460, eFloor_0)};
    // AE: 1955 snaps to 1962 ((x - 12) % 25 == 0 positions: 1937, 1962), a Slig is at its rectangle's left
    EXPECT_EQ(Place(Game::eAe, SligInit::Rule(), false, {1955, 440, 24, 24}, 0, lines).mRect.mX, 1962);
    // AO, inside the camera [1024, 2048): camera relative grid (15 mod 25 from the camera's left)
    EXPECT_EQ(Place(Game::eAo, SligInit::Rule(), false, {1055, 440, 24, 24}, 1024, lines).mRect.mX, 1024 + 40);
    // AO, a TLV outside the camera it is made in: not snapped
    EXPECT_EQ(Place(Game::eAo, SligInit::Rule(), false, {3100, 440, 24, 24}, 1024, lines).mRect.mX, 3100);
}

TEST(Placement, NoFloorInRangeIsReportedAndTheRectangleIsLeftAlone)
{
    const std::vector<PathLine> lines = {Line(0, 600, 2000, 600, eFloor_0)};
    const Result r = PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, lines);
    EXPECT_FALSE(r.mPlaced);
    EXPECT_FALSE(r.mReason.empty());
    EXPECT_EQ(r.mRect, (Rect{1962, 440, 24, 24}));
    // Dropped in the editor with no floor: the rectangle stays where it is
    const Result dropped = Place(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, lines);
    EXPECT_FALSE(dropped.mPlaced);
    EXPECT_EQ(dropped.mRect, (Rect{1962, 440, 24, 24}));
}

TEST(Placement, TheOtherScalesFloorIsIgnored)
{
    // Only a background floor under a full scale thing, and only a foreground floor under a half scale one
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, {Line(0, 460, 2000, 460, eBackgroundFloor_4)}).mPlaced);
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), true, {1962, 440, 12, 13}, 0, {Line(0, 460, 2000, 460, eBackgroundFloor_4)}).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), true, {1962, 440, 12, 13}, 0, {Line(0, 460, 2000, 460, eFloor_0)}).mPlaced);
}

TEST(Placement, ASlopedFloorGivesTheHitRoundedToAWholeNumber)
{
    // 1962 on a line from (1900, 450) to (2100, 470): y = 450 + 62 * 0.1 = 456.2
    const Result r = PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, {Line(1900, 450, 2100, 470, eFloor_0)});
    ASSERT_TRUE(r.mPlaced);
    EXPECT_EQ(StandingOf(Game::eAe, SligInit::Rule(), false, r.mRect, 0, {Line(1900, 450, 2100, 470, eFloor_0)}).mY, 456);
}

TEST(Placement, PlacingAnOriginalMakesAStandingRectanglePlacingItAgainChangesNothing)
{
    const std::vector<PathLine> lines = {Line(0, 460, 5000, 460, eFloor_0), Line(1900, 450, 2100, 470, eFloor_0)};
    for (const Rect& original : {Rect{1955, 440, 24, 24}, Rect{1962, 437, 24, 24}, Rect{37, 440, 12, 13}})
    {
        for (bool half : {false, true})
        {
            const Result first = PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), half, original, 0, lines);
            if (!first.mPlaced)
            {
                continue;
            }
            // An original stands where it did (no flag), whatever its x was
            EXPECT_EQ(CheckStanding(Game::eAe, SligInit::Rule(), half, first.mRect, 0, lines), "");
            const Result placed = Place(Game::eAe, SligInit::Rule(), half, first.mRect, 0, lines);
            ASSERT_TRUE(placed.mPlaced);
            const Result again = Place(Game::eAe, SligInit::Rule(), half, placed.mRect, 0, lines);
            ASSERT_TRUE(again.mPlaced);
            EXPECT_EQ(again.mRect, placed.mRect);
            EXPECT_EQ(CheckStanding(Game::eAe, SligInit::Rule(), half, placed.mRect, 0, lines), "");
        }
    }
}

TEST(Placement, AFloorThatMovedAwayIsFlaggedNotFollowed)
{
    const std::vector<PathLine> before = {Line(0, 460, 2000, 460, eFloor_0)};
    const Rect placed = PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, before).mRect;
    EXPECT_EQ(CheckStanding(Game::eAe, SligInit::Rule(), false, placed, 0, before), "");
    // The floor moves 30 down: out of range, so a reason
    EXPECT_NE(CheckStanding(Game::eAe, SligInit::Rule(), false, placed, 0, {Line(0, 490, 2000, 490, eFloor_0)}), "");
    // The floor moves 2 down: the game's ray still finds it, the object stands on it there
}

static Platform TrapDoor(s16 x1, s16 x2, s16 y, const char* key)
{
    Platform platform;
    platform.mLine = Line(x1, y, x2, y, eDynamicCollision_32);
    platform.mOrderKey = key;
    return platform;
}

TEST(Placement, AClosedTrapDoorIsAFloorOnlyIfTheOriginalGameHadMadeItFirst)
{
    // No static floor at all: a Slig can only stand on the trap door
    const std::vector<PathLine> none;
    const std::vector<Platform> platforms = {TrapDoor(1900, 2100, 460, "{05}")};
    // The Slig is made after the trap door (a higher id): the game's ray hits the door's line
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, none, platforms, "{09}", true).mPlaced);
    // The Slig is made first (a lower id): in the original game the ray went through the door
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, none, platforms, "{01}", true).mPlaced);
    // In the editor a new object always counts it (not as the original game ordered it)
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, none, platforms, "{01}", false).mPlaced);
    EXPECT_TRUE(Place(Game::eAe, SligInit::Rule(), false, {1962, 436, 24, 24}, 0, none, platforms).mPlaced);
    // A half scale thing does not see a full scale trap door
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, SligInit::Rule(), true, {1962, 440, 12, 13}, 0, none, platforms, "{09}", true).mPlaced);
}

static nlohmann::json OldPath(const char* game)
{
    return nlohmann::json::parse(std::string(R"({
      "path_version": 21, "game": ")") + game + R"(",
      "map": {"path_id": 1, "sound_info": {}, "collisions": [
         {"x": 0, "y": 460, "w": 5000, "h": 460, "line_type": "floor", "previous": -1, "next": -1, "line_length": 0}],
        "cameras": [{"id": 1, "name": "1", "x": 1, "y": 0, "map_objects": [
          {"tlv_type": "slig", "base": {"id": {"guid": "{01060F08-00000000-00000000-00000000}"}, "top_left_x": 1955, "top_left_y": 440, "bottom_right_x": 1979, "bottom_right_y": 464, "length": 0, "tlv_flags": 0, "tlv_specific_meaning": 0}, "slig": {"scale": "full"}},
          {"tlv_type": "hoist", "base": {"id": {"guid": "{01060F09-00000000-00000000-00000000}"}, "top_left_x": 100, "top_left_y": 440, "bottom_right_x": 124, "bottom_right_y": 464, "length": 0, "tlv_flags": 0, "tlv_specific_meaning": 0}}
        ]}]}})");
}

TEST(PathPlacement, AnOldPathIsUpgradedOnceAndThenLeftAlone)
{
    nlohmann::json path = OldPath("AE");
    PathPlacement::Report report;
    ASSERT_TRUE(PathPlacement::UpgradeToCurrent(path, &report));
    EXPECT_EQ(path.at("path_version").get<int>(), PathPlacement::kPlacedVersion);
    ASSERT_EQ(report.mRows.size(), 1u);
    EXPECT_TRUE(report.mRows[0].mHasFloor);

    const nlohmann::json& slig = path["map"]["cameras"][0]["map_objects"][0]["base"];
    // Nothing of the rectangle is rewritten
    EXPECT_EQ(slig.at("top_left_x").get<int>(), 1955);
    EXPECT_EQ(slig.at("bottom_right_x").get<int>(), 1979);
    EXPECT_EQ(slig.at("top_left_y").get<int>(), 440);
    EXPECT_EQ(slig.at("bottom_right_y").get<int>(), 464);
    // A type without a rule is untouched
    EXPECT_EQ(path["map"]["cameras"][0]["map_objects"][1]["base"].at("top_left_x").get<int>(), 100);

    // Saved, loaded and upgraded again: nothing changes
    const nlohmann::json once = path;
    EXPECT_FALSE(PathPlacement::UpgradeToCurrent(path, nullptr));
    EXPECT_EQ(path, once);
}

static FloorRule RuleOf(Game game, const char* name, const Facts& facts = Facts())
{
    FloorRule rule;
    EXPECT_TRUE(RuleFor(game, name, facts, rule)) << name;
    return rule;
}

TEST(Placement, EachTypeLooksForItsFloorFromWhereItsConstructorDid)
{
    const std::vector<PathLine> lines = {Line(0, 460, 2000, 460, eFloor_0)};
    // A scrab: x = left + 12, never snapped, the ray is 30 long (a floor 30 below the top is found, 31 is not)
    EXPECT_EQ(Place(Game::eAe, RuleOf(Game::eAe, "scrab"), false, {1000, 430, 24, 24}, 0, lines).mRect.mX, 1000);
    EXPECT_EQ(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "scrab"), false, {1000, 430, 24, 24}, 0, lines).mRect, (Rect{1000, 430, 24, 24}));
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "scrab"), false, {1000, 430, 24, 24}, 0, lines).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "scrab"), false, {1000, 429, 24, 24}, 0, lines).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "slog"), false, {1000, 435, 24, 24}, 0, lines).mPlaced);
    // A slog stands at its left x: the floor is looked for there
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "slog"), false, {1000, 440, 24, 24}, 0, {Line(990, 460, 1005, 460, eFloor_0)}).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "slog"), false, {1000, 440, 24, 24}, 0, {Line(1006, 460, 1100, 460, eFloor_0)}).mPlaced);
    // AE's slog ignores the scale for its floor, AO's does not
    const std::vector<PathLine> background = {Line(0, 460, 2000, 460, eBackgroundFloor_4)};
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "slog"), true, {1000, 440, 24, 24}, 0, lines).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "slog"), true, {1000, 440, 24, 24}, 0, background).mPlaced);
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAo, RuleOf(Game::eAo, "slog"), true, {1000, 440, 24, 24}, 0, background).mPlaced);
    // A uxb: AE at the middle, AO at left + 12; with no floor the rectangle is left alone (the game puts it at its own fallback)
    const std::vector<PathLine> none;
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "uxb"), false, {1000, 400, 24, 24}, 0, none).mPlaced);
    EXPECT_EQ(PathPlacement::PlaceOriginal(Game::eAo, RuleOf(Game::eAo, "uxb"), false, {1000, 400, 24, 24}, 0, none).mRect, (Rect{1000, 400, 24, 24}));
    // A paramite that spawns slightly higher starts its ray 20 above the top: a floor 4 below the top is found, 5 is not
    const Facts higher = {{"entrance_type", "slightly_higher_spawn_surprise_web"}};
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "paramite", higher), false, {1000, 456, 24, 24}, 0, lines).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "paramite", higher), false, {1000, 455, 24, 24}, 0, lines).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "paramite", higher), false, {1000, 400, 24, 24}, 0, none).mPlaced);
    // AO's mine is at a fixed offset: it needs no floor and any rectangle is put at (left + 12, top + 24)
    const Result mine = PathPlacement::PlaceOriginal(Game::eAo, RuleOf(Game::eAo, "mine"), false, {1000, 400, 30, 40}, 0, none);
    EXPECT_TRUE(mine.mPlaced);
    EXPECT_EQ(mine.mRect, (Rect{1000, 400, 30, 40}));
    EXPECT_EQ(Place(Game::eAo, RuleOf(Game::eAo, "mine"), false, mine.mRect, 0, none).mRect, mine.mRect);
    // A work wheel with no floor is made without one: its rectangle is left alone
    EXPECT_EQ(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "work_wheel"), false, {1000, 400, 24, 24}, 0, none).mRect, (Rect{1000, 400, 24, 24}));
    // A rectangle taller than the ray is long is found again where it was placed
    const Result tall = PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "crawling_slig"), false, {1000, 440, 24, 60}, 0, lines);
    EXPECT_TRUE(tall.mPlaced);
    const Result tallPlaced = Place(Game::eAe, RuleOf(Game::eAe, "crawling_slig"), false, tall.mRect, 0, lines);
    EXPECT_EQ(tallPlaced.mRect.Bottom(), 460);
    EXPECT_EQ(Place(Game::eAe, RuleOf(Game::eAe, "crawling_slig"), false, tallPlaced.mRect, 0, lines).mRect, tallPlaced.mRect);
    // A type with no rule
    FloorRule unused;
    EXPECT_FALSE(RuleFor(Game::eAe, "hoist", Facts(), unused));
}

TEST(Placement, AMudokonIsFoundByTheRayAcrossItsRectangleAndSnapsOnlyForTheJobsThatDo)
{
    // A floor that only the diagonal reaches: it ends before the middle of the rectangle, and the vertical ray at the middle misses it
    const std::vector<PathLine> lines = {Line(0, 435, 1006, 435, eFloor_0)};
    const Facts scrub = {{"job", "sit_scrub"}, {"emotion", "normal"}};
    const Result r = PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "mudokon", scrub), false, {1000, 430, 24, 24}, 0, lines);
    EXPECT_TRUE(r.mPlaced);
    // Its rectangle stays as it is: the ray uses all of it
    EXPECT_EQ(r.mRect, (Rect{1000, 430, 24, 24}));
    // Snaps for a scrub, not for a sick or wired one, nor for another job
    EXPECT_EQ(RuleOf(Game::eAe, "mudokon", scrub).mSnapsToGrid, true);
    EXPECT_EQ(RuleOf(Game::eAe, "mudokon", Facts{{"job", "sit_scrub"}, {"emotion", "sick"}}).mSnapsToGrid, false);
    EXPECT_EQ(RuleOf(Game::eAe, "mudokon", Facts{{"job", "sit_scrub"}, {"emotion", "wired"}}).mSnapsToGrid, false);
    EXPECT_EQ(RuleOf(Game::eAe, "mudokon", Facts{{"job", "angry_worker"}, {"emotion", "angry"}}).mSnapsToGrid, false);
}

TEST(Placement, AGlukkonThatWaitsForASwitchStartsAGridAwayAndAHangingFleechIsNotPlaced)
{
    const std::vector<PathLine> lines = {Line(0, 460, 2000, 460, eFloor_0)};
    // The floor starts at 1010: a waiting one that starts a grid to the left (987) has none under it
    const std::vector<PathLine> fromHere = {Line(1000, 460, 2000, 460, eFloor_0)};
    const Facts left = {{"spawn_switch_id", "5"}, {"spawn_type", "facing_left"}};
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "glukkon", left), false, {1000, 440, 24, 24}, 0, fromHere).mPlaced);
    const Facts none = {{"spawn_switch_id", "0"}, {"spawn_type", "facing_left"}};
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "glukkon", none), false, {1000, 440, 24, 24}, 0, fromHere).mPlaced);
    // A glukkon looks 79 below its top
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "glukkon"), false, {1000, 381, 24, 24}, 0, lines).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "glukkon"), false, {1000, 380, 24, 24}, 0, lines).mPlaced);
    // A hanging fleech is not placed at all
    FloorRule hanging;
    EXPECT_FALSE(RuleFor(Game::eAe, "fleech", Facts{{"hanging", "true"}}, hanging));
    EXPECT_TRUE(RuleFor(Game::eAe, "fleech", Facts{{"hanging", "false"}}, hanging));
}

TEST(Placement, ALiftIsMadeAtItsStartPointByTheFirstOfItsTlvsAndOnlyThingsMadeAfterThatStandOnIt)
{
    PlatformTlv top;
    top.mKey = "{08090408}";
    top.mRect = {3525, 218, 75, 20};
    top.mIsLift = true;
    top.mCameraX = 3;
    top.mCameraY = 0;
    PlatformTlv start = top;
    start.mKey = "{080904FC}";
    start.mRect = {3526, 340, 74, 20};
    start.mIsStartPoint = true;
    PlatformTlv trapDoor;
    trapDoor.mKey = "{08090500}";
    trapDoor.mRect = {100, 300, 50, 20};

    const std::vector<Platform> platforms = PlatformsOf(Game::eAo, {top, start, trapDoor});
    ASSERT_EQ(platforms.size(), 2u);
    // The trap door first, then the lift: its line is at the start point's top, and it was made by the lower of the two TLVs
    EXPECT_EQ(platforms[0].mLine.mRect.y, 300);
    EXPECT_EQ(platforms[1].mLine.mRect.y, 340);
    EXPECT_EQ(platforms[1].mLine.mRect.x, 3526);
    EXPECT_EQ(platforms[1].mOrderKey, "{08090408}");

    // AE wants the same lift id: a different id is a lift of its own at its own place
    top.mLiftId = 7;
    start.mLiftId = 8;
    EXPECT_EQ(PlatformsOf(Game::eAe, {top, start}).size(), 2u);
    EXPECT_EQ(PlatformsOf(Game::eAo, {top, start}).size(), 1u);

    // A thing made after the lift stands on it, one made before does not
    const std::vector<PathLine> none;
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAo, RuleOf(Game::eAo, "scrab"), false, {3550, 330, 24, 24}, 3072, none, platforms, "{08090470}", true).mPlaced);
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAo, RuleOf(Game::eAo, "scrab"), false, {3550, 330, 24, 24}, 3072, none, platforms, "{08090400}", true).mPlaced);
}

TEST(Placement, AStatusLightHangsFiftySixAboveTheFloorUnderItsMiddleUnlessItIgnoresTheGrid)
{
    const std::vector<PathLine> lines = {Line(0, 460, 2000, 460, eFloor_0)};
    const Facts snapping = {{"ignore_grid_snapping", "false"}};
    // The game's ray starts at the middle of the rectangle, so an original keeps its rectangle whole
    const Result r = PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "status_light", snapping), false, {1000, 400, 24, 24}, 0, lines);
    EXPECT_TRUE(r.mPlaced);
    EXPECT_EQ(r.mRect, (Rect{1000, 400, 24, 24}));
    EXPECT_TRUE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "status_light", snapping), true, {1000, 440, 12, 13}, 0, {Line(0, 460, 2000, 460, eBackgroundFloor_4)}).mPlaced);
    // Placed: the middle of its rectangle one below the light (56 above the floor), so the floor is in reach of the game's ray; placed again it stays
    const Result placed = Place(Game::eAe, RuleOf(Game::eAe, "status_light", snapping), false, r.mRect, 0, lines);
    EXPECT_TRUE(placed.mPlaced);
    EXPECT_EQ(placed.mRect.mY + placed.mRect.mH / 2, 460 - 56 + 1);
    EXPECT_EQ(Place(Game::eAe, RuleOf(Game::eAe, "status_light", snapping), false, placed.mRect, 0, lines).mRect, placed.mRect);
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "status_light", snapping), false, placed.mRect, 0, lines), "");
    // No floor within 56: it is at the middle height, not placed
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "status_light", snapping), false, {1000, 300, 24, 24}, 0, lines).mPlaced);
    // Ignoring the grid it is at the middle of the rectangle, floor or not: the rectangle says all
    const Facts ignoring = {{"ignore_grid_snapping", "true"}};
    EXPECT_EQ(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "status_light", ignoring), false, {1001, 400, 24, 24}, 0, lines).mRect, (Rect{1001, 400, 24, 24}));
}

TEST(Placement, WhatIsMadeWithoutAFloorIsNotFlaggedAndAPixelOffIsNot)
{
    const std::vector<PathLine> lines = {Line(0, 460, 2000, 460, eFloor_0)};
    const std::vector<PathLine> none;
    // A paramite that comes in on a web, a hanging fleech and a status light are fine with no floor
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "paramite", Facts{{"entrance_type", "surprise_web"}}), false, {1000, 300, 24, 24}, 0, lines), "");
    EXPECT_NE(CheckStanding(Game::eAe, RuleOf(Game::eAe, "paramite", Facts{{"entrance_type", "patrol"}}), false, {1000, 300, 24, 24}, 0, lines), "");
    EXPECT_NE(CheckStanding(Game::eAe, RuleOf(Game::eAe, "fleech", Facts{{"hanging", "false"}}), false, {1000, 300, 24, 60}, 0, lines), "");
    // An object whose floor is one beyond its ray is a pixel off and not flagged, two beyond is (the game finds none and it falls); one with its bottom a pixel off the floor is not
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "slam_door"), false, {1000, 435, 24, 24}, 0, lines), "");
    EXPECT_NE(CheckStanding(Game::eAe, RuleOf(Game::eAe, "slam_door"), false, {1000, 433, 24, 24}, 0, lines), "");
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "slam_door"), false, {1000, 436, 24, 23}, 0, lines), "");
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "slam_door"), false, {1000, 437, 24, 24}, 0, lines), "");
    // (what the rectangle's bottom says does not matter: the game's ray starts at its top)
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "slam_door"), false, {1000, 440, 24, 18}, 0, lines), "");
}

TEST(Placement, ADoorOrWellKeepsItsRectangleUnlessMoreThanOnePositionCanUseIt)
{
    const std::vector<PathLine> lines = {Line(0, 460, 5000, 460, eFloor_0)};
    // AE full scale grid: 12 + 25 n. A 24 wide rectangle holds one position: left exactly as authored
    const Rect door = {1037, 400, 24, 62};
    const Result same = PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "door"), false, door, 0, lines, {}, "", true, 640);
    EXPECT_TRUE(same.mPlaced);
    // An original keeps its rectangle (this one ends 2 below its floor) and is not flagged
    EXPECT_EQ(same.mRect, door);
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "door"), false, door, 0, lines), "");
    // One dropped in the editor gets its bottom 5 below the floor, where most original doors end (the exit ray of Abe is cut by its length), and placing it again changes nothing
    const Result dropped = Place(Game::eAe, RuleOf(Game::eAe, "door"), false, {1037, 400, 24, 40}, 0, lines);
    EXPECT_EQ(dropped.mRect, (Rect{1037, 400, 24, 65}));
    EXPECT_EQ(Place(Game::eAe, RuleOf(Game::eAe, "door"), false, dropped.mRect, 0, lines).mRect, dropped.mRect);
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "door"), false, dropped.mRect, 0, lines), "");
    // A floor that moved below its bottom is flagged
    EXPECT_NE(CheckStanding(Game::eAe, RuleOf(Game::eAe, "door"), false, dropped.mRect, 0, {Line(0, 480, 5000, 480, eFloor_0)}), "");
    // No floor under it: the rectangle stays and the editor flags it
    const std::vector<PathLine> nothing;
    EXPECT_FALSE(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "door"), false, door, 0, nothing, {}, "", true, 640).mPlaced);
    EXPECT_NE(CheckStanding(Game::eAe, RuleOf(Game::eAe, "door"), false, door, 0, nothing), "");
    // The AE mines path 9 door (half scale, a 24 wide rectangle at 1750): 1753 and 1766 are both within 15 of the door's own x (1766, the snapped middle), so the
    // left edge moves to the right of 1753 and the top, the bottom and the right are as authored
    const std::vector<PathLine> background = {Line(0, 460, 5000, 460, eBackgroundFloor_4)};
    const Result two = PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "door"), true, {1750, 400, 24, 62}, 0, background, {}, "", true, 640);
    EXPECT_EQ(two.mRect.mX, 1754);
    EXPECT_EQ(two.mRect.mX + two.mRect.mW, 1774);
    EXPECT_EQ(two.mRect.mY, 400);
    EXPECT_EQ(two.mRect.mH, 62);
    EXPECT_EQ(UsablePositions(Game::eAe, true, true, two.mRect, 0, background).size(), 1u);
    // Placed again it stays (but for its bottom, which the editor puts 5 below the floor)
    EXPECT_EQ(Place(Game::eAe, RuleOf(Game::eAe, "door"), true, two.mRect, 0, background).mRect.mX, two.mRect.mX);
    // AO: every position in the rectangle counts (monsaic_lines path 3: 304,296..351,320, positions 315 and 340): the door's own, 315, stays
    const std::vector<PathLine> aoLines = {Line(0, 320, 5000, 320, eFloor_0)};
    const Result ao = PathPlacement::PlaceOriginal(Game::eAo, RuleOf(Game::eAo, "door"), false, {304, 296, 47, 24}, 0, aoLines, {}, "", true, 480);
    EXPECT_EQ(UsablePositions(Game::eAo, true, false, ao.mRect, 0, aoLines).size(), 1u);
    EXPECT_EQ(ao.mRect.mX, 304);
    EXPECT_LT(ao.mRect.mX + ao.mRect.mW, 340);
    // A well: the one nearest its middle stays, a rectangle with no floor under any position is left as it is
    const Result well = PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "well_local"), false, {1030, 400, 47, 62}, 0, lines);
    EXPECT_EQ(UsablePositions(Game::eAe, false, false, well.mRect, 0, lines).size(), 1u);
    const std::vector<PathLine> none;
    EXPECT_EQ(PathPlacement::PlaceOriginal(Game::eAe, RuleOf(Game::eAe, "well_local"), false, {1030, 400, 47, 62}, 0, none).mRect, (Rect{1030, 400, 47, 62}));
    EXPECT_EQ(CheckStanding(Game::eAe, RuleOf(Game::eAe, "well_local"), false, {1030, 400, 47, 62}, 0, none), "");
}

TEST(PathPlacement, ANonFixWellKeepsItsRectangleAndOneWithAnAuthoringFixIsCutAndItsLeavesBaked)
{
    nlohmann::json path = OldPath("AO");
    const auto well = [](const char* id, int left, int top, int right, int bottom)
    {
        return nlohmann::json{{"tlv_type", "well_express"}, {"base", {{"id", {{"guid", id}}}, {"top_left_x", left}, {"top_left_y", top}, {"bottom_right_x", right}, {"bottom_right_y", bottom}, {"length", 0}, {"tlv_flags", 0}, {"tlv_specific_meaning", 0}}},
                              {"scale", "half"}, {"emit_leaves", true}, {"leaf_x", 0}, {"leaf_y", 0}};
    };
    path["map"]["cameras"][0]["map_objects"].push_back(well("{09080898-00000000-00000000-00000000}", 1557, 782, 1581, 827));
    path["map"]["cameras"][0]["map_objects"].push_back(well("{09080899-00000000-00000000-00000000}", 1557, 782, 1581, 827));
    path["map"]["collisions"].push_back({{"x", 0}, {"y", 827}, {"w", 5000}, {"h", 827}, {"line_type", "background_floor"}, {"previous", -1}, {"next", -1}, {"line_length", 0}});
    PathPlacement::Report report;
    PathPlacement::UpgradeToCurrent(path, &report);
    const nlohmann::json& fixed = path["map"]["cameras"][0]["map_objects"][2];
    const nlohmann::json& other = path["map"]["cameras"][0]["map_objects"][3];
    // The authoring fix: cut down to one position (the right edge moves in), leaves baked from the old rectangle (AO: left + PsxToPCX(width) / 2, at the top)
    EXPECT_EQ(fixed["base"].at("top_left_y").get<int>(), 782);
    EXPECT_EQ(fixed["base"].at("bottom_right_y").get<int>(), 827);
    EXPECT_LT(fixed["base"].at("bottom_right_x").get<int>(), 1581);
    EXPECT_EQ(fixed.at("leaf_x").get<int>(), 1557 + (40 * 24 + 11) / 23 / 2);
    EXPECT_EQ(fixed.at("leaf_y").get<int>(), 782);
    // Any other well is not rewritten (the report says it has more than one position)
    EXPECT_EQ(other["base"].at("bottom_right_x").get<int>(), 1581);
    EXPECT_EQ(other.at("leaf_x").get<int>(), 0);
    EXPECT_FALSE(report.mProblems.empty());
}

TEST(Placement, AScrabIsPutOnTheGridOnlyWhenItFindsAFloor)
{
    const std::vector<PathLine> lines = {Line(0, 460, 2000, 460, eFloor_0)};
    // x = left + 12 = 1005: not on the AE grid (12 mod 25); with a floor the game's ToStand puts it on 1012
    const Standing found = StandingOf(Game::eAe, RuleOf(Game::eAe, "scrab"), false, {993, 436, 24, 24}, 0, lines);
    EXPECT_TRUE(found.mFound);
    EXPECT_EQ(found.mX, 1012);
    // With no floor it falls from where it was made, unsnapped
    const Standing fallen = StandingOf(Game::eAe, RuleOf(Game::eAe, "scrab"), false, {993, 336, 24, 24}, 0, lines);
    EXPECT_FALSE(fallen.mFound);
    EXPECT_EQ(fallen.mX, 1005);
    // A placed rectangle has the grid x: placing it again changes nothing
    const Result placed = Place(Game::eAe, RuleOf(Game::eAe, "scrab"), false, {993, 436, 24, 24}, 0, lines);
    EXPECT_EQ(placed.mRect.mX + 12, 1012);
    EXPECT_EQ(Place(Game::eAe, RuleOf(Game::eAe, "scrab"), false, placed.mRect, 0, lines).mRect, placed.mRect);
}

TEST(Placement, StandingOfSaysYAsTheGamesFixedPointHoldsIt)
{
    // A floor at 460 under a 24 ray from 440: the hit is cut towards the start (459.96875 in the game's 24.8 maths), as every row of the spawn dump shows
    const std::vector<PathLine> lines = {Line(0, 460, 2000, 460, eFloor_0)};
    const Standing s = StandingOf(Game::eAe, SligInit::Rule(), false, {1962, 440, 24, 24}, 0, lines);
    EXPECT_TRUE(s.mFound);
    EXPECT_EQ(s.mY, 460);
    // (459.96875 is 459 and 31/32)
    EXPECT_EQ(s.mYFixed, (459 << 16) + (31 << 11));
}

TEST(Placement, ADoorIsAtTheSnappedMiddleAndTheLongRaysHitLessTwelveTimesItsScale)
{
    const std::vector<PathLine> lines = {Line(0, 460, 5000, 460, eFloor_0)};
    const Standing full = StandingOf(Game::eAe, RuleOf(Game::eAe, "door"), false, {1037, 400, 24, 65}, 0, lines);
    EXPECT_TRUE(full.mFound);
    EXPECT_EQ(full.mX, 1037);
    // The ray runs from 400 to the bottom of the camera cell (cell 1: 260 + 240 = 500): the hit is cut a little towards 400, and the door is 12 above it
    EXPECT_NEAR(full.mYFixed / 65536.0, 448.0, 0.5);
    EXPECT_LT(full.mYFixed, 448 << 16);
}

TEST(Placement, AThingMadeWithNoFloorIsWhereItsConstructorLeavesIt)
{
    const std::vector<PathLine> none;
    // AO's UXB stays 24 below the top of its rectangle (x = left + 12); AE's at the top; a work wheel 20 times its scale below it
    const Standing ao = StandingOf(Game::eAo, RuleOf(Game::eAo, "uxb"), false, {1000, 400, 24, 24}, 0, none);
    EXPECT_FALSE(ao.mFound);
    EXPECT_EQ(ao.mX, 1012);
    EXPECT_EQ(ao.mY, 424);
    EXPECT_EQ(StandingOf(Game::eAe, RuleOf(Game::eAe, "uxb"), false, {1000, 400, 24, 24}, 0, none).mY, 400);
    EXPECT_EQ(StandingOf(Game::eAe, RuleOf(Game::eAe, "work_wheel"), false, {1000, 400, 24, 24}, 0, none).mY, 420);
    EXPECT_EQ(StandingOf(Game::eAe, RuleOf(Game::eAe, "work_wheel"), true, {1000, 400, 24, 24}, 0, none).mY, 410);
}

TEST(Placement, AThingStandsOnlyOnThePlatformsMadeBeforeIt)
{
    // The caller passes the platforms the thing counts (Model::PlatformsMadeBefore): with the trap door line a Fleech 20 above it stands on it, without it it stays at its top
    const std::vector<PathLine> none;
    const std::vector<Platform> trapDoor = {TrapDoor(900, 1100, 460, "{05}")};
    const Rect fleech = {1000, 440, 24, 26};
    EXPECT_TRUE(StandingOf(Game::eAe, RuleOf(Game::eAe, "fleech"), false, fleech, 0, none, trapDoor).mFound);
    EXPECT_FALSE(StandingOf(Game::eAe, RuleOf(Game::eAe, "fleech"), false, fleech, 0, none, {}).mFound);
}

TEST(Placement, APositionFarOutsideTheGamesCoordinatesIsNotFoundAndNoRayIsCastFromIt)
{
    const std::vector<PathLine> lines = {Line(0, 460, 2000, 460, eFloor_0)};
    // What the editor's random tests drag an object to: far off the map. The game's fixed point could not hold these (16.16, the ray's 24.8: they would overflow)
    for (const Rect rect : {Rect{2000000000, 440, 24, 24}, Rect{1962, -2000000000, 24, 24}, Rect{-2147483647 - 1, 0, 24, 24}, Rect{1962, 440, 2000000000, 24}, Rect{100000, 440, 24, 24}})
    {
        EXPECT_FALSE(InRange(rect));
        EXPECT_FALSE(StandingOf(Game::eAe, SligInit::Rule(), false, rect, 0, lines).mFound);
        EXPECT_FALSE(StandingOfLines(Game::eAo, SligInit::Rule(), true, rect, 0, CollisionLineView{lines.data(), static_cast<s32>(lines.size())}).mFound);
        EXPECT_FALSE(Place(Game::eAe, SligInit::Rule(), false, rect, 0, lines).mPlaced);
        EXPECT_TRUE(UsablePositions(Game::eAe, true, false, rect, 0, lines).empty());
    }
    EXPECT_TRUE(InRange({1962, 440, 24, 24}));
    EXPECT_TRUE(InRange({-100, -100, 20000, 20000}));
}
