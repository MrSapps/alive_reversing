#include "Model.hpp"
#include "../../relive_lib/data_conversion/PathPlacement.hpp"
#include "../../relive_lib/data_conversion/PathJsonVersion.hpp"
#include <algorithm>
#include <optional>
#include "../../relive_lib/data_conversion/relive_tlvs_serialization.hpp"
#include "../../relive_lib/data_conversion/EnumSerialization.hpp"
#include <QFile>

Model::ModelException::~ModelException()
{

}

Model::ModelException::ModelException(const std::string& what)
    : mWhat(what)
{

}

Model::ObjectPropertyTypeNotFoundException::ObjectPropertyTypeNotFoundException(const std::string& structureName, const std::string& typeName)
    : ModelException(structureName + ":" + typeName)
    , mStructName(structureName)
    , mTypeName(typeName)
{

}

Model::JsonKeyNotFoundException::JsonKeyNotFoundException(const std::string& key)
    : ModelException(key)
    , mKey(key)
{

}

static std::optional<std::string> LoadFileToString(const std::string& fileName)
{
    QFile file(QString::fromStdString(fileName));
    if (!file.open(QIODevice::ReadOnly))
    {
        return {};
    }
    const QByteArray bytes = file.readAll();
    return std::string(bytes.constData(), static_cast<size_t>(bytes.size()));
}

static nlohmann::json ReadArray(nlohmann::json& o, const std::string& key)
{
    if (!o.contains(key) || !o.at(key).is_array())
    {
        throw Model::JsonKeyNotFoundException(key);
    }
    return o.at(key);
}

static nlohmann::json ReadObject(nlohmann::json& o, const std::string& key)
{
    if (!o.contains(key) || !o.at(key).is_object())
    {
        throw Model::JsonKeyNotFoundException(key);
    }
    return o.at(key);
}

static int ReadNumber(nlohmann::json& o, const std::string& key)
{
    if (!o.contains(key) || !o.at(key).is_number())
    {
        throw Model::JsonKeyNotFoundException(key);
    }
    return o.at(key).get<s32>();
}

static std::string ReadString(nlohmann::json& o, const std::string& key)
{
    if (!o.contains(key) || !o.at(key).is_string())
    {
        throw Model::JsonKeyNotFoundException(key);
    }
    return o.at(key);   
}

EditorCamera* Model::GetContainingCamera(MapObjectBase* pMapObject)
{
    EditorCamera* pContainingCamera = nullptr;
    for (auto& camera : mCameras)
    {
        for (auto& mapObj : camera->mMapObjects)
        {
            if (mapObj.get() == pMapObject)
            {
                pContainingCamera = camera.get();
                break;
            }
        }
    }
    return pContainingCamera;
}

