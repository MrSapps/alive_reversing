#include "stdafx.h"
#include "StoryRules.hpp"
#include "LevelRegistry.hpp"
#include "SwitchStates.hpp"
#include "data_conversion/EnumSerialization.hpp"
#include "nlohmann/json.hpp"

static EReliveLevelIds LevelFromJson(const nlohmann::json& j, const char* key)
{
    if (!j.contains(key) || !j[key].is_string())
    {
        return EReliveLevelIds::eNone;
    }
    // A level of the game or of a mod (the registry has them from the data's folders); a typo is no level
    EReliveLevelIds level = EReliveLevelIds::eNone;
    LevelRegistry::Find(j[key].get<std::string>(), level);
    if (level == EReliveLevelIds::eNone)
    {
        LOG_ERROR("game_config.json: \"%s\" is not a level", j[key].get<std::string>().c_str());
    }
    return level;
}

// A switch of a rule: a string is a global switch's name, a number a level switch
static std::vector<u16> SwitchesFromJson(const nlohmann::json& rule, const char* key)
{
    std::vector<u16> out;
    if (!rule.contains(key) || !rule[key].is_array())
    {
        return out;
    }
    for (const auto& v : rule[key])
    {
        if (v.is_string())
        {
            const u16 id = SwitchStates_GlobalId(v.get<std::string>());
            if (id == SwitchStates::kNoSwitch)
            {
                LOG_WARNING("game_config.json: the global switch \"%s\" is not declared", v.get<std::string>().c_str());
            }
            out.push_back(id);
        }
        else if (v.is_number_integer())
        {
            out.push_back(static_cast<u16>(v.get<s32>()));
        }
    }
    return out;
}

static std::vector<MenuRow> MenuRowsFromJson(const nlohmann::json& j, const char* key)
{
    std::vector<MenuRow> rows;
    if (!j.contains(key) || !j[key].is_array())
    {
        return rows;
    }
    for (const auto& r : j[key])
    {
        MenuRow row;
        row.mName = r.value("name", std::string());
        row.mLevel = LevelFromJson(r, "level");
        row.mPath = r.value("path", 1);
        row.mCamera = r.value("camera", 1);
        row.mStartScale = r.value("start_scale", -1);
        row.mAbeX = r.value("abe_x", 0);
        row.mAbeY = r.value("abe_y", 0);
        row.mDemoId = r.value("demo_id", 0);
        row.mMovie = r.value("movie", std::string());
        rows.push_back(std::move(row));
    }
    return rows;
}

static StoryEnding::Step StepFromJson(const nlohmann::json& j)
{
    StoryEnding::Step step;
    const nlohmann::json& go = j.contains("go") ? j["go"] : j;
    step.mLevel = LevelFromJson(go, "level");
    step.mPath = go.value("path", 1);
    step.mCamera = go.value("camera", 1);
    if (go.contains("movies") && go["movies"].is_array())
    {
        for (const auto& m : go["movies"])
        {
            step.mMovies.push_back(m.get<std::string>());
        }
    }
    step.mFreeAnimations = j.value("free_all_anim", false);
    return step;
}

static std::vector<StoryEnding> EndingsFromJson(const nlohmann::json& j)
{
    std::vector<StoryEnding> endings;
    if (!j.contains("endings") || !j["endings"].is_array())
    {
        return endings;
    }
    for (const auto& e : j["endings"])
    {
        StoryEnding ending;
        ending.mName = e.value("name", std::string());
        if (e.contains("when") && e["when"].is_object())
        {
            const auto& w = e["when"];
            if (w.contains("rescued_at_least"))
            {
                if (w["rescued_at_least"].is_string())
                {
                    ending.mRescuedIsTotal = w["rescued_at_least"].get<std::string>() == "total";
                    ending.mRescuedIsGood = w["rescued_at_least"].get<std::string>() == "good";
                }
                else
                {
                    ending.mRescuedAtLeast = w["rescued_at_least"].get<s32>();
                }
            }
            if (w.contains("killed_at_least"))
            {
                if (w["killed_at_least"].is_string())
                {
                    ending.mKilledIsBad = w["killed_at_least"].get<std::string>() == "bad";
                }
                else
                {
                    ending.mKilledAtLeast = w["killed_at_least"].get<s32>();
                }
            }
        }
        ending.mGo = StepFromJson(e);
        if (e.contains("then") && e["then"].is_array())
        {
            for (const auto& t : e["then"])
            {
                ending.mThen.push_back(StepFromJson(t));
            }
        }
        if (e.contains("abe_invincible"))
        {
            ending.mAbeInvincible = e["abe_invincible"].get<bool>() ? 1 : 0;
        }
        if (e.contains("infinite_throwables"))
        {
            ending.mInfiniteThrowables = e["infinite_throwables"].get<bool>() ? 1 : 0;
        }
        ending.mKillAbe = e.value("kill_abe", false);
        ending.mClearRestartTally = e.value("clear_restart_tally", false);
        ending.mRestoreTally = e.value("restore_tally", false);
        ending.mRemovePauseMenu = e.value("remove_pause_menu", false);
        ending.mStopGas = e.value("stop_gas", false);
        ending.mGiveThrowable = e.value("give_throwable", false);
        ending.mClears = SwitchesFromJson(e, "clears");
        endings.push_back(std::move(ending));
    }
    return endings;
}

