#include "LinkTargets.hpp"
#include "Model.hpp"
#include "EditorCamera.hpp"
#include "ReflectedFields.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <cstdlib>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>

static std::string LevelOf(const ReflectedFields& f, const char* label)
{
    return f.Enum(label);
}

static int IntOf(const ReflectedFields& f, const char* label, int fallback = 0)
{
    const ReflectedInt* i = f.Int(label);
    return i ? i->Get() : fallback;
}

bool LinkTargets::HasExits(const std::string& tlv)
{
    return tlv == "door" || tlv == "teleporter" || tlv == "well_express" || tlv == "well_local" || tlv == "bird_portal" || tlv == "level_loader" || tlv == "path_transition" || tlv == "elum_path_trans" || tlv == "mudokon_path_trans";
}

std::vector<ExitTarget> LinkTargets::Of(MapObjectBase& object)
{
    std::vector<ExitTarget> out;
    const ReflectedFields f = ReflectedFields::Of(object);
    if (f.mTlv == "door")
    {
        ExitTarget t;
        t.mLevel = LevelOf(f, "Next Level");
        t.mPath = IntOf(f, "Next Path");
        t.mCamera = IntOf(f, "Next Camera");
        t.mArrivalTlv = "door";
        t.mArrivalIdLabel = "Door ID";
        t.mArrivalId = IntOf(f, "Target Door ID");
        t.mSourceField = "Next Level / Path / Camera, Target Door ID";
        out.push_back(t);
    }
    else if (f.mTlv == "teleporter")
    {
        ExitTarget t;
        t.mLevel = LevelOf(f, "Destination Level");
        t.mPath = IntOf(f, "Destination Path");
        t.mCamera = IntOf(f, "Destination Camera");
        t.mArrivalTlv = "teleporter";
        t.mArrivalIdLabel = "Teleporter Switch ID";
        t.mArrivalId = IntOf(f, "Other Teleporter Switch ID");
        t.mSourceField = "Destination Level / Path / Camera, Other Teleporter Switch ID";
        out.push_back(t);
    }
    else if (f.mTlv == "well_express")
    {
        for (const bool on : {true, false})
        {
            ExitTarget t;
            t.mLabel = on ? "enabled" : "disabled";
            const char* prefix = on ? "Enabled Well " : "Disabled Well ";
            t.mLevel = LevelOf(f, (std::string(prefix) + "Level").c_str());
            t.mPath = IntOf(f, (std::string(prefix) + "Path").c_str());
            t.mCamera = IntOf(f, (std::string(prefix) + "Camera").c_str());
            t.mArrivalTlv = "well";
            t.mArrivalIdLabel = "(AO) Other Well ID";
            t.mArrivalId = IntOf(f, (std::string(prefix) + "ID").c_str());
            t.mSourceField = std::string(prefix) + "Level / Path / Camera / ID";
            out.push_back(t);
        }
    }
    else if (f.mTlv == "well_local")
    {
        for (const bool on : {true, false})
        {
            ExitTarget t;
            t.mLabel = on ? "enabled" : "disabled";
            t.mHasPoint = true;
            t.mX = IntOf(f, on ? "Enabled XPos" : "(AO) Disabled XPos");
            t.mY = IntOf(f, on ? "Enabled YPos" : "(AO) Disabled YPos");
            t.mSourceField = on ? "Enabled XPos / YPos" : "(AO) Disabled XPos / YPos";
            out.push_back(t);
        }
    }
    else if (f.mTlv == "bird_portal")
    {
        ExitTarget t;
        t.mPath = IntOf(f, "BirdPortalExit Path");
        t.mCamera = IntOf(f, "BirdPortalExit Camera");
        t.mArrivalTlv = "bird_portal_exit";
        t.mSourceField = "BirdPortalExit Path / Camera (its level is not shown: the exit is in this level)";
        out.push_back(t);
    }
    else if (f.mTlv == "level_loader")
    {
        ExitTarget t;
        t.mLevel = LevelOf(f, "Destination Level");
        t.mPath = IntOf(f, "Destination Path");
        t.mCamera = IntOf(f, "Destination Camera");
        t.mSourceField = "Destination Level / Path / Camera";
        out.push_back(t);
    }
    else if (f.mTlv == "path_transition" || f.mTlv == "elum_path_trans" || f.mTlv == "mudokon_path_trans")
    {
        ExitTarget t;
        t.mLevel = LevelOf(f, "Next Level");
        t.mPath = IntOf(f, "Next Path");
        t.mCamera = IntOf(f, "Next Camera");
        t.mSourceField = "Next Level / Path / Camera";
        out.push_back(t);
    }
    return out;
}