void Model::LoadJsonFromString(const std::string& json, const std::string& levelName)
{
    // TODO: Handle exception on bad data
    nlohmann::json root = nlohmann::json::parse(json);
    if (!levelName.empty())
    {
        mLevelName = levelName;
    }

    // A path from before the placement was in the json: every floor-standing thing is placed once (the rules the old constructors had), and the
    // path is then of the current version. It is shown as modified (UpgradedOnLoad) since the file does not have it yet.
    mUpgradedOnLoad = false;
    {
        nlohmann::json upgraded = root;
        try
        {
            if (PathPlacement::UpgradeToCurrent(upgraded, nullptr, levelName))
            {
                root = std::move(upgraded);
                mUpgradedOnLoad = true;
            }
        }
        catch (const std::exception&)
        {
            // Not a path the placement understands: it opens as it is
        }
    }

    const std::string game =  ReadString(root, "game");
    mGame = game == "AO" ? GameType::eAo : GameType::eAe;
    mPathVersion = ReadNumber(root, "path_version");

    nlohmann::json map = ReadObject(root, "map");
    mPathId = ReadNumber(map, "path_id");
    mSoundInfo = ReadObject(map, "sound_info").dump();
    mProperties = PathProperties();
    mColourInfoValid = false;
    mProperties.mEditorData = root.contains("editor") && root["editor"].is_object() ? root["editor"].dump() : std::string();
    mProperties.mThrowable = map.contains("throwable") && map["throwable"].is_string() ? map["throwable"].get<std::string>() : std::string("none");
    mProperties.mGridWidth = map.contains("grid_width") ? ReadNumber(map, "grid_width") : 0;
    mProperties.mGridHeight = map.contains("grid_height") ? ReadNumber(map, "grid_height") : 0;
    {
        nlohmann::json kept = nlohmann::json::object();
        // An ender path's own level values (reverb, background_music, mudokons) and the keys the engine reads that the editor has no property for (sound environment, world rules, the story's switches): kept as they are
        for (const char* key : {"reverb", "background_music", "mudokons", "sound_environment", "world_rules", "story_switches", "kills_elum"})
        {
            if (map.contains(key))
            {
                kept[key] = map.at(key);
            }
        }
        mEngineMapKeys = kept.dump();
        // The path's own colour tables (an ender path of AE): edited as the path's colours, which replace the level's for this path
        mProperties.mHasOwnTints = map.contains("tints");
        mProperties.mHasOwnPalettes = map.contains("palettes");
        if (mProperties.mHasOwnTints || mProperties.mHasOwnPalettes)
        {
            mProperties.mOwnColours = ColourTables::FromJson(map);
        }
        // ... and shown and edited as the path's properties
        if (map.contains("reverb") && map["reverb"].is_number_integer())
        {
            mProperties.mHasOwnReverb = true;
            mProperties.mOwnReverb = map["reverb"].get<s32>();
        }
        if (map.contains("background_music") && map["background_music"].is_number_integer())
        {
            mProperties.mHasOwnMusic = true;
            mProperties.mOwnBackgroundMusic = map["background_music"].get<s32>();
        }
        if (map.contains("mudokons") && map["mudokons"].is_object())
        {
            const nlohmann::json& muds = map["mudokons"];
            mProperties.mHasOwnMuds = true;
            mProperties.mOwnMudsTotal = muds.value("total", 0);
            mProperties.mOwnMudsGoodEnding = muds.value("good_ending", 0);
            mProperties.mOwnMudsBadEnding = muds.value("bad_ending", 0);
            mProperties.mOwnMudsInLevel = muds.value("in_level", 0);
        }
    }

    nlohmann::json cameras = ReadArray(map, "cameras");

    for (size_t i = 0; i < cameras.size(); i++)
    {
        nlohmann::json camera = cameras.at(static_cast<unsigned int>(i));

        auto tmpCamera = std::make_unique<EditorCamera>();
        tmpCamera->mId = ReadNumber(camera, "id");
        tmpCamera->mName = ReadString(camera, "name");
        tmpCamera->mX = ReadNumber(camera, "x");
        tmpCamera->mY = ReadNumber(camera, "y");
        // The area the camera is in (both keys, or neither)
        if (camera.contains("zulag_number") && camera.contains("muds_in_area"))
        {
            tmpCamera->mHasArea = true;
            tmpCamera->mZulagNumber = ReadNumber(camera, "zulag_number");
            tmpCamera->mMudsInArea = ReadNumber(camera, "muds_in_area");
        }

        if (camera.contains("map_objects") && camera["map_objects"].is_array())
        {
            nlohmann::json mapObjects = ReadArray(camera, "map_objects");

            for (const auto& mapObject : mapObjects)
            {
                const ReliveTypes objType = mapObject.at("tlv_type").template get<ReliveTypes>();
                auto it = MapObjectBase::GetEditorFactoryRegistry().find(objType);
                if (it != std::end(MapObjectBase::GetEditorFactoryRegistry()))
                {
                    tmpCamera->mMapObjects.emplace_back(it->second.mDeserializeFunc(mapObject));
                }
            }
        }
        mCameras.push_back(std::move(tmpCamera));
    }

    nlohmann::json collisionsArray = ReadArray(map, "collisions");
    for (size_t i = 0; i < collisionsArray.size(); i++)
    {
        nlohmann::json collision = collisionsArray.at(static_cast<u32>(i));
        auto tmpCollision = std::make_unique<CollisionObject>(static_cast<s32>(i));
        collision.get_to(tmpCollision->mLine);
        mCollisions.push_back(std::move(tmpCollision));
    }

    // Prefer the explicitly saved grid size (see ToJson) - falling back to re-deriving it from
    // the loaded cameras only for older save files written before "x_size"/"y_size" existed, so
    // those still open at whatever size their surviving cameras implied rather than failing to
    // load at all.
    if (map.contains("x_size") && map.contains("y_size") && map.at("x_size").is_number() && map.at("y_size").is_number())
    {
        mXSize = ReadNumber(map, "x_size");
        mYSize = ReadNumber(map, "y_size");
    }
    else
    {
        CalculateMapSize();
    }
    CreateEmptyCameras();
    // Nothing is clamped or resized here: a path the game accepts is opened and saved as it is. A rectangle under kMinObjectSize across, a line that runs past the
    // map's edge or a line length the file has are all valid for the game (it reads them), and changing them would change the game. The rules (minimum size,
    // inside the map, the length worked out from the endpoints) apply to what the user edits: an object or line they add, move or resize.
}

