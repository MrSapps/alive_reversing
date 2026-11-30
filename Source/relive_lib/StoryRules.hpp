#pragma once

#include "MapWrapper.hpp"
#include <memory>
#include <string>
#include <vector>

// The story of a game as data (game_config.json "rules", see Source/Tools/editor/DATA_DRIVEN.md section 13). A rule sets or clears switches (a string is a
// global switch's name, a number a level switch), and can give an ability, send Abe to a camera, or set a door's start state, when switches are on. The
// engine never asks which level it is for a story reason: a rule names the levels of the data.
struct StoryRule final
{
    enum class Kind : u8
    {
        eOnArrive,      // the screen change to a level (from a level, if given)
        eWhileGoingTo,  // every update while the next level is the level
        eWhileIn,       // every update while the current level is the level
        eOnCamera,      // Abe uses a door in the camera
        eOnDoor,        // a door of the level is made
    };
    Kind mKind = Kind::eOnArrive;
    EReliveLevelIds mLevel = EReliveLevelIds::eNone;
    EReliveLevelIds mFrom = EReliveLevelIds::eNone;
    s32 mPath = -1;
    s32 mCamera = -1;
    s32 mDoorId = -1;

    // switch ids (kNoSwitch for a name no game declares: the rule's condition then fails for `when`, holds for `unless`)
    std::vector<u16> mWhen;
    std::vector<u16> mUnless;
    std::vector<u16> mSets;
    std::vector<u16> mClears;

    struct Ability final
    {
        std::string mName;
        s32 mRingFrames = 0;
    };
    std::vector<Ability> mAbilities;

    struct Go final
    {
        EReliveLevelIds mLevel = EReliveLevelIds::eNone;
        s32 mPath = 0;
        s32 mCamera = 0;
        std::string mMovie;
        s32 mX = 0;
        s32 mY = 0;
    };
    bool mHasGo = false;
    Go mGo;

    // A door's start state: 0 none, 1 open, 2 closed
    s32 mDoorState = 0;
};

// One ending of the game (game_config.json "endings"): the first whose condition holds is the one that plays (GameEnderController). The state machine that waits
// for the portal and for a key between the steps is code; what it says is data: the thresholds are the level's (level_info.json "mudokons"), the screens, the
// movies and what each ending does to the world are here.
struct StoryEnding final
{
    std::string mName;
    // "rescued_at_least": a number, or "total" and "good" (the level's Mudokon counts); "killed_at_least": a number or "bad". -1: no such condition
    s32 mRescuedAtLeast = -1;
    s32 mKilledAtLeast = -1;
    bool mRescuedIsTotal = false;
    bool mRescuedIsGood = false;
    bool mKilledIsBad = false;

    struct Step final
    {
        EReliveLevelIds mLevel = EReliveLevelIds::eNone;
        s32 mPath = 1;
        s32 mCamera = 1;
        std::vector<std::string> mMovies;
        bool mFreeAnimations = false;
    };
    // The first screen, with its movies, and what follows each press of a key
    Step mGo;
    std::vector<Step> mThen;

    // What the ending does as it begins (absent: it leaves it as it is)
    s32 mAbeInvincible = -1;      // 0 or 1
    s32 mInfiniteThrowables = -1; // 0 or 1
    bool mKillAbe = false;
    bool mClearRestartTally = false;
    bool mRestoreTally = false;
    bool mRemovePauseMenu = false;
    bool mStopGas = false;
    bool mGiveThrowable = false; // a throwable if Abe has none (AO's very bad ending)
    std::vector<u16> mClears;     // switches set to 0
};

// A row of one of the menu's lists (game_config.json "level_select", "demos", "movie_select")
struct MenuRow final
{
    std::string mName;
    EReliveLevelIds mLevel = EReliveLevelIds::eNone;
    s32 mPath = 0;
    s32 mCamera = 0;
    // level_select: -1 full scale, -2 half, as the original menu had it; where Abe starts
    s32 mStartScale = -1;
    s32 mAbeX = 0;
    s32 mAbeY = 0;
    // demos: the number of its files (ATTR<n>.SAV, PLAYBK<n>.JOY)
    s32 mDemoId = 0;
    // movie_select: the movie to play, empty for none
    std::string mMovie;
};