std::string LinkTargets::Describe(const ExitTarget& t, const std::string& thisLevel, int thisPath)
{
    if (t.mHasPoint)
    {
        return std::string("-> (") + std::to_string(t.mX) + ", " + std::to_string(t.mY) + ")" + (t.mLabel.empty() ? "" : " " + t.mLabel);
    }
    std::string s = "-> ";
    const std::string level = t.mLevel.empty() ? thisLevel : t.mLevel;
    const int path = t.mPath < 0 ? thisPath : t.mPath;
    if (level != thisLevel)
    {
        s += level + " ";
    }
    s += "p" + std::to_string(path);
    if (t.mCamera >= 0)
    {
        s += " c" + std::to_string(t.mCamera);
    }
    if (t.mArrivalTlv == "door")
    {
        s += " door " + std::to_string(t.mArrivalId);
    }
    else if (t.mArrivalTlv == "teleporter")
    {
        s += " teleporter " + std::to_string(t.mArrivalId);
    }
    else if (t.mArrivalTlv == "well")
    {
        s += " well " + std::to_string(t.mArrivalId);
    }
    else if (t.mArrivalTlv == "bird_portal_exit")
    {
        s += " portal exit";
    }
    if (!t.mLabel.empty())
    {
        s += " (" + t.mLabel + ")";
    }
    return s;
}

TargetResolver::~TargetResolver() = default;

void TargetResolver::Forget()
{
    mLoaded.clear();
}

static bool Matches(const ExitTarget& target, MapObjectBase& object, std::string& tlv)
{
    const ReflectedFields f = ReflectedFields::Of(object);
    tlv = f.mTlv;
    if (target.mArrivalTlv == "well")
    {
        if (f.mTlv != "well_local" && f.mTlv != "well_express")
        {
            return false;
        }
    }
    else if (f.mTlv != target.mArrivalTlv)
    {
        return false;
    }
    if (target.mArrivalIdLabel.empty())
    {
        return true;
    }
    const ReflectedInt* id = f.Int(target.mArrivalIdLabel);
    return id && id->Get() == target.mArrivalId;
}

static ResolvedTarget Search(const Model& model, const ExitTarget& target, ResolvedTarget r)
{
    const EditorCamera* camera = nullptr;
    for (const auto& c : model.GetCameras())
    {
        if (!c->mName.empty() && std::atoi(c->mName.c_str()) == target.mCamera)
        {
            camera = c.get();
            break;
        }
    }
    if (!camera)
    {
        r.mResult = ResolvedTarget::Result::NoCamera;
        r.mMessage = "There is no camera " + std::to_string(target.mCamera) + " in that path";
        return r;
    }
    r.mCameraX = camera->mX;
    r.mCameraY = camera->mY;
    if (target.mArrivalTlv.empty())
    {
        r.mResult = ResolvedTarget::Result::Found;
        return r;
    }
    for (const auto& object : camera->mMapObjects)
    {
        std::string tlv;
        if (Matches(target, *object, tlv))
        {
            r.mResult = ResolvedTarget::Result::Found;
            r.mHasObject = true;
            r.mObjectTlv = tlv;
            r.mObjectX = object->XPos();
            r.mObjectY = object->YPos();
            return r;
        }
    }
    r.mResult = ResolvedTarget::Result::NoObject;
    r.mMessage = "Camera " + std::to_string(target.mCamera) + " has no " + target.mArrivalTlv + (target.mArrivalIdLabel.empty() ? std::string() : " with " + target.mArrivalIdLabel + " " + std::to_string(target.mArrivalId)) + ": the game would stop here";
    return r;
}

ResolvedTarget TargetResolver::Resolve(const ExitTarget& target, const Model& thisPath)
{
    ResolvedTarget r;
    if (target.mHasPoint)
    {
        r.mResult = ResolvedTarget::Result::Nothing;
        r.mSamePath = true;
        return r;
    }
    const std::string level = target.mLevel.empty() ? thisPath.LevelName() : target.mLevel;
    const int path = target.mPath < 0 ? thisPath.GetPathId() : target.mPath;
    if (target.mCamera < 0)
    {
        return r;
    }
    if (level == thisPath.LevelName() && path == thisPath.GetPathId())
    {
        r.mSamePath = true;
        return Search(thisPath, target, r);
    }
    bool fromMod = false;
    const std::string file = mFindFile ? mFindFile(level, path, fromMod) : std::string();
    if (file.empty())
    {
        r.mResult = ResolvedTarget::Result::NoPath;
        r.mMessage = "There is no path " + std::to_string(path) + " of level " + level + " (in the mod or the game data)";
        return r;
    }
    r.mFile = file;
    r.mFromMod = fromMod;
    const std::string key = file + "|" + std::to_string(QFileInfo(QString::fromStdString(file)).lastModified().toMSecsSinceEpoch());
    auto it = mLoaded.find(key);
    if (it == mLoaded.end())
    {
        auto model = std::make_shared<Model>();
        QFile f(QString::fromStdString(file));
        if (!f.open(QIODevice::ReadOnly))
        {
            r.mResult = ResolvedTarget::Result::NoPath;
            r.mMessage = "Could not read " + file;
            return r;
        }
        try
        {
            model->LoadJsonFromString(f.readAll().toStdString(), level);
        }
        catch (...)
        {
            r.mResult = ResolvedTarget::Result::NoPath;
            r.mMessage = "Could not load " + file;
            return r;
        }
        it = mLoaded.emplace(key, std::move(model)).first;
    }
    return Search(*it->second, target, r);
}