std::shared_ptr<StoryConfig> StoryConfig::Parse(const std::string& jsonText)
{
    auto config = std::make_shared<StoryConfig>();
    const nlohmann::json j = nlohmann::json::parse(jsonText, nullptr, false);
    if (j.is_discarded())
    {
        return config;
    }
    if (j.contains("menu_level"))
    {
        config->mMenuLevel = LevelFromJson(j, "menu_level");
    }
    if (j.contains("credits_level"))
    {
        config->mCreditsLevel = LevelFromJson(j, "credits_level");
    }
    if (j.contains("entry_greeting") && j["entry_greeting"].is_object())
    {
        config->mEntryGreeting = LevelFromJson(j["entry_greeting"], "level");
    }
    config->mEndings = EndingsFromJson(j);
    config->mLevelSelect = MenuRowsFromJson(j, "level_select");
    config->mDemos = MenuRowsFromJson(j, "demos");
    config->mMovieSelect = MenuRowsFromJson(j, "movie_select");
    config->mBackstoryMovie = j.value("backstory_movie", std::string());
    if (!j.contains("rules") || !j["rules"].is_array())
    {
        return config;
    }
    for (const auto& r : j["rules"])
    {
        StoryRule rule;
        if (r.contains("on_arrive"))
        {
            rule.mKind = StoryRule::Kind::eOnArrive;
            rule.mLevel = LevelFromJson(r["on_arrive"], "level");
            rule.mFrom = LevelFromJson(r["on_arrive"], "from");
        }
        else if (r.contains("while_going_to"))
        {
            rule.mKind = StoryRule::Kind::eWhileGoingTo;
            rule.mLevel = LevelFromJson(r["while_going_to"], "level");
        }
        else if (r.contains("while_in"))
        {
            rule.mKind = StoryRule::Kind::eWhileIn;
            rule.mLevel = LevelFromJson(r["while_in"], "level");
        }
        else if (r.contains("on_camera"))
        {
            rule.mKind = StoryRule::Kind::eOnCamera;
            rule.mLevel = LevelFromJson(r["on_camera"], "level");
            rule.mPath = r["on_camera"].value("path", -1);
            rule.mCamera = r["on_camera"].value("camera", -1);
        }
        else if (r.contains("on_door"))
        {
            rule.mKind = StoryRule::Kind::eOnDoor;
            rule.mLevel = LevelFromJson(r["on_door"], "level");
            rule.mDoorId = r["on_door"].value("door_id", -1);
        }
        else
        {
            LOG_ERROR("A rule of game_config.json has no trigger: ignored");
            continue;
        }
        if (rule.mLevel == EReliveLevelIds::eNone)
        {
            continue;
        }
        rule.mWhen = SwitchesFromJson(r, "when");
        rule.mUnless = SwitchesFromJson(r, "unless");
        rule.mSets = SwitchesFromJson(r, "sets");
        rule.mClears = SwitchesFromJson(r, "clears");
        if (r.contains("abilities") && r["abilities"].is_array())
        {
            for (const auto& a : r["abilities"])
            {
                StoryRule::Ability ability;
                ability.mName = a.value("name", std::string());
                ability.mRingFrames = a.value("ring_frames", 0);
                rule.mAbilities.push_back(ability);
            }
        }
        if (r.contains("go"))
        {
            rule.mHasGo = true;
            rule.mGo.mLevel = LevelFromJson(r["go"], "level");
            rule.mGo.mPath = r["go"].value("path", 0);
            rule.mGo.mCamera = r["go"].value("camera", 0);
            rule.mGo.mMovie = r["go"].value("movie", std::string());
            rule.mGo.mX = r["go"].value("x", 0);
            rule.mGo.mY = r["go"].value("y", 0);
        }
        if (r.contains("door"))
        {
            rule.mDoorState = r["door"].get<std::string>() == "closed" ? 2 : 1;
        }
        config->mRules.push_back(std::move(rule));
    }
    return config;
}