void Model::LoadJsonFromFile(const std::string& jsonFile)
{
    std::optional<std::string> jsonString = LoadFileToString(jsonFile);
    if (!jsonString)
    {
        throw IOReadException(jsonFile);
    }

    // .../levels/<level>/<path id>/path.json: the level is the folder two up from the file (what the game's per level animations go by)
    std::string levelName;
    std::string normalized = jsonFile;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    const size_t levels = normalized.rfind("/levels/");
    if (levels != std::string::npos)
    {
        const size_t start = levels + 8;
        const size_t end = normalized.find('/', start);
        if (end != std::string::npos)
        {
            levelName = normalized.substr(start, end - start);
        }
    }

    LoadJsonFromString(*jsonString, levelName);
    mLevelName = levelName;
}

void Model::CreateAsNewPath(s32 newPathId, GameType game, u32 xSize, u32 ySize)
{
    if (!IsValidPathId(newPathId))
    {
        throw ModelException("A path id is from 1 to 99");
    }
    // Reset everything to a blank xSize*ySize map of empty cameras (defaults to 4x4 - see the
    // header default - rather than the 1x1 this used to hardcode, so a brand new path starts
    // with room to actually lay a level out instead of immediately needing an "Edit map size").
    mCameras.clear();
    mCollisions.clear();

    mGame = game;
    mPathId = newPathId;
    mPathVersion = kPathJsonVersion;
    mSoundInfo = "{}";
    mProperties = PathProperties();
    mEngineMapKeys = "{}";

    mXSize = xSize;
    mYSize = ySize;

    CreateEmptyCameras();
}

