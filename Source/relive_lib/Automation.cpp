#include "Automation.hpp"
#include "LevelRegistry.hpp"
#include "NewGame.hpp"
#include "GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"
#include "GameObjects/ScreenManager.hpp"
#include <cstdlib>
#include "AutomationSpawn.hpp"
#include "BaseMap.hpp"
#include "Engine.hpp"
#include "GameType.hpp"
#include "PsxDisplay.hpp"
#include "SoundDebug.hpp"
#include "SpawnDump.hpp"
#include "StateHash.hpp"
#include "Bot/Ask/Checkpoint.hpp"
#include "SwitchStates.hpp"
#include "Movie.hpp"
#include "ResourceManager.hpp"
#include "StoryRules.hpp"
#include "logger.hpp"
#include "Renderer/IRenderer.hpp"
#include "GameObjects/BaseAliveGameObject.hpp"
#include "GameObjects/PlatformBase.hpp"
#include "GameObjects/IBirdPortal.hpp"
#include "GameObjects/Electrocute.hpp"
#include "ObjectIds.hpp"
#include "../AliveLibAE/InvisibleEffect.hpp"
#include "data_conversion/AnimConversionInfo.hpp"
#include "data_conversion/EnumSerialization.hpp"
#include "data_conversion/PNGFile.hpp"
#include "data_conversion/file_system.hpp"
#include "../AliveLibAE/Abe.hpp"
#include "../AliveLibAE/DDCheat.hpp"
#include "GameObjects/BaseThrowable.hpp"
#include "../AliveLibAE/GameEnderController.hpp"
#include "../AliveLibAO/DDCheat.hpp"
#include "../AliveLibAE/Input.hpp"
#include "../AliveLibAE/MainMenu.hpp"
#include "../AliveLibAE/PauseMenu.hpp"
#include "../AliveLibAE/QuikSave.hpp"
#include "../AliveLibAE/LCDStatusBoard.hpp"
#include "GameObjects/ThrowableArray.hpp"
#include "data_conversion/AEQuicksaveJson.hpp"
#include "nlohmann/json.hpp"
#include <algorithm>
#include "../AliveLibAO/Abe.hpp"
#include "../AliveLibAO/Slig.hpp"
#include "../AliveLibAO/Mudokon.hpp"
#include "GameObjects/BaseThrowable.hpp"
#include "../AliveLibAO/GameEnderController.hpp"
#include "../AliveLibAO/MainMenu.hpp"
#include "../AliveLibAO/PauseMenu.hpp"
#include "../AliveLibAO/QuikSave.hpp"
#include "../AliveLibAO/QuikSaveJson.hpp"
#include "../AliveLibAO/SaveGame.hpp"
#include <SDL3/SDL_timer.h>
#include <sstream>

extern s16 gNumCamSwappers; // Engine.cpp

// No default, so a type added to ReliveTypes without a name here is a warning
const char* ReliveTypeName(ReliveTypes type)
{
    switch (type)
    {
        case ReliveTypes::eNone: return "eNone";
        case ReliveTypes::eCrawlingSligButton: return "eCrawlingSligButton";
        case ReliveTypes::eWheelSyncer: return "eWheelSyncer";
        case ReliveTypes::eDemoSpawnPoint: return "eDemoSpawnPoint";
        case ReliveTypes::eMultiSwitchController: return "eMultiSwitchController";
        case ReliveTypes::eStatusLight: return "eStatusLight";
        case ReliveTypes::eSlapLock: return "eSlapLock";
        case ReliveTypes::eParamiteWebLine: return "eParamiteWebLine";
        case ReliveTypes::eGlukkonSwitch: return "eGlukkonSwitch";
        case ReliveTypes::eDoorBlocker: return "eDoorBlocker";
        case ReliveTypes::eTrainDoor: return "eTrainDoor";
        case ReliveTypes::eLevelLoader: return "eLevelLoader";
        case ReliveTypes::eSligGetWings: return "eSligGetWings";
        case ReliveTypes::eSligGetPants: return "eSligGetPants";
        case ReliveTypes::eTeleporter: return "eTeleporter";
        case ReliveTypes::eWater: return "eWater";
        case ReliveTypes::eWorkWheel: return "eWorkWheel";
        case ReliveTypes::eLCDScreen: return "eLCDScreen";
        case ReliveTypes::eInvisibleSwitch: return "eInvisibleSwitch";
        case ReliveTypes::eDoorFlame: return "eDoorFlame";
        case ReliveTypes::eMovingBomb: return "eMovingBomb";
        case ReliveTypes::eMainMenuController: return "eMainMenuController";
        case ReliveTypes::eHintFly: return "eHintFly";
        case ReliveTypes::eSecurityDoor: return "eSecurityDoor";
        case ReliveTypes::eCreditsController: return "eCreditsController";
        case ReliveTypes::eLCDStatusBoard: return "eLCDStatusBoard";
        case ReliveTypes::eSwitchStateBooleanLogic: return "eSwitchStateBooleanLogic";
        case ReliveTypes::eLightEffect: return "eLightEffect";
        case ReliveTypes::eSlogSpawner: return "eSlogSpawner";
        case ReliveTypes::eGasEmitter: return "eGasEmitter";
        case ReliveTypes::eRingCancel: return "eRingCancel";
        case ReliveTypes::eElumWall: return "eElumWall";
        case ReliveTypes::eAbeStart: return "eAbeStart";
        case ReliveTypes::eBeeSwarmHole: return "eBeeSwarmHole";
        case ReliveTypes::eFallingItem: return "eFallingItem";
        case ReliveTypes::eShadowZone: return "eShadowZone";
        case ReliveTypes::eStartController: return "eStartController";
        case ReliveTypes::eBirdPortalExit: return "eBirdPortalExit";
        case ReliveTypes::eHoneyDripTarget: return "eHoneyDripTarget";
        case ReliveTypes::ePathTransition: return "ePathTransition";
        case ReliveTypes::eZSligCover: return "eZSligCover";
        case ReliveTypes::eResetPath: return "eResetPath";
        case ReliveTypes::eElumPathTrans: return "eElumPathTrans";
        case ReliveTypes::eScrabBoundLeft: return "eScrabBoundLeft";
        case ReliveTypes::eScrabBoundRight: return "eScrabBoundRight";
        case ReliveTypes::eScrabNoFall: return "eScrabNoFall";
        case ReliveTypes::eMovingBombStopper: return "eMovingBombStopper";
        case ReliveTypes::eElumStart: return "eElumStart";
        case ReliveTypes::eEdge: return "eEdge";
        case ReliveTypes::eSoftLanding: return "eSoftLanding";
        case ReliveTypes::eMovieHandStone: return "eMovieHandStone";
        case ReliveTypes::eBellSongStone: return "eBellSongStone";
        case ReliveTypes::eDemoPlaybackStone: return "eDemoPlaybackStone";
        case ReliveTypes::eHandStone: return "eHandStone";
        case ReliveTypes::eHoist: return "eHoist";
        case ReliveTypes::eContinuePoint: return "eContinuePoint";
        case ReliveTypes::eWellLocal: return "eWellLocal";
        case ReliveTypes::eWellExpress: return "eWellExpress";
        case ReliveTypes::eMudokonPathTrans: return "eMudokonPathTrans";
        case ReliveTypes::eRingMudokon: return "eRingMudokon";
        case ReliveTypes::eLiftMudokon: return "eLiftMudokon";
        case ReliveTypes::eInvisibleZone: return "eInvisibleZone";
        case ReliveTypes::eEnemyStopper: return "eEnemyStopper";
        case ReliveTypes::eSligBoundLeft: return "eSligBoundLeft";
        case ReliveTypes::eSligBoundRight: return "eSligBoundRight";
        case ReliveTypes::eSligPersist: return "eSligPersist";
        case ReliveTypes::eZzzSpawner: return "eZzzSpawner";
        case ReliveTypes::eKillUnsavedMuds: return "eKillUnsavedMuds";
        case ReliveTypes::eDeathDrop: return "eDeathDrop";
        case ReliveTypes::eAlarm: return "eAlarm";
        case ReliveTypes::eScreenManager: return "eScreenManager";
        case ReliveTypes::eBackgroundAnimation: return "eBackgroundAnimation";
        case ReliveTypes::eBat: return "eBat";
        case ReliveTypes::eLiftMover: return "eLiftMover";
        case ReliveTypes::eTimedMine: return "eTimedMine";
        case ReliveTypes::eBullet: return "eBullet";
        case ReliveTypes::eDDCheat: return "eDDCheat";
        case ReliveTypes::eBells: return "eBells";
        case ReliveTypes::eChimeLock: return "eChimeLock";
        case ReliveTypes::eGasCountDown: return "eGasCountDown";
        case ReliveTypes::eParticleBurst: return "eParticleBurst";
        case ReliveTypes::eDoor: return "eDoor";
        case ReliveTypes::eGameSpeak: return "eGameSpeak";
        case ReliveTypes::eElectricWall: return "eElectricWall";
        case ReliveTypes::eElum: return "eElum";
        case ReliveTypes::eBellHammer: return "eBellHammer";
        case ReliveTypes::ePalOverwriter: return "ePalOverwriter";
        case ReliveTypes::eGroundExplosion: return "eGroundExplosion";
        case ReliveTypes::eSecurityClaw: return "eSecurityClaw";
        case ReliveTypes::eRockSpawner: return "eRockSpawner";
        case ReliveTypes::eFlintLockFire: return "eFlintLockFire";
        case ReliveTypes::eThrowableTotalIndicator: return "eThrowableTotalIndicator";
        case ReliveTypes::eFootSwitch: return "eFootSwitch";
        case ReliveTypes::eGameEnderController: return "eGameEnderController";
        case ReliveTypes::eDeathBird: return "eDeathBird";
        case ReliveTypes::eLoadingFile: return "eLoadingFile";
        case ReliveTypes::eGrenade: return "eGrenade";
        case ReliveTypes::eBoomMachine: return "eBoomMachine";
        case ReliveTypes::eBackgroundGlukkon: return "eBackgroundGlukkon";
        case ReliveTypes::eAbe: return "eAbe";
        case ReliveTypes::MainMenuFade: return "MainMenuFade";
        case ReliveTypes::eHoneySack: return "eHoneySack";
        case ReliveTypes::eHoney: return "eHoney";
        case ReliveTypes::eClawOrBirdPortalTerminator: return "eClawOrBirdPortalTerminator";
        case ReliveTypes::eMudokon: return "eMudokon";
        case ReliveTypes::eLiftPoint: return "eLiftPoint";
        case ReliveTypes::eMeat: return "eMeat";
        case ReliveTypes::eMeatSack: return "eMeatSack";
        case ReliveTypes::eMeatSaw: return "eMeatSaw";
        case ReliveTypes::eMine: return "eMine";
        case ReliveTypes::eRollingBallStopperShaker: return "eRollingBallStopperShaker";
        case ReliveTypes::eMotionDetector: return "eMotionDetector";
        case ReliveTypes::eRollingBallStopper: return "eRollingBallStopper";
        case ReliveTypes::ePauseMenu: return "ePauseMenu";
        case ReliveTypes::eParamite: return "eParamite";
        case ReliveTypes::eDemoPlayback: return "eDemoPlayback";
        case ReliveTypes::eBirdPortal: return "eBirdPortal";
        case ReliveTypes::eBirdPortalTerminator: return "eBirdPortalTerminator";
        case ReliveTypes::eFG1: return "eFG1";
        case ReliveTypes::eAbilityRing: return "eAbilityRing";
        case ReliveTypes::eRock: return "eRock";
        case ReliveTypes::eRockSack: return "eRockSack";
        case ReliveTypes::eRollingBall: return "eRollingBall";
        case ReliveTypes::eRope: return "eRope";
        case ReliveTypes::eAirExplosion: return "eAirExplosion";
        case ReliveTypes::eRedLaser: return "eRedLaser";
        case ReliveTypes::eScrab: return "eScrab";
        case ReliveTypes::eScreenClipper: return "eScreenClipper";
        case ReliveTypes::eEffectBase: return "eEffectBase";
        case ReliveTypes::eFade: return "eFade";
        case ReliveTypes::eFlash: return "eFlash";
        case ReliveTypes::eScreenWave: return "eScreenWave";
        case ReliveTypes::eUnknown: return "eUnknown";
        case ReliveTypes::eShrykull: return "eShrykull";
        case ReliveTypes::eSlig: return "eSlig";
        case ReliveTypes::eSlog: return "eSlog";
        case ReliveTypes::SlingMud: return "SlingMud";
        case ReliveTypes::eSligSpawner: return "eSligSpawner";
        case ReliveTypes::eZBall: return "eZBall";
        case ReliveTypes::eParticle: return "eParticle";
        case ReliveTypes::eZapLine: return "eZapLine";
        case ReliveTypes::eBeeSwarm: return "eBeeSwarm";
        case ReliveTypes::eBeeNest: return "eBeeNest";
        case ReliveTypes::eLever: return "eLever";
        case ReliveTypes::eTrapDoor: return "eTrapDoor";
        case ReliveTypes::eUXB: return "eUXB";
        case ReliveTypes::eMovie: return "eMovie";
        case ReliveTypes::eCameraSwapper: return "eCameraSwapper";
        case ReliveTypes::eElectrocute: return "eElectrocute";
        case ReliveTypes::eTimedMine_or_MovingBomb: return "eTimedMine_or_MovingBomb";
        case ReliveTypes::eBone: return "eBone";
        case ReliveTypes::eBoneBag: return "eBoneBag";
        case ReliveTypes::eBrewMachine: return "eBrewMachine";
        case ReliveTypes::eSligButton: return "eSligButton";
        case ReliveTypes::eExplosionSet: return "eExplosionSet";
        case ReliveTypes::eZapSpark: return "eZapSpark";
        case ReliveTypes::eMetal: return "eMetal";
        case ReliveTypes::eMinesAlarm: return "eMinesAlarm";
        case ReliveTypes::eCrawlingSlig: return "eCrawlingSlig";
        case ReliveTypes::eDrill: return "eDrill";
        case ReliveTypes::eLaughingGas: return "eLaughingGas";
        case ReliveTypes::eDoorLock: return "eDoorLock";
        case ReliveTypes::eDove: return "eDove";
        case ReliveTypes::eEvilFart: return "eEvilFart";
        case ReliveTypes::eFleech: return "eFleech";
        case ReliveTypes::ePossessionFlicker: return "ePossessionFlicker";
        case ReliveTypes::eFlyingSlig: return "eFlyingSlig";
        case ReliveTypes::eFlyingSligSpawner: return "eFlyingSligSpawner";
        case ReliveTypes::eColourfulMeter: return "eColourfulMeter";
        case ReliveTypes::eAnimationState: return "eAnimationState";
        case ReliveTypes::eSpark: return "eSpark";
        case ReliveTypes::eHoneyDrip: return "eHoneyDrip";
        case ReliveTypes::eBellSong: return "eBellSong";
        case ReliveTypes::eClaw: return "eClaw";
        case ReliveTypes::eBoomMachinePipe: return "eBoomMachinePipe";
        case ReliveTypes::eRollingBallShaker: return "eRollingBallShaker";
        case ReliveTypes::eParamiteWeb: return "eParamiteWeb";
        case ReliveTypes::eCircularFade: return "eCircularFade";
        case ReliveTypes::eOrbWhirlWind: return "eOrbWhirlWind";
        case ReliveTypes::eDeathGas: return "eDeathGas";
        case ReliveTypes::eBulletShell: return "eBulletShell";
        case ReliveTypes::eGibs: return "eGibs";
        case ReliveTypes::eBlood: return "eBlood";
        case ReliveTypes::eGameSpeakListener: return "eGameSpeakListener";
        case ReliveTypes::eAliveObjectState: return "eAliveObjectState";
        case ReliveTypes::eEventsState: return "eEventsState";
        case ReliveTypes::eWorldStatics: return "eWorldStatics";
        case ReliveTypes::eSlapLock_OrbWhirlWind: return "eSlapLock_OrbWhirlWind";
        case ReliveTypes::eGreeter: return "eGreeter";
        case ReliveTypes::eGlukkon: return "eGlukkon";
        case ReliveTypes::eHelpPhone: return "eHelpPhone";
        case ReliveTypes::eEyeOrbPart: return "eEyeOrbPart";
        case ReliveTypes::eInvisibleEffect: return "eInvisibleEffect";
        case ReliveTypes::ePulley: return "ePulley";
        case ReliveTypes::eResourceManager: return "eResourceManager";
        case ReliveTypes::eSligGetPantsOrWings: return "eSligGetPantsOrWings";
        case ReliveTypes::eRingOrLiftMud: return "eRingOrLiftMud";
        case ReliveTypes::eSecurityOrb: return "eSecurityOrb";
        case ReliveTypes::eText: return "eText";
        case ReliveTypes::eMineCar: return "eMineCar";
        case ReliveTypes::eGreeterBody: return "eGreeterBody";
        case ReliveTypes::eMusicController: return "eMusicController";
        case ReliveTypes::eMusicTrigger: return "eMusicTrigger";
        case ReliveTypes::ePullRingRope: return "ePullRingRope";
        case ReliveTypes::eScrabSpawner: return "eScrabSpawner";
        case ReliveTypes::eMainMenuTransistion: return "eMainMenuTransistion";
        case ReliveTypes::eScreenShake: return "eScreenShake";
        case ReliveTypes::eSlamDoor: return "eSlamDoor";
        case ReliveTypes::eSnoozeParticle: return "eSnoozeParticle";
        case ReliveTypes::eLeaf: return "eLeaf";
        case ReliveTypes::eSlurgSpawner: return "eSlurgSpawner";
        case ReliveTypes::eSlurg: return "eSlurg";
        case ReliveTypes::eTimerTrigger: return "eTimerTrigger";
        case ReliveTypes::eTorturedMud: return "eTorturedMud";
        case ReliveTypes::eWebLine: return "eWebLine";
        case ReliveTypes::eWell: return "eWell";
        case ReliveTypes::eThrowableArray: return "eThrowableArray";
        case ReliveTypes::eDoorLight: return "eDoorLight";
        case ReliveTypes::eHoistParticle: return "eHoistParticle";
    }
    return "unknown";
}