bool StoryConfig::Holds(const StoryRule& rule)
{
    for (u16 id : rule.mWhen)
    {
        if (!SwitchStates_Get(id))
        {
            return false;
        }
    }
    for (u16 id : rule.mUnless)
    {
        if (SwitchStates_Get(id))
        {
            return false;
        }
    }
    return true;
}

static void Apply(const StoryRule& rule)
{
    for (u16 id : rule.mSets)
    {
        SwitchStates_Set(id, 1);
    }
    for (u16 id : rule.mClears)
    {
        SwitchStates_Set(id, 0);
    }
}

void StoryConfig::OnArrive(EReliveLevelIds from, EReliveLevelIds to) const
{
    for (const StoryRule& rule : mRules)
    {
        if (rule.mKind == StoryRule::Kind::eOnArrive && rule.mLevel == to && (rule.mFrom == EReliveLevelIds::eNone || rule.mFrom == from) && Holds(rule))
        {
            Apply(rule);
        }
    }
}

std::vector<StoryRule::Ability> StoryConfig::While(StoryRule::Kind kind, EReliveLevelIds level) const
{
    std::vector<StoryRule::Ability> abilities;
    for (const StoryRule& rule : mRules)
    {
        if (rule.mKind == kind && rule.mLevel == level && Holds(rule))
        {
            Apply(rule);
            abilities.insert(abilities.end(), rule.mAbilities.begin(), rule.mAbilities.end());
        }
    }
    return abilities;
}

const StoryRule* StoryConfig::OnCamera(EReliveLevelIds level, s32 path, s32 camera) const
{
    for (const StoryRule& rule : mRules)
    {
        if (rule.mKind == StoryRule::Kind::eOnCamera && rule.mLevel == level && rule.mPath == path && rule.mCamera == camera && Holds(rule))
        {
            return &rule;
        }
    }
    return nullptr;
}

s32 StoryConfig::OnDoor(EReliveLevelIds level, s32 doorId) const
{
    s32 state = 0;
    for (const StoryRule& rule : mRules)
    {
        if (rule.mKind == StoryRule::Kind::eOnDoor && rule.mLevel == level && rule.mDoorId == doorId && Holds(rule))
        {
            Apply(rule);
            if (rule.mDoorState)
            {
                state = rule.mDoorState;
            }
        }
    }
    return state;
}

bool StoryConfig::ParseStart(const std::string& jsonText, EReliveLevelIds& level, s32& path, s32& camera)
{
    StartSpec spec;
    if (!ParseStartSpec(jsonText, spec))
    {
        return false;
    }
    level = spec.mLevel;
    path = spec.mPath;
    camera = spec.mCamera;
    return true;
}

bool StoryConfig::ParseStartSpec(const std::string& jsonText, StartSpec& spec)
{
    const nlohmann::json j = nlohmann::json::parse(jsonText, nullptr, false);
    if (j.is_discarded() || !j.contains("start") || !j["start"].is_object())
    {
        return false;
    }
    const nlohmann::json& start = j["start"];
    const EReliveLevelIds level = LevelFromJson(start, "level");
    if (level == EReliveLevelIds::eNone)
    {
        return false;
    }
    spec = StartSpec();
    spec.mLevel = level;
    spec.mPath = start.value("path", 1);
    spec.mCamera = start.value("camera", 1);
    spec.mHasPosition = start.contains("x") && start.contains("y") && start["x"].is_number() && start["y"].is_number();
    if (spec.mHasPosition)
    {
        spec.mX = start["x"].get<s32>();
        spec.mY = start["y"].get<s32>();
    }
    spec.mHalf = start.value("scale", std::string("full")) == "half";
    const std::string at = start.value("at", std::string());
    spec.mAt = at == "continue_point" ? StartSpec::At::eContinuePoint : at == "start" ? StartSpec::At::eStart : StartSpec::At::eCameraDefault;
    return true;
}

const StoryEnding* StoryConfig::ChooseEnding(s32 rescued, s32 killed, s32 total, s32 good, s32 bad) const
{
    for (const StoryEnding& e : mEndings)
    {
        const s32 rescuedNeeded = e.mRescuedIsTotal ? total : e.mRescuedIsGood ? good : e.mRescuedAtLeast;
        const s32 killedNeeded = e.mKilledIsBad ? bad : e.mKilledAtLeast;
        if ((rescuedNeeded < 0 || rescued >= rescuedNeeded) && (killedNeeded < 0 || killed >= killedNeeded))
        {
            return &e;
        }
    }
    return nullptr;
}

const StoryEnding* StoryConfig::FindEnding(const std::string& name) const
{
    for (const StoryEnding& e : mEndings)
    {
        if (e.mName == name)
        {
            return &e;
        }
    }
    return nullptr;
}
