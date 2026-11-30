#include "GameConfigRows.hpp"
#include "GameConfigDocument.hpp"
#include <QRegularExpression>
#include <algorithm>

// The rule triggers, in the order the engine documents them
const std::vector<std::string>& GameConfigRows::TriggerKinds()
{
    static const std::vector<std::string> kinds = {"on_arrive", "while_going_to", "while_in", "on_camera", "on_door"};
    return kinds;
}


// A level name as a file has it: lower case letters, digits and _. Whether a level of that name exists is not asked here: a name nobody has declared is kept as typed (the panel shows it in red).
bool GameConfigRows::IsLevel(const QString& name)
{
    static const QRegularExpression valid("^[A-Za-z0-9_]+$");
    return valid.match(name).hasMatch();
}

bool GameConfigRows::ParseInt(const QString& text, int& out)
{
    bool ok = false;
    out = text.trimmed().toInt(&ok);
    return ok;
}

// "a, 12, b" -> a switch list (a number is a level switch, a name must be a declared global switch)
static bool ParseSwitches(const QString& text, const std::vector<std::string>& declared, nlohmann::json& out, std::string& error)
{
    out = nlohmann::json::array();
    for (const QString& part : text.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts))
    {
        int number = 0;
        if (GameConfigRows::ParseInt(part, number))
        {
            if (number < 2 || number > 255)
            {
                error = "A level switch is 2 to 255: " + part.toStdString();
                return false;
            }
            out.push_back(number);
            continue;
        }
        if (std::find(declared.begin(), declared.end(), part.toStdString()) == declared.end())
        {
            error = "No global switch is declared with the name " + part.toStdString() + " (add it in the Switches tab)";
            return false;
        }
        out.push_back(part.toStdString());
    }
    return true;
}

static QString SwitchesText(const nlohmann::json& j, const char* key)
{
    QStringList parts;
    if (j.contains(key) && j[key].is_array())
    {
        for (const auto& v : j[key])
        {
            parts << (v.is_string() ? QString::fromStdString(v.get<std::string>()) : QString::number(v.get<int>()));
        }
    }
    return parts.join(", ");
}

static QString Str(const nlohmann::json& j, const char* key)
{
    return j.contains(key) && j[key].is_string() ? QString::fromStdString(j[key].get<std::string>()) : QString();
}
static QString Num(const nlohmann::json& j, const char* key)
{
    return j.contains(key) && j[key].is_number_integer() ? QString::number(j[key].get<int>()) : QString();
}

// The effect of a rule as one line: "give shrykull 60; go necrum 3 10 REWARD.DDV 2287 800; door open"
static QString EffectText(const nlohmann::json& r)
{
    QStringList parts;
    if (r.contains("abilities") && r["abilities"].is_array())
    {
        for (const auto& a : r["abilities"])
        {
            QString p = "give " + Str(a, "name");
            if (a.contains("ring_frames"))
            {
                p += " " + Num(a, "ring_frames");
            }
            parts << p;
        }
    }
    if (r.contains("go") && r["go"].is_object())
    {
        const auto& g = r["go"];
        const QString movie = Str(g, "movie");
        parts << QString("go %1 %2 %3 %4 %5 %6").arg(Str(g, "level"), Num(g, "path"), Num(g, "camera"), movie.isEmpty() ? QString("-") : movie, Num(g, "x"), Num(g, "y"));
    }
    if (r.contains("door") && r["door"].is_string())
    {
        parts << "door " + Str(r, "door");
    }
    return parts.join("; ");
}

