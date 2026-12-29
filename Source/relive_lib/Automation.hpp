#pragma once

#include "Types.hpp"
#include "data_conversion/guid.hpp"
#include "StateHash.hpp"
#include "BotDriver.hpp"
#include <memory>
#include <map>
#include <string>
#include <vector>

class BaseMap;
class FileSystem;
class SpawnDump;
class ResourceManager;

// Runs a script of commands (-automation=<file>), so a tool or a test can drive the game and see
// what it's doing without anyone watching it. With SDL_VIDEO_DRIVER=offscreen it needs no display.
//
// One command a line, its arguments separated by spaces. # starts a comment.
//
//   start <level> <path> <camera> [<x> <y> [half]]
//       Start a new game at a camera, like the menus' level select: no movies, Abe made and put at
//       world position (x, y), or near the middle of the camera. half: Abe at half scale, in the background (sprite scale 0.5,
//       Scale::Bg, the half scale Abe layer), as a door out into the background makes him; for standing him on a background floor.
//       His x is put where it is asked, so for a position he can walk to, give one on the grid (see Grid.cpp). Levels are named as in the path
//       JSON files, e.g. rupture_farms (see data_conversion/EnumSerialization.hpp).
//   wait_frames <n>
//       Let n frames run. A modal's frames (the pause menu, a movie) count too.
//   wait_until in_game
//       Until there's a controlled character on a loaded camera outside the menus.
//   wait_until camera <level> <path> <camera>
//       Until that camera is loaded.
//   hold <buttons> <frames>
//       Hold these buttons down on pad 1 for that many frames, then release them. Buttons are
//       joined with +, e.g. hold left+run 20. Names: up, down, left, right, run, action, sneak,
//       throw, hop, roll (AO) or fart (AE), speak1-speak8 (AE's 1-8 or AO's 4), chant,
//       pause, confirm (the menus' OK), back, cheat.
//   switch <id> <0|1>
//       Set a switch state, as a lever would.
//   visited <barracks|bonewerkz|feeco_ender> <0|1>
//       AE: say that the boss of that part has been dealt with (the game's own record, which FeeCo Depot's doors
//       and electric walls go by), for a script that starts after it.
//   electrocute [extra]
//       Electrocute the controlled character, as an electric wall does (it dies at the end). extra
//       adds the third, black sweep: the character is erased (AE: the greeter's and wall's).
//   invisible <out|in|now>
//       AE only. Abe's invisibility power: fade out, fade back in, or invisible straight away.
//   both_temples
//       AO only. Marks both temples (Paramonia's and Scrabania's) done, as their bird portals do, so
//       Abe is given the Shrykull in Monsaic Lines, also when the game was started there.
//   healing
//       AE only. Gives Abe the healing power he has in Necrum once both vault trials are done (his chant
//       then cures sick Mudokons), so that Necrum's last part can be started at without playing the trials.
//   take_damage <victim type> <damaging type>
//       The live object of the first type nearest to the controlled character is hit as by an object of the second (a type name as dump_objects shows it,
//       e.g. take_damage eMudokon eScrab): through its own VTakeDamage, so a knockback or a death plays as in the game.
//   kill_mudokon
//       AE only. The Mudokon nearest to the controlled character dies as the game counts a death (health 0, taken away): its destructor tallies it against the Zulag the camera is in.
//       dump_state then has "killed_mudokons", "rescued_mudokons" and "killed_per_zulag".
//   give_throwables <count> [rock|meat|bone|grenade]
//       Abe has that many more throwables, as if he had picked them up (both games). The type is what he then carries if he carried none; with none given a throw makes
//       the one the path says (its "throwable"), as before the type was kept.
//   expect_objects <type> <count>
//       Fail unless exactly that many live objects have that type name (as dump_objects shows it,
//       e.g. eSlamDoor).
//   expect_object_near <type> <x> <y> <range>
//       Fail unless a live object with that type name (one that can be stood on or hit: a creature, a lift...) is within range of that
//       world position on both x and y.
//   expect_switch <id> <value>
//       Fail unless that switch has that state.
//   expect_controlled <type|none>
//       Fail unless the controlled character has that type name (as dump_objects shows it, e.g. eElum).
//   checkpoint
//       AO only. Save what dying goes back to, as touching a continue point does.
//   expect_abe_near <x> <y> <range>
//       Fail unless the controlled character is within range of that world position on both x and y.
//   screenshot <file.png>
//       The next frame's 640x240 framebuffer, before it's scaled to the window.
//   dump_state <file.json>
//       The game, level/path/camera, frame numbers, whether a movie or other modal is running.
//       (AE: also "zulag_number" and "muds_in_area", the area the camera is in.)
//   dump_objects <file.json>
//       Every game object, with its position and animation (blend mode, tint, layer...).
//   fmv <name>
//       Play a movie (e.g. BA1114), the way the game's camera changes do. It takes over the main loop
//       until it ends or is skipped: wait_frames counts its frames, and quit quits through it.
//       `hold confirm 5` (or back or pause) skips it, as a pad's button does; a movie that a door or a camera change plays
//       runs at its own pace on the wall clock, so a script that does not skip it waits the movie's length.
//   music <type> [<owner> [<flag4> [<flag20>]]]
//       Ask the game's MusicController for a music type (name or number, see SoundDebug.hpp) as
//       abe (default), other (a second dummy object) or none, with the controller's two flags.
//   kill_other
//       Destroy the dummy owner, so the controller's owner is dead.
//   sfx <index> [<volume> [<right volume>]]
//       Play a relive::SoundEffects entry (its index in Sfx.hpp), at its default volume if none;
//       with a right volume, in stereo.
//   sfx_pitch <index> <volume> <pitch>
//       Play a sound effect with a pitch offset in 1/128 semitones (SFX_Play_Pitch).
//   seq_play <index> [<volume> [<repeat>]]
//       Play a SEQ by its index in the game's SEQ table (volume default 100, repeat 0 = forever,
//       default 1). seq_stop <index> stops it.
//   hash_log <file> [full|brief] [<first game frame> <last game frame>]
//       From now on, write a line "<game frame> <hash>" for each game frame to the file when the
//       script ends. The hash covers the whole world (see StateHash.hpp), so two runs of a script
//       that match line for line are deterministic. full adds a line for each thing hashed, to find
//       which one first differs.
//   record_frames <file> [<type name> ...]
//       From now on, after each game frame, one line per live object of those types (as dump_objects names them: eSlig, eAbe,
//       eRock, eGrenade, eBone, eMeat; none given: eSlig and eAbe) to the file, which is written by record_frames off or when the
//       script ends. Tab separated with a header: frame, type, id (the object's index, stable while it lives), x and y (with the
//       fraction), x and y speed, sprite scale, facing left, motion, animation frame, brain, brain sub-state, the frames left on its
//       two timers (negative: run out; AO's Slig), health, extra (a throwable: 1 when it is falling, else 0). -1 for what a type has
//       not. AO's Slig, Abe and throwables only.
//   record_frames off
//       Stop and write the file.
//   hash_mark <name>
//       Remember the whole world (see StateHash.hpp) under that name.
//   dump_raw <file>
//       Every object's memory as hex words, to find which bytes differ when a "raw" part of hash_log full does.
//   expect_hash <name> [ignore <class>...]
//       Fail unless the world is the one hash_mark <name> saw: the same frame, random seed, camera,
//       switches and objects (in any order). ignore leaves out objects of those C++ classes (Spark...),
//       e.g. cosmetic effects a save doesn't keep. The failure says what differs.
//   restore_check <frames> [<buttons>]
//       Save, run the frames with the buttons held, restore, check the world is the one that was saved,
//       run the frames again and check it's what the first run came to. Logs a line for the camera and goes
//       on whatever happens (expect_restore_checks fails at the end), so a script can sweep many cameras.
//       Skipped when the controlled character is dead, as a quicksave isn't taken then.
//   expect_restore_checks
//       Fail if any restore_check did.
//   bot_ask <line file | -> <first start> <last start> <step> <out file> [all] [play] [done=line|switch:<id>|rest:<x>] [safe=<n>] [horizon=<n>] [maxtries=<n>]
//       Asks the game (Bot/Ask/Oracle.hpp): the line (a file of bot_do / hold / wait_frames lines, or "-": the oracle_line steps) is played from the
//       world as it is, after standing each start frame in the window (every 8th first; all: every one), each time from a checkpoint, and
//       the out file says for each start tried whether he and the Mudokons came through (PASS) or what stopped it (kind, frame, nearest
//       object type). play: then plays the buttons of the chosen start for real and compares each frame with what the try saw.
//   oracle_line <a line of a script>
//       Adds a step to the line "-" of bot_ask.
//   expect_oracle_clean [pass]
//       Fail unless the oracle has been asked, no restore was off and no prediction differed; with pass also unless the last ask found a way.
//   save_game <file.json> / load_game <file.json>
//       Write the game as a file the way the pause menu saves (AE: the quicksave; AO: the game's save file, AO::SaveData) and start from one
//       (what the menu's load does). A save of a mod level carries the level's name.
//   save_world <file.json> / load_world <file.json>
//       The whole world as a file: every object, not only what the game's own save keeps. AE: the same as save_game / load_game.
//       AO: AO's quicksave (AO::Quicksave, written as its json, AliveLibAO/QuikSaveJson.hpp), which the bot's checkpoints restore
//       exactly, so a Slig is where it was and doing what it did. (AO's save_game keeps only Abe, the switches and the flags, so the
//       enemies start over on load_game.) load_world restores like quickload, from a file; the file is for the build that wrote it.
//   save_paths <dir> <settle frames> [world]
//       A save at each path's entry, <settle frames> in, as <dir>/<level>_<path>_f<frame>.json (what the path suite's harvests make).
//       With "world", AO writes save_world's file for each, not its own save.
//   quicksave
//       Take a quicksave (AE's DoQuicksave, AO's quicksave) into memory.
//   quickload
//       Restore the last quicksave and wait for the camera to load. With hash_log, the lines after
//       it should repeat the ones after the quicksave if a restore is exact.
//   press_f5 / press_f6
//       The player's quick save and quick load keys: unlike quicksave and quickload, done when and how the game does it for them.
//   (A script runs with the frame skip off: the game never leaves a frame undrawn when it takes long, so screenshot gets the
//   frame the script asked for on a loaded machine. With it on, 1 run in 6 with the CPU busy got the frame after.)
//   draw <0|1>
//       0: run frames without drawing or showing them and without waiting for the frame time (much faster, the
//       game's state is the same). Screenshots need 1, the default.
//   bot_do <what> ...
//       One step of the bot's pilot (see Bot/Pilot.hpp), run until it's done; a failure fails the script.
//         bot_do wait <frames> [<buttons>]
//         bot_do move <x> [walk|run|sneak|roll] to the grid cell of world x (roll ends crouched)
//         bot_do face <left|right>
//         bot_do runjump <x> <left|right> run that way and jump from the cell of world x, until he lands or hangs
//         bot_do walkoff <left|right> walk off the end of the floor that way and land
//         bot_do press <buttons> [<max frames>] hold until Abe starts something, then let it play out
//   bot <profile>
//       The bot plays from here on by a profile: save_all, kill_all, average or any, then options after commas
//       (seed=<n>, human), e.g. bot save_all,seed=7. See Bot/BOT_DESIGN.md.
//   bot_order <file>
//       Before bot: what to do first on a path, goals only (Bot/Planner/Order.hpp; Source/Tools/bot_runs/order_ao.txt).
//   bot_wait <max frames>
//       Until the bot is done or stuck, or that many frames have run. Logs its report.
//   expect_bot done|stuck|running
//       Fail unless that is the bot's state.
//   bot_report <file>
//       What the bot is doing and sees, in a few lines, with the end of its log.
//   bot_inputs <file>
//       The buttons of every frame of the bot's run that counted, to play back.
//   expect_bot_restores <at least>
//       Fail unless the bot has gone back to a checkpoint (after a death) that many times.
//   bot_stop
//       The bot stops playing and lets go of the buttons.
//   replay <inputs file>
//       Hold the buttons a bot_inputs file lists, a line a frame, with no bot: started at the same point of the
//       same script it gives the same game (see tests/automation/run_bot_replay.cmake). Fails if the game frame
//       isn't the one the inputs start at.
//   bot_goto <x> <y> [half]
//       The bot takes Abe to the floor cell at that world position (half: on a background floor), by its nav graph.
//       Fails if it can't.
//   bot_log <file>
//       The bot's decisions, written when the script ends. Each world the bot is stuck in is kept beside it, for load_world:
//       <file>.stuck_<level>_<path>_<x>_<y>.json, the last one of each place.
//   bot_nav_dump <file> [saves]
//       The bot's nav graph of the current path as text: its floors, and every edge that isn't a plain step.
//       saves: as a run that saves Mudokons has them (its ways and its planning problem).
//   bot_trace <file>
//       From now on, a line per frame of what Abe does and the buttons held, written when the script ends.
//   spawn_record <file>
//       From now on, record every object the level data makes (what each TLV's factory function adds to the
//       game's objects, the extra objects some TLVs make too) and write them, sorted, one line each, to the
//       file when the script ends: the level, path and camera of the start that loaded them, the TLV's id,
//       type and rectangle, the object, where it is, its scale, facing and starting animation, and whether it
//       is standing on a collision line. While it's on, each start clears the path's "already made" flags first,
//       so that every start makes what its camera loads from a fresh path, as a first visit would.
//   spawn_snapshot
//       Add to the lines of the objects made since the last one how each is a frame later (still there, where,
//       on a line). A script does start, wait_frames 1, spawn_snapshot for each camera (see
//       Source/Tools/placement_baseline).
//   timeout <seconds>
//       Fail if the script is still running after this long, counted from the start (default 120).
//   quit
//       Quit, which is also done when the script runs out.
//
// File paths are relative to the working directory (the game data). A command that fails logs an
// error and quits, and relive then returns 1.
class Automation final
{
public:
    struct Command final
    {
        s32 mLine = 0;
        std::string mName;
        std::vector<std::string> mArgs;
    };