std::string Model::ToJson() const
{
    nlohmann::json root = nlohmann::json::object();

    root["game"] = mGame == GameType::eAo ? "AO" : "AE";
    root["path_version"] = mPathVersion;

    if (!mProperties.mEditorData.empty())
    {
        root["editor"] = nlohmann::json::parse(mProperties.mEditorData);
    }

    nlohmann::json map = nlohmann::json::object();
    map["path_id"] = mPathId;
    map["sound_info"] = nlohmann::json::parse(mSoundInfo);
    map["throwable"] = mProperties.mThrowable;
    if (mProperties.mGridWidth > 0)
    {
        map["grid_width"] = mProperties.mGridWidth;
    }
    if (mProperties.mGridHeight > 0)
    {
        map["grid_height"] = mProperties.mGridHeight;
    }
    const nlohmann::json engineMapKeys = nlohmann::json::parse(mEngineMapKeys);
    for (const auto& item : engineMapKeys.items())
    {
        map[item.key()] = item.value();
    }
    if (mProperties.mHasOwnTints || mProperties.mHasOwnPalettes)
    {
        nlohmann::json colours = nlohmann::json::object();
        if (mProperties.mHasOwnTints)
        {
            colours["tints"] = nlohmann::json::object();
        }
        if (mProperties.mHasOwnPalettes)
        {
            colours["palettes"] = nlohmann::json::object();
        }
        mProperties.mOwnColours.WriteTo(colours);
        for (const char* key : {"tints", "palettes"})
        {
            if (colours.contains(key))
            {
                map[key] = colours[key];
            }
        }
    }
    // The values the panel edits go over the kept ones (a key is only written where the file had it)
    if (mProperties.mHasOwnReverb)
    {
        map["reverb"] = mProperties.mOwnReverb;
    }
    if (mProperties.mHasOwnMusic)
    {
        map["background_music"] = mProperties.mOwnBackgroundMusic;
    }
    if (mProperties.mHasOwnMuds)
    {
        nlohmann::json muds = map.contains("mudokons") && map["mudokons"].is_object() ? map["mudokons"] : nlohmann::json::object();
        for (const auto& [key, value] : {std::pair<const char*, s32>{"total", mProperties.mOwnMudsTotal}, {"good_ending", mProperties.mOwnMudsGoodEnding}, {"bad_ending", mProperties.mOwnMudsBadEnding}, {"in_level", mProperties.mOwnMudsInLevel}})
        {
            if (muds.contains(key) || value != 0)
            {
                muds[key] = value;
            }
        }
        map["mudokons"] = muds;
    }
    // The grid's own dimensions weren't persisted at all until now - LoadJsonFromString instead
    // re-derived them from the highest x/y among the cameras that actually got saved below
    // (CalculateMapSize). That happened to round-trip a still-all-empty 1x1 path only by luck
    // (0 cameras saved -> derived size 0,0 -> clamped up to 1x1, coincidentally right), but
    // silently shrank any bigger grid with an untouched cell past the last saved camera (e.g. a
    // freshly created path at the new 4x4 default, or any map whose far edge was never used) back
    // down to whatever smaller area its saved cameras still spanned. Save the real size
    // explicitly instead of trying to reconstruct it after the fact.
    map["x_size"] = mXSize;
    map["y_size"] = mYSize;

    /*
    map << "path_bnd" << mMapInfo.mPathBnd;
    map << "path_id" << mMapInfo.mPathId;
    map << "x_grid_size" << mMapInfo.mXGridSize;
    map << "x_size" << mMapInfo.mXSize;
    map << "y_grid_size" << mMapInfo.mYGridSize;
    map << "y_size" << mMapInfo.mYSize;

    map << "abe_start_xpos" << mMapInfo.mAbeStartXPos;
    map << "abe_start_ypos" << mMapInfo.mAbeStartYPos;

    map << "num_muds_in_path" << mMapInfo.mNumMudsInPath;
    map << "total_muds" << mMapInfo.mTotalMuds;
    map << "num_muds_for_bad_ending" << mMapInfo.mBadEndingMuds;
    map << "num_muds_for_good_ending" << mMapInfo.mGoodEndingMuds;

    jsonxx::Array LCDScreenMessages;
    for (const auto& msg : mMapInfo.mLCDScreenMessages)
    {
        LCDScreenMessages << msg;
    }
    map << "lcdscreen_messages" << LCDScreenMessages;

    jsonxx::Array hintFlyMessages;
    for (const auto& msg : mMapInfo.mHintFlyMessages)
    {
        hintFlyMessages << msg;
    }
    map << "hintfly_messages" << hintFlyMessages;
    */

    nlohmann::json cameras = nlohmann::json::array();
    for (auto& camera : mCameras)
    {

        // mId == 0 is not a reliable "no camera here" sentinel: it's also the valid id of a
        // real, freshly-created first camera in a path whose path id is 0, so that condition
        // silently dropped it (and any other still-empty-of-objects camera with id 0) from the
        // saved JSON. mName is only ever set once a camera is actually created (SetCamera when a camera gets its image)
        // - CameraGraphicsItem::Load uses the same mName.empty() check to mean "no camera here".
        //
        // But mName.empty() alone isn't a reliable "nothing to save here" check either: a map
        // object can be added to a camera grid cell before it's ever given an image (AddObjectDialog
        // pushes straight onto EditorCamera::mMapObjects with no such requirement), so a camera
        // with map objects but still no name used to get silently dropped too, along with every
        // object placed in it. Keep it whenever it has a name *or* actual content to save.
        if (!camera->mName.empty() || !camera->mMapObjects.empty() || camera->mHasArea)
        {
            nlohmann::json mapObjects = nlohmann::json::array();
            for (auto& mapObject : camera->mMapObjects)
            {
                mapObjects.push_back(mapObject->SerializeObject());
            }

            nlohmann::json camObj{
                {"name", camera->mName},
                {"id", camera->mId},
                {"x", camera->mX},
                {"y", camera->mY},
                {"map_objects", mapObjects}};
            if (camera->mHasArea)
            {
                camObj["zulag_number"] = camera->mZulagNumber;
                camObj["muds_in_area"] = camera->mMudsInArea;
            }

            cameras.push_back(camObj);
        }
    }

    nlohmann::json collisionsArray = nlohmann::json::array();
    for (auto& collision : mCollisions)
    {
        // The model links lines by id (CollisionObject::mId), the saved data by index in this
        // list: ids stop matching indices as soon as a line has been deleted.
        PathLine line = collision->mLine;
        line.mNext = static_cast<s16>(IndexOfCollisionId(line.mNext));
        line.mPrevious = static_cast<s16>(IndexOfCollisionId(line.mPrevious));
        nlohmann::json collisionObj = nlohmann::json::object();
        to_json(collisionObj, line);
        collisionsArray.push_back(collisionObj);
    }

    map["collisions"] = collisionsArray;
    map["cameras"] = cameras;

    root["map"] = map;

    return root.dump(4);
}