static const char_type* TypeName(ReliveTypes type)
{
    return ReliveTypeName(type);
}

static std::string LevelName(EReliveLevelIds level)
{
    return nlohmann::json(level).get<std::string>();
}

// AO's quicksave of now as save_world's file: its json, and the level, path and camera by the names a "start" takes (the keys
// AO's own save has them under, so a script can start where the save is before it loads it). The game's own quicksave is put back
// as it was, so a later death goes back to the game's own last save.
static std::string AoWorldText(BaseMap& map)
{
    auto active = std::make_unique<AO::Quicksave>(AO::QuikSave::gActiveQuicksaveData);
    AO::QuikSave::DoQuicksave(map);
    nlohmann::json j;
    AO::to_json(j, AO::QuikSave::gActiveQuicksaveData);
    AO::QuikSave::gActiveQuicksaveData = *active;
    j["current_level"] = LevelName(map.mCurrentLevel);
    j["current_path"] = map.mCurrentPath;
    j["current_camera"] = map.mCurrentCamera;
    return j.dump();
}

// eNone if name isn't a level of the game or of a mod (a typo is not made a level here)
static EReliveLevelIds LevelFromName(const std::string& name)
{
    EReliveLevelIds level = EReliveLevelIds::eNone;
    return LevelRegistry::Find(name, level) ? level : EReliveLevelIds::eNone;
}

static bool ParseInt(const std::string& text, s32& value)
{
    try
    {
        std::size_t used = 0;
        value = std::stoi(text, &used);
        return used == text.size();
    }
    catch (const std::exception&)
    {
        return false;
    }
}

// The arguments naming a camera, from first on: <level> <path> <camera>
static bool CheckCameraArgs(const Automation::Command& command, std::size_t first, std::string& error)
{
    if (LevelFromName(command.mArgs[first]) == EReliveLevelIds::eNone)
    {
        error = "unknown level '" + command.mArgs[first] + "'";
        return false;
    }

    for (std::size_t i = first + 1; i < first + 3; i++)
    {
        s32 value = 0;
        if (!ParseInt(command.mArgs[i], value) || value < 0)
        {
            error = "'" + command.mArgs[i] + "' isn't a path or camera number";
            return false;
        }
    }
    return true;
}

// Checks a command's arguments, setting error if they're wrong
static bool CheckCommand(const Automation::Command& command, std::string& error)
{
    const std::string& name = command.mName;
    const std::size_t argCount = command.mArgs.size();

    auto expectArgs = [&](std::size_t count, const char_type* usage)
    {
        if (argCount != count)
        {
            error = std::string("expected: ") + usage;
            return false;
        }
        return true;
    };

    auto expectNumber = [&](const std::string& arg, s32 minimum)
    {
        s32 value = 0;
        if (!ParseInt(arg, value) || value < minimum)
        {
            error = "'" + arg + "' isn't a number of at least " + std::to_string(minimum);
            return false;
        }
        return true;
    };

    if (name == "start")
    {
        if ((argCount != 3 && argCount != 5 && argCount != 6) || (argCount == 6 && command.mArgs[5] != "half"))
        {
            error = "expected: start <level> <path> <camera> [<x> <y> [half]]";
            return false;
        }
        if (!CheckCameraArgs(command, 0, error))
        {
            return false;
        }
        if (argCount == 6 && command.mArgs[5] != "half")
        {
            error = "expected: start <level> <path> <camera> <x> <y> half";
            return false;
        }
        return argCount == 3 || (expectNumber(command.mArgs[3], 0) && expectNumber(command.mArgs[4], 0));
    }

    if (SoundDebug::IsSoundCommand(name))
    {
        return SoundDebug::Check(name, command.mArgs, error);
    }

    if (name == "fmv")
    {
        return expectArgs(1, "fmv <name>");
    }

    if (name == "wait_frames")
    {
        return expectArgs(1, "wait_frames <n>") && expectNumber(command.mArgs[0], 1);
    }

    if (name == "wait_until")
    {
        if (argCount == 1 && command.mArgs[0] == "in_game")
        {
            return true;
        }
        if (argCount == 4 && command.mArgs[0] == "camera")
        {
            return CheckCameraArgs(command, 1, error);
        }
        // (any camera of that path)
        if (argCount == 3 && command.mArgs[0] == "path")
        {
            return expectNumber(command.mArgs[2], 1);
        }
        error = "expected: wait_until in_game, wait_until camera <level> <path> <camera>, or wait_until path <level> <path>";
        return false;
    }

    if (name == "hold")
    {
        u32 bits = 0;
        return expectArgs(2, "hold <buttons> <frames>") && Automation::ParseButtons(command.mArgs[0], bits, error) && expectNumber(command.mArgs[1], 1);
    }

    if (name == "electrocute")
    {
        if (argCount > 1 || (argCount == 1 && command.mArgs[0] != "extra"))
        {
            error = "expected: electrocute [extra]";
            return false;
        }
        return true;
    }

    if (name == "invincible")
    {
        return expectArgs(0, "invincible");
    }

    if (name == "show_only")
    {
        if (argCount != 1 && argCount != 3)
        {
            error = "expected: show_only <type name, e.g. eWell, or a comma separated list: eWell,eFG1> [<x> <y>]";
            return false;
        }
        return true;
    }

    if (name == "hide_objects")
    {
        if (argCount != 1 && argCount != 3)
        {
            error = "expected: hide_objects <type name, e.g. eWell> [<x> <y>]";
            return false;
        }
        return true;
    }

    if (name == "spawn")
    {
        if (argCount != 1 || !AutomationSpawn::IsKnown(command.mArgs[0]))
        {
            error = "expected: spawn <name>, one of:";
            for (const std::string& known : AutomationSpawn::Names())
            {
                error += " " + known;
            }
            return false;
        }
        return true;
    }

    if (name == "invisible")
    {
        if (argCount != 1 || (command.mArgs[0] != "out" && command.mArgs[0] != "in" && command.mArgs[0] != "now"))
        {
            error = "expected: invisible <out|in|now>";
            return false;
        }
        return true;
    }

    if (name == "both_temples")
    {
        return expectArgs(0, "both_temples");
    }

    if (name == "healing")
    {
        return expectArgs(0, "healing");
    }

    if (name == "kill_mudokon")
    {
        return expectArgs(0, "kill_mudokon");
    }

    if (name == "take_damage")
    {
        return expectArgs(2, "take_damage <victim type> <damaging type>");
    }

    if (name == "give_throwables")
    {
        PathThrowable ignored = PathThrowable::eNone;
        if (argCount == 2 && !PathThrowableByName(command.mArgs[1], ignored))
        {
            error = "expected: give_throwables <count> [rock|meat|bone|grenade|none]";
            return false;
        }
        return (argCount == 1 || argCount == 2) && expectNumber(command.mArgs[0], 0);
    }

    if (name == "switch")
    {
        return expectArgs(2, "switch <id> <0|1>") && expectNumber(command.mArgs[0], 0) && expectNumber(command.mArgs[1], 0);
    }

    if (name == "remove_abe")
    {
        return expectArgs(0, "remove_abe");
    }

    if (name == "set_tally")
    {
        return expectArgs(2, "set_tally <killed> <rescued>") && expectNumber(command.mArgs[0], 0) && expectNumber(command.mArgs[1], 0);
    }

    if (name == "end_game")
    {
        return expectArgs(0, "end_game");
    }

    if (name == "story_flag")
    {
        return expectArgs(2, "story_flag <name> <0|1>") && expectNumber(command.mArgs[1], 0);
    }

    if (name == "visited")
    {
        // (the first: barracks, bonewerkz, or anything else for feeco_ender)
        return expectArgs(2, "visited <barracks|bonewerkz|feeco_ender> <0|1>") && expectNumber(command.mArgs[1], 0);
    }

    if (name == "expect_objects")
    {
        return expectArgs(2, "expect_objects <type> <count>") && expectNumber(command.mArgs[1], 0);
    }

    if (name == "expect_switch")
    {
        return expectArgs(2, "expect_switch <id> <value>") && expectNumber(command.mArgs[0], 0) && expectNumber(command.mArgs[1], 0);
    }

    if (name == "expect_controlled")
    {
        return expectArgs(1, "expect_controlled <type|none>");
    }

    if (name == "checkpoint")
    {
        return expectArgs(0, "checkpoint");
    }

    if (name == "expect_object_near")
    {
        return expectArgs(4, "expect_object_near <type> <x> <y> <range>") && expectNumber(command.mArgs[1], -100000) && expectNumber(command.mArgs[2], -100000) && expectNumber(command.mArgs[3], 0);
    }
    if (name == "expect_abe_near")
    {
        return expectArgs(3, "expect_abe_near <x> <y> <range>") && expectNumber(command.mArgs[0], -100000) && expectNumber(command.mArgs[1], -100000) && expectNumber(command.mArgs[2], 0);
    }

    if (name == "screenshot")
    {
        return expectArgs(1, "screenshot <file.png>");
    }

    if (name == "dump_state")
    {
        return expectArgs(1, "dump_state <file.json>");
    }

    if (name == "dump_objects")
    {
        return expectArgs(1, "dump_objects <file.json>");
    }

    if (name == "dump_game_config")
    {
        return expectArgs(1, "dump_game_config <file.json>");
    }

    if (name == "restore_at")
    {
        if (argCount < 1 || argCount > 2 || (argCount == 2 && command.mArgs[1] != "report") || !expectNumber(command.mArgs[0], 0))
        {
            error = "expected: restore_at <game frame> [report]";
            return false;
        }
        return true;
    }

    if (name == "hash_log")
    {
        const bool named = argCount == 2 || argCount == 4;
        s32 first = 0;
        s32 last = 0;
        const bool range = argCount < 3 || (ParseInt(command.mArgs[argCount - 2], first) && ParseInt(command.mArgs[argCount - 1], last) && first >= 0 && last >= first);
        if (argCount < 1 || argCount > 4 || !range || (named && command.mArgs[1] != "full" && command.mArgs[1] != "brief"))
        {
            error = "expected: hash_log <file> [full|brief] [<first game frame> <last game frame>]";
            return false;
        }
        return true;
    }

    if (name == "record_frames")
    {
        if (argCount < 1)
        {
            error = "expected: record_frames <file> [<type name> ...] or record_frames off";
            return false;
        }
        return true;
    }

    if (name == "spawn_record")
    {
        return expectArgs(1, "spawn_record <file>");
    }

    if (name == "spawn_snapshot")
    {
        return expectArgs(0, "spawn_snapshot");
    }

    if (name == "hash_mark")
    {
        return expectArgs(1, "hash_mark <name>");
    }

    if (name == "dump_raw")
    {
        return expectArgs(1, "dump_raw <file>");
    }

    if (name == "expect_hash")
    {
        if (argCount < 1 || (argCount > 1 && command.mArgs[1] != "ignore") || argCount == 2)
        {
            error = "expected: expect_hash <name> [ignore <class>...]";
            return false;
        }
        return true;
    }

    if (name == "quicksave" || name == "press_f5" || name == "press_f6")
    {
        return expectArgs(0, name.c_str());
    }

    if (name == "save_game" || name == "load_game")
    {
        return expectArgs(1, name == "save_game" ? "save_game <file.json>" : "load_game <file.json>");
    }

    if (name == "save_world" || name == "load_world")
    {
        return expectArgs(1, name == "save_world" ? "save_world <file.json>" : "load_world <file.json>");
    }

    if (name == "quickload")
    {
        return expectArgs(0, "quickload");
    }

    if (name == "bot_trace")
    {
        return expectArgs(1, "bot_trace <file>");
    }

    if (name == "bot_moves")
    {
        return expectArgs(1, "bot_moves <file>");
    }

    if (name == "bot_nav_dump")
    {
        if (argCount == 2 && command.mArgs[1] == "saves")
        {
            return true;
        }
        return expectArgs(1, "bot_nav_dump <file> [saves]");
    }

    if (name == "bot_log")
    {
        return expectArgs(1, "bot_log <file>");
    }

    if (name == "bot_order")
    {
        return expectArgs(1, "bot_order <file>");
    }

    if (name == "bot")
    {
        return expectArgs(1, "bot <profile>") && IBotDriver::MakeAo()->ProfileOk(command.mArgs[0], error);
    }

    if (name == "bot_wait")
    {
        return expectArgs(1, "bot_wait <max frames>") && expectNumber(command.mArgs[0], 1);
    }

    if (name == "bot_wait_leave")
    {
        return expectArgs(1, "bot_wait_leave <max frames>") && expectNumber(command.mArgs[0], 1);
    }

    if (name == "save_paths")
    {
        // (a third argument, "world", makes AO write the whole world as save_world does, not AO's own save)
        if (argCount == 3 && command.mArgs[2] == "world")
        {
            return expectNumber(command.mArgs[1], 0);
        }
        return expectArgs(2, "save_paths <dir> <settle frames> [world]") && expectNumber(command.mArgs[1], 0);
    }

    if (name == "bot_stop")
    {
        return expectArgs(0, "bot_stop");
    }

    if (name == "expect_bot_restores")
    {
        return expectArgs(1, "expect_bot_restores <at least>") && expectNumber(command.mArgs[0], 0);
    }

    if (name == "replay")
    {
        return expectArgs(argCount == 3 ? 3 : 1, "replay <inputs file> [until <game frame>]");
    }

    if (name == "bot_report" || name == "bot_inputs")
    {
        return expectArgs(1, (name + " <file>").c_str());
    }

    if (name == "expect_bot")
    {
        if (argCount != 1 || (command.mArgs[0] != "done" && command.mArgs[0] != "stuck" && command.mArgs[0] != "running"))
        {
            error = "expected: expect_bot done|stuck|running";
            return false;
        }
        return true;
    }

    if (name == "bot_goto")
    {
        if ((argCount != 2 && argCount != 3) || !expectNumber(command.mArgs[0], -100000) || !expectNumber(command.mArgs[1], -100000) || (argCount == 3 && command.mArgs[2] != "half"))
        {
            error = "expected: bot_goto <x> <y> [half]";
            return false;
        }
        return true;
    }

    if (name == "bot_do")
    {
        const std::string what = argCount > 0 ? command.mArgs[0] : "";
        u32 bits = 0;
        if (what == "wait" && (argCount == 2 || argCount == 3) && expectNumber(command.mArgs[1], 0))
        {
            return argCount == 2 || Automation::ParseButtons(command.mArgs[2], bits, error);
        }
        if (what == "move" && (argCount == 2 || argCount == 3) && expectNumber(command.mArgs[1], -100000))
        {
            if (argCount == 3 && command.mArgs[2] != "walk" && command.mArgs[2] != "run" && command.mArgs[2] != "sneak" && command.mArgs[2] != "roll")
            {
                error = "expected: bot_do move <x> [walk|run|sneak|roll]";
                return false;
            }
            return true;
        }
        if (what == "runroll" && argCount == 3 && expectNumber(command.mArgs[1], -100000) && expectNumber(command.mArgs[2], -100000))
        {
            return true;
        }
        if (what == "face" && argCount == 2 && (command.mArgs[1] == "left" || command.mArgs[1] == "right"))
        {
            return true;
        }
        if (what == "runjump" && argCount == 3 && expectNumber(command.mArgs[1], -100000) && (command.mArgs[2] == "left" || command.mArgs[2] == "right"))
        {
            return true;
        }
        if (what == "walkoff" && argCount == 2 && (command.mArgs[1] == "left" || command.mArgs[1] == "right"))
        {
            return true;
        }
        if (what == "press" && (argCount == 2 || argCount == 3))
        {
            return Automation::ParseButtons(command.mArgs[1], bits, error) && (argCount == 2 || expectNumber(command.mArgs[2], 1));
        }
        error = "expected: bot_do wait|move|face|press ... (see Automation.hpp)";
        return false;
    }

    if (name == "draw")
    {
        return expectArgs(1, "draw <0|1>") && expectNumber(command.mArgs[0], 0);
    }

    if (name == "render")
    {
        return expectArgs(1, "render <0|1>") && expectNumber(command.mArgs[0], 0);
    }

    if (name == "restore_check")
    {
        if (argCount < 1 || argCount > 2 || !expectNumber(command.mArgs[0], 1))
        {
            error = "expected: restore_check <frames> [<buttons>]";
            return false;
        }
        u32 bits = 0;
        return argCount == 1 || command.mArgs[1] == "replay" || Automation::ParseButtons(command.mArgs[1], bits, error);
    }

    if (name == "expect_restore_checks")
    {
        return expectArgs(0, "expect_restore_checks");
    }

    if (name == "bot_ask")
    {
        if (argCount < 5 || !expectNumber(command.mArgs[1], 0) || !expectNumber(command.mArgs[2], 0) || !expectNumber(command.mArgs[3], 1))
        {
            error = "expected: bot_ask <line file> <first start> <last start> <step> <out file> [all] [play] [done=line|switch:<id>|rest:<x>] [safe=<n>] [horizon=<n>] [maxtries=<n>]";
            return false;
        }
        return true;
    }

    if (name == "expect_oracle_clean")
    {
        return argCount <= 1;
    }

    // oracle_line <a script line>: adds a step to the line "-" of bot_ask stands for
    if (name == "oracle_line")
    {
        return argCount >= 1;
    }

    if (name == "timeout")
    {
        return expectArgs(1, "timeout <seconds>") && expectNumber(command.mArgs[0], 1);
    }

    if (name == "quit")
    {
        return expectArgs(0, "quit");
    }

    error = "unknown command '" + name + "'";
    return false;
}