static bool ParseEffect(const QString& text, nlohmann::json& rule, std::string& error)
{
    for (const QString& raw : text.split(';', Qt::SkipEmptyParts))
    {
        const QStringList t = raw.simplified().split(' ', Qt::SkipEmptyParts);
        if (t.isEmpty())
        {
            continue;
        }
        if (t[0] == "give" && t.size() >= 2)
        {
            nlohmann::json a = {{"name", t[1].toStdString()}};
            int ring = 0;
            if (t.size() >= 3 && GameConfigRows::ParseInt(t[2], ring))
            {
                a["ring_frames"] = ring;
            }
            if (!rule.contains("abilities"))
            {
                rule["abilities"] = nlohmann::json::array();
            }
            rule["abilities"].push_back(a);
        }
        else if (t[0] == "go" && t.size() == 7)
        {
            int p = 0, c = 0, x = 0, y = 0;
            if (!GameConfigRows::IsLevel(t[1]) || !GameConfigRows::ParseInt(t[2], p) || !GameConfigRows::ParseInt(t[3], c) || !GameConfigRows::ParseInt(t[5], x) || !GameConfigRows::ParseInt(t[6], y))
            {
                error = "go needs: go <level> <path> <camera> <movie or -> <x> <y>";
                return false;
            }
            nlohmann::json g = {{"level", t[1].toStdString()}, {"path", p}, {"camera", c}, {"x", x}, {"y", y}};
            if (t[4] != "-")
            {
                g["movie"] = t[4].toStdString();
            }
            rule["go"] = g;
        }
        else if (t[0] == "door" && t.size() == 2 && (t[1] == "open" || t[1] == "closed"))
        {
            rule["door"] = t[1].toStdString();
        }
        else
        {
            error = "An effect is: give <ability> [frames]; go <level> <path> <camera> <movie or -> <x> <y>; door open|closed";
            return false;
        }
    }
    return true;
}

static const char* const kRuleColumns[] = {"Trigger", "Level", "From", "Path", "Camera", "Door id", "When", "Unless", "Sets", "Clears", "Effect"};


static std::string KindOf(const nlohmann::json& r)
{
    for (const std::string& k : GameConfigRows::TriggerKinds())
    {
        if (r.contains(k))
        {
            return k;
        }
    }
    return std::string();
}

std::vector<QString> GameConfigRows::RuleRowText(const nlohmann::json& r)
{
    const std::string kind = KindOf(r);
    const nlohmann::json t = kind.empty() ? nlohmann::json::object() : r[kind];
    return {QString::fromStdString(kind), Str(t, "level"), Str(t, "from"), Num(t, "path"), Num(t, "camera"), Num(t, "door_id"), SwitchesText(r, "when"), SwitchesText(r, "unless"), SwitchesText(r, "sets"), SwitchesText(r, "clears"), EffectText(r)};
}

bool GameConfigRows::RuleColumnUsed(const std::string& kind, int column)
{
    switch (column)
    {
        case kKind:
        case kLevel:
        case kWhen:
        case kUnless:
            return true;
        case kFrom:
            return kind == "on_arrive";
        case kPath:
        case kCamera:
            return kind == "on_camera";
        case kDoor:
            return kind == "on_door";
        case kSets:
        case kClears:
            return kind != "on_camera";
        case kEffect:
            return kind != "on_arrive"; // while_*: abilities; on_camera: go; on_door: the door's state
        default:
            return true;
    }
}