void Model::CreateEmptyCameras()
{
    // Make sure every cell in the "map" has a camera object
    for (u32 x = 0; x < XSize(); x++)
    {
        for (u32 y = 0; y < YSize(); y++)
        {
            if (!CameraAt(x, y))
            {
                auto cam = std::make_unique<EditorCamera>();
                cam->mX = x;
                cam->mY = y;
                mCameras.emplace_back(std::move(cam));
            }
        }
    }
}

void Model::CalculateMapSize()
{
    mXSize = 0;
    mYSize = 0;

    for (const auto& cam : mCameras)
    {
        if (cam->mX > static_cast<s32>(mXSize))
        {
            mXSize = cam->mX;
        }

        if (cam->mY > static_cast<s32>(mYSize))
        {
            mYSize = cam->mY;
        }
    }

    mXSize++;
    mYSize++;
}


const LevelInfo& Model::ColourInfo() const
{
    if (!mColourInfoValid)
    {
        mColourInfo = mLevelFacts.mColours.ToInfo();
        // An ender path's own tables replace the level's (each key on its own, as LevelColours::Read does)
        if (mProperties.mHasOwnTints)
        {
            mColourInfo.mTints = mProperties.mOwnColours.mTints;
        }
        if (mProperties.mHasOwnPalettes)
        {
            mColourInfo.mPalettes = mProperties.mOwnColours.mPalettes;
        }
        mColourInfoValid = true;
    }
    return mColourInfo;
}

u64 Model::PulleyKey() const
{
    // (the counter plus the number of objects: a path is filled object by object without the counter moving)
    u64 objects = 0;
    for (const auto& camera : mCameras)
    {
        objects += camera->mMapObjects.size();
    }
    return mChangeCounter * 1000003ull + objects;
}

const PulleyPairs& Model::Pulleys() const
{
    const u64 key = PulleyKey();
    if (!mPulleyPairs || mPulleyPairsCounter != key)
    {
        mPulleyPairs = std::make_unique<PulleyPairs>(PulleyPairs::Build(*this));
        mPulleyPairsCounter = key;
    }
    return *mPulleyPairs;
}