bool Automation::Parse(const std::string& script, std::vector<Command>& commands, std::string& error)
{
    commands.clear();

    std::istringstream lines(script);
    std::string line;
    s32 lineNumber = 0;
    while (std::getline(lines, line))
    {
        lineNumber++;

        const std::size_t comment = line.find('#');
        if (comment != std::string::npos)
        {
            line.erase(comment);
        }

        std::istringstream words(line);
        Command command;
        command.mLine = lineNumber;
        if (!(words >> command.mName))
        {
            continue;
        }

        std::string arg;
        while (words >> arg)
        {
            command.mArgs.push_back(arg);
        }

        std::string why;
        if (!CheckCommand(command, why))
        {
            error = "line " + std::to_string(lineNumber) + ": " + why;
            return false;
        }
        commands.push_back(std::move(command));
    }
    return true;
}

Automation::~Automation()
{
    if (mBot && !mBotTracePath.empty())
    {
        SaveText(mBotTracePath, mBot->Trace());
    }
    if (mBot && !mBotLogPath.empty())
    {
        SaveBotLog();
    }
    mBot.reset();
    FlushHashLog();
    FlushSpawnDump();
    if (!mPlayMode)
    {
        SoundDebug::SetScriptFrame(false, 0);
    }
}

Automation::Automation(FileSystem& fs, ResourceManager& resMan, std::vector<Command> commands)
    : mFs(fs)
    , mResMan(resMan)
    , mCommands(std::move(commands))
    , mStartTicks(static_cast<u32>(SDL_GetTicks()))
{
}

Automation::Result Automation::Update(BaseMap& map, bool betweenFrames)
{
    mLoadedInThisTurn = false;
    // A modal (the pause menu, a movie) runs a frame of its own each loop iteration
    const bool frameTick = betweenFrames || map.GetActiveModal() != nullptr;
    // (the frames of the tries the game is asked are not frames of the run: it goes back to where it was after each)
    if (frameTick && !(mBot && mBot->OracleTrying()))
    {
        mFrames++;
    }
    if (!mPlayMode)
    {
        SoundDebug::SetScriptFrame(true, mFrames);
    }

    if (!mHashLogPath.empty() && betweenFrames && !mRestoring && !TheBot().OracleTrying())
    {
        LogHash(map);
    }

    if (!mFrameRecordPath.empty() && betweenFrames && !mRestoring && !TheBot().OracleTrying())
    {
        RecordFrames();
    }

    // (before the bot's turn: the first line it plays on a path begins in this world)
    if (!mSavePathsDir.empty() && betweenFrames && !mRestoring)
    {
        SavePathEntry(map);
    }

    // The bot acts on what the last frame left, before the commands look at it (not on the go-round a restore_at makes: that is no frame, and a turn
    // there would use the next input a frame early)
    if (mBot && !mRestoring)
    {
        TakeBotTurn(map, betweenFrames);
    }

    if (!mClockStarted)
    {
        mClockStarted = true;
        mStartTicks = static_cast<u32>(SDL_GetTicks());
    }

    // (the world is a try's while the game is asked: no command judges it, there is one test for all of them. The time limit holds in it)
    const auto late = [this]() { return !mPlayMode && mNextCommand < mCommands.size() && static_cast<u32>(SDL_GetTicks()) - mStartTicks > mTimeoutMs; };
    if (mBot && mBot->OracleTrying() && !late())
    {
        return Result::eContinue;
    }

    // Commands that finish straight away all run now, e.g. a dump then a screenshot
    while (mNextCommand < mCommands.size())
    {
        const Command& command = mCommands[mNextCommand];

        if (late())
        {
            Fail(command, "timed out after " + std::to_string(mTimeoutMs / 1000) + " seconds");
        }
        else if (command.mName == "quit")
        {
            LOG_INFO("[automation] line %d: quit", command.mLine);
            return Result::eQuit;
        }
        else if (RunCommand(command, map, betweenFrames))
        {
            LOG_INFO("[automation] line %d: %s done", command.mLine, command.mName.c_str());
            mNextCommand++;
            mStep = 0;
            continue;
        }

        if (mFailed)
        {
            return Result::eQuit;
        }
        return Result::eContinue;
    }

    if (mPlayMode)
    {
        return Result::eContinue;
    }
    LOG_INFO("[automation] script finished");
    return Result::eQuit;
}

void Automation::TakeBotTurn(BaseMap& map, bool betweenFrames)
{
    mBotTurnBetweenFrames = betweenFrames;
    mBot->Turn(map, betweenFrames);
    gPsxDisplay.mTrying = gPsxDisplay.mSkipDraw && mBot->OracleTrying();
    static const u32 kLogEvery = 20000; // how often what the log has grown by is written
    if (!mBotLogPath.empty() && ++mBotLogTurns % kLogEvery == 0)
    {
        SaveBotLog();
    }
}

IBotDriver& Automation::TheBot()
{
    if (!mBot)
    {
        mBot = GetGameType() == GameType::eAe ? IBotDriver::MakeAe() : IBotDriver::MakeAo();
        mBot->OnStuck([this](BaseMap& map) { SaveStuckWorld(map); });
    }
    return *mBot;
}

bool Automation::ParseButtons(const std::string& buttons, u32& bits, std::string& error)
{
    struct Button final
    {
        const char* mName;
        u32 mBits;
    };
    // The shared (AE) InputCommands, which AO's input converts from
    static const Button kButtons[] = {
        {"up", InputCommands::eUp},
        {"down", InputCommands::eDown},
        {"left", InputCommands::eLeft},
        {"right", InputCommands::eRight},
        {"run", InputCommands::eRun},
        {"action", InputCommands::eDoAction},
        {"sneak", InputCommands::eSneak},
        {"throw", InputCommands::eThrowItem},
        {"hop", InputCommands::eHop},
        {"roll", InputCommands::eFartOrRoll},
        {"fart", InputCommands::eFartOrRoll},
        {"speak1", InputCommands::eGameSpeak1},
        {"speak2", InputCommands::eGameSpeak2},
        {"speak3", InputCommands::eGameSpeak3},
        {"speak4", InputCommands::eGameSpeak4},
        {"speak5", InputCommands::eGameSpeak5},
        {"speak6", InputCommands::eGameSpeak6},
        {"speak7", InputCommands::eGameSpeak7},
        {"speak8", InputCommands::eGameSpeak8},
        {"chant", InputCommands::eChant},
        {"pause", InputCommands::ePause},
        {"confirm", InputCommands::eUnPause_OrConfirm},
        {"back", InputCommands::eBack},
        {"cheat", InputCommands::eCheatMode},
    };

    bits = 0;
    std::stringstream ss(buttons);
    std::string name;
    while (std::getline(ss, name, '+'))
    {
        bool found = false;
        for (const Button& button : kButtons)
        {
            if (name == button.mName)
            {
                bits |= button.mBits;
                found = true;
                break;
            }
        }
        if (!found)
        {
            error = "unknown button " + name + " (up, down, left, right, run, action, sneak, throw, hop, roll, fart, speak1-8, chant, pause, back, cheat)";
            return false;
        }
    }
    if (bits == 0)
    {
        error = "no buttons";
        return false;
    }
    return true;
}

