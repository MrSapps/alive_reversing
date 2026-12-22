#pragma once

#include "../Types.hpp"
#include <string>
#include "LevelGraph.hpp"
#include "NavGraph.hpp"
#include "World.hpp"

namespace relive
{
struct Path_SlogSpawner;
}
class BaseMap;
class BaseAliveGameObject;
class BinaryPath;

namespace Bot {

// Pad buttons, the same bits as InputCommands (checked in GameView.cpp), so the game neutral parts of the bot need
// none of the games' headers
namespace Btn {
enum : u32
{
    eUp = 1u << 0,
    eDown = 1u << 1,
    eLeft = 1u << 2,
    eRight = 1u << 3,
    eRun = 1u << 4,
    eAction = 1u << 5,
    eSneak = 1u << 6,
    eThrow = 1u << 7,
    eHop = 1u << 8,
    eFartOrRoll = 1u << 9,
    eSpeak1 = 1u << 10,
    eSpeak2 = 1u << 11,
    eSpeak3 = 1u << 12,
    eSpeak4 = 1u << 13,
    eSpeak5 = 1u << 14,
    eSpeak6 = 1u << 15,
    eSpeak7 = 1u << 16,
    eSpeak8 = 1u << 17,
    eChant = 1u << 18,
    eConfirm = 1u << 20,
};
} // namespace Btn

// What Abe is going into or through by his motion (observed, both games' motions map to these): what an up, a down or an
// action press is seen to have done
enum class Through : u8
{
    eNone,
    eDoor,
    eWell,
    eHoist,  // up to or down from a ledge, hanging, or a pull ring
    eLift,   // onto a lift's rope, or riding it
    eLever,
    eWheel,
    ePickUp,
    eThrow,
    eMineCar,
    eMachine,   // a boom machine or a Brew machine
    eHandStone,
    eMount,     // onto or off AO's Elum
    eSlap,      // a slap at a UXB or a timed mine (AO: arms or disarms it)
};


// What Abe is doing, as far as steering him needs to know. Both games' motions map to these.
enum class Move : u8
{
    eIdle,     // standing still, takes any input
    eCrouch,   // crouched and still
    eHang,     // hanging from a ledge: up climbs, down drops
    eLiftIdle, // holding a lift's rope
    eTurn,
    eWalk,
    eRun,
    eSneak,
    eRoll,
    eAir,  // hopping, jumping or falling
    eDead, // dying or dead
    eBusy, // anything else that has to play out (landing, speaking, a lever, a door, a well...)
};

const char* MoveName(Move move);

struct AbeState final
{
    bool mValid = false;
    // World pixels, and the same in 16.16 fixed point
    s32 mX = 0;
    s32 mY = 0;
    s32 mXFp = 0;
    s32 mYFp = 0;
    s32 mVelXFp = 0;
    s32 mVelYFp = 0;
    bool mFacingLeft = false;
    bool mHalfScale = false;
    Move mMove = Move::eBusy;
    // The game's own motion number and animation frame
    s16 mMotion = 0;
    s16 mAnimFrame = 0;
    bool mOnGround = false;
    // The top of what can be hit of him now (his bounding rectangle)
    s32 mTop = 0;
    // and the rest of it
    s32 mBoxX1 = 0;
    s32 mBoxX2 = 0;
    s32 mBoxBottom = 0;
    s32 mHealthFp = 0;
    s32 mLevel = 0;
    s32 mPath = 0;
    s32 mCamera = 0;
    u32 mFrame = 0;
    // A camera change, a door's fade or a movie is under way: nothing to steer
    bool mTransition = false;
    // He rides a beast (AO's Elum): the pad steers it, his place and move are its, and he does nothing on foot
    bool mRiding = false;
    // What his motion takes him into or through (observed)
    Through mThrough = Through::eNone;
    // He chants (both games' chant motion and its end, or turns into the Shrykull by it; observed, as a chant held may not start one)
    bool mChanting = false;

    // Twice the width of a grid cell in pixels (cells are 12.5 pixels at half scale)
    s32 Grid2() const
    {
        return mHalfScale ? 25 : 50;
    }

    bool Settled() const
    {
        return mMove == Move::eIdle || mMove == Move::eCrouch || mMove == Move::eHang || mMove == Move::eLiftIdle;
    }
};

// Reads the game. The only part of the bot that knows the two games' classes.
class GameView final
{
public:
    static AbeState ReadAbe(BaseMap& map);
    static Move ClassifyMotion(bool isAe, s16 motion);
    // Whether that is his chant motion or its end (or the Shrykull's coming and going)
    static bool ChantMotion(bool isAe, s16 motion);
    // What that motion of his goes into or through
    static Through ThroughOf(bool isAe, s16 motion);
    // A word of the game's GameSpeak buffer (AO's or AE's GameSpeakEvents, as a number) as a Word
    static Word WordOf(bool isAe, s32 event);
    // What a live Mudokon with that motion is doing
    static MudDoing MudAct(bool isAe, s32 motion);
    static std::string LevelName(s32 level);
    // What the nav graph is built from: a path's floors and walls and the TLVs that change where Abe can go.
    // level and pathId are the path's own, to tell a door within it from one that leaves it.
    static NavInput BuildNavInput(BinaryPath& path, s32 level, s32 pathId);
    // The same for the path the game is in (saves: for a run that saves Mudokons, NavInput::mSaves)
    static NavInput BuildNavInput(BaseMap& map, bool saves = false);
    // Every path of the level the game is in
    // saves (AE, saving them): an express well counts only the ways out it really has (NavGraph::WellLeadsOut)
    static std::vector<PathSummary> ReadLevel(BaseMap& map, bool saves = false);
    // What one feature adds to a path's summary: its way out and what it wants
    static void SummaryExits(const NavFeature& f, bool saves, PathSummary& summary);
    // Another path of the level, as its data has it (nothing of it is about until Abe is there): for weighing
    // whether it is worth going to. False if it isn't loaded.
    static bool ReadPath(BaseMap& map, s32 pathId, NavInput& input, World& world);
    // The entities of the current path (made again if the path has changed) as they are now
    static void ReadWorld(BaseMap& map, World& world);
    // The frames a trap door that shuts by itself stays open once its opening animation is done: its TLV's stay-open
    // time in AE, and always 20 in AO, whatever its TLV says (TrapDoor's constructor)
    // AO: where a kennel makes its Slog, which way it comes out facing, and at what scale: {x, 1 if left, 1 if half}
    static std::array<s32, 3> KennelSpawn(const relive::Path_SlogSpawner& tlv);
    static s32 TrapDoorOpenFrames(bool isAe, s32 tlvStayOpen);
    // AO: a Slig's TLV left marked made (created and destroyed both set) with no Slig object of it about is gone for this
    // visit. Its Slig died and its destructor marked another TLV: it looks its own up by its top left corner, and the
    // first Slig TLV whose box holds that point is taken (two Sligs' boxes that touch). Neither the camera's load nor a
    // bound makes it again, as both want its flags clear.
    static bool AoSligTlvSpent(bool created, bool destroyed, bool objectAbout);
    // AO: a Slig spawner whose Slig starts out after him (Slig::Brain_StartChasing), its switch on: its Slig is made as he comes
    // onto its screen, waits out of sight and runs at him on its floor, shooting. That floor of its screen is not come onto
    // along it from another screen on its side until the Slig is dead or the switch is off (FeatureKind::eDanger, mA 4, its
    // World::ChaseSpawnSwitch); down or up onto it from another floor of the screen, as he is there when it comes, is left be.
    static void MarkChaseSpawnEntries(NavInput& in, const World& world);
};

} // namespace Bot