QString GameConfigRows::RuleSentence(const nlohmann::json& r)
{
    const std::string kind = KindOf(r);
    if (kind.empty())
    {
        return QStringLiteral("(no trigger)");
    }
    const nlohmann::json t = r[kind];
    const QString level = Str(t, "level");
    QString when;
    if (kind == "on_arrive")
    {
        when = QStringLiteral("Abe arrives in %1").arg(level) + (Str(t, "from").isEmpty() ? QString() : QStringLiteral(" from %1").arg(Str(t, "from")));
    }
    else if (kind == "while_going_to")
    {
        when = QStringLiteral("going to %1").arg(level);
    }
    else if (kind == "while_in")
    {
        when = QStringLiteral("in %1").arg(level);
    }
    else if (kind == "on_camera")
    {
        when = QStringLiteral("Abe uses a door in %1 path %2 camera %3").arg(level, Num(t, "path"), Num(t, "camera"));
    }
    else
    {
        when = QStringLiteral("door %1 of %2 is made").arg(Num(t, "door_id"), level);
    }
    const QString on = SwitchesText(r, "when");
    const QString off = SwitchesText(r, "unless");
    QString text = QStringLiteral("when ") + when;
    if (!on.isEmpty())
    {
        text += QStringLiteral(" and %1 set").arg(on);
    }
    if (!off.isEmpty())
    {
        text += QStringLiteral(" and %1 not set").arg(off);
    }
    QStringList then;
    if (kind != "on_camera")
    {
        if (!SwitchesText(r, "sets").isEmpty())
        {
            then << QStringLiteral("set %1").arg(SwitchesText(r, "sets"));
        }
        if (!SwitchesText(r, "clears").isEmpty())
        {
            then << QStringLiteral("clear %1").arg(SwitchesText(r, "clears"));
        }
    }
    if ((kind == "while_going_to" || kind == "while_in") && r.contains("abilities") && r["abilities"].is_array() && !r["abilities"].empty())
    {
        then << QStringLiteral("give %1").arg(EffectText(r));
    }
    if (kind == "on_camera" && r.contains("go") && r["go"].is_object())
    {
        const auto& g = r["go"];
        then << QStringLiteral("send Abe to %1 path %2 camera %3").arg(Str(g, "level"), Num(g, "path"), Num(g, "camera"));
    }
    if (kind == "on_door" && r.contains("door") && r["door"].is_string())
    {
        then << QStringLiteral("the door starts %1").arg(Str(r, "door"));
    }
    return text + QStringLiteral(", then ") + (then.isEmpty() ? QStringLiteral("nothing") : then.join(QStringLiteral(", ")));
}

// A row's texts back into the rule `base`; false and an error text if a cell is wrong
bool GameConfigRows::RuleFromRow(const std::vector<QString>& c, const nlohmann::json& base, const std::vector<std::string>& declared, nlohmann::json& out, std::string& error)
{
    out = base.is_object() ? base : nlohmann::json::object();
    for (const std::string& k : GameConfigRows::TriggerKinds())
    {
        out.erase(k);
    }
    for (const char* k : {"when", "unless", "sets", "clears", "abilities", "go", "door"})
    {
        out.erase(k);
    }
    const std::string kind = c[kKind].toStdString();
    if (std::find(GameConfigRows::TriggerKinds().begin(), GameConfigRows::TriggerKinds().end(), kind) == GameConfigRows::TriggerKinds().end())
    {
        error = "The trigger is one of on_arrive, while_going_to, while_in, on_camera, on_door";
        return false;
    }
    if (!GameConfigRows::IsLevel(c[kLevel]))
    {
        error = "Not a level name (lower case letters, digits and _): " + c[kLevel].toStdString();
        return false;
    }
    nlohmann::json t = {{"level", c[kLevel].toStdString()}};
    if (kind == "on_arrive" && !c[kFrom].isEmpty())
    {
        if (!GameConfigRows::IsLevel(c[kFrom]))
        {
            error = "Not a level: " + c[kFrom].toStdString();
            return false;
        }
        t["from"] = c[kFrom].toStdString();
    }
    if (kind == "on_camera")
    {
        int p = 0, cam = 0;
        if (!GameConfigRows::ParseInt(c[kPath], p) || !GameConfigRows::ParseInt(c[kCamera], cam))
        {
            error = "An on_camera rule needs a path and a camera";
            return false;
        }
        t["path"] = p;
        t["camera"] = cam;
    }
    if (kind == "on_door")
    {
        int d = 0;
        if (!GameConfigRows::ParseInt(c[kDoor], d))
        {
            error = "An on_door rule needs a door id";
            return false;
        }
        t["door_id"] = d;
    }
    out[kind] = t;
    const std::pair<RuleColumn, const char*> lists[] = {{kWhen, "when"}, {kUnless, "unless"}, {kSets, "sets"}, {kClears, "clears"}};
    for (const auto& [col, key] : lists)
    {
        nlohmann::json list;
        if (!ParseSwitches(c[col], declared, list, error))
        {
            return false;
        }
        if (!list.empty())
        {
            out[key] = list;
        }
    }
    return ParseEffect(c[kEffect], out, error);
}