bool Automation::RunCommand(const Command& command, BaseMap& map, bool betweenFrames)
{
    const std::string& name = command.mName;
    const std::vector<std::string>& args = command.mArgs;

    if (name == "start")
    {
        return Start(command, map, betweenFrames);
    }

    if (SoundDebug::IsSoundCommand(name))
    {
        // Between frames, so it's in the same place in the run each time
        if (!betweenFrames)
        {
            return false;
        }
        std::string error;
        if (!SoundDebug::Run(name, args, error, map, mResMan))
        {
            Fail(command, error);
            return false;
        }
        return true;
    }

    if (name == "fmv")
    {
        // Starts the movie as the game's camera and menu code do: an object that takes over the main
        // loop once it updates. Between frames, so it's always in the same place in the run
        if (!betweenFrames)
        {
            return false;
        }
        relive_new Movie(args[0].c_str(), mResMan, map);
        return true;
    }

    if (name == "wait_frames")
    {
        if (mStep == 0)
        {
            mWaitUntilFrame = mFrames + static_cast<u32>(std::stoi(args[0]));
            mStep = 1;
        }
        return (betweenFrames || map.GetActiveModal()) && mFrames >= mWaitUntilFrame;
    }

    if (name == "wait_until")
    {
        return WaitUntil(command, map, betweenFrames);
    }

    if (name == "hold")
    {
        const bool frameTick = betweenFrames || map.GetActiveModal() != nullptr;
        if (mStep == 0)
        {
            if (!frameTick)
            {
                return false;
            }
            u32 bits = 0;
            std::string error;
            ParseButtons(args[0], bits, error);
            Input().mAutomationInput = bits;
            mWaitUntilFrame = mFrames + static_cast<u32>(std::stoi(args[1]));
            mStep = 1;
        }
        if (frameTick && mFrames >= mWaitUntilFrame)
        {
            Input().mAutomationInput = 0;
            return true;
        }
        return false;
    }

    if (name == "electrocute")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (!sControlledCharacter)
        {
            Fail(command, "there is no controlled character");
            return true;
        }
        relive_new Electrocute(sControlledCharacter, !args.empty(), true, mResMan, map);
        return true;
    }

    if (name == "invincible")
    {
        if (GetGameType() == GameType::eAe)
        {
            gAbeInvincible = true;
        }
        else
        {
            AO::gAbeInvulnerableCheat = 1;
        }
        return true;
    }

    if (name == "spawn")
    {
        if (!betweenFrames)
        {
            return false;
        }
        // Ask for what it needs first and let the main loop's own loading wait load it (no game frame runs meanwhile); the command
        // is asked again after it, so the object is made at the same frame whatever the load time
        if (!mSpawnPended)
        {
            mSpawnPended = true;
            AutomationSpawn::Pend(args[0], mResMan);
            mResMan.RequestLoadingWait();
            return false;
        }
        if (mResMan.IsLoading() || mResMan.LoadingWaitRequested())
        {
            return false;
        }
        mSpawnPended = false;
        if (!AutomationSpawn::Spawn(args[0], mResMan, map))
        {
            Fail(command, "there is no controlled character");
        }
        return true;
    }

    if (name == "invisible")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (!sControlledCharacter || GetGameType() != GameType::eAe)
        {
            Fail(command, "invisible needs AE and a controlled character");
            return true;
        }
        InvisibleEffect* pEffect = nullptr;
        if (sControlledCharacter == gAbe)
        {
            // His own power's, which a save keeps with him
            pEffect = gAbe->InvisibilityEffect();
        }
        else
        {
            pEffect = static_cast<InvisibleEffect*>(sObjectIds.Find_Impl(mInvisibleEffectId));
            if (!pEffect || pEffect->GetDead())
            {
                pEffect = relive_new InvisibleEffect(sControlledCharacter, mResMan, map);
                mInvisibleEffectId = pEffect->mBaseGameObjectId;
            }
        }
        if (args[0] == "out")
        {
            pEffect->BecomeInvisible();
        }
        else if (args[0] == "in")
        {
            pEffect->BecomeVisible();
        }
        else
        {
            pEffect->InstantInvisibility();
        }
        return true;
    }

    if (name == "both_temples")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (!AO::gAbe || GetGameType() != GameType::eAo)
        {
            Fail(command, "both_temples needs AO and Abe");
            return true;
        }
        // (both tattoos: coming into Monsaic Lines then gives the Shrykull, as Abe.cpp does)
        SwitchStates_Set(StorySwitch::Paramonia(), 1);
        SwitchStates_Set(StorySwitch::Scrabania(), 1);
        // (and on the way there: a start in Monsaic Lines itself has no level change into it)
        SwitchStates_Set(StorySwitch::ShrykullToGive(), 1);
        return true;
    }

    if (name == "healing")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (!gAbe || GetGameType() != GameType::eAe)
        {
            Fail(command, "healing needs AE and Abe");
            return true;
        }
        // (as Abe.cpp does when he comes into Necrum with both trials done)
        gAbe->mHaveHealing = true;
        gAbe->mHaveShrykull = 0;
        gAbe->mHaveInvisibility = 0;
        gAbe->mRingPulseTimer = static_cast<s32>(sGnFrame) + 200000;
        return true;
    }

    if (name == "take_damage")
    {
        if (!betweenFrames)
        {
            return false;
        }
        // The nearest live object of the victim's type to the controlled character is hit by something of the other type, through its own VTakeDamage
        auto typeByName = [](const std::string& n) {
            for (s32 i = 7000; i < 7400; i++)
            {
                if (n == TypeName(static_cast<ReliveTypes>(i)))
                {
                    return static_cast<ReliveTypes>(i);
                }
            }
            return ReliveTypes::eNone;
        };
        const ReliveTypes victimType = typeByName(args[0]);
        const ReliveTypes sourceType = typeByName(args[1]);
        BaseGameObject* pVictim = nullptr;
        f64 nearest = 1e12;
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj)
            {
                break;
            }
            auto* pAlive = dynamic_cast<BaseAliveGameObject*>(pObj);
            if (pAlive && !pObj->GetDead() && pObj->Type() == victimType)
            {
                const f64 d = sControlledCharacter ? std::abs(FP_GetDouble(pAlive->mXPos) - FP_GetDouble(sControlledCharacter->mXPos)) : 0.0;
                if (d < nearest)
                {
                    nearest = d;
                    pVictim = pObj;
                }
            }
        }
        if (!pVictim || sourceType == ReliveTypes::eNone)
        {
            Fail(command, "take_damage: no such victim or damaging type");
            return true;
        }
        class DamageSource final : public BaseGameObject
        {
        public:
            DamageSource(ReliveTypes type, ResourceManager& resMan, BaseMap& map)
                : BaseGameObject(true, 0, resMan, map)
            {
                SetType(type);
            }
        };
        auto* pSource = relive_new DamageSource(sourceType, mResMan, map);
        dynamic_cast<BaseAliveGameObject*>(pVictim)->VTakeDamage(pSource);
        pSource->SetDead(true);
        return true;
    }

    if (name == "kill_mudokon")
    {
        if (!betweenFrames)
        {
            return false;
        }
        // Kills the Mudokon nearest to the controlled character the way the game counts a death: its health is 0 and it is taken away, and its destructor tallies the kill against the
        // Zulag the camera is in (gKilledMudokons and gSavedKilledMudsPerZulag)
        BaseAliveGameObject* pNearest = nullptr;
        f64 nearest = 1e12;
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj)
            {
                break;
            }
            if (!pObj->GetDead() && pObj->Type() == ReliveTypes::eMudokon)
            {
                auto* pAlive = static_cast<BaseAliveGameObject*>(pObj);
                const f64 d = sControlledCharacter ? std::abs(FP_GetDouble(pAlive->mXPos) - FP_GetDouble(sControlledCharacter->mXPos)) : 0.0;
                if (d < nearest)
                {
                    nearest = d;
                    pNearest = pAlive;
                }
            }
        }
        if (!pNearest)
        {
            Fail(command, "kill_mudokon: no Mudokon");
            return true;
        }
        pNearest->mHealth = FP_FromInteger(0);
        pNearest->SetDead(true);
        return true;
    }

    if (name == "give_throwables")
    {
        if (!betweenFrames)
        {
            return false;
        }
        const bool isAe = GetGameType() == GameType::eAe;
        if (isAe ? !gAbe : !AO::gAbe)
        {
            Fail(command, "give_throwables needs Abe");
            return true;
        }
        // What picking up that many from the floor does: Abe's own count and the throwable array's. The type (default: none, the path's) is what he carries then
        const s16 count = static_cast<s16>(std::stoi(args[0]));
        PathThrowable type = PathThrowable::eNone;
        if (args.size() == 2)
        {
            PathThrowableByName(args[1], type);
        }
        if (isAe)
        {
            gAbe->mThrowableCarry.OnPickedUp(gAbe->mBaseThrowableCount, type, map.mThrowable);
            gAbe->mBaseThrowableCount = static_cast<s16>(gAbe->mBaseThrowableCount + count);
        }
        else
        {
            AO::gAbe->mThrowableCarry.OnPickedUp(AO::gAbe->field_19C_throwable_count, type, map.mThrowable);
            AO::gAbe->field_19C_throwable_count = static_cast<s8>(AO::gAbe->field_19C_throwable_count + count);
        }
        if (!gThrowableArray)
        {
            gThrowableArray = relive_new ThrowableArray(mResMan, map);
        }
        gThrowableArray->Add(count);
        return true;
    }

    if (name == "remove_abe")
    {
        // As the menu and the credits do with him (Abe.cpp: "Remove Abe for menu/credits levels"): a game begun after it makes a new one
        if (!betweenFrames)
        {
            return false;
        }
        if (GetGameType() == GameType::eAe)
        {
            if (gAbe)
            {
                gAbe->SetDead(true);
            }
        }
        else if (AO::gAbe)
        {
            AO::gAbe->SetDead(true);
        }
        return true;
    }

    if (name == "set_tally")
    {
        if (!betweenFrames)
        {
            return false;
        }
        // AO keeps its tally in its own pair (AO::gKilledMudokons), apart from AE's
        const s16 killed = static_cast<s16>(std::stoi(args[0]));
        const s16 rescued = static_cast<s16>(std::stoi(args[1]));
        if (GetGameType() == GameType::eAo)
        {
            AO::gKilledMudokons = killed;
            AO::gRescuedMudokons = rescued;
        }
        else
        {
            gKilledMudokons = killed;
            gRescuedMudokons = rescued;
        }
        return true;
    }

    if (name == "end_game")
    {
        // The game ender decides the ending now (as when Abe's bird portal collapses), from the tally
        if (!betweenFrames)
        {
            return false;
        }
        if (GetGameType() == GameType::eAe)
        {
            CreateGameEnderController(mResMan, map);
            for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
            {
                BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
                if (pObj && pObj->Type() == ReliveTypes::eGameEnderController)
                {
                    static_cast<::GameEnderController*>(pObj)->ForceEnding();
                }
            }
        }
        else
        {
            AO::GameEnderController::CreateGameEnderController(mResMan, map);
            for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
            {
                BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
                if (pObj && pObj->Type() == ReliveTypes::eGameEnderController)
                {
                    auto* pEnder = static_cast<AO::GameEnderController*>(pObj);
                    pEnder->mState = AO::GameEnderControllerStates::eDetermineEnding_1;
                    pEnder->mTimer = 0;
                }
            }
        }
        return true;
    }

    if (name == "story_flag")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (args[0] == "healing" && GetGameType() == GameType::eAe && gAbe)
        {
            // an ability of Abe's, not a switch
            gAbe->mHaveHealing = std::stoi(args[1]) != 0;
            return true;
        }
        const u16 id = SwitchStates_GlobalId(args[0]);
        if (id == SwitchStates::kNoSwitch)
        {
            Fail(command, "no global switch is declared with the name " + args[0]);
            return true;
        }
        SwitchStates_Set(id, std::stoi(args[1]) != 0 ? 1 : 0);
        return true;
    }

    if (name == "visited")
    {
        if (!betweenFrames)
        {
            return false;
        }
        const bool value = std::stoi(args[1]) != 0;
        if (args[0] == "barracks")
        {
            SwitchStates_Set(StorySwitch::VisitedBarracks(), value ? 1 : 0);
        }
        else if (args[0] == "bonewerkz")
        {
            SwitchStates_Set(StorySwitch::VisitedBonewerkz(), value ? 1 : 0);
        }
        else
        {
            SwitchStates_Set(StorySwitch::VisitedFeecoEnder(), value ? 1 : 0);
        }
        return true;
    }

    if (name == "switch")
    {
        if (!betweenFrames)
        {
            return false;
        }
        SwitchStates_Set(static_cast<u16>(std::stoi(args[0])), static_cast<s8>(std::stoi(args[1])));
        return true;
    }

    if (name == "hide_objects")
    {
        // Stops the objects of a type that exist now from drawing (to see what they add to the picture); objects made later still draw
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj)
            {
                break;
            }
            if (!pObj->GetDead() && args[0] == TypeName(pObj->Type()))
            {
                // With a position only the object at it (an animated object's x and y)
                if (args.size() == 3)
                {
                    auto* pAnimated = dynamic_cast<BaseAnimatedWithPhysicsGameObject*>(pObj);
                    if (!pAnimated || FP_GetExponent(pAnimated->mXPos) != std::stoi(args[1]) || FP_GetExponent(pAnimated->mYPos) != std::stoi(args[2]))
                    {
                        continue;
                    }
                }
                // Out of the drawables list, not SetDrawable(false): an object's destructor takes itself out of the list only while it is drawable, so one that had been switched off
                // here was left in it for the render loop to read after it was freed (found by the drawing audit: a drill's spark)
                gObjListDrawables->Remove_Item(pObj);
            }
        }
        return true;
    }

    if (name == "show_only")
    {
        // Stops every object that exists now from drawing but the ones of a type (with a position: only the one there) and the screen manager (which draws the camera image), so a screenshot shows what those alone draw
        // (the well bake takes the pictures of the wells this way: Abe, leaves and everything else off)
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj)
            {
                break;
            }
            // The type may be a comma separated list ("eBoneBag,eFG1"); the position (if any) is for the first type, the others are kept whole
            bool keep = false;
            if (!pObj->GetDead())
            {
                const std::string typeName = TypeName(pObj->Type());
                keep = args[0] == typeName || (args[0].find(',') != std::string::npos && args[0].substr(0, args[0].find(',')) == typeName);
                if (keep && args.size() == 3)
                {
                    auto* pAnimated = dynamic_cast<BaseAnimatedWithPhysicsGameObject*>(pObj);
                    keep = pAnimated && FP_GetExponent(pAnimated->mXPos) == std::stoi(args[1]) && FP_GetExponent(pAnimated->mYPos) == std::stoi(args[2]);
                }
                for (size_t from = args[0].find(','); !keep && from != std::string::npos; )
                {
                    const size_t next = args[0].find(',', from + 1);
                    keep = args[0].substr(from + 1, next == std::string::npos ? std::string::npos : next - from - 1) == typeName;
                    from = next;
                }
            }
            if (!keep && pObj != gScreenManager)
            {
                // See hide_objects: out of the list, the flag stays
                gObjListDrawables->Remove_Item(pObj);
            }
        }
        return true;
    }

    if (name == "expect_objects")
    {
        s32 count = 0;
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj)
            {
                break;
            }
            if (!pObj->GetDead() && args[0] == TypeName(pObj->Type()))
            {
                count++;
            }
        }
        if (count != std::stoi(args[1]))
        {
            Fail(command, "expected " + args[1] + " " + args[0] + ", found " + std::to_string(count));
        }
        return true;
    }

    if (name == "expect_object_near")
    {
        std::string found;
        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            if (!pObj)
            {
                break;
            }
            if (pObj->GetDead() || args[0] != TypeName(pObj->Type()))
            {
                continue;
            }
            const s32 x = FP_GetExponent(pObj->mXPos);
            const s32 y = FP_GetExponent(pObj->mYPos);
            if (std::abs(x - std::stoi(args[1])) <= std::stoi(args[3]) && std::abs(y - std::stoi(args[2])) <= std::stoi(args[3]))
            {
                return true;
            }
            found += " " + std::to_string(x) + ", " + std::to_string(y) + ";";
        }
        Fail(command, "no " + args[0] + " is near " + args[1] + ", " + args[2] + ", they are at:" + (found.empty() ? " (none)" : found));
        return true;
    }

    if (name == "expect_controlled")
    {
        const std::string type = sControlledCharacter ? TypeName(sControlledCharacter->Type()) : "none";
        if (type != args[0])
        {
            Fail(command, "expected " + args[0] + " to be controlled, it is " + type);
        }
        return true;
    }

    if (name == "checkpoint")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (GetGameType() == GameType::eAe)
        {
            Fail(command, "checkpoint is AO only");
            return false;
        }
        AO::SaveGame::SaveCheckpoint(map);
        return true;
    }

    if (name == "expect_switch")
    {
        const s32 value = SwitchStates_Get(static_cast<u16>(std::stoi(args[0])));
        if (value != std::stoi(args[1]))
        {
            Fail(command, "expected switch " + args[0] + " to be " + args[1] + ", it is " + std::to_string(value));
        }
        return true;
    }

    if (name == "expect_abe_near")
    {
        // Where the controlled character is, give or take range on x and y (a respawn at the checkpoint, say)
        if (!sControlledCharacter)
        {
            Fail(command, "there is no controlled character");
            return true;
        }
        const s32 x = FP_GetExponent(sControlledCharacter->mXPos);
        const s32 y = FP_GetExponent(sControlledCharacter->mYPos);
        if (std::abs(x - std::stoi(args[0])) > std::stoi(args[2]) || std::abs(y - std::stoi(args[1])) > std::stoi(args[2]))
        {
            Fail(command, "the controlled character is at " + std::to_string(x) + ", " + std::to_string(y) + ", not near " + args[0] + ", " + args[1]);
        }
        return true;
    }

    if (name == "screenshot")
    {
        if (!Screenshot(args[0]))
        {
            return false;
        }
        return !mFailed;
    }

    if (name == "dump_state")
    {
        return SaveText(args[0], StateJson(map));
    }

    if (name == "dump_objects")
    {
        return SaveText(args[0], ObjectsJson());
    }

    if (name == "dump_game_config")
    {
        // The game_config.json the game runs with (the mod's over the game's, GameConfigMerge.hpp), and what the engine made of it
        nlohmann::json j;
        j["text"] = mResMan.GameConfigText();
        j["declared_switches"] = mResMan.GlobalSwitchNames();
        if (map.mStory)
        {
            j["story"] = {
                {"rules", map.mStory->RuleCount()},
                {"endings", map.mStory->Endings().size()},
                {"level_select", map.mStory->LevelSelect().size()},
                {"demos", map.mStory->Demos().size()},
                {"movie_select", map.mStory->MovieSelect().size()},
                {"backstory_movie", map.mStory->BackstoryMovie()},
            };
        }
        return SaveText(args[0], j.dump(2));
    }

    if (name == "dump_raw")
    {
        return betweenFrames && SaveText(args[0], StateHash::RawMemoryDump());
    }

    if (name == "hash_mark")
    {
        if (!betweenFrames)
        {
            return false;
        }
        mHashMarks[args[0]] = StateHash::Compute(map, true);
        return true;
    }

    if (name == "expect_hash")
    {
        if (!betweenFrames)
        {
            return false;
        }
        auto mark = mHashMarks.find(args[0]);
        if (mark == mHashMarks.end())
        {
            Fail(command, "no hash_mark called " + args[0]);
            return false;
        }
        const std::vector<std::string> ignore(args.begin() + (args.size() > 1 ? 2 : 1), args.end());
        const std::string difference = StateHash::Compute(map, true).Differences(mark->second, ignore);
        if (!difference.empty())
        {
            Fail(command, "the world isn't what hash_mark " + args[0] + " saw: " + difference);
            return false;
        }
        return true;
    }

    if (name == "record_frames")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (args[0] == "off")
        {
            FlushFrameRecord();
            return true;
        }
        mFrameRecordPath = args[0];
        mFrameRecordTypes.assign(args.begin() + 1, args.end());
        if (mFrameRecordTypes.empty())
        {
            mFrameRecordTypes = {"eSlig", "eAbe"};
        }
        mFrameRecordedFrame = 0;
        mFrameRecord = "frame\ttype\tid\tx\ty\tvx\tvy\tscale\tleft\tmotion\tanim_frame\tbrain\tbrain_sub\ttimer_a\ttimer_b\thealth\textra\tzone_left\tzone_right\tpause_left_least\tpause_left_most\tpause_right_least\tpause_right_most\n";
        return true;
    }

    if (name == "spawn_record")
    {
        if (!betweenFrames)
        {
            return false;
        }
        mSpawnDump = std::make_unique<SpawnDump>(map.GetPath().mFactory);
        mSpawnDumpPath = args[0];
        return true;
    }

    if (name == "spawn_snapshot")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (!mSpawnDump)
        {
            Fail(command, "spawn_snapshot needs spawn_record first");
            return false;
        }
        mSpawnDump->Snapshot();
        return true;
    }

    if (name == "hash_log")
    {
        if (!betweenFrames)
        {
            return false;
        }
        mHashLogPath = args[0];
        const std::string detail = args.size() % 2 == 0 ? args[1] : "";
        mHashDetail = detail == "full" ? HashDetail::eFull : detail == "brief" ? HashDetail::eBrief : HashDetail::eParts;
        const bool range = args.size() > 2;
        mHashLogFrom = range ? static_cast<u32>(std::stoul(args[args.size() - 2])) : 0;
        mHashLogTo = range ? static_cast<u32>(std::stoul(args.back())) : UINT32_MAX;
        mHashLog.clear();
        LogHash(map);
        return true;
    }

    if (name == "press_f5" || name == "press_f6")
    {
        // (what the key handler does, see Sys.cpp)
        (name == "press_f5" ? gQuicksave_SaveNextFrame : gQuicksave_LoadNextFrame) = true;
        return true;
    }

    if (name == "quicksave")
    {
        if (!betweenFrames)
        {
            return false;
        }
        if (GetGameType() == GameType::eAe)
        {
            QuikSave::DoQuicksave(map);
        }
        else
        {
            AO::QuikSave::DoQuicksave(map);
        }
        return true;
    }

    if (name == "save_game")
    {
        // A quicksave written to a file, as the pause menu saves (AE): a later run starts from it with load_game
        if (!betweenFrames)
        {
            return false;
        }
        if (GetGameType() != GameType::eAe)
        {
            // AO's save is the game's own save file format (AO::SaveData), written as its json
            return SaveText(args[0], AO::SaveGame::SaveToJson(map));
        }
        // (with no Abe there is nothing to save: the game is ending, GameEnderController has deleted him)
        if (!gAbe)
        {
            LOG_WARNING("[automation] save_game %s: no Abe (the game is ending), nothing saved", args[0].c_str());
            return true;
        }
        QuikSave::DoQuicksave(map);
        nlohmann::json j;
        to_json(j, QuikSave::gActiveQuicksaveData);
        return SaveText(args[0], j.dump());
    }

    if (name == "save_world")
    {
        // The whole world as a file (AE: the same as save_game). AO's own save keeps only Abe, the switches and flags, so the
        // enemies start over on load_game; this is AO's quicksave, which the bot's checkpoints restore exactly.
        if (!betweenFrames)
        {
            return false;
        }
        if (GetGameType() == GameType::eAe)
        {
            if (!gAbe)
            {
                LOG_WARNING("[automation] save_world %s: no Abe (the game is ending), nothing saved", args[0].c_str());
                return true;
            }
            QuikSave::DoQuicksave(map);
            nlohmann::json j;
            to_json(j, QuikSave::gActiveQuicksaveData);
            return SaveText(args[0], j.dump());
        }
        if (!AO::gAbe)
        {
            LOG_WARNING("[automation] save_world %s: no Abe (the game is ending), nothing saved", args[0].c_str());
            return true;
        }
        return SaveText(args[0], AoWorldText(map));
    }

    // restore_at <game frame>: once the real timeline (not a try of the bot's oracle) is at that frame, the world is saved, loaded back and
    // compared with what was saved; what differs is logged ("[restore_at]"). The script goes on, the run with it: a difference that matters shows later
    if (name == "restore_at")
    {
        if (mStep == 0)
        {
            if (!betweenFrames || sGnFrame < static_cast<u32>(std::stoul(command.mArgs[0])) || TheBot().OracleTrying() || map.mPendingSaveRestore
                || gNumCamSwappers != 0 || map.mCamState != BaseMap::CamChangeStates::eInactive_0)
            {
                return false;
            }
            // A quick save is refused when Abe is dying: nothing to compare then, and never counted as the same
            const bool abeAlive = GetGameType() == GameType::eAe ? (gAbe && gAbe->mHealth > FP_FromInteger(0)) : (AO::gAbe && AO::gAbe->mHealth > FP_FromInteger(0));
            if (!abeAlive)
            {
                LOG_ERROR("[restore_at] frame %s: not checked: Abe is dead", std::to_string(sGnFrame).c_str());
                return true;
            }
            BaseGameObject::DestroyDeadObjects();
            mRestoreAtSaved = StateHash::Compute(map, true);
            mRestoreAtWhere = std::to_string(sGnFrame);
            map.mRestoreKeepsInput = true;
            if (GetGameType() == GameType::eAe)
            {
                QuikSave::DoQuicksave(map);
                QuikSave::StashActive();
                QuikSave::UnstashActive();
                QuikSave::LoadActive(map);
            }
            else
            {
                AO::QuikSave::DoQuicksave(map);
                AO::QuikSave::StashActive();
                AO::QuikSave::UnstashActive();
                AO::QuikSave::LoadActive(map);
            }
            mRestoring = true;
            mStep = 1;
            return false;
        }
        if (betweenFrames && !map.mPendingSaveRestore && map.mCamState == BaseMap::CamChangeStates::eInactive_0 && gNumCamSwappers == 0)
        {
            mRestoring = false;
            const StateHash restored = StateHash::Compute(map, true);
            const std::string difference = mRestoreAtSaved.Differences(restored, {});
            if (difference.empty())
            {
                LOG_INFO("[restore_at] frame %s: restored world is the saved one", mRestoreAtWhere.c_str());
            }
            else if (restored.mTotalNoAnimOrder == mRestoreAtSaved.mTotalNoAnimOrder)
            {
                // Nothing iterates the list of animations (it is only in the hash): the order they are in changes nothing
                LOG_INFO("[restore_at] frame %s: restored world is the saved one, but for the order of the animations", mRestoreAtWhere.c_str());
            }
            else if (command.mArgs.size() > 1)
            {
                LOG_ERROR("[restore_at] frame %s: restored world differs: %s", mRestoreAtWhere.c_str(), difference.c_str());
            }
            else
            {
                Fail(command, "frame " + mRestoreAtWhere + ": the restored world isn't the saved one: " + difference);
            }
            mStep = 0;
            return true;
        }
        return false;
    }

    if (name == "restore_check")
    {
        return RestoreCheck(command, map, betweenFrames);
    }

    // The Oracle (Bot/Ask/Oracle.hpp), asked as a test: the line of the file from each start frame in the window, the answer in the out file
    if (name == "bot_ask")
    {
        std::string out;
        std::string error;
        const IBotDriver::AskStatus status = TheBot().Ask(map, betweenFrames, args, mOracleLine, [this](const std::string& file) { return mFs.LoadToString(file.c_str()); }, mStep, out, error);
        if (status == IBotDriver::AskStatus::eFailed)
        {
            Fail(command, error);
            return true;
        }
        if (status == IBotDriver::AskStatus::eDone)
        {
            SaveText(args[4], out);
            return true;
        }
        return false;
    }

    if (name == "oracle_line")
    {
        for (std::size_t i = 0; i < args.size(); i++)
        {
            mOracleLine += (i ? " " : "") + args[i];
        }
        mOracleLine += "\n";
        return true;
    }

    // expect_oracle_clean [pass]: no restore and no prediction differed; with pass the last ask found a start that gets through
    if (name == "expect_oracle_clean")
    {
        std::string why;
        if (!TheBot().OracleClean(!args.empty(), why))
        {
            Fail(command, why);
            return false;
        }
        return true;
    }

    if (name == "expect_restore_checks")
    {
        if (mFailedRestoreChecks > 0)
        {
            Fail(command, std::to_string(mFailedRestoreChecks) + " of " + std::to_string(mRestoreChecks) + " restore checks failed");
            return false;
        }
        return true;
    }

    if (name == "bot_order")
    {
        std::string error;
        const std::string text = mFs.LoadToString(command.mArgs[0].c_str());
        if (text.empty() || !TheBot().TakeOrder(text, error))
        {
            Fail(command, text.empty() ? "no order in " + command.mArgs[0] : error);
        }
        return true;
    }

    if (name == "bot")
    {
        if (mStep == 0)
        {
            TheBot().Start(command.mArgs[0]);
            // (straight after a load: the world was saved before the bot's turn, so its first one is in this very frame, as in the game that was saved)
            mStep = mLoadedInThisTurn ? 1 : 0;
            mStep == 1 ? TakeBotTurn(map, betweenFrames) : void();
            return mStep == 0;
        }
        return true;
    }

    if (name == "bot_stop")
    {
        TheBot().Stop();
        return true;
    }

    if (name == "expect_bot_restores")
    {
        if (TheBot().Restores() < std::stoi(command.mArgs[0]))
        {
            Fail(command, "the bot went back " + std::to_string(TheBot().Restores()) + " times");
        }
        return true;
    }

    if (name == "replay")
    {
        if (mStep == 0)
        {
            // "start <game frame>" then a line of hex button bits per frame, as bot_inputs writes
            mReplay.clear();
            mReplayAt = 0;
            std::istringstream in(mFs.LoadToString(command.mArgs[0].c_str()));
            std::string word;
            u32 startFrame = 0;
            if (!(in >> word >> startFrame) || word != "start")
            {
                Fail(command, "not an inputs file: " + command.mArgs[0]);
                return true;
            }
            while (in >> word)
            {
                mReplay.push_back(static_cast<u32>(std::stoul(word, nullptr, 16)));
            }
            mReplayStartFrame = startFrame;
            mStep = 1;
            return false;
        }
        // A line with the top bit set is for an iteration a modal (a movie) ran in, the rest for game frames
        const u32 kModalInput = 0x80000000u;
        const bool nextIsModal = mReplayAt < mReplay.size() && (mReplay[mReplayAt] & kModalInput) != 0;
        if (!betweenFrames)
        {
            if (nextIsModal && map.GetActiveModal())
            {
                Input().mAutomationInput = mReplay[mReplayAt++] & ~kModalInput;
            }
            return false;
        }
        if (mReplayAt == 0 && sGnFrame != mReplayStartFrame)
        {
            Fail(command, "the inputs start at game frame " + std::to_string(mReplayStartFrame) + " but this is frame " + std::to_string(sGnFrame));
            return true;
        }
        // The modal is over: what was left for it isn't wanted
        while (mReplayAt < mReplay.size() && (mReplay[mReplayAt] & kModalInput) != 0)
        {
            mReplayAt++;
        }
        if (command.mArgs.size() >= 3 && command.mArgs[1] == "until" && sGnFrame >= static_cast<u32>(std::stoul(command.mArgs[2])))
        {
            // Stops before the inputs of that frame are fed: restore_check <frames> replay goes on from here
            return true;
        }
        if (mReplayAt >= mReplay.size())
        {
            Input().mAutomationInput = 0;
            return true;
        }
        Input().mAutomationInput = mReplay[mReplayAt++];
        return false;
    }

    if (name == "bot_wait_leave")
    {
        // As bot_wait, and also done once Abe is on another path than the one he was on when it began (a path test: from a save at
        // a path's entry until he leaves it)
        IBotDriver& bot = TheBot();
        if (mStep == 0)
        {
            mWaitUntilFrame = mFrames + static_cast<u32>(std::stoi(command.mArgs[0]));
            mLeaveLevel = static_cast<s32>(map.mCurrentLevel);
            mLeavePath = map.mCurrentPath;
            mStep = 1;
        }
        // (not while he is out of the path on an errand that brings him back to it: a ring or grenades for what is left there)
        const bool left = betweenFrames && sControlledCharacter && map.mCamState == BaseMap::CamChangeStates::eInactive_0 &&
            (static_cast<s32>(map.mCurrentLevel) != mLeaveLevel || map.mCurrentPath != mLeavePath) && !bot.OnErrandBackTo(mLeaveLevel, mLeavePath);
        if (bot.GetState() == IBotDriver::State::eRunning && mFrames < mWaitUntilFrame && !left)
        {
            return false;
        }
        LOG_INFO("[bot_wait_leave] %s to %s %d at frame %u: %s", left ? "left" : "did not leave", LevelName(map.mCurrentLevel).c_str(), static_cast<s32>(map.mCurrentPath), mFrames, bot.Report().c_str());
        return true;
    }

    if (name == "save_paths")
    {
        mSavePathsDir = command.mArgs[0];
        mSavePathsSettle = static_cast<u32>(std::stoi(command.mArgs[1]));
        mSavePathsWorld = command.mArgs.size() > 2;
        mSavePathsLevel = static_cast<s32>(map.mCurrentLevel);
        mSavePathsPath = map.mCurrentPath;
        mSavePathsDue = 0;
        return true;
    }

    if (name == "bot_wait")
    {
        IBotDriver& bot = TheBot();
        if (mStep == 0)
        {
            mWaitUntilFrame = mFrames + static_cast<u32>(std::stoi(command.mArgs[0]));
            mStep = 1;
        }
        if (bot.GetState() == IBotDriver::State::eRunning && mFrames < mWaitUntilFrame)
        {
            return false;
        }
        LOG_INFO("[bot_wait] %s", bot.Report().c_str());
        return true;
    }

    if (name == "bot_report")
    {
        return SaveText(command.mArgs[0], TheBot().ReportWithOracle());
    }

    if (name == "bot_inputs")
    {
        return SaveText(command.mArgs[0], TheBot().InputsText());
    }

    if (name == "expect_bot")
    {
        const IBotDriver::State state = TheBot().GetState();
        const char* is = state == IBotDriver::State::eDone ? "done" : state == IBotDriver::State::eStuck ? "stuck" : state == IBotDriver::State::eRunning ? "running" : "idle";
        if (command.mArgs[0] != is)
        {
            Fail(command, "the bot is " + std::string(is) + ": " + TheBot().Why());
        }
        return true;
    }

    if (name == "bot_log")
    {
        mBotLogPath = command.mArgs[0];
        mBotLogSaved = 0;
        TheBot();
        return true;
    }

    if (name == "bot_goto")
    {
        IBotDriver& bot = TheBot();
        if (mStep == 0)
        {
            bot.GoTo(std::stoi(command.mArgs[0]), std::stoi(command.mArgs[1]), command.mArgs.size() > 2);
            mStep = 1;
            return false;
        }
        if (bot.GetState() == IBotDriver::State::eRunning)
        {
            return false;
        }
        const IBotDriver::AbeNow abe = bot.Abe();
        LOG_INFO("[bot_goto] %s at %d,%d f=%u deaths=%d restores=%d", bot.GetState() == IBotDriver::State::eDone ? "done" : bot.Why().c_str(), abe.mX, abe.mY, abe.mFrame, bot.Deaths(), bot.Restores());
        if (bot.GetState() != IBotDriver::State::eDone)
        {
            Fail(command, "bot_goto: " + bot.Why());
        }
        return true;
    }

    if (name == "bot_moves")
    {
        std::string text;
        return TheBot().ProbeMoves(map, betweenFrames, text) && SaveText(command.mArgs[0], text);
    }

    if (name == "bot_nav_dump")
    {
        std::string text;
        TheBot().NavDump(map, command.mArgs.size() > 1 && command.mArgs[1] == "saves", text);
        return SaveText(command.mArgs[0], text);
    }

    if (name == "bot_trace")
    {
        mBotTracePath = command.mArgs[0];
        TheBot().StartTrace();
        return true;
    }

    if (name == "bot_do")
    {
        IBotDriver& bot = TheBot();
        if (mStep == 0)
        {
            const std::string& what = command.mArgs[0];
            std::string error;
            u32 bits = 0;
            if (what == "wait")
            {
                if (command.mArgs.size() > 2)
                {
                    ParseButtons(command.mArgs[2], bits, error);
                }
            }
            else if (what != "move" && what != "runroll" && what != "face" && what != "runjump" && what != "walkoff")
            {
                ParseButtons(command.mArgs[1], bits, error);
            }
            bot.Do(command.mArgs, bits);
            mStep = 1;
            return false;
        }
        if (bot.PilotBusy())
        {
            return false;
        }
        const IBotDriver::AbeNow abe = bot.Abe();
        LOG_INFO("[bot_do] %s: %s at %d,%d %s", command.mArgs[0].c_str(), bot.PilotDone() ? "done" : bot.PilotWhy().c_str(), abe.mX, abe.mY, abe.mMove.c_str());
        if (!bot.PilotDone())
        {
            Fail(command, "bot_do failed: " + bot.PilotWhy());
        }
        return true;
    }

    if (name == "draw")
    {
        gPsxDisplay.mSkipDraw = command.mArgs[0] == "0";
        return true;
    }

    if (name == "render")
    {
        gPsxDisplay.mSkipRender = command.mArgs[0] == "0";
        return true;
    }

    if (name == "quickload" || name == "load_game" || name == "load_world")
    {
        // The restore loads in the background and changes camera, so wait for the next quiet frame
        if (mStep == 0)
        {
            if (!betweenFrames)
            {
                return false;
            }
            // (load_game: the quicksave from a file save_game wrote, then the same as quickload)
            if (name == "load_game" || name == "load_world")
            {
                const std::string text = mFs.LoadToString(args[0].c_str());
                if (text.empty())
                {
                    Fail(command, "can't read " + args[0]);
                    return false;
                }
                // (a file from before there was a version is good enough for a script: only the game's own menus refuse it)
                const auto unversioned = SaveFile::Unversioned::eAllow;
                SaveFile::Problem problem = SaveFile::Problem::eNone;
                if (GetGameType() == GameType::eAe)
                {
                    problem = QuikSave::ActivateText(text, unversioned, mResMan);
                }
                else if (name == "load_world")
                {
                    // AO: the quicksave save_world wrote, restored as the bot's checkpoints are
                    problem = AO::QuikSave::ActivateText(text, unversioned);
                }
                // AO: the game's save file (what the menu's load does); it makes Abe and starts the camera change
                else if (AO::SaveGame::LoadFromJson(text, unversioned, map))
                {
                    mRestoring = true;
                    mStep = 1;
                    return false;
                }
                else
                {
                    problem = SaveFile::Problem::eDamaged;
                }
                if (problem != SaveFile::Problem::eNone)
                {
                    Fail(command, args[0] + ": " + SaveFile::Message(problem) + " (see the log)");
                    return false;
                }
            }
            map.mRestoreKeepsInput = true;
            if (GetGameType() == GameType::eAe)
            {
                QuikSave::LoadActive(map);
            }
            else
            {
                AO::QuikSave::LoadActive(map);
            }
            mRestoring = true;
            mStep = 1;
            return false;
        }
        // Done once the restore has made its objects and the camera change is over (see Engine::RunFrame). The
        // resource manager can go on loading in the background after that
        if (betweenFrames && !map.mPendingSaveRestore && map.mCamState == BaseMap::CamChangeStates::eInactive_0 && gNumCamSwappers == 0)
        {
            mRestoring = false;
            mLoadedInThisTurn = true;
            // The restored state itself, before any frame has run
            if (!mHashLogPath.empty())
            {
                LogHash(map);
            }
            return true;
        }
        return false;
    }

    if (name == "timeout")
    {
        mTimeoutMs = static_cast<u32>(std::stoi(args[0])) * 1000;
        return true;
    }

    Fail(command, "unknown command");
    return false;
}

