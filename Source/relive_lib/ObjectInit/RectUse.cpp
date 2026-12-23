#include "RectUse.hpp"

struct RectUseRow
{
    ReliveTypes mType;
    // 0 both games, 1 AE only, 2 AO only
    int mGames;
    RectUse::Kind mKind;
    const char* mReason;
};

// Read in the code, AE and AO both where the type is in both (RECT_USE.md has the method and the types that stay areas). "top left" is the TLV's mTopLeftX and mTopLeftY.
static const RectUseRow kRows[] = {
    {ReliveTypes::eSecurityOrb, 0, RectUse::Kind::ePoint, "AliveLibAE/SecurityOrb.cpp:35, AliveLibAO/SecurityOrb.cpp:33: position = top left"},
    {ReliveTypes::eBackgroundAnimation, 0, RectUse::Kind::ePoint, "GameObjects/BackgroundAnimation.cpp:30: position = top left"},
    {ReliveTypes::eBackgroundGlukkon, 2, RectUse::Kind::ePoint, "AliveLibAO/BackgroundGlukkon.cpp:52: position = top left"},
    {ReliveTypes::eBeeNest, 2, RectUse::Kind::ePoint, "AliveLibAO/BeeNest.cpp:26: swarm position = top left"},
    {ReliveTypes::eFlintLockFire, 2, RectUse::Kind::ePoint, "AliveLibAO/FlintLockFire.cpp:91: position = top left"},
    {ReliveTypes::eHintFly, 2, RectUse::Kind::ePoint, "AliveLibAO/HintFly.cpp:78: position = top left"},
    {ReliveTypes::eLightEffect, 2, RectUse::Kind::ePoint, "AliveLibAO/LightEffect.cpp:41: position = top left"},
    {ReliveTypes::eMeatSack, 0, RectUse::Kind::ePoint, "AliveLibAE/MeatSack.cpp:38, AliveLibAO/MeatSack.cpp:38: position = top left"},
    {ReliveTypes::eRollingBall, 0, RectUse::Kind::ePoint, "AliveLibAE/RollingBall.cpp:76, AliveLibAO/RollingBall.cpp:76: position = top left"},
    {ReliveTypes::eZBall, 2, RectUse::Kind::ePoint, "AliveLibAO/ZBall.cpp:87: position = top left"},
    {ReliveTypes::eZzzSpawner, 0, RectUse::Kind::ePoint, "GameObjects/ZzzSpawner.cpp:16: position = top left"},
    {ReliveTypes::eTorturedMud, 1, RectUse::Kind::ePoint, "AliveLibAE/TorturedMudokon.cpp:35: position = top left"},
    {ReliveTypes::eHoneySack, 2, RectUse::Kind::ePoint, "AliveLibAO/HoneySack.cpp:42: position = top left"},
    {ReliveTypes::eGasEmitter, 0, RectUse::Kind::ePoint, "GameObjects/GasEmitter.cpp:40: emitter position = top left"},
    {ReliveTypes::eBoomMachine, 0, RectUse::Kind::ePoint, "GameObjects/BoomMachine.cpp:45: top left plus half a grid cell"},
    {ReliveTypes::eChimeLock, 2, RectUse::Kind::ePoint, "AliveLibAO/ChimeLock.cpp:56-120: top left plus constants"},
    {ReliveTypes::eGasCountDown, 0, RectUse::Kind::ePoint, "GameObjects/GasCountDown.cpp:33-34: the digits are drawn at the top left (LcdLayout::GasCountDown); the right and bottom are never read"},
    {ReliveTypes::eColourfulMeter, 1, RectUse::Kind::ePoint, "AliveLibAE/ColourfulMeter.cpp:21-22,34-35: the gauge and the countdown text are placed from the top left; the right and bottom are never read"},
    {ReliveTypes::ePulley, 0, RectUse::Kind::ePoint, "AliveLibAE/LiftPoint.cpp:645-700 (PulleyInit): only the TLV's left (matched against the lift's platform) and top (where the wheel is) are read; AO LiftPoint.cpp:609-640 the same"},
    {ReliveTypes::eLCDStatusBoard, 0, RectUse::Kind::ePoint, "AliveLibAE/LCDStatusBoard.cpp:39-40, AO the same: the board's screen position = top left"},
    {ReliveTypes::eMine, 0, RectUse::Kind::ePositionOnly, "GameObjects/Mine.cpp:51: MineInit (the floor under the rectangle); no other read"},
    {ReliveTypes::eTimedMine, 2, RectUse::Kind::ePositionOnly, "AliveLibAO/TimedMine.cpp:67,73: top left plus 12, or the middle"},
    {ReliveTypes::eUXB, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/UXB.cpp:155, AliveLibAO/UXB.cpp:140: UxbInit (floor)"},
    {ReliveTypes::eStatusLight, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/StatusLight.cpp:59: StatusLightInit (floor or trap door)"},
    {ReliveTypes::eFlyingSlig, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/FlyingSlig.cpp:205-211: the middle, then FlyingSligInit: the rectangle is the ray that finds its track line"},
    {ReliveTypes::eFlyingSligSpawner, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/FlyingSligSpawner.cpp:92: finds itself again by a 25 by 25 box at its top left (any size passes); the slig it makes is placed as a flying slig"},
    {ReliveTypes::eMeatSaw, 2, RectUse::Kind::ePositionOnly, "AliveLibAO/MeatSaw.cpp:69: MeatSawInit (left plus 8, top less the travel)"},
    {ReliveTypes::eDoorFlame, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/DoorFlame.cpp:332: DoorFlameInit (top left plus constants)"},
    {ReliveTypes::ePullRingRope, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/PullRingRope.cpp:42: PullRingRopeInit (the middle, top plus 24 plus the rope)"},
    {ReliveTypes::eMudokon, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/Mudokon.cpp:314,561: the middle, MudokonInit (floor); AO the same"},
    {ReliveTypes::eFleech, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/Fleech.cpp:143-147: the middle for the hoist, FleechInit (floor or hanging)"},
    {ReliveTypes::eScrab, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/Scrab.cpp:66,111: top left plus 12, ScrabInit (floor)"},
    {ReliveTypes::eParamite, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/Paramite.cpp:103: top left plus 12, ParamiteInit (floor)"},
    {ReliveTypes::eSlog, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/Slog.cpp:92-145: top left, SlogInit (floor)"},
    {ReliveTypes::eGlukkon, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/Glukkon.cpp:1932: GlukkonInit (floor)"},
    {ReliveTypes::eGreeter, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/Greeter.cpp:48: GreeterInit"},
    {ReliveTypes::eCrawlingSlig, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/CrawlingSlig.cpp:100: the middle, CrawlingSligInit (floor)"},
    {ReliveTypes::eSlurg, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/Slurg.cpp:55: SlurgInit (floor)"},
    {ReliveTypes::eMovingBomb, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/MovingBomb.cpp:56,75: MovingBombInit: the rectangle is the ray that finds its track line"},
    {ReliveTypes::eBat, 2, RectUse::Kind::ePositionOnly, "AliveLibAO/Bat.cpp:40: BatInit: the rectangle is the ray that finds its track line"},
    {ReliveTypes::SlingMud, 2, RectUse::Kind::ePositionOnly, "AliveLibAO/SlingMudokon.cpp:69: SlingMudokonInit: the rectangle is the ray that finds its track line"},
    {ReliveTypes::eParamiteWebLine, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/ParamiteWebLine.cpp:55-59: ParamiteWebLineInit (the rectangle is the ray that finds its line)"},
    {ReliveTypes::eFootSwitch, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/FootSwitch.cpp:52-53: the middle and the bottom; AO FootSwitch.cpp:45: top left plus 12"},
    {ReliveTypes::eRockSack, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/RockSack.cpp:40-41: the middle and the bottom"},
    {ReliveTypes::eBoneBag, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/BoneBag.cpp:45-46: the middle and the bottom"},
    {ReliveTypes::eBrewMachine, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/BrewMachine.cpp:43-45: the middle; the text at top left plus 5"},
    {ReliveTypes::eDoorBlocker, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/DoorBlocker.cpp:23: the middle"},
    {ReliveTypes::eCrawlingSligButton, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/CrawlingSligButton.cpp:62-63: the middle and the bottom"},
    {ReliveTypes::eSlapLock, 1, RectUse::Kind::ePositionOnly, "AliveLibAE/SlapLock.cpp:55-58: the middle and the bottom"},
    {ReliveTypes::eFallingItem, 0, RectUse::Kind::ePositionOnly, "AliveLibAE/FallingItem.cpp:48-49,74-75: the middle and the bottom (where it is placed); no area read"},
    {ReliveTypes::eLever, 2, RectUse::Kind::ePositionOnly, "AliveLibAO/Lever.cpp:38: LeverInit (floor). AE is an AREA: Slig::FindLever (AliveLibAE/Slig.cpp:6177-6192) looks the lever up by the Slig's position inside its rectangle"},
};

static const RectUseRow* Find(ReliveTypes type, GameType game)
{
    for (const RectUseRow& row : kRows)
    {
        if (row.mType == type && (row.mGames == 0 || (row.mGames == 1 && game == GameType::eAe) || (row.mGames == 2 && game == GameType::eAo)))
        {
            return &row;
        }
    }
    return nullptr;
}

RectUse::Kind RectUse::Of(ReliveTypes type, GameType game)
{
    const RectUseRow* row = Find(type, game);
    return row ? row->mKind : Kind::eArea;
}

bool RectUse::IsNotAnArea(ReliveTypes type, GameType game)
{
    return Of(type, game) != Kind::eArea;
}

const char* RectUse::Reason(ReliveTypes type, GameType game)
{
    const RectUseRow* row = Find(type, game);
    return row ? row->mReason : "";
}