const GameConfigRows::ListSpec& GameConfigRows::SpecOf(const std::string& name)
{
    static const ListSpec levelSelect = {"level_select", {{"Name", "name", ListColumn::Text}, {"Level", "level", ListColumn::Level}, {"Path", "path", ListColumn::Int}, {"Camera", "camera", ListColumn::Int}, {"Start scale", "start_scale", ListColumn::Int}, {"Abe x", "abe_x", ListColumn::Int}, {"Abe y", "abe_y", ListColumn::Int}}};
    static const ListSpec demos = {"demos", {{"Name", "name", ListColumn::Text}, {"Level", "level", ListColumn::Level}, {"Path", "path", ListColumn::Int}, {"Camera", "camera", ListColumn::Int}, {"Demo id", "demo_id", ListColumn::Int}}};
    static const ListSpec movies = {"movie_select", {{"Name", "name", ListColumn::Text}, {"Movie", "movie", ListColumn::Text}}};
    return name == "level_select" ? levelSelect : (name == "demos" ? demos : movies);
}

std::vector<QString> GameConfigRows::ListRowText(const std::string& name, const nlohmann::json& row)
{
    std::vector<QString> cells;
    for (const ListColumn& col : SpecOf(name).mColumns)
    {
        cells.push_back(col.mType == ListColumn::Int ? Num(row, col.mKey) : Str(row, col.mKey));
    }
    return cells;
}

bool GameConfigRows::ListRowFromText(const std::string& name, const std::vector<QString>& cells, const nlohmann::json& base, nlohmann::json& out, std::string& error)
{
    out = base.is_object() ? base : nlohmann::json::object();
    const ListSpec& spec = SpecOf(name);
    for (std::size_t c = 0; c < spec.mColumns.size(); ++c)
    {
        const ListColumn& col = spec.mColumns[c];
        if (cells[c].isEmpty() && !out.contains(col.mKey))
        {
            continue; // not in the file, not typed: stays out
        }
        if (col.mType == ListColumn::Int)
        {
            int v = 0;
            if (!GameConfigRows::ParseInt(cells[c], v))
            {
                error = std::string(col.mTitle) + " is a number";
                return false;
            }
            out[col.mKey] = v;
        }
        else if (col.mType == ListColumn::Level)
        {
            if (!GameConfigRows::IsLevel(cells[c]))
            {
                error = "Not a level: " + cells[c].toStdString();
                return false;
            }
            out[col.mKey] = cells[c].toStdString();
        }
        else
        {
            out[col.mKey] = cells[c].toStdString();
        }
    }
    return true;
}

// ---- Help texts ----------------------------------------------------------------------------------

QString GameConfigRows::RuleColumnTitle(int column)
{
    return QString::fromLatin1(kRuleColumns[column]);
}

QString GameConfigRows::EffectHelp()
{
    return QStringLiteral(
        "What the rule does besides setting and clearing switches, as text. Several effects are separated by ;\n"
        "  give <ability> [frames]        gives Abe an ability (healing, shrykull ...); frames is the length of the ring effect\n"
        "  go <level> <path> <camera> <movie or -> <x> <y>    sends Abe to that camera, playing the movie first (- for none), standing at x, y\n"
        "  door open | door closed        the door's start state (an on_door rule)\n"
        "Example: give healing 30; go necrum 3 10 REWARD.DDV 2287 800");
}