// For finding what differs: with RELIVE_RESTORE_DUMP=<prefix> the raw memory of the objects is written as <prefix>.A (when
// saved), .C (the original, later), .B (just restored) and .D (the restored, later), the same format as dump_raw
// The motions of the controlled character that are him dying, or the sequence that follows: the game saves nothing of it
// that a restore could be compared with, and it ends by loading the checkpoint
static bool IsDyingMotion(s32 motion)
{
    if (GetGameType() == GameType::eAe)
    {
        switch (static_cast<eAbeMotions>(motion))
        {
            case eAbeMotions::Motion_56_DeathDropFall_4591F0:
            case eAbeMotions::Motion_57_Dead_4589A0:
            case eAbeMotions::Motion_58_DeadPre_4593E0:
            case eAbeMotions::Motion_84_FallLandDie_45A420:
            case eAbeMotions::Motion_109_ZShotRolling:
            case eAbeMotions::Motion_110_ZShot:
            case eAbeMotions::Motion_129_PoisonGasDeath:
                return true;
            default:
                return false;
        }
    }
    switch (static_cast<AO::eAbeMotions>(motion))
    {
        case AO::eAbeMotions::Motion_59_DeathDropFall:
        case AO::eAbeMotions::Motion_60_Dead:
        case AO::eAbeMotions::Motion_86_FallLandDie:
        case AO::eAbeMotions::Motion_147_ShotRolling:
        case AO::eAbeMotions::Motion_148_Shot:
        case AO::eAbeMotions::Motion_164_PoisonGasDeath:
            return true;
        default:
            return false;
    }
}