    // Splits a script into commands, checking each one's name and arguments. On an error, returns
    // false with error saying what's wrong and on which line.
    static bool Parse(const std::string& script, std::vector<Command>& commands, std::string& error);

    Automation(FileSystem& fs, ResourceManager& resMan, std::vector<Command> commands);

    // True if a command begins a new game: then the game_config's own start must not also begin one
    bool BeginsANewGame() const
    {
        for (const Command& command : mCommands)
        {
            if (command.mName == "start")
            {
                return true;
            }
        }
        return false;
    }

    // For -start: run the commands (a `start`), then leave the game to the player instead of quitting; none of what a script run changes (the sound debug's script frame, the timeout) applies
    void SetPlayMode()
    {
        mPlayMode = true;
    }
    ~Automation();

    enum class Result
    {
        eContinue,
        eQuit,
    };

    // Called every main loop iteration. betweenFrames says nothing is part way through (a frame, a
    // modal such as a movie, a camera change or loading), so the game can be changed.
    Result Update(BaseMap& map, bool betweenFrames);

    bool Failed() const
    {
        return mFailed;
    }

private:
    // Runs the current command. True once it's done.
    bool RunCommand(const Command& command, BaseMap& map, bool betweenFrames);
    bool Start(const Command& command, BaseMap& map, bool betweenFrames);
    void DumpRestoreCheckRaw(const char* suffix);
    u32 NextCheckReplayInput();
    bool RestoreCheck(const Command& command, BaseMap& map, bool betweenFrames);
    bool Screenshot(const std::string& path);
    bool WaitUntil(const Command& command, BaseMap& map, bool betweenFrames) const;
    void SavePathEntry(BaseMap& map);
    void SaveWholeWorld(BaseMap& map, const std::string& file);
    void SaveStuckWorld(BaseMap& map);
    // The InputCommands bits of a +-joined button list, false with error for an unknown name
public:
    static bool ParseButtons(const std::string& buttons, u32& bits, std::string& error);

private:
    bool SaveText(const std::string& path, const std::string& text);
    void SaveBotLog();
    void LogHash(BaseMap& map);
    void FlushHashLog();
    std::string StateJson(BaseMap& map) const;
    void FlushSpawnDump();
    std::string ObjectsJson() const;
    void Fail(const Command& command, const std::string& why);