class StoryConfig final
{
public:
    // The rules of a game_config.json. The global switches must be declared first (names are resolved here).
    static std::shared_ptr<StoryConfig> Parse(const std::string& jsonText);

    // The screen change to `to` from `from`: the rules' sets and clears
    void OnArrive(EReliveLevelIds from, EReliveLevelIds to) const;

    // The rules of kind eWhileGoingTo / eWhileIn for the level: sets and clears applied, abilities returned
    std::vector<StoryRule::Ability> While(StoryRule::Kind kind, EReliveLevelIds level) const;

    // The first eOnCamera rule for the camera whose switches hold, null if none
    const StoryRule* OnCamera(EReliveLevelIds level, s32 path, s32 camera) const;

    // The eOnDoor rules for the door, in order: sets and clears applied, a door state returned (0 none, 1 open, 2 closed)
    s32 OnDoor(EReliveLevelIds level, s32 doorId) const;

    static bool Holds(const StoryRule& rule);

    // Where the game opens (game_config.json "start"): false if it names none, then the engine's own default is used. Reads only that key, so it can be asked
    // before the global switches are declared.
    static bool ParseStart(const std::string& jsonText, EReliveLevelIds& level, s32& path, s32& camera);

    // The whole "start" of the config: where the game opens, and (when it is not a menu or credits level) where Abe stands and how
    struct StartSpec final
    {
        EReliveLevelIds mLevel = EReliveLevelIds::eNone;
        s32 mPath = 1;
        s32 mCamera = 1;
        bool mHasPosition = false; // "x" and "y"
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;            // "scale": "half"
        enum class At
        {
            eCameraDefault,
            eContinuePoint, // "at": "continue_point"
            eStart,         // "at": "start"
        };
        At mAt = At::eCameraDefault;
    };
    static bool ParseStartSpec(const std::string& jsonText, StartSpec& spec);

    // The levels the game's flow treats as its menu and its credits (game_config.json "menu_level", "credits_level"; the menu and the credits when it names none)
    bool IsMenuOrCredits(EReliveLevelIds level) const
    {
        return level == mMenuLevel || level == mCreditsLevel;
    }
    bool IsMenu(EReliveLevelIds level) const
    {
        return level == mMenuLevel;
    }
    bool IsCredits(EReliveLevelIds level) const
    {
        return level == mCreditsLevel;
    }
    // The level whose first screen Abe greets in (AE: the Mines; "entry_greeting")
    bool IsEntryGreeting(EReliveLevelIds level) const
    {
        return mEntryGreeting != EReliveLevelIds::eNone && level == mEntryGreeting;
    }

    // The menus' lists: the level select (the cheat), the demos (the attract mode and the demo list), the movie select
    const std::vector<MenuRow>& LevelSelect() const { return mLevelSelect; }
    const std::vector<MenuRow>& Demos() const { return mDemos; }
    const std::vector<MenuRow>& MovieSelect() const { return mMovieSelect; }
    // The endings, in the order they are tried (empty: the game has none in its config)
    const std::vector<StoryEnding>& Endings() const { return mEndings; }
    // The first ending whose condition holds for the tally and the level's counts, null if none
    const StoryEnding* ChooseEnding(s32 rescued, s32 killed, s32 total, s32 good, s32 bad) const;
    // The ending of that name, null if none (an old save names its ending by the original game's tiers)
    const StoryEnding* FindEnding(const std::string& name) const;

    // How many rules the config has (a test reads it)
    std::size_t RuleCount() const { return mRules.size(); }

    // The movie of the main menu's backstory button (AE)
    const std::string& BackstoryMovie() const { return mBackstoryMovie; }

private:
    std::vector<StoryEnding> mEndings;
    std::vector<MenuRow> mLevelSelect;
    std::vector<MenuRow> mDemos;
    std::vector<MenuRow> mMovieSelect;
    std::string mBackstoryMovie;
    std::vector<StoryRule> mRules;
    EReliveLevelIds mMenuLevel = EReliveLevelIds::eMenu;
    EReliveLevelIds mCreditsLevel = EReliveLevelIds::eCredits;
    EReliveLevelIds mEntryGreeting = EReliveLevelIds::eNone;
};