static bool IsIdleMotion(s32 motion)
{
    return GetGameType() == GameType::eAe ? motion == static_cast<s32>(eAbeMotions::Motion_0_Idle_44EEB0) : motion == static_cast<s32>(AO::eAbeMotions::Motion_0_Idle);
}

// For finding why the order of a list differs: RELIVE_RESTORE_ORDERS=<part name, e.g. anim_order> logs it at each point of a check
static void LogRestoreCheckOrder(const char* point, const StateHash& hash)
{
    const char* pName = std::getenv("RELIVE_RESTORE_ORDERS");
    if (!pName)
    {
        return;
    }
    for (const StateHash::Part& part : hash.mParts)
    {
        if (part.mName == pName)
        {
            std::string flat = part.mText;
            std::replace(flat.begin(), flat.end(), '\n', ',');
            LOG_INFO("[restore_check] order %s %s: %s", pName, point, flat.c_str());
        }
    }
}

void Automation::DumpRestoreCheckRaw(const char* suffix)
{
    const char* pPrefix = std::getenv("RELIVE_RESTORE_DUMP");
    if (pPrefix)
    {
        SaveText(std::string(pPrefix) + "." + suffix, StateHash::RawMemoryDump());
    }
}

// The next game frame's buttons of the replay file (the modal iterations' are not for game frames)
u32 Automation::NextCheckReplayInput()
{
    while (mCheckReplayAt < mReplay.size() && (mReplay[mCheckReplayAt] & 0x80000000u) != 0)
    {
        mCheckReplayAt++;
    }
    return mCheckReplayAt < mReplay.size() ? mReplay[mCheckReplayAt++] : 0;
}