QString GameConfigRows::RuleColumnHelp(int column)
{
    switch (column)
    {
        case kKind:
            return QStringLiteral("When the rule applies: on_arrive (the screen change to the level), while_going_to (every update while the next level is the level), while_in (every update while the current level is the level), on_camera (Abe uses a door in the camera), on_door (a door of the level is made)");
        case kFrom:
            return QStringLiteral("on_arrive only: the level the player comes from (empty: any)");
        case kPath:
        case kCamera:
            return QStringLiteral("on_camera only: the camera whose door is used");
        case kDoor:
            return QStringLiteral("on_door only: the door's id");
        case kWhen:
            return QStringLiteral("Switches that must all be on (a global switch's name, or a level switch number 2 to 255), separated by commas");
        case kUnless:
            return QStringLiteral("Switches that must all be off");
        case kSets:
            return QStringLiteral("Switches the rule turns on");
        case kClears:
            return QStringLiteral("Switches the rule turns off");
        case kEffect:
            return EffectHelp();
        default:
            return QString();
    }
}

// ---- Endings ---------------------------------------------------------------------------------------

static const char* const kEndingColumns[] = {"Name", "Rescued at least", "Killed at least", "Level", "Path", "Camera", "Movies", "Free animations", "Abe invincible", "Infinite throwables", "Kill Abe", "Clear restart tally", "Restore tally", "Remove pause menu", "Stop gas", "Give throwable", "Clears"};
static const char* const kEndingFlags[] = {"abe_invincible", "infinite_throwables", "kill_abe", "clear_restart_tally", "restore_tally", "remove_pause_menu", "stop_gas", "give_throwable"};
enum EndingColumn { eName, eRescued, eKilled, eLevel, ePath, eCamera, eMovies, eFree, eFlags /* 8 flags follow */, eClears = eFlags + 8, eEndingColumnCount };

int GameConfigRows::EndingColumnCount()
{
    return eEndingColumnCount;
}

QString GameConfigRows::EndingColumnTitle(int column)
{
    return QString::fromLatin1(kEndingColumns[column]);
}

QString GameConfigRows::EndingColumnHelp(int column)
{
    switch (column)
    {
        case eName:
            return QStringLiteral("The ending's name (saves name the ending that was played)");
        case eRescued:
            return QStringLiteral("The ending needs at least this many Mudokons rescued: a number, total (every Mudokon of the level) or good (the level's good ending count). Empty: no condition");
        case eKilled:
            return QStringLiteral("The ending needs at least this many Mudokons killed: a number, or bad (the level's bad ending count). Empty: no condition");
        case eLevel:
        case ePath:
        case eCamera:
            return QStringLiteral("The first screen of the ending");
        case eMovies:
            return QStringLiteral("The movies of the first screen, in order, separated by commas");
        case eFree:
            return QStringLiteral("Free all animations before this screen");
        case eClears:
            return QStringLiteral("Switches turned off as the ending begins");
        default:
            return column >= eFlags && column < eClears ? QStringLiteral("yes or no; empty leaves it as it is (not in the file)") : QString();
    }
}

// The object that holds a screen's level, path, camera and movies: "go" when there is one, else the object itself
static const nlohmann::json& GoOf(const nlohmann::json& step)
{
    return step.contains("go") && step["go"].is_object() ? step["go"] : step;
}

static QString TriText(const nlohmann::json& j, const char* key)
{
    return j.contains(key) && j[key].is_boolean() ? (j[key].get<bool>() ? QStringLiteral("yes") : QStringLiteral("no")) : QString();
}

static QString MoviesText(const nlohmann::json& go)
{
    QStringList parts;
    if (go.contains("movies") && go["movies"].is_array())
    {
        for (const auto& m : go["movies"])
        {
            parts << QString::fromStdString(m.get<std::string>());
        }
    }
    return parts.join(", ");
}

static QString ConditionText(const nlohmann::json& ending, const char* key)
{
    if (!ending.contains("when") || !ending["when"].is_object() || !ending["when"].contains(key))
    {
        return QString();
    }
    const auto& v = ending["when"][key];
    return v.is_string() ? QString::fromStdString(v.get<std::string>()) : QString::number(v.get<int>());
}

static bool ParseTri(const QString& text, const char* key, nlohmann::json& out, std::string& error)
{
    if (text.isEmpty())
    {
        out.erase(key);
    }
    else if (text == "yes" || text == "no")
    {
        out[key] = text == "yes";
    }
    else
    {
        error = std::string(key) + " is yes, no or empty";
        return false;
    }
    return true;
}