    FileSystem& mFs;
    ResourceManager& mResMan;
    std::vector<Command> mCommands;
    std::size_t mNextCommand = 0;
    bool mFailed = false;

    bool mPlayMode = false;
    u32 mStartTicks = 0;
    // The timeout clock starts with the first command, not with the process: a first run on data that is still converting (the movies) took more than the default 120 seconds before the script began
    bool mClockStarted = false;
    bool mSpawnPended = false; // the spawn command has asked for the animations of what it makes and waits for the loading wait
    u32 mTimeoutMs = 120 * 1000;
    // Frames started since the script began
    u32 mFrames = 0;

    // The current command's progress
    bool mLoadedInThisTurn = false; // a load came to its end in this turn: no frame has run in the loaded world
    s32 mStep = 0;
    u32 mWaitUntilFrame = 0;
    // bot_wait_leave: the path it began on
    s32 mLeaveLevel = -1;
    s32 mLeavePath = -1;
    // save_paths: where the saves go, the frames after a path's entry, the path Abe is on and the frame its save is due (0: none due)
    std::string mSavePathsDir;
    u32 mSavePathsSettle = 0;
    bool mSavePathsWorld = false;
    s32 mSavePathsLevel = -1;
    s32 mSavePathsPath = -1;
    u32 mSavePathsDue = 0;
    u32 mSavePathsLast = 0;
    // record_frames: its file, the type names it records and the lines so far
    std::string mFrameRecordPath;
    std::vector<std::string> mFrameRecordTypes;
    std::string mFrameRecord;
    u32 mFrameRecordedFrame = 0;
    void RecordFrames();
    void FlushFrameRecord();
    // hash_log's file, whether it logs each part, the log so far and the last frame logged
    std::string mHashLogPath;
    enum class HashDetail : u8 { eParts, eFull, eBrief }; // each part's hash; with what it is made of; the world's hash alone (a line a frame: a whole game)
    HashDetail mHashDetail = HashDetail::eParts;
    u32 mHashLogFrom = 0;
    u32 mHashLogTo = UINT32_MAX;
    std::string mHashLog;
    u32 mHashLoggedFrame = 0;
    u64 mHashLoggedTotal = 0;
    // restore_check's progress: the world saved and after the frames run, what differed once restored and
    // again the frames on, and the counts over a script
    StateHash mCheckSaved;
    StateHash mCheckLater;
    std::string mCheckJson;
    std::string mCheckAtRestore;
    std::string mCheckWhere;
    u32 mCheckButtons = 0;
    // restore_check <frames> replay: the inputs of the replay file are fed, from the position the replay stopped at
    bool mCheckReplay = false;
    std::size_t mCheckReplayAt = 0;
    // The controlled character died while it waited: the game puts the last quicksave back, so what is left isn't a
    // continuation of the world that was saved
    s32 mCheckDiedMotion = -1;
    bool mCheckDied = false;
    // A restore_check that is skipped waits for the world to be quiet again before the script goes on, up to this frame
    u32 mSettleUntil = 0;
    bool mSettleRetry = false;
    bool mCheckRetried = false;
    // The steps oracle_line has added: the line "-" of bot_ask
    std::string mOracleLine;
    s32 mRestoreChecks = 0;
    s32 mFailedRestoreChecks = 0;
    // hash_mark's worlds
    std::map<std::string, StateHash> mHashMarks;
    // quickload is waiting for the restore to finish; nothing is logged until it has
    bool mRestoring = false;
    // restore_at <game frame>: the world saved and loaded back in the real timeline (not in a try of the bot), and compared
    StateHash mRestoreAtSaved;
    std::string mRestoreAtWhere;

    void TakeBotTurn(BaseMap& map, bool betweenFrames);
    IBotDriver& TheBot();
    std::unique_ptr<IBotDriver> mBot;
    std::string mBotTracePath;
    std::string mBotLogPath;
    bool mBotTurnBetweenFrames = false; // the turn the bot has now: a world can be saved in it
    std::size_t mBotLogSaved = 0; // how much of the log is in its file
    u32 mBotLogTurns = 0; // the log is saved as it grows, every so many turns, so a run that is cut off still tells what it did
    // replay's buttons and how far it is through them
    std::vector<u32> mReplay;
    std::size_t mReplayAt = 0;
    u32 mReplayStartFrame = 0;

    // spawn_record's recorder and where it writes
    std::unique_ptr<SpawnDump> mSpawnDump;
    std::string mSpawnDumpPath;

    // The invisibility effect the invisible command made
    Guid mInvisibleEffectId;
};