bool Automation::RestoreCheck(const Command& command, BaseMap& map, bool betweenFrames)
{
    const bool frameTick = betweenFrames || map.GetActiveModal() != nullptr;
    const std::vector<std::string>& args = command.mArgs;

    // Skipping a check leaves the game where it is, e.g. in its death sequence: the script goes on once that is over,
    // or the next camera it starts would cut it short and leave the character dying for the rest of the run
    const auto skipAndSettle = [this]()
    {
        Input().mAutomationInput = 0;
        mSettleUntil = mFrames + 1500;
        // Once it is calm the check is made, a check is only skipped for good if that is still not possible
        mSettleRetry = !mCheckRetried;
        mCheckRetried = true;
        mStep = 6;
        return false;
    };

    switch (mStep)
    {
        case 0:
        {
            if (!betweenFrames)
            {
                return false;
            }
            mCheckJson.clear();
            mCheckWhere = LevelName(map.mCurrentLevel) + " " + std::to_string(map.mCurrentPath) + " " + std::to_string(map.mCurrentCamera);
            if (!sControlledCharacter || !(sControlledCharacter->mHealth > FP_FromInteger(0)))
            {
                LOG_INFO("[restore_check] %s: skipped, the controlled character is dead", mCheckWhere.c_str());
                return skipAndSettle();
            }

            // Nor in the death sequence, which gives the character his health back before it is over
            if (IsDyingMotion(sControlledCharacter->VGetMotion(eMotionType::eCurrentMotion)))
            {
                LOG_INFO("[restore_check] %s: skipped, the controlled character is dying", mCheckWhere.c_str());
                return skipAndSettle();
            }

            // The game saves between camera changes: the swapper and the fades that count as one are made again by nothing
            if (gNumCamSwappers != 0 || map.mCamState != BaseMap::CamChangeStates::eInactive_0)
            {
                LOG_INFO("[restore_check] %s: skipped, a camera change is under way (%d camera swappers, state %d)", mCheckWhere.c_str(), static_cast<s32>(gNumCamSwappers), static_cast<s32>(map.mCamState));
                return skipAndSettle();
            }

            // So that the world saved is in the order the one that is restored will be
            BaseGameObject::DestroyDeadObjects();
            mCheckSaved = StateHash::Compute(map, true);
            LogRestoreCheckOrder("A", mCheckSaved);
            DumpRestoreCheckRaw("A");
            if (GetGameType() == GameType::eAe)
            {
                QuikSave::DoQuicksave(map);
                QuikSave::StashActive();
            }
            else
            {
                AO::QuikSave::DoQuicksave(map);
                AO::QuikSave::StashActive();
            }

            std::string error;
            mCheckDied = false;
            mCheckButtons = 0;
            if (args.size() > 1)
            {
                ParseButtons(args[1], mCheckButtons, error);
            }
            mCheckReplay = args.size() > 1 && args[1] == "replay";
            mCheckReplayAt = mReplayAt;
            Input().mAutomationInput = mCheckReplay ? NextCheckReplayInput() : mCheckButtons;
            mWaitUntilFrame = mFrames + static_cast<u32>(std::stoi(args[0]));
            mStep = 1;
            return false;
        }

        case 1:
            if (!mCheckDied && (!sControlledCharacter || !(sControlledCharacter->mHealth > FP_FromInteger(0)) || IsDyingMotion(sControlledCharacter->VGetMotion(eMotionType::eCurrentMotion))))
            {
                mCheckDied = true;
                mCheckDiedMotion = sControlledCharacter ? sControlledCharacter->VGetMotion(eMotionType::eCurrentMotion) : -1;
                // What dying goes back to is what this check saved, where he may be falling to his death: back to where the script started
                if (GetGameType() == GameType::eAe)
                {
                    QuikSave::UnstashStart();
                }
                else
                {
                    AO::QuikSave::UnstashStart();
                }
            }
            if (frameTick && mFrames >= mWaitUntilFrame)
            {
                Input().mAutomationInput = 0;
                mStep = 2;
            }
            else if (mCheckReplay && betweenFrames)
            {
                Input().mAutomationInput = NextCheckReplayInput();
            }
            return false;

        case 2:
            if (!betweenFrames)
            {
                return false;
            }
            if (mCheckDied || !sControlledCharacter || !(sControlledCharacter->mHealth > FP_FromInteger(0)) || IsDyingMotion(sControlledCharacter->VGetMotion(eMotionType::eCurrentMotion)))
            {
                LOG_INFO("[restore_check] %s: skipped, the controlled character died while it waited (motion %d, died at motion %d)", mCheckWhere.c_str(), sControlledCharacter ? sControlledCharacter->VGetMotion(eMotionType::eCurrentMotion) : -1, mCheckDiedMotion);
                // What dying goes back to is what the check saved, where he may be falling to his death: back to where the script started
                if (GetGameType() == GameType::eAe)
                {
                    QuikSave::UnstashStart();
                }
                else
                {
                    AO::QuikSave::UnstashStart();
                }
                return skipAndSettle();
            }
            mCheckLater = StateHash::Compute(map, true);
            LogRestoreCheckOrder("C", mCheckLater);
            DumpRestoreCheckRaw("C");
            map.mRestoreKeepsInput = true;
            if (GetGameType() == GameType::eAe)
            {
                // What the wait did may have made another save (a continue point does): it is the one from the start that is loaded
                QuikSave::UnstashActive();
                // The save is loaded as it is from a file
                mCheckJson = QuikSave::RoundTripThroughJson();
                QuikSave::LoadActive(map);
            }
            else
            {
                AO::QuikSave::UnstashActive();
                AO::QuikSave::LoadActive(map);
            }
            mRestoring = true;
            mStep = 3;
            return false;

        case 3:
            if (betweenFrames && !map.mPendingSaveRestore && map.mCamState == BaseMap::CamChangeStates::eInactive_0 && gNumCamSwappers == 0)
            {
                mRestoring = false;
                const StateHash restored = StateHash::Compute(map, true);
                LogRestoreCheckOrder("B", restored);
                mCheckAtRestore = mCheckSaved.Differences(restored, {});
                DumpRestoreCheckRaw("B");
                mCheckReplayAt = mReplayAt;
                Input().mAutomationInput = mCheckReplay ? NextCheckReplayInput() : mCheckButtons;
                mWaitUntilFrame = mFrames + static_cast<u32>(std::stoi(args[0]));
                mStep = 4;
            }
            return false;

        case 4:
            if (frameTick && mFrames >= mWaitUntilFrame)
            {
                Input().mAutomationInput = 0;
                mStep = 5;
            }
            else if (mCheckReplay && betweenFrames)
            {
                Input().mAutomationInput = NextCheckReplayInput();
            }
            return false;

        case 6:
        {
            if (!betweenFrames)
            {
                return false;
            }
            // Alive and standing: the death sequence ends by loading the checkpoint, where he is
            const bool calm = sControlledCharacter && sControlledCharacter->mHealth > FP_FromInteger(0)
                && IsIdleMotion(sControlledCharacter->VGetMotion(eMotionType::eCurrentMotion))
                && gNumCamSwappers == 0 && map.mCamState == BaseMap::CamChangeStates::eInactive_0 && !map.mPendingSaveRestore;
            if (calm || mFrames >= mSettleUntil)
            {
                LOG_INFO("[restore_check] %s: settled after %s (swappers %d, cam state %d, frame %d, motion %d, health %d)", mCheckWhere.c_str(), calm ? "it was calm" : "the time ran out", static_cast<s32>(gNumCamSwappers), static_cast<s32>(map.mCamState), static_cast<s32>(sGnFrame), sControlledCharacter ? sControlledCharacter->VGetMotion(eMotionType::eCurrentMotion) : -1, sControlledCharacter ? FP_GetExponent(sControlledCharacter->mHealth) : -1);
                if (!calm)
                {
                    std::string names;
                    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
                    {
                        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
                        if (pObj && !pObj->GetDead())
                        {
                            names += StateHash::ClassName(*pObj) + (pObj->GetUpdatable() ? " " : "(not updatable) ");
                        }
                    }
                    LOG_INFO("[restore_check] %s: objects: %s", mCheckWhere.c_str(), names.c_str());
                }
                mStep = 0;
                if (calm && mSettleRetry)
                {
                    mSettleRetry = false;
                    return false;
                }
                mSettleRetry = false;
                mCheckRetried = false;
                return true;
            }
            return false;
        }

        default:
        {
            if (!betweenFrames)
            {
                return false;
            }
            const StateHash atEndHash = StateHash::Compute(map, true);
            LogRestoreCheckOrder("D", atEndHash);
            const std::string atEnd = mCheckLater.Differences(atEndHash, {});
            DumpRestoreCheckRaw("D");
            mRestoreChecks++;
            mCheckRetried = false;
            if (mCheckAtRestore.empty() && atEnd.empty() && mCheckJson.empty())
            {
                LOG_INFO("[restore_check] %s: OK", mCheckWhere.c_str());
            }
            else
            {
                mFailedRestoreChecks++;
                if (!mCheckJson.empty())
                {
                    LOG_ERROR("[restore_check] %s: %s", mCheckWhere.c_str(), mCheckJson.c_str());
                }
                if (!mCheckAtRestore.empty())
                {
                    LOG_ERROR("[restore_check] %s: restored world differs: %s", mCheckWhere.c_str(), mCheckAtRestore.c_str());
                }
                if (!atEnd.empty())
                {
                    LOG_ERROR("[restore_check] %s: %s frames on it differs: %s", mCheckWhere.c_str(), args[0].c_str(), atEnd.c_str());
                }
            }
            return true;
        }
    }
}

bool Automation::Start(const Command& command, BaseMap& map, bool betweenFrames)
{
    if (!betweenFrames)
    {
        return false;
    }

    SoundDebug::ForgetOwners();
    NewGame::Where where;
    where.mLevel = LevelFromName(command.mArgs[0]);
    where.mPath = static_cast<s16>(std::stoi(command.mArgs[1]));
    where.mCamera = static_cast<s16>(std::stoi(command.mArgs[2]));
    where.mHasPosition = command.mArgs.size() >= 5;
    if (where.mHasPosition)
    {
        where.mX = std::stoi(command.mArgs[3]);
        where.mY = std::stoi(command.mArgs[4]);
    }
    where.mHalf = command.mArgs.size() == 6;

    if (mStep == 0)
    {
        // Like the menus when a game's begun: pend what Abe needs, and make him once it's loaded
        NewGame::PendAbe(mResMan);
        mStep = 1;
        return false;
    }

    if (mStep == 1)
    {
        // The menu is finished with, as it is when a game's begun from it. AO's ignores camera
        // changes, so it would carry on otherwise.
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (dynamic_cast<AO::Menu*>(pObj) || dynamic_cast<MainMenuController*>(pObj))
            {
                pObj->SetDead(true);
            }
        }

        NewGame::MakeAbe(mResMan, map, where);

        if (mSpawnDump)
        {
            // Recording what the level data makes: this camera loads as a first visit would
            // (A level that isn't the loaded one is loaded from its data, with no flags set; touching the path
            // while it loads would race with the loading)
            if (map.mCurrentLevel == where.mLevel)
            {
                map.Reset_TLVs(where.mPath);
            }
            mSpawnDump->SetContext(where.mLevel, where.mPath, where.mCamera);
        }

        map.SetActiveCam(where.mLevel, where.mPath, where.mCamera, CameraSwapEffects::eInstantChange_0, {}, 0);
        mStep = 2;
        return false;
    }

    if (map.mCurrentLevel != where.mLevel || map.mCurrentPath != where.mPath || map.mCurrentCamera != where.mCamera)
    {
        return false;
    }

    NewGame::Finish(map, where);
    return true;
}

// save_paths: a save at each path's entry, written as <dir>/<level>_<path>_f<frame>.json: <settle> frames in, or while the bot plays in the first frame the world
// can be saved in (it asks its first question then, whatever he is doing, and plays on from there: later is in the middle of the path), and none when that has not
// come after <settle> frames. The game's own quicksave is put back as it
// was (as the bot's checkpoints do), so a death still goes back to the game's own last save.
void Automation::SavePathEntry(BaseMap& map)
{
    // (the world is a try's while the game is asked: a try that leaves the path has not left it)
    if (mBot && mBot->OracleTrying())
    {
        return;
    }
    const bool plays = mBot && mBot->GetState() == IBotDriver::State::eRunning;
    if (!sControlledCharacter || map.mCurrentLevel == EReliveLevelIds::eMenu || map.mCamState != BaseMap::CamChangeStates::eInactive_0)
    {
        return;
    }
    if (static_cast<s32>(map.mCurrentLevel) != mSavePathsLevel || map.mCurrentPath != mSavePathsPath)
    {
        mSavePathsLevel = static_cast<s32>(map.mCurrentLevel);
        mSavePathsPath = map.mCurrentPath;
        mSavePathsDue = mFrames + (plays ? 0 : mSavePathsSettle);
        mSavePathsLast = mFrames + mSavePathsSettle;
    }
    if (mSavePathsDue == 0 || mFrames < mSavePathsDue)
    {
        return;
    }
    // (the bot comes into a path when the dead are gone: the last object takes the place of one that goes, so a save before that has another order)
    if (plays && mFrames <= mSavePathsLast && !(Bot::Checkpoint::CanSave(map) && Bot::Checkpoint::TheDeadAreGone()))
    {
        return;
    }
    mSavePathsDue = 0;
    if (plays && mFrames > mSavePathsLast)
    {
        LOG_WARNING("[save_paths] %s %d: the world could not be saved in the first %u frames: no save", LevelName(map.mCurrentLevel).c_str(), static_cast<s32>(map.mCurrentPath), mSavePathsSettle);
        return;
    }
    const std::string file = mSavePathsDir + "/" + LevelName(map.mCurrentLevel) + "_" + std::to_string(map.mCurrentPath) + "_f" + std::to_string(mFrames) + ".json";
    LOG_INFO("[save_paths] %s: he is %s", file.c_str(), mBot ? mBot->Abe().mMove.c_str() : "nobody's to say");
    if (GetGameType() != GameType::eAe && !mSavePathsWorld)
    {
        SaveText(file, AO::SaveGame::SaveToJson(map));
        return;
    }
    SaveWholeWorld(map, file);
}

// The world as save_world writes it. The game's own quicksave is put back as it was
void Automation::SaveWholeWorld(BaseMap& map, const std::string& file)
{
    if (GetGameType() != GameType::eAe)
    {
        AO::gAbe ? SaveText(file, AoWorldText(map)) : false;
        return;
    }
    if (!gAbe)
    {
        return;
    }
    auto active = std::make_unique<::Quicksave>(QuikSave::gActiveQuicksaveData);
    QuikSave::DoQuicksave(map);
    nlohmann::json j;
    to_json(j, QuikSave::gActiveQuicksaveData);
    QuikSave::gActiveQuicksaveData = *active;
    SaveText(file, j.dump());
}

// The bot is stuck and will go back to an earlier world: this one is kept beside its log, a file for each place, so that the place can be looked at
// without playing the path up to it again
void Automation::SaveStuckWorld(BaseMap& map)
{
    if (mBotLogPath.empty() || !mBotTurnBetweenFrames || !Bot::Checkpoint::CanSave(map))
    {
        return;
    }
    const IBotDriver::AbeNow abe = mBot->Abe();
    const std::string file = mBotLogPath + ".stuck_" + LevelName(map.mCurrentLevel) + "_" + std::to_string(map.mCurrentPath) + "_" + std::to_string(abe.mX) + "_" + std::to_string(abe.mY) + ".json";
    LOG_INFO("[bot_log] stuck at frame %u: %s", abe.mFrame, file.c_str());
    SaveWholeWorld(map, file);
}

bool Automation::WaitUntil(const Command& command, BaseMap& map, bool betweenFrames) const
{
    if (!betweenFrames)
    {
        return false;
    }

    if (command.mArgs[0] == "in_game")
    {
        return sControlledCharacter && map.mCurrentLevel != EReliveLevelIds::eMenu;
    }

    if (command.mArgs[0] == "path")
    {
        return map.mCurrentLevel == LevelFromName(command.mArgs[1]) && map.mCurrentPath == std::stoi(command.mArgs[2]) && sControlledCharacter && map.mCamState == BaseMap::CamChangeStates::eInactive_0;
    }

    return map.mCurrentLevel == LevelFromName(command.mArgs[1])
        && map.mCurrentPath == std::stoi(command.mArgs[2])
        && map.mCurrentCamera == std::stoi(command.mArgs[3]);
}

bool Automation::Screenshot(const std::string& path)
{
    IRenderer* pRenderer = IRenderer::GetRenderer();
    if (mStep == 0)
    {
        pRenderer->RequestCapture();
        mStep = 1;
        return false;
    }

    std::vector<u8> pixels;
    s32 width = 0;
    s32 height = 0;
    if (!pRenderer->TakeCapture(pixels, width, height))
    {
        return false;
    }

    PNGFile png;
    const std::vector<u8> encoded = png.Encode(reinterpret_cast<const u32*>(pixels.data()), width, height);
    if (!mFs.Save(path.c_str(), encoded))
    {
        Fail(mCommands[mNextCommand], "couldn't save " + path);
    }
    return true;
}