// Writes level, path, camera and movies of a screen into the object that holds them
static bool WriteScreen(const QString& level, const QString& path, const QString& camera, const QString& movies, nlohmann::json& step, std::string& error)
{
    nlohmann::json& go = step.contains("go") && step["go"].is_object() ? step["go"] : step;
    if (level.isEmpty())
    {
        go.erase("level");
    }
    else if (GameConfigRows::IsLevel(level))
    {
        go["level"] = level.toStdString();
    }
    else
    {
        error = "Not a level: " + level.toStdString();
        return false;
    }
    for (const auto& [text, key] : {std::pair<QString, const char*>{path, "path"}, {camera, "camera"}})
    {
        int v = 0;
        if (text.isEmpty())
        {
            go.erase(key);
        }
        else if (GameConfigRows::ParseInt(text, v))
        {
            go[key] = v;
        }
        else
        {
            error = std::string(key) + " is a number";
            return false;
        }
    }
    nlohmann::json list = nlohmann::json::array();
    for (const QString& m : movies.split(QRegularExpression("\\s*,\\s*"), Qt::SkipEmptyParts))
    {
        list.push_back(m.trimmed().toStdString());
    }
    if (!list.empty() || (go.contains("movies") && go["movies"].is_array()))
    {
        go["movies"] = list; // an empty list that the file has stays an empty list
    }
    return true;
}

std::vector<QString> GameConfigRows::EndingRowText(const nlohmann::json& e)
{
    const nlohmann::json& go = GoOf(e);
    std::vector<QString> cells = {Str(e, "name"), ConditionText(e, "rescued_at_least"), ConditionText(e, "killed_at_least"), Str(go, "level"), Num(go, "path"), Num(go, "camera"), MoviesText(go), TriText(e, "free_all_anim")};
    for (const char* flag : kEndingFlags)
    {
        cells.push_back(TriText(e, flag));
    }
    cells.push_back(SwitchesText(e, "clears"));
    return cells;
}

bool GameConfigRows::EndingFromRow(const std::vector<QString>& c, const nlohmann::json& base, const std::vector<std::string>& declared, nlohmann::json& out, std::string& error)
{
    out = base.is_object() ? base : nlohmann::json::object();
    if (c[eName].isEmpty())
    {
        error = "An ending needs a name";
        return false;
    }
    out["name"] = c[eName].toStdString();
    // the condition: keys of "when" the editor has no cell for stay
    nlohmann::json when = out.contains("when") && out["when"].is_object() ? out["when"] : nlohmann::json::object();
    const auto condition = [&](const QString& text, const char* key, const char* word, bool allowTotalAndGood)
    {
        int v = 0;
        if (text.isEmpty())
        {
            when.erase(key);
        }
        else if (GameConfigRows::ParseInt(text, v))
        {
            when[key] = v;
        }
        else if (text == word || (allowTotalAndGood && (text == "total" || text == "good")))
        {
            when[key] = text.toStdString();
        }
        else
        {
            error = std::string(key) + " is a number" + (allowTotalAndGood ? ", total or good" : ", or bad");
            return false;
        }
        return true;
    };
    if (!condition(c[eRescued], "rescued_at_least", "total", true) || !condition(c[eKilled], "killed_at_least", "bad", false))
    {
        return false;
    }
    if (when.empty() && !(base.contains("when") && base["when"].is_object()))
    {
        out.erase("when");
    }
    else
    {
        out["when"] = when;
    }
    if (!WriteScreen(c[eLevel], c[ePath], c[eCamera], c[eMovies], out, error) || !ParseTri(c[eFree], "free_all_anim", out, error))
    {
        return false;
    }
    for (std::size_t i = 0; i < 8; ++i)
    {
        if (!ParseTri(c[eFlags + i], kEndingFlags[i], out, error))
        {
            return false;
        }
    }
    nlohmann::json clears;
    if (!ParseSwitches(c[eClears], declared, clears, error))
    {
        return false;
    }
    if (!clears.empty() || (base.contains("clears") && base["clears"].is_array()))
    {
        out["clears"] = clears;
    }
    return true;
}