void Automation::LogHash(BaseMap& map)
{
    if (sGnFrame < mHashLogFrom || sGnFrame > mHashLogTo)
    {
        return;
    }
    const StateHash hash = StateHash::Compute(map, mHashDetail == HashDetail::eFull);
    // One line per state: loading and other waits go round the main loop without a frame passing
    if (sGnFrame == mHashLoggedFrame && hash.mTotal == mHashLoggedTotal)
    {
        return;
    }
    mHashLoggedFrame = sGnFrame;
    mHashLoggedTotal = hash.mTotal;
    // (the second hash leaves the order of the animations out: nothing iterates them for play, only the hash and ReorderLists, and it differs between
    // runs of the same game; the first one is the whole)
    char line[64] = {};
    snprintf(line, sizeof(line), "%u %016llx %016llx\n", sGnFrame, static_cast<unsigned long long>(hash.mTotal), static_cast<unsigned long long>(hash.mTotalNoAnimOrder));
    mHashLog += line;
    if (mHashDetail == HashDetail::eBrief)
    {
        return;
    }
    for (const StateHash::Part& part : hash.mParts)
    {
        snprintf(line, sizeof(line), "  %016llx ", static_cast<unsigned long long>(part.mHash));
        mHashLog += line + part.mName + "\n";
        if (!part.mText.empty())
        {
            mHashLog += "    " + part.mText + "\n";
        }
    }
}

void Automation::FlushSpawnDump()
{
    if (mSpawnDump && !mSpawnDumpPath.empty())
    {
        SaveText(mSpawnDumpPath, mSpawnDump->Text());
    }
    mSpawnDump.reset();
}

static f64 ToDouble(FP value);

void Automation::FlushFrameRecord()
{
    if (!mFrameRecordPath.empty() && !mFs.Save(mFrameRecordPath.c_str(), std::vector<u8>(mFrameRecord.begin(), mFrameRecord.end())))
    {
        LOG_ERROR("[automation] couldn't save %s", mFrameRecordPath.c_str());
    }
    mFrameRecordPath.clear();
}

// record_frames: a line for each live object of the types asked for, after the game frame that has just run
void Automation::RecordFrames()
{
    if (sGnFrame == mFrameRecordedFrame)
    {
        return;
    }
    mFrameRecordedFrame = sGnFrame;
    const bool ao = GetGameType() == GameType::eAo;
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj)
        {
            break;
        }
        if (pObj->GetDead())
        {
            continue;
        }
        if (auto* pPortal = dynamic_cast<IBirdPortal*>(pObj))
        {
            // A portal is no animated object: its line has the state in the brain column, the doves it has and its timer
            if (std::find(mFrameRecordTypes.begin(), mFrameRecordTypes.end(), "eBirdPortal") != mFrameRecordTypes.end())
            {
                char line[256] = {};
                snprintf(line, sizeof(line), "%u\teBirdPortal\t%d\t%.4f\t%.4f\t0\t0\t0\t0\t0\t0\t%d\t%d\t%d\t-1\t0\t%d\t0\t0\t0\t0\t0\t0\n", sGnFrame, i, ToDouble(pPortal->mXPos), ToDouble(pPortal->mYPos), static_cast<s32>(pPortal->mState), pPortal->DovesExist() ? 1 : 0, pPortal->RecordTimer(), 0);
                mFrameRecord += line;
            }
            continue;
        }
        if (!pObj->GetIsBaseAnimatedWithPhysicsObj())
        {
            continue;
        }
        const std::string type = TypeName(pObj->Type());
        if (std::find(mFrameRecordTypes.begin(), mFrameRecordTypes.end(), type) == mFrameRecordTypes.end())
        {
            continue;
        }
        auto* pAnimated = static_cast<BaseAnimatedWithPhysicsGameObject*>(pObj);
        s32 motion = -1;
        f64 health = -1;
        if (pAnimated->GetIsBaseAliveGameObject())
        {
            auto* pAlive = static_cast<BaseAliveGameObject*>(pAnimated);
            motion = pAlive->VGetMotion(eMotionType::eCurrentMotion);
            health = ToDouble(pAlive->mHealth);
        }
        s32 brain = -1;
        s32 brainSub = -1;
        s32 timerA = -1;
        s32 timerB = -1;
        s32 extra = -1;
        s32 beat[6] = {-1, -1, -1, -1, -1, -1};
        if (ao && pObj->Type() == ReliveTypes::eSlig)
        {
            auto* pSlig = static_cast<AO::Slig*>(pObj);
            brain = pSlig->BrainCode();
            brainSub = pSlig->BrainSub();
            timerA = pSlig->TimerLeftA();
            timerB = pSlig->TimerLeftB();
            beat[0] = pSlig->ZoneLeft();
            beat[1] = pSlig->ZoneRight();
            beat[2] = pSlig->PauseLeftLeast();
            beat[3] = pSlig->PauseLeftMost();
            beat[4] = pSlig->PauseRightLeast();
            beat[5] = pSlig->PauseRightMost();
        }
        if (ao && (pObj->Type() == ReliveTypes::eMudokon || pObj->Type() == ReliveTypes::eRingOrLiftMud))
        {
            auto* pMud = static_cast<AO::Mudokon*>(pObj);
            brain = pMud->field_1B8_brain_state;
            brainSub = pMud->field_1BA_brain_sub_state;
            timerA = pMud->field_1C0_timer;
            extra = pMud->mBirdPortalId != Guid{} ? 1 : 0;
        }
        if (auto* pThrowable = dynamic_cast<BaseThrowable*>(pObj))
        {
            extra = pThrowable->VIsFalling() ? 1 : 0;
        }
        char line[512] = {};
        snprintf(line, sizeof(line), "%u\t%s\t%d\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%.2f\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", sGnFrame, type.c_str(), i,
                 ToDouble(pAnimated->mXPos), ToDouble(pAnimated->mYPos), ToDouble(pAnimated->mVelX), ToDouble(pAnimated->mVelY), ToDouble(pAnimated->GetSpriteScale()),
                 pAnimated->GetAnimation().GetFlipX() ? 1 : 0, motion, pAnimated->GetAnimation().GetCurrentFrame(), brain, brainSub, timerA, timerB, health, extra, beat[0], beat[1], beat[2], beat[3], beat[4], beat[5]);
        mFrameRecord += line;
    }
}

void Automation::FlushHashLog()
{
    if (!mHashLogPath.empty() && !mFs.Save(mHashLogPath.c_str(), std::vector<u8>(mHashLog.begin(), mHashLog.end())))
    {
        LOG_ERROR("[automation] couldn't save %s", mHashLogPath.c_str());
    }
    mHashLogPath.clear();
    FlushFrameRecord();
}

// What the bot's log has grown by goes on the end of its file (the first time the file is made anew)
void Automation::SaveBotLog()
{
    const std::string& log = mBot->LogText();
    AutoFILE file = mFs.OpenFile(mBotLogPath.c_str(), mBotLogSaved == 0 ? "wb" : "ab");
    if (!file.GetFile())
    {
        Fail(mCommands[mNextCommand], "couldn't save " + mBotLogPath);
        return;
    }
    file.Write(reinterpret_cast<const u8*>(log.data()) + mBotLogSaved, static_cast<u32>(log.size() - mBotLogSaved));
    mBotLogSaved = log.size();
}

bool Automation::SaveText(const std::string& path, const std::string& text)
{
    if (!mFs.Save(path.c_str(), std::vector<u8>(text.begin(), text.end())))
    {
        Fail(mCommands[mNextCommand], "couldn't save " + path);
        return false;
    }
    return true;
}

static f64 ToDouble(FP value)
{
    return FP_GetDouble(value);
}

std::string Automation::StateJson(BaseMap& map) const
{
    nlohmann::json state;
    state["game"] = GetGameType() == GameType::eAe ? "AE" : "AO";
    state["level"] = LevelName(map.mCurrentLevel);
    state["path"] = map.mCurrentPath;
    state["camera"] = map.mCurrentCamera;
    state["in_menu"] = map.mCurrentLevel == EReliveLevelIds::eMenu;
    state["camera_changing"] = map.DirectCameraChangePending() || map.LevelChanged() || map.PathChanged() || map.CameraChanged();
    state["game_frame"] = sGnFrame;
    state["script_frame"] = mFrames;
    state["movie_playing"] = Movie::gMovieRefCount > 0;
    state["loading"] = mResMan.IsLoading();
    if (GetGameType() == GameType::eAe)
    {
        // The area the camera put Abe in (what a status board's constructor sets, or the camera's "zulag_number" and "muds_in_area")
        state["zulag_number"] = gZulagNumber;
        state["muds_in_area"] = gMudokonsInArea;
        state["killed_mudokons"] = gKilledMudokons;
        state["rescued_mudokons"] = gRescuedMudokons;
        nlohmann::json perZulag = nlohmann::json::array();
        for (s8 n : gSavedKilledMudsPerZulag.mData)
        {
            perZulag.push_back(n);
        }
        state["killed_per_zulag"] = perZulag;
    }

    {
        // The global switches that are set, by name (a mod's own too)
        nlohmann::json flags = nlohmann::json::array();
        nlohmann::json globals = nlohmann::json::object();
        for (const std::string& name : SwitchStates_GlobalNames())
        {
            if (SwitchStates_Get(SwitchStates_GlobalId(name)))
            {
                flags.push_back(name);
                globals[name] = SwitchStates_Get(SwitchStates_GlobalId(name));
            }
        }
        if (GetGameType() == GameType::eAe && gAbe && gAbe->mHaveHealing)
        {
            flags.push_back("healing");
        }
        state["story_flags"] = flags;
        state["abe_invincible"] = gAbeInvincible;
        state["infinite_throwables"] = gInfiniteThrowables;
        state["tally"] = GetGameType() == GameType::eAo ? nlohmann::json({{"killed", AO::gKilledMudokons}, {"rescued", AO::gRescuedMudokons}}) : nlohmann::json({{"killed", gKilledMudokons}, {"rescued", gRescuedMudokons}});
        if (GetGameType() == GameType::eAo)
        {
            if (AO::gAbe)
            {
                state["continue_point"] = {{"zone", AO::gAbe->mContinuePointZoneNumber}, {"level", static_cast<s32>(AO::gAbe->mContinuePointLevel)}, {"path", AO::gAbe->mContinuePointPath}, {"camera", AO::gAbe->mContinuePointCamera}};
            }
            state["restart_tally"] = {{"killed", AO::GameEnderController::gRestartRuptureFarmsKilledMuds.Get()}, {"rescued", AO::GameEnderController::gRestartRuptureFarmsSavedMuds.Get()}};
        }
        state["global_switches"] = globals;
    }

    BaseGameObject* pModal = map.GetActiveModal();
    state["modal"] = pModal ? nlohmann::json(TypeName(pModal->Type())) : nlohmann::json();

    if (sControlledCharacter)
    {
        state["controlled_character"] = {
            {"type", TypeName(sControlledCharacter->Type())},
            {"x", ToDouble(sControlledCharacter->mXPos)},
            {"y", ToDouble(sControlledCharacter->mYPos)}};
    }
    else
    {
        state["controlled_character"] = nullptr;
    }

    PSX_Point camPos = {};
    if (map.mCurrentLevel != EReliveLevelIds::eNone)
    {
        map.GetCurrentCamCoords(&camPos);
    }
    state["camera_world_pos"] = {camPos.x, camPos.y};

    return state.dump(2);
}

std::string Automation::ObjectsJson() const
{
    nlohmann::json objects = nlohmann::json::array();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj)
        {
            break;
        }

        nlohmann::json object;
        object["index"] = i;
        object["type"] = TypeName(pObj->Type());
        object["class"] = StateHash::ClassName(*pObj);
        object["dead"] = pObj->GetDead();
        object["updatable"] = pObj->GetUpdatable();
        object["drawable"] = pObj->GetDrawable();

        // A bird portal is not an animated object: what its state machine is waiting at
        if (auto* pPortal = dynamic_cast<IBirdPortal*>(pObj))
        {
            object["portal_state"] = static_cast<s32>(pPortal->mState);
            object["portal_type"] = static_cast<s32>(pPortal->mPortalType);
        }

        if (pObj->GetIsBaseAnimatedWithPhysicsObj())
        {
            auto pAnimated = static_cast<BaseAnimatedWithPhysicsGameObject*>(pObj);
            object["x"] = ToDouble(pAnimated->mXPos);
            object["y"] = ToDouble(pAnimated->mYPos);
            object["sprite_scale"] = ToDouble(pAnimated->GetSpriteScale());
            // Where the picture is drawn from its x and y: VStackOnObjectsOfType (a few units, by how many of its kind were made before it) and AO's 5 (SpriteDrawOffset)
            object["draw_x_offset"] = pAnimated->mXOffset;
            object["draw_y_offset"] = pAnimated->mYOffset;
            object["vel_x"] = ToDouble(pAnimated->mVelX);
            object["vel_y"] = ToDouble(pAnimated->mVelY);
            if (pAnimated->GetAnimation().GetRender())
            {
                const PSX_RECT bound = pAnimated->VGetBoundingRect();
                object["bound"] = {bound.x, bound.y, bound.w, bound.h};
            }
            if (pAnimated->GetIsBaseAliveGameObject())
            {
                auto pAlive = static_cast<BaseAliveGameObject*>(pAnimated);
                object["health"] = ToDouble(pAlive->mHealth);
                object["motion"] = pAlive->VGetMotion(eMotionType::eCurrentMotion);
                object["next_motion"] = pAlive->VGetMotion(eMotionType::eNextMotion);
                object["previous_motion"] = pAlive->VGetMotion(eMotionType::ePreviousMotion);
            }
            object["rgb"] = {pAnimated->mRGB.r, pAnimated->mRGB.g, pAnimated->mRGB.b};

            Animation& anim = pAnimated->GetAnimation();
            if (anim.mAnimRes.mId != AnimId::None)
            {
                const RGB16& animRgb = anim.GetRgb();
                object["anim"] = {
                    {"id", AnimRecName(anim.mAnimRes.mId)},
                    {"frame", anim.GetCurrentFrame()},
                    {"frame_change_counter", anim.GetFrameChangeCounter()},
                    {"frame_delay", anim.GetFrameDelay()},
                    {"animate", anim.GetAnimate()},
                    {"loop", anim.GetLoop()},
                    {"render", anim.GetRender()},
                    {"layer", static_cast<s32>(anim.GetRenderLayer())},
                    {"semi_trans", anim.GetSemiTrans()},
                    // Blending off means the rgb tints it
                    {"blending", anim.GetBlending()},
                    {"blend_mode", static_cast<s32>(anim.GetBlendMode())},
                    {"flip_x", anim.GetFlipX()},
                    {"rgb", {animRgb.r, animRgb.g, animRgb.b}}};
            }
        }

        objects.push_back(std::move(object));
    }
    return objects.dump(2);
}

void Automation::Fail(const Command& command, const std::string& why)
{
    LOG_ERROR("[automation] line %d (%s): %s", command.mLine, command.mName.c_str(), why.c_str());
    mFailed = true;
}