int GameConfigRows::StepColumnCount()
{
    return 5;
}

QString GameConfigRows::StepColumnTitle(int column)
{
    static const char* const titles[] = {"Level", "Path", "Camera", "Movies", "Free animations"};
    return QString::fromLatin1(titles[column]);
}

std::vector<QString> GameConfigRows::StepRowText(const nlohmann::json& step)
{
    const nlohmann::json& go = GoOf(step);
    return {Str(go, "level"), Num(go, "path"), Num(go, "camera"), MoviesText(go), TriText(step, "free_all_anim")};
}

bool GameConfigRows::StepFromRow(const std::vector<QString>& c, const nlohmann::json& base, nlohmann::json& out, std::string& error)
{
    out = base.is_object() ? base : nlohmann::json::object();
    return WriteScreen(c[0], c[1], c[2], c[3], out, error) && ParseTri(c[4], "free_all_anim", out, error);
}

nlohmann::json GameConfigRows::NewEnding()
{
    return {{"name", "new ending"}, {"go", {{"level", GameConfigDocument::LevelNames().front()}, {"path", 1}, {"camera", 1}}}};
}

nlohmann::json GameConfigRows::NewStep()
{
    return {{"go", {{"level", GameConfigDocument::LevelNames().front()}, {"path", 1}, {"camera", 1}}}};
}

// ---- The game's start ----------------------------------------------------------------------------------

const std::vector<std::string>& GameConfigRows::StartKeys()
{
    static const std::vector<std::string> keys = {"start.mode", "start.level", "start.path", "start.camera", "start.x", "start.y", "start.scale", "start.at"};
    return keys;
}

static bool IsMenuOrCredits(const nlohmann::json& config, const std::string& level)
{
    const std::string menu = config.value("menu_level", std::string("menu"));
    const std::string credits = config.value("credits_level", std::string("credits"));
    return level == menu || level == credits;
}

QString GameConfigRows::StartKeyText(const nlohmann::json& config, const std::string& key)
{
    const nlohmann::json start = config.contains("start") && config["start"].is_object() ? config["start"] : nlohmann::json::object();
    if (key == "start.mode")
    {
        return start.contains("level") && start["level"].is_string() && !IsMenuOrCredits(config, start["level"].get<std::string>()) ? QStringLiteral("level") : QStringLiteral("menu");
    }
    if (key == "start.level")
    {
        return Str(start, "level");
    }
    if (key == "start.path" || key == "start.camera")
    {
        return Num(start, key == "start.path" ? "path" : "camera");
    }
    if (key == "start.x" || key == "start.y")
    {
        return Num(start, key == "start.x" ? "x" : "y");
    }
    if (key == "start.scale")
    {
        return start.value("scale", std::string()) == "half" ? QStringLiteral("half") : QStringLiteral("full");
    }
    if (key == "start.at")
    {
        const std::string at = start.value("at", std::string());
        return at == "continue_point" || at == "start" ? QString::fromStdString(at) : QStringLiteral("camera_default");
    }
    return QString();
}

bool GameConfigRows::SetStartKey(nlohmann::json& config, const std::string& key, const QString& text, const std::string& menuLevel, const std::string& firstLevel, std::string& error)
{
    if (!config.contains("start") || !config["start"].is_object())
    {
        config["start"] = nlohmann::json::object();
    }
    nlohmann::json& start = config["start"];
    const std::string value = text.trimmed().toStdString();
    if (key == "start.mode")
    {
        if (value == "menu")
        {
            // the menu's own screens begin the game: a position, a scale and an "at" mean nothing there
            start["level"] = menuLevel;
            for (const char* k : {"x", "y", "scale", "at"})
            {
                start.erase(k);
            }
        }
        else if (value == "level")
        {
            if (!start.contains("level") || !start["level"].is_string() || IsMenuOrCredits(config, start["level"].get<std::string>()))
            {
                start["level"] = firstLevel;
                // (the menu's camera numbers are not a level's: path and camera start from 1)
                start["path"] = 1;
                start["camera"] = 1;
            }
        }
        else
        {
            error = "The start is the menu or a level";
            return false;
        }
        return true;
    }
    if (key == "start.level")
    {
        if (!IsLevel(text.trimmed()))
        {
            error = "Not a level name (letters, digits and _): " + value;
            return false;
        }
        start["level"] = value;
        return true;
    }
    if (key == "start.path" || key == "start.camera" || key == "start.x" || key == "start.y")
    {
        const char* jsonKey = key == "start.path" ? "path" : key == "start.camera" ? "camera" : key == "start.x" ? "x" : "y";
        int v = 0;
        if (value.empty() && (key == "start.x" || key == "start.y"))
        {
            start.erase(jsonKey); // not set
            return true;
        }
        if (!ParseInt(text, v) || ((key == "start.path" || key == "start.camera") && v < 0))
        {
            error = std::string(jsonKey) + " is a number";
            return false;
        }
        start[jsonKey] = v;
        return true;
    }
    if (key == "start.scale")
    {
        if (value == "half")
        {
            start["scale"] = "half";
        }
        else if (value == "full" || value.empty())
        {
            if (start.contains("scale"))
            {
                start["scale"] = "full";
            }
        }
        else
        {
            error = "The scale is full or half";
            return false;
        }
        return true;
    }
    if (key == "start.at")
    {
        if (value == "continue_point" || value == "start")
        {
            start["at"] = value;
        }
        else if (value == "camera_default" || value.empty())
        {
            start.erase("at");
        }
        else
        {
            error = "At is the camera's default, its continue point or its start controller";
            return false;
        }
        return true;
    }
    error = "No such start key";
    return false;
}

QStringList GameConfigRows::StartWarnings(const nlohmann::json& config, const QStringList& levels, const StartFacts& facts)
{
    QStringList out;
    if (!config.contains("start") || !config["start"].is_object() || !config["start"].contains("level") || !config["start"]["level"].is_string())
    {
        return out; // no start: the game opens as it always did
    }
    const nlohmann::json& start = config["start"];
    const std::string level = start["level"].get<std::string>();
    const bool hasX = start.contains("x");
    const bool hasY = start.contains("y");
    const bool hasAt = start.contains("at") && (start["at"] == "continue_point" || start["at"] == "start");
    const bool hasScale = start.value("scale", std::string()) == "half";
    if (!levels.isEmpty() && !levels.contains(QString::fromStdString(level)))
    {
        out << QStringLiteral("No level of the game or of the mod has the name \"%1\": the game cannot open there.").arg(QString::fromStdString(level));
    }
    if (IsMenuOrCredits(config, level))
    {
        if (hasX || hasY || hasAt || hasScale)
        {
            out << QStringLiteral("The start is the menu or credits level: its screens begin the game themselves, so the position, scale and \"at\" are ignored.");
        }
        return out;
    }
    if (hasX != hasY)
    {
        out << QStringLiteral("x and y go together: with only one of them the position is ignored.");
    }
    if (facts.mKnown)
    {
        if (!facts.mHasCamera)
        {
            out << QStringLiteral("The level's path has no such camera: the game cannot open there.");
        }
        else if (start.value("at", std::string()) == "continue_point" && !facts.mHasContinuePoint)
        {
            out << QStringLiteral("The camera has no continue point: the camera's default position is used.");
        }
        else if (start.value("at", std::string()) == "start" && !facts.mHasStartController)
        {
            out << QStringLiteral("The camera has no start controller: the camera's default position is used.");
        }
    }
    if (hasX && hasY && hasAt)
    {
        out << QStringLiteral("Both a position (x, y) and \"at\" are given: the position is used and \"at\" is ignored.");
    }
    return out;
}
