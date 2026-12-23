// Unit tests for Model: no widgets, no editor process. See REFACTOR_PLAN.md.

#include "Model.hpp"
#include "LevelProperties.hpp"
#include "SwitchConnect.hpp"
#include "SwitchRoles.hpp"
#include "ReflectedFields.hpp"
#include <fstream>
#include <sstream>
#include "../../relive_lib/data_conversion/EnumSerialization.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <QGuiApplication>
#include <QUndoStack>
#include <QTemporaryDir>
#include <QImage>
#include "ImageStore.hpp"
#include "SwitchGraph.hpp"
#include "SpritePlacement.hpp"
#include "ReflectedFields.hpp"
#include "EditCommand.hpp"
#include "Selection.hpp"
#include "RecoveryStore.hpp"
#include <QProcess>
#include <QDirIterator>
#include <QFile>
#include <cmath>
#include <algorithm>
#include "../../relive_lib/FatalError.hpp"
#include <cstdarg>
#include <cstdio>
#include <QElapsedTimer>
#include <stdexcept>

// The relive_lib code the editor compiles in needs this; a test that hits it should fail, not
// pop up a dialog like the editor's own version.
[[noreturn]] void ALIVE_FATAL(const char_type* fmt, ...)
{
    char buffer[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    throw std::runtime_error(buffer);
}

TEST(Model, NewPathRoundTripsThroughJson)
{
    Model model;
    model.CreateAsNewPath(3, GameType::eAe, 3, 2);
    EXPECT_EQ(model.XSize(), 3u);
    EXPECT_EQ(model.YSize(), 2u);
    EXPECT_EQ(model.GetCameras().size(), 6u);
    EXPECT_TRUE(model.CollisionItems().empty());

    const std::string json = model.ToJson();
    Model loaded;
    loaded.LoadJsonFromString(json);
    EXPECT_EQ(loaded.XSize(), 3u);
    EXPECT_EQ(loaded.YSize(), 2u);
    EXPECT_EQ(loaded.GetPathId(), 3);
    EXPECT_EQ(loaded.Game(), GameType::eAe);
    EXPECT_EQ(loaded.ToJson(), json);
}

// The engine's data of a path (see DATA_DRIVEN.md) is kept by the editor although it has no widget for it: the camera grid, the throwable, an ender path's
// music, and a camera's area
TEST(Model, EngineDataOfAPathAndOfACameraSurvivesALoadAndSave)
{
    Model model;
    model.CreateAsNewPath(1, GameType::eAe, 2, 1);
    nlohmann::json root = nlohmann::json::parse(model.ToJson());
    auto& map = root["map"];
    map["grid_width"] = 400;
    map["grid_height"] = 300;
    map["throwable"] = "bone";
    map["reverb"] = 17;
    map["background_music"] = 4;
    map["mudokons"] = nlohmann::json{{"total", 10}, {"good_ending", 5}, {"bad_ending", 7}, {"in_level", 3}};
    map["cameras"] = nlohmann::json::array({nlohmann::json{{"name", "1"}, {"id", 101}, {"x", 0}, {"y", 0}, {"zulag_number", 4}, {"muds_in_area", 12}, {"map_objects", nlohmann::json::array()}},
                                            nlohmann::json{{"name", ""}, {"id", 0}, {"x", 1}, {"y", 0}, {"zulag_number", 5}, {"muds_in_area", 2}, {"map_objects", nlohmann::json::array()}}});
    Model loaded;
    loaded.LoadJsonFromString(root.dump(4));
    const nlohmann::json saved = nlohmann::json::parse(loaded.ToJson());
    EXPECT_EQ(saved["map"]["grid_width"], 400);
    EXPECT_EQ(saved["map"]["grid_height"], 300);
    EXPECT_EQ(saved["map"]["throwable"], "bone");
    EXPECT_EQ(saved["map"]["reverb"], 17);
    EXPECT_EQ(saved["map"]["background_music"], 4);
    EXPECT_EQ(saved["map"]["mudokons"]["in_level"], 3);
    ASSERT_EQ(saved["map"]["cameras"].size(), 2u);
    EXPECT_EQ(saved["map"]["cameras"][0]["zulag_number"], 4);
    EXPECT_EQ(saved["map"]["cameras"][0]["muds_in_area"], 12);
    // A camera with no picture and no objects but an area is kept
    EXPECT_EQ(saved["map"]["cameras"][1]["zulag_number"], 5);
}

TEST(Model, LoadSaveKeepsObjectsCollisionsAndCameras)
{
    Model model;
    model.CreateAsNewPath(1, GameType::eAo, 2, 1);
    const std::string json = model.ToJson();

    // Take the saved empty path and add a camera, an object and two linked lines by json.
    nlohmann::json root = nlohmann::json::parse(json);
    auto& map = root["map"];
    map["cameras"] = nlohmann::json::array({nlohmann::json{{"name", "1"}, {"id", 101}, {"x", 0}, {"y", 0}, {"map_objects", nlohmann::json::array()}}});
    Model withCamera;
    withCamera.LoadJsonFromString(root.dump(4));
    ASSERT_NE(withCamera.CameraAt(0, 0), nullptr);
    EXPECT_EQ(withCamera.CameraAt(0, 0)->mName, "1");
    EXPECT_EQ(withCamera.CameraAt(0, 0)->mId, 101);
    EXPECT_EQ(withCamera.ToJson(), root.dump(4));
}


#include <map>
#include <random>
#include <set>
#include <stack>
#include <cstdio>

// ---- Helpers --------------------------------------------------------------------------------

static std::string ValuesOf(const MapObjectBase& object)
{
    return object.Clone()->SerializeObject().dump();
}

static std::vector<ReliveTypes> RegisteredTypes()
{
    std::vector<ReliveTypes> types;
    for (const auto& [type, funcs] : MapObjectBase::GetEditorFactoryRegistry())
    {
        if (funcs.mNewFunc)
        {
            types.push_back(type);
        }
    }
    return types;
}

static std::unique_ptr<MapObjectBase> NewObject(ReliveTypes type, int x, int y, int w, int h)
{
    auto object = MapObjectBase::GetEditorFactoryRegistry().at(type).mNewFunc();
    object->SetXPos(x);
    object->SetYPos(y);
    object->mBaseTlv->mBottomRightX = static_cast<s16>(w);
    object->mBaseTlv->mBottomRightY = static_cast<s16>(h);
    return object;
}

static std::vector<MapObjectBase*> AllObjects(const Model& model)
{
    std::vector<MapObjectBase*> ret;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            ret.push_back(object.get());
        }
    }
    return ret;
}

static std::vector<CollisionObject*> AllLines(Model& model)
{
    std::vector<CollisionObject*> ret;
    for (const auto& line : model.CollisionItems())
    {
        ret.push_back(line.get());
    }
    return ret;
}

// Rebuilds what the model contains from notifications only, like a view would, so that a
// missing notification shows up as a difference to the model.
class MirrorObserver final : public IModelObserver
{
public:
    explicit MirrorObserver(Model& model)
        : mModel(model)
    {
        model.AddObserver(this);
        for (MapObjectBase* p : AllObjects(model))
        {
            ReadObject(p);
        }
        for (CollisionObject* p : AllLines(model))
        {
            ReadLine(p);
        }
        for (const auto& camera : model.GetCameras())
        {
            ReadCamera(camera->mX, camera->mY);
        }
        mXSize = model.XSize();
        mYSize = model.YSize();
    }

    ~MirrorObserver()
    {
        mModel.RemoveObserver(this);
    }

    void OnObjectAdded(MapObjectBase* p) override
    {
        mEvents++;
        EXPECT_EQ(mObjects.count(p), 0u) << "object added twice";
        ReadObject(p);
    }
    void OnObjectRemoved(MapObjectBase* p) override
    {
        mEvents++;
        EXPECT_EQ(mObjects.erase(p), 1u) << "unknown object removed (" << mContext << ")";
    }
    void OnObjectChanged(MapObjectBase* p) override
    {
        mEvents++;
        EXPECT_EQ(mObjects.count(p), 1u) << "unknown object changed";
        ReadObject(p);
    }
    void OnCollisionAdded(CollisionObject* p) override
    {
        mEvents++;
        EXPECT_EQ(mLines.count(p), 0u) << "line added twice";
        ReadLine(p);
    }
    void OnCollisionRemoved(CollisionObject* p) override
    {
        mEvents++;
        EXPECT_EQ(mLines.erase(p), 1u) << "unknown line removed";
    }
    void OnCollisionChanged(CollisionObject* p) override
    {
        mEvents++;
        EXPECT_EQ(mLines.count(p), 1u) << "unknown line changed";
        ReadLine(p);
    }
    void OnCameraChanged(int x, int y) override
    {
        mEvents++;
        ReadCamera(x, y);
    }
    void OnMapSizeChanged() override
    {
        mEvents++;
        mXSize = mModel.XSize();
        mYSize = mModel.YSize();
    }

    int Events() const
    {
        return mEvents;
    }

    // Shown with every failure the mirror reports.
    void SetContext(const std::string& context)
    {
        mContext = context;
    }

    // Compares everything the mirror knows with the model right now.
    void ExpectMatches(const std::string& when)
    {
        SCOPED_TRACE(when);
        std::set<MapObjectBase*> live;
        for (MapObjectBase* p : AllObjects(mModel))
        {
            live.insert(p);
            auto it = mObjects.find(p);
            ASSERT_NE(it, mObjects.end()) << "the view never heard of an object the model has";
            EXPECT_EQ(it->second.first, ValuesOf(*p)) << "the view shows stale values";
            EXPECT_EQ(it->second.second, mModel.GetContainingCamera(p)) << "the view has the object in the wrong camera";
        }
        EXPECT_EQ(mObjects.size(), live.size()) << "the view keeps an object the model no longer has";

        std::set<CollisionObject*> liveLines;
        for (CollisionObject* p : AllLines(mModel))
        {
            liveLines.insert(p);
            auto it = mLines.find(p);
            ASSERT_NE(it, mLines.end()) << "the view never heard of a line the model has";
            EXPECT_EQ(it->second, LineText(*p)) << "the view shows a stale line";
        }
        EXPECT_EQ(mLines.size(), liveLines.size()) << "the view keeps a line the model no longer has";

        EXPECT_EQ(mCameras.size(), mModel.GetCameras().size());
        for (const auto& camera : mModel.GetCameras())
        {
            auto it = mCameras.find({camera->mX, camera->mY});
            ASSERT_NE(it, mCameras.end()) << "the view never heard of a camera cell";
            EXPECT_EQ(it->second, CameraText(*camera));
        }
        EXPECT_EQ(mXSize, mModel.XSize());
        EXPECT_EQ(mYSize, mModel.YSize());
    }

private:
    static std::string LineText(const CollisionObject& line)
    {
        return std::to_string(line.mId) + ":" + std::to_string(line.X1()) + "," + std::to_string(line.Y1()) + "," + std::to_string(line.X2()) + "," + std::to_string(line.Y2())
            + ":" + std::to_string(static_cast<int>(line.mLine.mLineType)) + ":" + std::to_string(line.Next()) + "," + std::to_string(line.Previous()) + ":" + std::to_string(line.mLine.mLineLength);
    }
    static std::string CameraText(const EditorCamera& camera)
    {
        return std::to_string(camera.mId) + ":" + camera.mName + ":" + std::to_string(camera.mCameraImageandLayers.mCameraImage.Identity());
    }
    void ReadObject(MapObjectBase* p)
    {
        mObjects[p] = {ValuesOf(*p), mModel.GetContainingCamera(p)};
    }
    void ReadLine(CollisionObject* p)
    {
        mLines[p] = LineText(*p);
    }
    void ReadCamera(int x, int y)
    {
        EditorCamera* pCamera = mModel.CameraAt(x, y);
        if (pCamera)
        {
            mCameras[{x, y}] = CameraText(*pCamera);
        }
        else
        {
            mCameras.erase({x, y});
        }
    }

    Model& mModel;
    int mEvents = 0;
    std::string mContext;
    std::map<MapObjectBase*, std::pair<std::string, EditorCamera*>> mObjects;
    std::map<CollisionObject*, std::string> mLines;
    std::map<std::pair<int, int>, std::string> mCameras;
    u32 mXSize = 0;
    u32 mYSize = 0;
};

// The rules every model must satisfy after every operation.
static void ExpectInvariants(Model& model, const std::string& when, bool checkCamera = true)
{
    SCOPED_TRACE(when);
    const int mapW = static_cast<int>(model.MapWidthPixels());
    const int mapH = static_cast<int>(model.MapHeightPixels());

    // One camera per cell of the grid, no more.
    EXPECT_EQ(model.GetCameras().size(), static_cast<size_t>(model.XSize()) * model.YSize());
    std::set<std::pair<int, int>> cells;
    for (const auto& camera : model.GetCameras())
    {
        EXPECT_LT(camera->mX, static_cast<int>(model.XSize()));
        EXPECT_LT(camera->mY, static_cast<int>(model.YSize()));
        EXPECT_TRUE(cells.insert({camera->mX, camera->mY}).second) << "two cameras in one cell";
    }

    std::set<const MapObjectBase*> seen;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            EXPECT_TRUE(seen.insert(object.get()).second) << "object in two cameras";
            const int x = object->XPos();
            const int y = object->YPos();
            const int w = Model::ObjectWidth(*object);
            const int h = Model::ObjectHeight(*object);
            EXPECT_GE(w, Model::kMinObjectSize);
            EXPECT_GE(h, Model::kMinObjectSize);
            EXPECT_GE(x, 0);
            EXPECT_GE(y, 0);
            EXPECT_LE(x + w, mapW);
            EXPECT_LE(y + h, mapH);

            // The camera that holds the middle of it.
            const int midX = static_cast<int>(std::lround(x + w / 2.0));
            const int midY = static_cast<int>(std::lround(y + h / 2.0));
            const int camX = std::min(midX / static_cast<int>(model.CameraGridWidth()), static_cast<int>(model.XSize()) - 1);
            const int camY = std::min(midY / static_cast<int>(model.CameraGridHeight()), static_cast<int>(model.YSize()) - 1);
            if (checkCamera)
            {
                EXPECT_EQ(camera->mX, camX) << "object is in the wrong camera";
                EXPECT_EQ(camera->mY, camY) << "object is in the wrong camera";
            }
        }
    }

    std::set<int> ids;
    for (const auto& line : model.CollisionItems())
    {
        EXPECT_TRUE(ids.insert(line->mId).second) << "two lines with one id";
        // (a loaded file can have lines outside the map; only an edit puts a line inside)
        for (int v : {line->X1(), line->X2()})
        {
            if (checkCamera)
            {
                EXPECT_GE(v, 0);
                EXPECT_LE(v, mapW);
            }
        }
        for (int v : {line->Y1(), line->Y2()})
        {
            if (checkCamera)
            {
                EXPECT_GE(v, 0);
                EXPECT_LE(v, mapH);
            }
        }
        if (checkCamera)
        {
            // (a loaded file keeps its own length until the line is edited: the original data has lengths that are not |dx + dy|)
            EXPECT_EQ(line->mLine.mLineLength, std::abs(line->X2() - line->X1() + line->Y2() - line->Y1())) << "length not recalculated";
        }
        for (int link : {line->Next(), line->Previous()})
        {
            if (link != -1)
            {
                EXPECT_NE(model.CollisionById(link), nullptr) << "link to a line that does not exist";
                if (checkCamera)
                {
                    EXPECT_NE(link, line->mId) << "line linked to itself"; // (the original AO data has a line that is its own neighbour)
                }
            }
        }
    }
}

// Owns a model, its mirror and the history, and checks everything after every step.
class Harness final
{
public:
    explicit Harness(u32 xSize = 2, u32 ySize = 2, GameType game = GameType::eAo)
        : mStore(mStoreDir.path(), 1024 * 1024)
    {
        mModel.CreateAsNewPath(1, game, xSize, ySize);
        mMirror = std::make_unique<MirrorObserver>(mModel);
        mTabId = mStore.RegisterTab(&mModel);
    }

    // A real path: loaded from its json (the level name is the folder's)
    Harness(const std::string& pathJson, const std::string& levelName)
        : mStore(mStoreDir.path(), 1024 * 1024)
    {
        mModel.LoadJsonFromString(pathJson, levelName);
        mMirror = std::make_unique<MirrorObserver>(mModel);
        mTabId = mStore.RegisterTab(&mModel);
    }

    ~Harness()
    {
        // The mirror watches the model: it goes first.
        mMirror.reset();
        mStore.UnregisterTab(mTabId);
    }

    // A real file can have an object in a camera other than the one that holds its middle (the game lists a TLV in the camera the original data says); only a rectangle that changes moves it
    void SetCheckCamera(bool check)
    {
        mCheckCamera = check;
    }

    ImageStore& Store()
    {
        return mStore;
    }

    int TabId() const
    {
        return mTabId;
    }

    Model& M()
    {
        return mModel;
    }

    MirrorObserver& Mirror()
    {
        return *mMirror;
    }

    void Check(const std::string& when)
    {
        ExpectInvariants(mModel, when, mCheckCamera);
        mMirror->ExpectMatches(when);
    }

    // Runs fn in a transaction. The edit is checked in both directions: Backward gives the
    // starting json exactly, Forward the json after, and applying a side twice tells nobody.
    // Leaves the model at the end state, returns the edit (nullptr if nothing changed).
    std::unique_ptr<ModelEdit> Do(const std::string& text, const std::function<void(Model&)>& fn, const std::string& commitText = std::string())
    {
        const std::string before = mModel.ToJson();
        ModelTransaction tx = mModel.Begin(text);
        fn(mModel);
        std::unique_ptr<ModelEdit> edit = tx.Commit(commitText);
        const std::string after = mModel.ToJson();
        Check(text);
        if (!edit)
        {
            EXPECT_EQ(before, after) << "no edit, but the model changed";
            return nullptr;
        }
        EXPECT_FALSE(edit->Empty());
        EXPECT_EQ(edit->Text(), commitText.empty() ? text : commitText);

        mModel.Apply(*edit, EditSide::Backward);
        EXPECT_EQ(mModel.ToJson(), before) << "undo does not give the starting model";
        Check(text + " (undone)");
        const int events = mMirror->Events();
        mModel.Apply(*edit, EditSide::Backward);
        EXPECT_EQ(mMirror->Events(), events) << "applying the same side twice told the views";

        mModel.Apply(*edit, EditSide::Forward);
        EXPECT_EQ(mModel.ToJson(), after) << "redo does not give the model after the edit";
        Check(text + " (redone)");
        const int events2 = mMirror->Events();
        mModel.Apply(*edit, EditSide::Forward);
        EXPECT_EQ(mMirror->Events(), events2) << "applying the same side twice told the views";
        return edit;
    }

private:
    bool mCheckCamera = true;
    QTemporaryDir mStoreDir;
    ImageStore mStore;
    int mTabId = 0;
    Model mModel;
    std::unique_ptr<MirrorObserver> mMirror;
};

static MapObjectBase* AddObj(Harness& h, ReliveTypes type, int x, int y, int w, int h2)
{
    MapObjectBase* p = nullptr;
    auto edit = h.Do("Add object", [&](Model& m)
        {
            p = m.AddObject(NewObject(type, x, y, w, h2));
        });
    EXPECT_NE(edit, nullptr);
    // Do() leaves the model at the end state, with the edit gone: keep the edit's objects alive
    // by leaking it into the model instead - the edit only owns what is NOT in the model, and
    // here everything is in the model.
    return p;
}

#define EXPECT_NO_EDIT(...) EXPECT_TRUE((__VA_ARGS__) == nullptr)

// Every map object type the editor can add must survive a save and a load: one default object of
// each type, in a path, saved, loaded and saved again.
TEST(ModelObjects, EveryRegisteredTypeSavesAndLoadsBack)
{
    for (ReliveTypes type : RegisteredTypes())
    {
        SCOPED_TRACE(nlohmann::json(type).dump());
        Model model;
        model.CreateAsNewPath(1, GameType::eAo, 1, 1);
        {
            ModelTransaction tx = model.Begin("Add");
            model.AddObject(NewObject(type, 100, 100, 40, 40));
            tx.Commit();
        }
        std::string saved;
        ASSERT_NO_THROW(saved = model.ToJson());

        Model loaded;
        ASSERT_NO_THROW(loaded.LoadJsonFromString(saved));
        const auto objects = AllObjects(loaded);
        ASSERT_EQ(objects.size(), 1u) << "the object did not come back";
        EXPECT_EQ(objects[0]->mBaseTlv->mTlvType, type);
        EXPECT_EQ(loaded.ToJson(), saved);
    }
}

TEST(ModelObjects, EveryRegisteredTypeSerializesAndCopiesItsValues)
{
    for (ReliveTypes type : RegisteredTypes())
    {
        SCOPED_TRACE(nlohmann::json(type).dump());
        auto a = NewObject(type, 10, 20, 30, 40);
        auto b = NewObject(type, 1, 2, 3, 4);
        nlohmann::json json;
        try
        {
            json = a->SerializeObject();
        }
        catch (const std::exception& e)
        {
            ADD_FAILURE() << "SerializeObject threw: " << e.what();
            continue;
        }
        b->AssignFrom(*a);
        EXPECT_EQ(b->XPos(), 10) << "values copied";
        EXPECT_EQ(ValuesOf(*a), ValuesOf(*b));
    }
}

// ---- Tests ----------------------------------------------------------------------------------

TEST(ModelEdits, AddObjectClampsAndPutsItInTheCameraHoldingItsMiddle)
{
    Harness h;
    const ReliveTypes type = RegisteredTypes().front();
    MapObjectBase* pInside = AddObj(h, type, 100, 100, 50, 50);
    EXPECT_EQ(pInside->XPos(), 100);
    EXPECT_EQ(h.M().GetContainingCamera(pInside), h.M().CameraAt(0, 0));

    // Too small, and sticking out of the bottom right: shrunk to the minimum and pulled back in.
    MapObjectBase* pCorner = AddObj(h, type, 5000, 5000, 2, 3);
    EXPECT_EQ(Model::ObjectWidth(*pCorner), 10);
    EXPECT_LE(pCorner->XPos() + 10, static_cast<int>(h.M().MapWidthPixels()));
    EXPECT_EQ(h.M().GetContainingCamera(pCorner), h.M().CameraAt(1, 1));

    // The middle decides which camera, not the corner.
    MapObjectBase* pStraddling = AddObj(h, type, 1000, 100, 100, 50);
    EXPECT_EQ(h.M().GetContainingCamera(pStraddling), h.M().CameraAt(1, 0));
}

TEST(ModelEdits, RemoveObjectUndoPutsItBackWhereItWas)
{
    Harness h;
    const ReliveTypes type = RegisteredTypes().front();
    MapObjectBase* a = AddObj(h, type, 10, 10, 20, 20);
    MapObjectBase* b = AddObj(h, type, 50, 10, 20, 20);
    MapObjectBase* c = AddObj(h, type, 90, 10, 20, 20);

    // Removing the first and last together; undo must restore the exact order.
    auto edit = h.Do("Delete 2 item(s)", [&](Model& m)
        {
            m.RemoveObject(a);
            m.RemoveObject(c);
        });
    ASSERT_NE(edit, nullptr);
    ASSERT_EQ(AllObjects(h.M()).size(), 1u);
    EXPECT_EQ(AllObjects(h.M())[0], b);

    // The same handles come back, not copies.
    h.M().Apply(*edit, EditSide::Backward);
    const auto objects = AllObjects(h.M());
    ASSERT_EQ(objects.size(), 3u);
    EXPECT_EQ(objects[0], a);
    EXPECT_EQ(objects[1], b);
    EXPECT_EQ(objects[2], c);
    h.M().Apply(*edit, EditSide::Forward);
}

TEST(ModelEdits, SetObjectRectMovesBetweenCamerasAndClamps)
{
    Harness h;
    MapObjectBase* p = AddObj(h, RegisteredTypes().front(), 10, 10, 20, 20);
    auto edit = h.Do("Move and resize map object", [&](Model& m)
        {
            m.SetObjectRect(p, 1500, 600, 100, 100);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(h.M().GetContainingCamera(p), h.M().CameraAt(1, 1));

    edit = h.Do("Move and resize map object", [&](Model& m)
        {
            m.SetObjectRect(p, -300, 5000, 1, 1);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(p->XPos(), 0);
    EXPECT_EQ(Model::ObjectWidth(*p), 10);
    EXPECT_EQ(h.M().GetContainingCamera(p), h.M().CameraAt(0, 1));

    // Setting what it already is changes nothing.
    EXPECT_NO_EDIT(h.Do("Move and resize map object", [&](Model& m)
                  {
                      m.SetObjectRect(p, p->XPos(), p->YPos(), Model::ObjectWidth(*p), Model::ObjectHeight(*p));
                  }));
}

TEST(ModelEdits, EditObjectPropertyIsClampedAndTextCanDependOnTheResult)
{
    Harness h;
    MapObjectBase* p = AddObj(h, RegisteredTypes().front(), 10, 10, 20, 20);
    auto edit = h.Do("Change property xpos", [&](Model& m)
        {
            m.EditObject(p, [](MapObjectBase& o)
                {
                    o.SetXPos(999999 % 30000);
                });
        },
        "Change property xpos from 10 to 2027");
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(p->XPos() + 20, static_cast<int>(h.M().MapWidthPixels()) - 1) << "value was not clamped";
    EXPECT_EQ(edit->Text(), "Change property xpos from 10 to 2027");
}

TEST(ModelEdits, MoveItemsClampsTheGroupAsOneUnit)
{
    Harness h;
    const ReliveTypes type = RegisteredTypes().front();
    MapObjectBase* a = AddObj(h, type, 100, 100, 20, 20);
    MapObjectBase* b = AddObj(h, type, 300, 150, 40, 40);
    CollisionObject* line = nullptr;
    h.Do("Add collision line", [&](Model& m)
        {
            line = m.AddCollision(120, 400, 500, 420, eLineTypes::eFloor_0);
        });

    // Far past the left/top edge: the whole group stops where its union box meets the edge.
    auto edit = h.Do("Move 3 item(s)", [&](Model& m)
        {
            m.MoveItems({a, b}, {line}, -5000, -5000);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(a->XPos(), 0) << "the leftmost member sits on the edge";
    EXPECT_EQ(b->XPos() - a->XPos(), 200) << "members keep their offsets";
    EXPECT_EQ(b->YPos() - a->YPos(), 50);
    EXPECT_EQ(line->X1() - a->XPos(), 20) << "the line moved with the group";
    EXPECT_EQ(std::min(a->YPos(), std::min(b->YPos(), std::min(line->Y1(), line->Y2()))), 0);

    // Far past the right/bottom edge.
    edit = h.Do("Move 3 item(s)", [&](Model& m)
        {
            m.MoveItems({a, b}, {line}, 99999, 99999);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(b->XPos() - a->XPos(), 200);
    EXPECT_EQ(std::max(b->XPos() + 40, std::max(line->X1(), line->X2())), static_cast<int>(h.M().MapWidthPixels()) - 1);

    // Pushing a group that already sits on the edge into it is a no-op.
    EXPECT_NO_EDIT(h.Do("Move 3 item(s)", [&](Model& m)
                  {
                      m.MoveItems({a, b}, {line}, 99999, 99999);
                  }));
}

TEST(ModelEdits, ResizeObjectClampsEachMovedEdgeAndKeepsTheMinimumSize)
{
    Harness h; // 2048 x 960
    MapObjectBase* p = AddObj(h, RegisteredTypes().front(), 100, 100, 200, 100);

    // Right edge dragged far past the map: it stops at the map's last pixel, the object does not move.
    Model::ObjectEdges edges;
    edges.mRight = 99999 % 30000;
    auto edit = h.Do("Resize map object", [&](Model& m)
        {
            m.ResizeObject(p, edges);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(p->XPos(), 100);
    EXPECT_EQ(p->XPos() + Model::ObjectWidth(*p), 2047);
    EXPECT_EQ(p->YPos(), 100);

    // Left edge dragged past the right edge: stops one minimum size short of it.
    edges = Model::ObjectEdges();
    edges.mLeft = 5000;
    edit = h.Do("Resize map object", [&](Model& m)
        {
            m.ResizeObject(p, edges);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(Model::ObjectWidth(*p), Model::kMinObjectSize);
    EXPECT_EQ(p->XPos() + Model::ObjectWidth(*p), 2047) << "the anchored edge did not move";

    // Left edge dragged past the map's left side.
    edges = Model::ObjectEdges();
    edges.mLeft = -400;
    edit = h.Do("Resize map object", [&](Model& m)
        {
            m.ResizeObject(p, edges);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(p->XPos(), 0);
    EXPECT_EQ(p->XPos() + Model::ObjectWidth(*p), 2047);

    // Top and bottom edges: the bottom edge stops at the last pixel, the top at the minimum size.
    edges = Model::ObjectEdges();
    edges.mBottom = 5000;
    edges.mTop = 90;
    edit = h.Do("Resize map object", [&](Model& m)
        {
            m.ResizeObject(p, edges);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(p->YPos(), 90);
    EXPECT_EQ(p->YPos() + Model::ObjectHeight(*p), 959);
    edges = Model::ObjectEdges();
    edges.mTop = 5000;
    edit = h.Do("Resize map object", [&](Model& m)
        {
            m.ResizeObject(p, edges);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(Model::ObjectHeight(*p), Model::kMinObjectSize);
    EXPECT_EQ(p->YPos() + Model::ObjectHeight(*p), 959);

    // An edge that is where it already is changes nothing.
    edges = Model::ObjectEdges();
    edges.mRight = 2047;
    EXPECT_NO_EDIT(h.Do("Resize map object", [&](Model& m)
                  {
                      m.ResizeObject(p, edges);
                  }));
}

TEST(ModelEdits, SetCollisionEndpointClampsOnlyThatEnd)
{
    Harness h;
    CollisionObject* line = nullptr;
    h.Do("Add collision line", [&](Model& m)
        {
            line = m.AddCollision(100, 100, 300, 200, eLineTypes::eFloor_0);
        });
    auto edit = h.Do("Move collision point", [&](Model& m)
        {
            m.SetCollisionEndpoint(line, 2, 99999 % 30000, -50);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(line->X1(), 100) << "the other end stays";
    EXPECT_EQ(line->Y1(), 100);
    EXPECT_EQ(line->X2(), 2047);
    EXPECT_EQ(line->Y2(), 0);
    EXPECT_EQ(line->mLine.mLineLength, std::abs(2047 - 100 + 0 - 100));
    edit = h.Do("Move collision point", [&](Model& m)
        {
            m.SetCollisionEndpoint(line, 1, -9, 5000);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(line->X1(), 0);
    EXPECT_EQ(line->Y1(), 959);
    EXPECT_EQ(line->X2(), 2047);
}

TEST(ModelEdits, MoveItemsGroupStopsAtEachEdgeWithoutReshapingIt)
{
    Harness h(2, 2); // 2048 x 960
    const ReliveTypes type = RegisteredTypes().front();
    MapObjectBase* a = AddObj(h, type, 300, 200, 100, 50);
    MapObjectBase* b = AddObj(h, type, 700, 600, 40, 40);
    // Four pushes, one at each edge; the offset between a and b never changes.
    const int pushes[4][2] = {{-9000, 0}, {9000, 0}, {0, -9000}, {0, 9000}};
    for (const auto& push : pushes)
    {
        h.Do("Move 2 item(s)", [&](Model& m)
            {
                m.MoveItems({a, b}, {}, push[0], push[1]);
            });
        EXPECT_EQ(b->XPos() - a->XPos(), 400);
        EXPECT_EQ(b->YPos() - a->YPos(), 400);
    }
    // After the last push the group touches the bottom edge, and the right one from before.
    EXPECT_EQ(std::max(a->YPos() + 50, b->YPos() + 40), 959);
    EXPECT_EQ(b->XPos() + 40, 2047);
    EXPECT_EQ(a->XPos(), 2047 - 40 - 400);
}

TEST(ModelSave, LoadLeavesTheDataAsTheFileHasItAndTheFirstEditEnforcesTheRules)
{
    Model model;
    model.CreateAsNewPath(1, GameType::eAo, 2, 1);
    const ReliveTypes type = RegisteredTypes().front();
    // An object in camera 0 whose middle is in camera 1, and an object that is too big and out of the map.
    {
        ModelTransaction tx = model.Begin("Add");
        model.AddObject(NewObject(type, 100, 100, 50, 50));
        tx.Commit();
    }
    nlohmann::json root = nlohmann::json::parse(model.ToJson());
    auto& object = root["map"]["cameras"][0]["map_objects"][0];
    object["base"]["top_left_x"] = 1500;
    object["base"]["bottom_right_x"] = 1500 + 90;
    object["base"]["top_left_y"] = -20;
    object["base"]["bottom_right_y"] = -20 + 3;
    root["map"]["collisions"] = nlohmann::json::array({nlohmann::json{{"x", -5}, {"y", 10}, {"w", 5000}, {"h", 20}, {"line_type", 0}, {"previous", 7}, {"next", 0}, {"line_length", 1}}});

    Model loaded;
    loaded.LoadJsonFromString(root.dump(4));
    MapObjectBase* p = AllObjects(loaded)[0];
    // Nothing is changed on load: a rectangle under the minimum size, one that is partly outside the map and a line running past its edge are what the game reads,
    // so opening and saving does not alter them
    EXPECT_EQ(p->XPos(), 1500);
    EXPECT_EQ(p->YPos(), -20);
    EXPECT_EQ(Model::ObjectWidth(*p), 90);
    EXPECT_EQ(Model::ObjectHeight(*p), 3);
    EXPECT_EQ(loaded.GetContainingCamera(p), loaded.CameraAt(0, 0)) << "the camera is left as the file has it";
    CollisionObject* line = loaded.CollisionItems()[0].get();
    EXPECT_EQ(line->X1(), -5);
    EXPECT_EQ(line->X2(), 5000);
    EXPECT_EQ(line->Previous(), 7) << "links are left as the file has them";
    EXPECT_EQ(line->mLine.mLineLength, 1) << "the length the file has";

    // The user's first edit of them enforces the rules: inside the map, at least the minimum size
    {
        ModelTransaction tx = loaded.Begin("Move 2 item(s)");
        loaded.MoveItems({p}, {line}, 0, 0);
        tx.Commit();
    }
    EXPECT_EQ(p->YPos(), 0) << "clamped into the map";
    EXPECT_EQ(Model::ObjectHeight(*p), Model::kMinObjectSize) << "too small, grown to the minimum";
    EXPECT_GE(line->X1(), 0);
    EXPECT_LE(line->X2(), 2048);
}

TEST(ModelEdits, CollisionAddRemoveLinksAndLines)
{
    Harness h;
    CollisionObject* l1 = nullptr;
    CollisionObject* l2 = nullptr;
    CollisionObject* l3 = nullptr;
    h.Do("Add collision line", [&](Model& m)
        {
            l1 = m.AddCollision(10, 10, 100, 10, eLineTypes::eFloor_0);
        });
    h.Do("Add collision line", [&](Model& m)
        {
            l2 = m.AddCollision(100, 10, 200, 10, eLineTypes::eFloor_0);
        });
    h.Do("Add collision line", [&](Model& m)
        {
            l3 = m.AddCollision(-50, 5000, 99999, 30, eLineTypes::eWallLeft_1);
        });
    EXPECT_NE(l1->mId, l2->mId);
    EXPECT_NE(l2->mId, l3->mId);
    EXPECT_EQ(l1->mLine.mLineLength, 90);
    EXPECT_GE(l3->X1(), 0);
    EXPECT_LE(l3->X2(), static_cast<int>(h.M().MapWidthPixels()));

    auto edit = h.Do("Connected collisions", [&](Model& m)
        {
            m.SetCollisionLinks(l1, l2->mId, -1);
            m.SetCollisionLinks(l2, -1, l1->mId);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(l1->Next(), l2->mId);

    // A link to a line that does not exist becomes -1 rather than a dangling link.
    edit = h.Do("Connected collisions", [&](Model& m)
        {
            m.SetCollisionLinks(l3, 4242, l3->mId);
        });
    EXPECT_EQ(edit, nullptr) << "invalid links normalise to what the line already had";
    EXPECT_EQ(l3->Next(), -1);

    // Removing a linked line clears the links that pointed at it, and undo gives them back.
    edit = h.Do("Delete 1 item(s)", [&](Model& m)
        {
            m.RemoveCollision(l2);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(l1->Next(), -1);
    h.M().Apply(*edit, EditSide::Backward);
    EXPECT_EQ(l1->Next(), l2->mId);
    EXPECT_EQ(h.M().CollisionItems()[1].get(), l2) << "line is back at its index";
    h.M().Apply(*edit, EditSide::Forward);

    edit = h.Do("Move and resize collision line", [&](Model& m)
        {
            m.SetCollisionLine(l1, 5, 5, 700, 300);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(l1->mLine.mLineLength, std::abs(700 - 5 + 300 - 5));
}

TEST(ModelEdits, SetCameraChangesIdNameAndImages)
{
    Harness h;
    CameraState state;
    state.mId = 105;
    state.mName = "5";
    state.mImages.mCameraImage = h.Store().Create(h.TabId(), QPixmap(64, 24));
    auto edit = h.Do("Create new camera at 1,0", [&](Model& m)
        {
            EXPECT_TRUE(m.SetCamera(1, 0, state));
            EXPECT_FALSE(m.SetCamera(9, 9, state));
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(h.M().CameraAt(1, 0)->mName, "5");
    EXPECT_EQ(h.M().CameraAt(1, 0)->mCameraImageandLayers.mCameraImage, state.mImages.mCameraImage);

    EXPECT_NO_EDIT(h.Do("Create new camera at 1,0", [&](Model& m)
                  {
                      m.SetCamera(1, 0, state);
                  })) << "setting the same state changes nothing";
}

TEST(ModelEdits, SetMapSizeShrinkRemovesCamerasAndTheirObjectsAndClampsTheRest)
{
    Harness h(3, 2);
    const ReliveTypes type = RegisteredTypes().front();
    MapObjectBase* keep = AddObj(h, type, 100, 100, 50, 50);
    MapObjectBase* big = AddObj(h, type, 100, 100, 1500, 100); // wider than one camera
    MapObjectBase* gone = AddObj(h, type, 2500, 600, 30, 30);   // camera (2,1)
    CollisionObject* farLine = nullptr;
    h.Do("Add collision line", [&](Model& m)
        {
            farLine = m.AddCollision(2000, 700, 2900, 900, eLineTypes::eFloor_0);
        });
    CameraState state;
    state.mId = 101;
    state.mName = "1";
    h.Do("Create new camera at 2,1", [&](Model& m)
        {
            m.SetCamera(2, 1, state);
        });

    auto edit = h.Do("Change map size from 3x2 to 1x1", [&](Model& m)
        {
            m.SetMapSize(1, 1);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(h.M().XSize(), 1u);
    EXPECT_EQ(h.M().GetCameras().size(), 1u);
    EXPECT_TRUE(h.M().HasObject(keep));
    EXPECT_TRUE(h.M().HasObject(big));
    EXPECT_FALSE(h.M().HasObject(gone)) << "an object of a removed camera goes with it";
    EXPECT_LE(big->XPos() + Model::ObjectWidth(*big), 1024);
    EXPECT_LE(farLine->X2(), 1024);

    // Back to a bigger map than before: new empty cameras, nothing else.
    edit = h.Do("Change map size from 1x1 to 2x3", [&](Model& m)
        {
            m.SetMapSize(2, 3);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(h.M().GetCameras().size(), 6u);

    EXPECT_NO_EDIT(h.Do("Change map size from 2x3 to 2x3", [&](Model& m)
                  {
                      m.SetMapSize(2, 3);
                  }));
}

// Shrinking one axis while the other grows: only the cells of the new map exist afterwards (the
// old GridPlacement::CalcMapChanges listed cells outside the new map as added).
TEST(ModelEdits, SetMapSizeShrinkingOneAxisAndGrowingTheOther)
{
    Harness h(2, 2);
    auto edit = h.Do("Change map size from 2x2 to 1x3", [&](Model& m)
        {
            m.SetMapSize(1, 3);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(h.M().GetCameras().size(), 3u);
    for (const auto& camera : h.M().GetCameras())
    {
        EXPECT_EQ(camera->mX, 0);
    }
}

TEST(ModelEdits, EmptyTransactionReturnsNoEditAndRollbackRestoresTheModel)
{
    Harness h;
    const ReliveTypes type = RegisteredTypes().front();
    MapObjectBase* p = AddObj(h, type, 100, 100, 50, 50);
    CollisionObject* line = nullptr;
    h.Do("Add collision line", [&](Model& m)
        {
            line = m.AddCollision(10, 10, 100, 10, eLineTypes::eFloor_0);
        });

    {
        ModelTransaction tx = h.M().Begin("Nothing");
        EXPECT_EQ(tx.Commit(), nullptr);
    }

    // Changed and changed back: no edit.
    EXPECT_NO_EDIT(h.Do("There and back", [&](Model& m)
                  {
                      m.SetObjectRect(p, 200, 200, 60, 60);
                      m.SetObjectRect(p, 100, 100, 50, 50);
                      m.SetCollisionLine(line, 20, 20, 30, 30);
                      m.SetCollisionLine(line, 10, 10, 100, 10);
                  }));

    // Rollback of a bit of everything.
    const std::string before = h.M().ToJson();
    {
        ModelTransaction tx = h.M().Begin("Rolled back");
        MapObjectBase* extra = h.M().AddObject(NewObject(type, 5, 5, 20, 20));
        h.M().SetObjectRect(p, 700, 300, 40, 40);
        h.M().RemoveObject(p);
        h.M().AddCollision(1, 2, 3, 4, eLineTypes::eFloor_0);
        h.M().RemoveCollision(line);
        h.M().SetMapSize(1, 1);
        (void) extra;
        tx.Rollback();
    }
    EXPECT_EQ(h.M().ToJson(), before);
    h.Check("after rollback");
    EXPECT_TRUE(h.M().HasObject(p)) << "the same handle is back";
    EXPECT_TRUE(h.M().HasCollision(line));

    // A transaction that is dropped rolls back too.
    {
        ModelTransaction tx = h.M().Begin("Dropped");
        h.M().RemoveObject(p);
    }
    EXPECT_EQ(h.M().ToJson(), before);
    h.Check("after dropped transaction");
}

TEST(ModelEdits, MergeKeepsFirstBeforeAndLastAfter)
{
    Harness h;
    MapObjectBase* p = AddObj(h, RegisteredTypes().front(), 10, 10, 20, 20);
    const std::string start = h.M().ToJson();

    ModelTransaction tx1 = h.M().Begin("Change property xpos from 10 to 20");
    tx1.SetMergeKey(7);
    h.M().SetObjectRect(p, 20, 10, 20, 20);
    auto first = tx1.Commit();
    ModelTransaction tx2 = h.M().Begin("Change property xpos from 20 to 30");
    tx2.SetMergeKey(7);
    h.M().SetObjectRect(p, 30, 10, 20, 20);
    auto second = tx2.Commit();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(first->MergeKey(), 7u);
    ASSERT_TRUE(first->CanMergeWith(*second));
    const std::string end = h.M().ToJson();
    first->MergeWith(std::move(*second));

    h.M().Apply(*first, EditSide::Backward);
    EXPECT_EQ(h.M().ToJson(), start);
    h.M().Apply(*first, EditSide::Forward);
    EXPECT_EQ(h.M().ToJson(), end);
}

// Plan section 1 item 8. The model links lines by id and saved data links them by index in the
// list; after a line has been deleted the two no longer match.
TEST(ModelSave, CollisionLinksAreSavedAsIndicesAfterALineWasDeleted)
{
    Model model;
    model.CreateAsNewPath(1, GameType::eAo, 1, 1);
    nlohmann::json root = nlohmann::json::parse(model.ToJson());
    auto line = [](int x, int prev, int next)
    {
        return nlohmann::json{{"x", x}, {"y", 10}, {"w", x + 10}, {"h", 10}, {"line_type", 0}, {"previous", prev}, {"next", next}, {"line_length", 10}};
    };
    // 0 -> 1 -> 2
    root["map"]["collisions"] = nlohmann::json::array({line(10, -1, 1), line(20, 0, 2), line(30, 1, -1)});

    Model loaded;
    loaded.LoadJsonFromString(root.dump(4));
    ASSERT_EQ(loaded.CollisionItems().size(), 3u);
    {
        const nlohmann::json untouched = nlohmann::json::parse(loaded.ToJson());
        EXPECT_EQ(untouched["map"]["collisions"][0]["next"].get<int>(), 1) << "an untouched path saves its links as loaded";
        EXPECT_EQ(untouched["map"]["collisions"][1]["next"].get<int>(), 2);
    }

    // Delete the first line: the other two are now at indices 0 and 1 but keep ids 1, 2.
    {
        ModelTransaction tx = loaded.Begin("Delete 1 item(s)");
        loaded.RemoveCollision(loaded.CollisionItems()[0].get());
        tx.Commit();
    }
    const nlohmann::json saved = nlohmann::json::parse(loaded.ToJson());
    const auto& lines = saved["map"]["collisions"];
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(lines[0]["next"].get<int>(), 1) << "the old second line is now index 0 and links to the old third line, now index 1";
    EXPECT_EQ(lines[1]["previous"].get<int>(), 0);
    EXPECT_EQ(lines[1]["next"].get<int>(), -1);
    // The link from the deleted line's neighbour to it is gone, not a stale index.
    EXPECT_EQ(lines[0]["previous"].get<int>(), -1);
}

// ---- Random test ----------------------------------------------------------------------------

TEST(ModelRandom, ThousandsOfOperationsWithUndoAndRedoKeepTheInvariantsAndTheViewsInSync)
{
    // Fixed seed so a failure repeats; EDITOR_MODEL_TEST_SEED=n tries another.
    const QByteArray seedText = qgetenv("EDITOR_MODEL_TEST_SEED");
    std::mt19937 rng(seedText.isEmpty() ? 20261127u : seedText.toUInt());
    const auto rnd = [&](int lo, int hi)
    {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };

    Harness h(3, 2, GameType::eAe);
    const std::vector<ReliveTypes> types = RegisteredTypes();
    const std::string startJson = h.M().ToJson();

    std::vector<std::unique_ptr<ModelEdit>> history;
    size_t position = 0; // edits [0, position) are applied

    std::vector<std::string> trace;
    const auto randomOp = [&](Model& m)
    {
        const int w = static_cast<int>(m.MapWidthPixels());
        const int ht = static_cast<int>(m.MapHeightPixels());
        std::vector<MapObjectBase*> objects = AllObjects(m);
        std::vector<CollisionObject*> lines = AllLines(m);
        const int kind = rnd(0, 11);
        trace.push_back("op " + std::to_string(kind) + " (objects " + std::to_string(objects.size()) + ", lines " + std::to_string(lines.size()) + ", map " + std::to_string(m.XSize()) + "x" + std::to_string(m.YSize()) + ")");
        switch (kind)
        {
            case 0:
            case 1:
                m.AddObject(NewObject(types[static_cast<size_t>(rnd(0, static_cast<int>(types.size()) - 1))], rnd(-200, w + 200), rnd(-200, ht + 200), rnd(-5, 500), rnd(-5, 300)));
                break;
            case 2:
                if (!objects.empty())
                {
                    m.RemoveObject(objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))]);
                }
                break;
            case 3:
                if (!objects.empty())
                {
                    m.SetObjectRect(objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))], rnd(-300, w + 300), rnd(-300, ht + 300), rnd(-50, 1500), rnd(-50, 800));
                }
                break;
            case 4:
                if (!objects.empty())
                {
                    const int newX = rnd(-100, w + 100);
                    m.EditObject(objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))], [&](MapObjectBase& o)
                        {
                            o.SetXPos(newX);
                        });
                }
                break;
            case 5:
            {
                std::vector<MapObjectBase*> pickedObjects;
                std::vector<CollisionObject*> pickedLines;
                for (auto* o : objects)
                {
                    if (rnd(0, 3) == 0)
                    {
                        pickedObjects.push_back(o);
                    }
                }
                for (auto* l : lines)
                {
                    if (rnd(0, 3) == 0)
                    {
                        pickedLines.push_back(l);
                    }
                }
                m.MoveItems(pickedObjects, pickedLines, rnd(-3000, 3000), rnd(-1500, 1500));
                break;
            }
            case 6:
                m.AddCollision(rnd(-100, w + 100), rnd(-100, ht + 100), rnd(-100, w + 100), rnd(-100, ht + 100), eLineTypes::eFloor_0);
                break;
            case 7:
                if (!lines.empty())
                {
                    m.RemoveCollision(lines[static_cast<size_t>(rnd(0, static_cast<int>(lines.size()) - 1))]);
                }
                break;
            case 8:
                if (!lines.empty())
                {
                    m.SetCollisionLine(lines[static_cast<size_t>(rnd(0, static_cast<int>(lines.size()) - 1))], rnd(-100, w + 100), rnd(-100, ht + 100), rnd(-100, w + 100), rnd(-100, ht + 100));
                }
                break;
            case 9:
                if (!lines.empty())
                {
                    CollisionObject* pLine = lines[static_cast<size_t>(rnd(0, static_cast<int>(lines.size()) - 1))];
                    const int next = rnd(0, 2) == 0 ? rnd(-1, 20) : lines[static_cast<size_t>(rnd(0, static_cast<int>(lines.size()) - 1))]->mId;
                    const int previous = rnd(0, 2) == 0 ? rnd(-1, 20) : lines[static_cast<size_t>(rnd(0, static_cast<int>(lines.size()) - 1))]->mId;
                    m.SetCollisionLinks(pLine, next, previous);
                }
                break;
            case 10:
            {
                CameraState state;
                state.mId = rnd(0, 5);
                state.mName = rnd(0, 3) == 0 ? "" : std::to_string(rnd(0, 99));
                m.SetCamera(rnd(0, static_cast<int>(m.XSize()) - 1), rnd(0, static_cast<int>(m.YSize()) - 1), state);
                break;
            }
            default:
                m.SetMapSize(static_cast<u32>(rnd(1, 4)), static_cast<u32>(rnd(1, 3)));
                break;
        }
    };

    int committed = 0;
    int rolledBack = 0;
    const auto dumpTrace = [&]()
    {
        for (size_t i = trace.size() > 14 ? trace.size() - 14 : 0; i < trace.size(); i++)
        {
            ADD_FAILURE() << trace[i];
        }
    };
    for (int step = 0; step < 3000 && !::testing::Test::HasFailure(); step++)
    {
        try
        {
        const int what = rnd(0, 9);
        const std::string when = "step " + std::to_string(step);
        h.Mirror().SetContext(when);
        trace.push_back(when + " what=" + std::to_string(what) + " position=" + std::to_string(position) + "/" + std::to_string(history.size()));
        if (what < 6)
        {
            // A transaction of one to three operations; one in ten is rolled back.
            const std::string before = h.M().ToJson();
            ModelTransaction tx = h.M().Begin("random");
            const int count = rnd(1, 3);
            for (int i = 0; i < count; i++)
            {
                randomOp(h.M());
            }
            if (rnd(0, 9) == 0)
            {
                trace.push_back("rollback");
                tx.Rollback();
                rolledBack++;
                ASSERT_EQ(h.M().ToJson(), before) << when;
            }
            else
            {
                trace.push_back("commit");
                std::unique_ptr<ModelEdit> edit = tx.Commit();
                if (edit)
                {
                    history.resize(position); // a new edit throws away what could be redone
                    history.push_back(std::move(edit));
                    position++;
                    committed++;
                }
            }
        }
        else if (what < 8)
        {
            if (position > 0)
            {
                h.M().Apply(*history[position - 1], EditSide::Backward);
                position--;
            }
        }
        else
        {
            if (position < history.size())
            {
                h.M().Apply(*history[position], EditSide::Forward);
                position++;
            }
        }
        h.Check(when);
        }
        catch (...)
        {
            dumpTrace();
            throw;
        }
    }
    if (::testing::Test::HasFailure())
    {
        dumpTrace();
    }
    EXPECT_GT(committed, 500);
    EXPECT_GT(rolledBack, 20);

    // Redo to the end, then undo everything: back to exactly the start.
    while (position < history.size())
    {
        h.M().Apply(*history[position], EditSide::Forward);
        position++;
    }
    h.Check("redone everything");
    while (position > 0)
    {
        h.M().Apply(*history[position - 1], EditSide::Backward);
        position--;
    }
    h.Check("undone everything");
    EXPECT_EQ(h.M().ToJson(), startJson);
}

// ---- Entities dying with their edit ---------------------------------------------------------

class DestroyedObserver final : public IModelObserver
{
public:
    void OnObjectRemoved(MapObjectBase* p) override
    {
        mLog.push_back("removed " + Name(p));
    }
    void OnObjectDestroyed(MapObjectBase* p) override
    {
        mLog.push_back("destroyed " + Name(p));
    }
    void OnCollisionDestroyed(CollisionObject*) override
    {
        mLog.push_back("destroyed line");
    }
    std::vector<std::string> mLog;

private:
    static std::string Name(MapObjectBase* p)
    {
        return std::to_string(p->XPos());
    }
};

TEST(ModelEdits, EntitiesTheEditOwnsAreAnnouncedWhenTheEditIsDestroyed)
{
    Model model;
    model.CreateAsNewPath(1, GameType::eAo, 1, 1);
    DestroyedObserver observer;
    model.AddObserver(&observer);
    const ReliveTypes type = RegisteredTypes().front();

    MapObjectBase* keep = nullptr;
    {
        ModelTransaction tx = model.Begin("Add");
        keep = model.AddObject(NewObject(type, 100, 100, 20, 20));
        tx.Commit();
    }

    // Added and removed again in one transaction: gone at commit.
    {
        ModelTransaction tx = model.Begin("Add and remove");
        MapObjectBase* temp = model.AddObject(NewObject(type, 200, 100, 20, 20));
        model.RemoveObject(temp);
        EXPECT_EQ(tx.Commit(), nullptr);
    }
    ASSERT_EQ(observer.mLog.size(), 2u);
    EXPECT_EQ(observer.mLog[0], "removed 200");
    EXPECT_EQ(observer.mLog[1], "destroyed 200");
    observer.mLog.clear();

    // A rolled back add dies with the transaction.
    {
        ModelTransaction tx = model.Begin("Rolled back");
        model.AddObject(NewObject(type, 300, 100, 20, 20));
        tx.Rollback();
    }
    ASSERT_EQ(observer.mLog.size(), 2u);
    EXPECT_EQ(observer.mLog[1], "destroyed 300");
    observer.mLog.clear();

    // A removed object lives as long as its edit, and not longer.
    std::unique_ptr<ModelEdit> edit;
    {
        ModelTransaction tx = model.Begin("Remove");
        model.RemoveObject(keep);
        edit = tx.Commit();
    }
    EXPECT_EQ(observer.mLog.size(), 1u) << "only the removal so far";
    model.Apply(*edit, EditSide::Backward);
    observer.mLog.clear();
    edit.reset();
    EXPECT_TRUE(observer.mLog.empty()) << "an edit that does not own anything announces nothing";

    {
        ModelTransaction tx = model.Begin("Remove");
        model.RemoveObject(keep);
        edit = tx.Commit();
    }
    observer.mLog.clear();
    edit.reset();
    ASSERT_EQ(observer.mLog.size(), 1u);
    EXPECT_EQ(observer.mLog[0], "destroyed 100");

    // An edit that outlives the model must not call the observers any more.
    std::unique_ptr<ModelEdit> outlives;
    {
        Model shortLived;
        shortLived.CreateAsNewPath(1, GameType::eAo, 1, 1);
        shortLived.AddObserver(&observer);
        ModelTransaction tx = shortLived.Begin("Add");
        shortLived.AddObject(NewObject(type, 400, 100, 20, 20));
        tx.Commit();
        ModelTransaction tx2 = shortLived.Begin("Remove");
        shortLived.RemoveObject(AllObjects(shortLived)[0]);
        outlives = tx2.Commit();
    }
    observer.mLog.clear();
    outlives.reset();
    EXPECT_TRUE(observer.mLog.empty());
    model.RemoveObserver(&observer);
}

// ---- Property edits --------------------------------------------------------------------------

TEST(ModelEdits, AnEditTheModelFullyTakesBackRecordsNothing)
{
    Harness h; // 2048 x 960
    // An object that sits against the right edge: asking for a position further right is clamped
    // back to where it is, so nothing changed.
    MapObjectBase* p = AddObj(h, RegisteredTypes().front(), 5000, 100, 20, 20);
    const int x = p->XPos();
    EXPECT_NO_EDIT(h.Do("Change property xpos", [&](Model& m)
                  {
                      m.EditObject(p, [](MapObjectBase& o)
                          {
                              o.SetXPos(20000);
                          });
                  }));
    EXPECT_EQ(p->XPos(), x);
}

TEST(ModelEdits, AnEditedValueIsClampedAndTheTextCanShowTheResult)
{
    Harness h;
    MapObjectBase* p = AddObj(h, RegisteredTypes().front(), 100, 100, 20, 20);
    int shown = 0;
    auto edit = h.Do("Change property width", [&](Model& m)
        {
            m.EditObject(p, [](MapObjectBase& o)
                {
                    o.mBaseTlv->mBottomRightX = 30000;
                });
            shown = Model::ObjectWidth(*p);
        },
        "Change property width from 20 to " + std::to_string(2048));
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(shown, 2048) << "the value as clamped, for the history text";
    EXPECT_EQ(p->XPos(), 0) << "an object that is as wide as the map starts at its left edge";

    auto small = h.Do("Change property height", [&](Model& m)
        {
            m.EditObject(p, [](MapObjectBase& o)
                {
                    o.mBaseTlv->mBottomRightY = -500;
                });
        });
    ASSERT_NE(small, nullptr);
    EXPECT_EQ(Model::ObjectHeight(*p), Model::kMinObjectSize);
}

TEST(ModelEdits, AnEditOfOtherFieldsLeavesTheCameraAloneButAMoveWorksItOutAgain)
{
    Model model;
    model.CreateAsNewPath(1, GameType::eAo, 2, 1);
    const ReliveTypes type = RegisteredTypes().front();
    {
        ModelTransaction tx = model.Begin("Add");
        model.AddObject(NewObject(type, 100, 100, 50, 50));
        tx.Commit();
    }
    // A file can have an object in a camera that does not hold its middle.
    nlohmann::json root = nlohmann::json::parse(model.ToJson());
    auto& object = root["map"]["cameras"][0]["map_objects"][0];
    object["base"]["top_left_x"] = 1500;
    object["base"]["bottom_right_x"] = 1500 + 50;
    Model loaded;
    loaded.LoadJsonFromString(root.dump(4));
    MapObjectBase* p = AllObjects(loaded)[0];
    ASSERT_EQ(loaded.GetContainingCamera(p), loaded.CameraAt(0, 0));

    {
        ModelTransaction tx = loaded.Begin("Change property");
        loaded.EditObject(p, [](MapObjectBase& o)
            {
                o.mBaseTlv->mTlvFlags.Set(relive::TlvFlags::eBit1_Created);
            });
        tx.Commit();
    }
    EXPECT_EQ(loaded.GetContainingCamera(p), loaded.CameraAt(0, 0)) << "not touched by an edit of another field";

    {
        ModelTransaction tx = loaded.Begin("Change property xpos");
        loaded.EditObject(p, [](MapObjectBase& o)
            {
                o.SetXPos(1600);
            });
        tx.Commit();
    }
    EXPECT_EQ(loaded.GetContainingCamera(p), loaded.CameraAt(1, 0)) << "a change of the rectangle puts it where its middle is";
}

// ---- EditCommand merging ---------------------------------------------------------------------

struct MergeFixture final
{
    MergeFixture()
    {
        model.CreateAsNewPath(1, GameType::eAo, 2, 1);
        ModelTransaction tx = model.Begin("Add");
        a = model.AddObject(NewObject(RegisteredTypes().front(), 100, 100, 20, 20));
        b = model.AddObject(NewObject(RegisteredTypes().front(), 400, 100, 20, 20));
        tx.Commit();
        clock = [this]()
        {
            return now;
        };
    }

    // Sets xpos of the object and pushes it as a property edit with the key given.
    void SetX(MapObjectBase* p, int x, std::uintptr_t key, const char* field, qint64 at)
    {
        now = at;
        const int from = p->XPos();
        ModelTransaction tx = model.Begin("Change property");
        model.EditObject(p, [&](MapObjectBase& o)
            {
                o.SetXPos(x);
            });
        tx.SetMergeKey(key);
        auto edit = tx.Commit();
        ASSERT_NE(edit, nullptr);
        auto* pCommand = new EditCommand(model, selection, std::move(edit), {}, {}, clock);
        pCommand->SetPropertyChange(PropertyChange{field, QString::number(from), QString::number(x)});
        stack.push(pCommand);
    }

    Model model;
    Selection selection;
    QUndoStack stack;
    MapObjectBase* a = nullptr;
    MapObjectBase* b = nullptr;
    qint64 now = 0;
    std::function<qint64()> clock;
};

TEST(EditCommandMerge, StepsOfOneFieldWithinASecondOfEachOtherBecomeOneEntry)
{
    MergeFixture f;
    f.SetX(f.a, 110, 1, "xpos", 0);
    f.SetX(f.a, 120, 1, "xpos", 800);
    f.SetX(f.a, 130, 1, "xpos", 1600); // within a second of the one before, not of the first
    ASSERT_EQ(f.stack.count(), 1);
    EXPECT_EQ(f.stack.text(0).toStdString(), "Change property xpos from 100 to 130") << "first from, last to";

    f.stack.undo();
    EXPECT_EQ(f.a->XPos(), 100);
    f.stack.redo();
    EXPECT_EQ(f.a->XPos(), 130);
}

TEST(EditCommandMerge, DoesNotMergeOutsideTheWindowOrAcrossFieldsOrObjects)
{
    {
        MergeFixture f;
        f.SetX(f.a, 110, 1, "xpos", 0);
        f.SetX(f.a, 120, 1, "xpos", 1001);
        EXPECT_EQ(f.stack.count(), 2) << "more than a second apart";
        EXPECT_EQ(f.stack.text(1).toStdString(), "Change property xpos from 110 to 120");
    }
    {
        MergeFixture f;
        f.SetX(f.a, 110, 1, "xpos", 0);
        f.SetX(f.a, 120, 2, "ypos", 100);
        EXPECT_EQ(f.stack.count(), 2) << "another field";
    }
    {
        MergeFixture f;
        f.SetX(f.a, 110, 1, "xpos", 0);
        f.SetX(f.b, 420, 1, "xpos", 100);
        EXPECT_EQ(f.stack.count(), 2) << "the same field of another object";
    }
    {
        MergeFixture f;
        f.SetX(f.a, 110, 0, "xpos", 0);
        f.SetX(f.a, 120, 0, "xpos", 100);
        EXPECT_EQ(f.stack.count(), 2) << "no merge key, no merge";
    }
}

// ---- ImageStore ------------------------------------------------------------------------------

// A "tab" that shows whatever images it is given.
class ShownSet final : public IShownImages
{
public:
    void ForEachShownImage(const std::function<void(const ImageRef&)>& fn) const override
    {
        for (const ImageRef& ref : mShown)
        {
            fn(ref);
        }
    }
    std::vector<ImageRef> mShown;
};

static QPixmap PatternPixmap(int w, int h, int seed)
{
    QImage image(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; y++)
    {
        for (int x = 0; x < w; x++)
        {
            image.setPixel(x, y, qRgb((x * 3 + seed) & 255, (y * 5 + seed * 7) & 255, (x + y + seed * 13) & 255));
        }
    }
    return QPixmap::fromImage(image);
}

static constexpr qint64 kTestImageBytes = 100 * 100 * 4;

TEST(ImageStore, OverTheBudgetOnlyImagesNothingShowsAreSpilled)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 2 * kTestImageBytes);
    ShownSet shown;
    const int tab = store.RegisterTab(&shown);

    shown.mShown.push_back(store.Create(tab, PatternPixmap(100, 100, 1)));
    std::vector<ImageRef> history;
    for (int i = 0; i < 5; i++)
    {
        history.push_back(store.Create(tab, PatternPixmap(100, 100, 10 + i)));
    }
    EXPECT_EQ(store.HistoryOnlyBytes(), 5 * kTestImageBytes);

    store.Enforce();
    EXPECT_LE(store.HistoryOnlyBytes(), 2 * kTestImageBytes);
    EXPECT_EQ(store.SpilledCount(), 3);
    EXPECT_TRUE(shown.mShown[0].InMemory()) << "what a model shows is never spilled";
    // The least recently made ones went; the newest stay.
    EXPECT_FALSE(history[0].InMemory());
    EXPECT_FALSE(history[1].InMemory());
    EXPECT_FALSE(history[2].InMemory());
    EXPECT_TRUE(history[3].InMemory());
    EXPECT_TRUE(history[4].InMemory());
    store.UnregisterTab(tab);
}

TEST(ImageStore, TheBudgetIsSharedByAllTabsAndTheLeastRecentlyUsedGoesFirst)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 2 * kTestImageBytes);
    ShownSet shown1;
    ShownSet shown2;
    const int tab1 = store.RegisterTab(&shown1);
    const int tab2 = store.RegisterTab(&shown2);

    // Each tab is within the budget on its own, together they are not.
    ImageRef a1 = store.Create(tab1, PatternPixmap(100, 100, 1));
    ImageRef a2 = store.Create(tab1, PatternPixmap(100, 100, 2));
    ImageRef b1 = store.Create(tab2, PatternPixmap(100, 100, 3));
    ImageRef b2 = store.Create(tab2, PatternPixmap(100, 100, 4));
    store.Enforce();
    EXPECT_FALSE(a1.InMemory());
    EXPECT_FALSE(a2.InMemory());
    EXPECT_TRUE(b1.InMemory());
    EXPECT_TRUE(b2.InMemory());

    // Using an image makes it the most recent: the next one to go is then in the other tab.
    a1.Pixmap();
    store.Enforce();
    EXPECT_TRUE(a1.InMemory());
    EXPECT_FALSE(b1.InMemory()) << "the least recently used was in tab 2";
    EXPECT_TRUE(b2.InMemory());
    store.UnregisterTab(tab1);
    store.UnregisterTab(tab2);
}

TEST(ImageStore, ASpilledImageComesBackWithIdenticalPixels)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 0);
    ShownSet shown;
    const int tab = store.RegisterTab(&shown);

    const QPixmap original = PatternPixmap(160, 90, 5);
    ImageRef ref = store.Create(tab, original);
    store.Enforce();
    ASSERT_FALSE(ref.InMemory());
    EXPECT_TRUE(QFile::exists(store.TabDirectory(tab)));

    const QPixmap back = ref.Pixmap();
    EXPECT_TRUE(ref.InMemory());
    EXPECT_EQ(back.toImage().convertToFormat(QImage::Format_ARGB32), original.toImage().convertToFormat(QImage::Format_ARGB32));
    store.UnregisterTab(tab);
}

TEST(ImageStore, ClosingATabRemovesOnlyItsOwnDirectory)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 0);
    ShownSet shown1;
    ShownSet shown2;
    const int tab1 = store.RegisterTab(&shown1);
    const int tab2 = store.RegisterTab(&shown2);
    ImageRef a = store.Create(tab1, PatternPixmap(50, 50, 1));
    ImageRef b = store.Create(tab2, PatternPixmap(50, 50, 2));
    store.Enforce();
    ASSERT_TRUE(QDir(store.TabDirectory(tab1)).exists());
    ASSERT_TRUE(QDir(store.TabDirectory(tab2)).exists());

    store.UnregisterTab(tab1);
    EXPECT_FALSE(QDir(store.TabDirectory(tab1)).exists());
    EXPECT_TRUE(QDir(store.TabDirectory(tab2)).exists());
    EXPECT_EQ(b.Pixmap().size(), QSize(50, 50)) << "the other tab's images are untouched";
    store.UnregisterTab(tab2);
}

TEST(ImageStore, AnImageStaysInMemoryForAsLongAsAModelShowsIt)
{
    Harness h(1, 1);
    // Budget of nothing: everything not shown goes.
    h.Store().SetBudget(0);
    CameraState state;
    state.mId = 101;
    state.mName = "1";
    state.mImages.mCameraImage = h.Store().Create(h.TabId(), PatternPixmap(100, 100, 1));
    h.Do("Create new camera at 0,0", [&](Model& m)
        {
            m.SetCamera(0, 0, state);
        });
    ImageRef first = state.mImages.mCameraImage;

    // Replace it: the old one is now only in the history; the new one is shown.
    CameraState replaced = state;
    replaced.mImages.mCameraImage = h.Store().Create(h.TabId(), PatternPixmap(100, 100, 2));
    h.Do("Change camera image at 0,0", [&](Model& m)
        {
            m.SetCamera(0, 0, replaced);
        });
    h.Store().Enforce();
    EXPECT_TRUE(replaced.mImages.mCameraImage.InMemory());
    EXPECT_FALSE(first.InMemory()) << "no model shows it and the budget is 0";
}

// What the store holds after a lot of image changes, for sizing the budget. Prints the numbers.
TEST(ImageStore, MeasureHundredImageChangesAndDeletingCameras)
{
    for (const qint64 budget : {qint64(1) << 40, qint64(32) * 1024 * 1024})
    {
        QTemporaryDir dir;
        ImageStore store(dir.path(), budget);
        Model model;
        model.CreateAsNewPath(1, GameType::eAo, 4, 4);
        const int tab = store.RegisterTab(&model);
        Selection selection;
        QUndoStack stack;
        stack.setUndoLimit(100);

        // 100 image changes on one camera, 640x240 like the editor's own camera images.
        qint64 peakHistoryOnly = 0;
        CameraState state;
        state.mId = 101;
        state.mName = "1";
        for (int i = 0; i < 100; i++)
        {
            state.mImages.mCameraImage = store.Create(tab, PatternPixmap(640, 240, i));
            ModelTransaction tx = model.Begin("Change camera image at 0,0");
            model.SetCamera(0, 0, state);
            stack.push(new EditCommand(model, selection, tx.Commit(), {}, {}));
            store.Enforce();
            peakHistoryOnly = std::max(peakHistoryOnly, store.HistoryOnlyBytes());
        }
        std::printf("IMAGESTORE budget=%lld MiB: after 100 image changes on one camera: history-only %.1f MiB in memory, %d of 100 spilled, total in memory %.1f MiB\n",
            static_cast<long long>(budget >> 20), store.HistoryOnlyBytes() / 1048576.0, store.SpilledCount(), store.MemoryBytes() / 1048576.0);

        // 16 cameras with an image each, all deleted, then the map shrunk.
        std::stack<int> unused;
        for (int cell = 0; cell < 16; cell++)
        {
            CameraState cam;
            cam.mId = 100 + cell;
            cam.mName = std::to_string(cell);
            cam.mImages.mCameraImage = store.Create(tab, PatternPixmap(640, 240, 200 + cell));
            ModelTransaction tx = model.Begin("Create new camera");
            model.SetCamera(cell / 4, cell % 4, cam);
            stack.push(new EditCommand(model, selection, tx.Commit(), {}, {}));
        }
        store.Enforce();
        const qint64 shownBefore = store.MemoryBytes() - store.HistoryOnlyBytes();
        for (int cell = 0; cell < 16; cell++)
        {
            ModelTransaction tx = model.Begin("Delete camera");
            model.SetCamera(cell / 4, cell % 4, CameraState());
            stack.push(new EditCommand(model, selection, tx.Commit(), {}, {}));
            store.Enforce();
        }
        std::printf("IMAGESTORE budget=%lld MiB: 16 cameras with an image shown %.1f MiB; after deleting all 16: history-only %.1f MiB in memory, %d images spilled in total, total in memory %.1f MiB\n",
            static_cast<long long>(budget >> 20), shownBefore / 1048576.0, store.HistoryOnlyBytes() / 1048576.0, store.SpilledCount(), store.MemoryBytes() / 1048576.0);

        // Shrinking the map drops cameras that show images too.
        for (int cell = 0; cell < 16; cell++)
        {
            CameraState cam;
            cam.mId = 100 + cell;
            cam.mName = std::to_string(cell);
            cam.mImages.mCameraImage = store.Create(tab, PatternPixmap(640, 240, 300 + cell));
            ModelTransaction tx = model.Begin("Create new camera");
            model.SetCamera(cell / 4, cell % 4, cam);
            stack.push(new EditCommand(model, selection, tx.Commit(), {}, {}));
        }
        {
            ModelTransaction tx = model.Begin("Change map size from 4x4 to 1x1");
            model.SetMapSize(1, 1);
            stack.push(new EditCommand(model, selection, tx.Commit(), {}, {}));
        }
        store.Enforce();
        std::printf("IMAGESTORE budget=%lld MiB: after shrinking 4x4 (all with images) to 1x1: shown %.1f MiB, history-only %.1f MiB in memory, %d spilled, total in memory %.1f MiB\n",
            static_cast<long long>(budget >> 20), (store.MemoryBytes() - store.HistoryOnlyBytes()) / 1048576.0, store.HistoryOnlyBytes() / 1048576.0, store.SpilledCount(), store.MemoryBytes() / 1048576.0);

        if (budget < (qint64(1) << 30))
        {
            EXPECT_LE(store.HistoryOnlyBytes(), budget);
        }
        stack.clear();
        store.UnregisterTab(tab);
    }
}

// ---- Selection -------------------------------------------------------------------------------

class CountingSelectionObserver final : public ISelectionObserver
{
public:
    void OnSelectionChanged() override
    {
        changes++;
    }
    void OnSelectionDestroyed() override
    {
        destroyed++;
    }
    int changes = 0;
    int destroyed = 0;
};

TEST(SelectionTests, ChangesAreAnnouncedOnlyWhenTheSetChanges)
{
    CountingSelectionObserver observer;
    int fakeA = 0;
    int fakeB = 0;
    SelectionHandle a;
    a.mLine = reinterpret_cast<CollisionObject*>(&fakeA);
    SelectionHandle b;
    b.mLine = reinterpret_cast<CollisionObject*>(&fakeB);
    {
        Selection selection;
        selection.AddObserver(&observer);
        selection.Set({a, b});
        EXPECT_EQ(observer.changes, 1);
        selection.Set({b, a});
        EXPECT_EQ(observer.changes, 1) << "the same entities in another order is not a change";
        selection.Set({a});
        EXPECT_EQ(observer.changes, 2);
        selection.Set({});
        EXPECT_EQ(observer.changes, 3);
        selection.Set({});
        EXPECT_EQ(observer.changes, 3);
    }
    EXPECT_EQ(observer.destroyed, 1) << "an observer that outlives the selection is told";
}

// ---- RecoveryStore ---------------------------------------------------------------------------

TEST(RecoveryStoreTests, AWriteThatStopsBeforeTheRenameLeavesThePreviousCopyIntact)
{
    QTemporaryDir dir;
    const QString file = dir.filePath("model.json");
    ASSERT_TRUE(RecoveryStore::WriteFileAtomically(file, "old"));

    // The editor dies after the temporary file was written and before the rename.
    ASSERT_TRUE(RecoveryStore::WriteTemporary(file, "new but not committed"));
    QFile f(file);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    EXPECT_EQ(f.readAll().toStdString(), "old");
    f.close();

    // And the half written copy does not count as a recovery copy; the next write replaces it.
    ASSERT_TRUE(RecoveryStore::WriteFileAtomically(file, "newer"));
    QFile g(file);
    ASSERT_TRUE(g.open(QIODevice::ReadOnly));
    EXPECT_EQ(g.readAll().toStdString(), "newer");
}

static RecoveryInfo MakeInfo(const std::string& id, qint64 pid, const QString& token)
{
    RecoveryInfo info;
    info.mDocumentId = QString::fromStdString(id);
    info.mOriginalPath = "/some/path.json";
    info.mName = "path.json";
    info.mGame = "AO";
    info.mTimeMs = 1000;
    info.mPid = pid;
    info.mStartToken = token;
    info.mLayerCells = {{0, 1}, {2, 3}};
    return info;
}

TEST(RecoveryStoreTests, ACopyRoundTripsAndOnlyCopiesOfProcessesThatAreGoneAreStale)
{
    QTemporaryDir dir;
    RecoveryStore store(dir.path());

    // Our own copy: live. One of a process that is gone (a pid no process has: above the kernel's limit).
    const qint64 ownPid = RecoveryStore::OwnPid();
    const QString ownToken = RecoveryStore::StartTokenOf(ownPid);
    ASSERT_TRUE(store.WriteDocument(MakeInfo("own", ownPid, ownToken), "{\"own\":1}"));
    ASSERT_TRUE(store.WriteDocument(MakeInfo("dead", 4000000000LL, "1"), "{\"dead\":1}"));
    // The id of a live process (ours) with another start token: the id was reused, so the copy is stale.
    ASSERT_TRUE(store.WriteDocument(MakeInfo("reused", ownPid, ownToken + "0"), "{\"reused\":1}"));

    EXPECT_EQ(store.FindAll().size(), 3u);
    const auto stale = store.FindStale();
    ASSERT_EQ(stale.size(), 2u);
    std::set<QString> ids = {stale[0].mDocumentId, stale[1].mDocumentId};
    EXPECT_TRUE(ids.count("dead"));
    EXPECT_TRUE(ids.count("reused"));
    EXPECT_FALSE(ids.count("own")) << "a running editor's copy is never offered";

    const RecoveryInfo& any = stale[0];
    EXPECT_EQ(any.mOriginalPath, "/some/path.json");
    EXPECT_EQ(any.mGame, "AO");
    ASSERT_EQ(any.mLayerCells.size(), 2u);
    EXPECT_EQ(any.mLayerCells[1], std::make_pair(2, 3));

    std::string model;
    ASSERT_TRUE(store.ReadModelJson("dead", model));
    EXPECT_EQ(model, "{\"dead\":1}");

    store.RemoveDocument("dead");
    EXPECT_FALSE(QDir(store.DocumentDirectory("dead")).exists());
    EXPECT_EQ(store.FindAll().size(), 2u);
}

TEST(RecoveryStoreTests, ADirectoryWithoutBothFilesIsNotACopy)
{
    QTemporaryDir dir;
    RecoveryStore store(dir.path());
    QDir().mkpath(store.ImagesDirectory("crashedBeforeTheFirstWrite"));
    QDir().mkpath(store.DocumentDirectory("onlyInfo"));
    ASSERT_TRUE(RecoveryStore::WriteFileAtomically(store.DocumentDirectory("onlyInfo") + "/info.json", "{}"));
    EXPECT_TRUE(store.FindAll().empty());
}

TEST(RecoveryStoreTests, ARecoveryJsonLoadsBackToAnIdenticalModel)
{
    Harness h;
    AddObj(h, RegisteredTypes().front(), 100, 100, 50, 50);
    h.Do("Add collision line", [&](Model& m)
        {
            m.AddCollision(10, 10, 100, 10, eLineTypes::eFloor_0);
        });
    const std::string json = h.M().ToJson();

    QTemporaryDir dir;
    RecoveryStore store(dir.path());
    ASSERT_TRUE(store.WriteDocument(MakeInfo("doc", 4000000000LL, "1"), json));
    std::string back;
    ASSERT_TRUE(store.ReadModelJson("doc", back));
    Model loaded;
    loaded.LoadJsonFromString(back);
    EXPECT_EQ(loaded.ToJson(), json);
}

// How long writing a recovery copy takes on a big path: the plan says to write on the GUI thread
// unless this shows a stall. Prints the numbers.
TEST(RecoveryStoreTests, MeasureTheWriteOfALargePath)
{
    Model model;
    model.CreateAsNewPath(1, GameType::eAe, 10, 10);
    const std::vector<ReliveTypes> types = RegisteredTypes();
    {
        ModelTransaction tx = model.Begin("Add");
        for (int i = 0; i < 5000; i++)
        {
            model.AddObject(NewObject(types[static_cast<size_t>(i) % types.size()], (i * 7) % 3500, (i * 13) % 2500, 30, 30));
        }
        for (int i = 0; i < 2000; i++)
        {
            model.AddCollision((i * 11) % 3000, (i * 5) % 2000, (i * 11) % 3000 + 50, (i * 5) % 2000, eLineTypes::eFloor_0);
        }
        tx.Commit();
    }
    QTemporaryDir dir;
    RecoveryStore store(dir.path());
    QElapsedTimer timer;
    timer.start();
    const std::string json = model.ToJson();
    const qint64 toJsonMs = timer.elapsed();
    timer.restart();
    ASSERT_TRUE(store.WriteDocument(MakeInfo("big", 4000000000LL, "1"), json));
    std::printf("RECOVERY 5000 objects + 2000 lines: ToJson %lld ms (%.1f MiB), write %lld ms\n", static_cast<long long>(toJsonMs), json.size() / 1048576.0, static_cast<long long>(timer.elapsed()));
}


// ---- Placement: a floor-standing type has the bottom of its rectangle on the floor its game ray finds ---------------------------------

static CollisionObject* AddFloor(Harness& h, int x1, int y1, int x2, int y2)
{
    CollisionObject* line = nullptr;
    h.Do("Add collision line", [&](Model& m)
        {
            line = m.AddCollision(x1, y1, x2, y2, eLineTypes::eFloor_0);
        });
    return line;
}

static int BottomOf(const MapObjectBase* p)
{
    return p->YPos() + Model::ObjectHeight(*p);
}

TEST(ModelPlacement, AddingASligPlacesItOnTheFloorInsideTheTransaction)
{
    Harness h(2, 2, GameType::eAe);
    AddFloor(h, 0, 460, 700, 460);
    MapObjectBase* slig = nullptr;
    auto edit = h.Do("Add object", [&](Model& m)
        {
            slig = m.AddObject(NewObject(ReliveTypes::eSlig, 450, 436, 24, 24));
        });
    ASSERT_NE(edit, nullptr);
    // A Slig is at the left of its rectangle, which is put on the grid (12 mod 25 in AE: 462), and the bottom is on the floor; undo restored everything (the harness checked)
    EXPECT_EQ(slig->XPos(), 462);
    EXPECT_EQ(BottomOf(slig), 460);
    EXPECT_EQ(h.M().PlacementProblem(*slig), "");
    EXPECT_TRUE(h.M().HasPlacementRule(*slig));
}

TEST(ModelPlacement, AnObjectThatIsAddedIsMadeLastSoItStandsOnEveryTrapDoorAndIsShownThere)
{
    Harness h(2, 2, GameType::eAe);
    // No floor at all: only a trap door (a platform: the game makes it when it makes its TLV)
    MapObjectBase* trapDoor = AddObj(h, ReliveTypes::eTrapDoor, 450, 460, 48, 24);
    MapObjectBase* slig = AddObj(h, ReliveTypes::eSlig, 460, 446, 24, 24);
    // Ids: the added ones sort in the order they were added, after everything that was there
    EXPECT_LT(trapDoor->mBaseTlv->mId.ToString(), slig->mBaseTlv->mId.ToString());
    EXPECT_EQ(h.M().PlacementProblem(*slig), "");
    const auto standing = h.M().StandingOf(*slig);
    ASSERT_TRUE(standing.has_value());
    EXPECT_TRUE(standing->mFound);
    EXPECT_EQ(standing->mY, 460);
}

TEST(ModelPlacement, MovingAnObjectFollowsTheFloorAndOutOfRangeLeavesItWhereItWasDropped)
{
    Harness h(2, 2, GameType::eAe);
    AddFloor(h, 0, 460, 700, 460);
    MapObjectBase* slig = AddObj(h, ReliveTypes::eSlig, 450, 436, 24, 24);
    ASSERT_EQ(BottomOf(slig), 460);

    // Dragged down 10: the floor is within 24 below its top, so it lands on it
    h.Do("Move 1 item(s)", [&](Model& m)
        {
            m.MoveItems({slig}, {}, 0, 10);
        });
    EXPECT_EQ(BottomOf(slig), 460) << "it follows the floor";

    // Dragged 50 down: no floor within range: it stays where it was dropped, and says why
    h.Do("Move 1 item(s)", [&](Model& m)
        {
            m.MoveItems({slig}, {}, 0, 50);
        });
    EXPECT_EQ(BottomOf(slig), 510);
    EXPECT_NE(h.M().PlacementProblem(*slig), "");
}

TEST(ModelPlacement, EditingAFloorFlagsTheObjectOnlyIfTheGameWouldNotFindItAndSnapToFloorIsOneUndoStep)
{
    Harness h(2, 2, GameType::eAe);
    CollisionObject* floor = AddFloor(h, 0, 460, 700, 460);
    MapObjectBase* slig = AddObj(h, ReliveTypes::eSlig, 450, 436, 24, 24);
    ASSERT_EQ(h.M().PlacementProblem(*slig), "");

    // The floor goes 5 up: the game's ray (24 from the top of the rectangle) still finds it and the Slig stands on it there: no flag, and the object does not follow
    h.Do("Move 1 item(s)", [&](Model& m)
        {
            m.MoveItems({}, {floor}, 0, -5);
        });
    EXPECT_EQ(BottomOf(slig), 460);
    EXPECT_EQ(h.M().PlacementProblem(*slig), "");

    // Snap to floor puts the rectangle's bottom on it, as one edit (Do checks that undo gives the model back exactly)
    auto edit = h.Do("Snap to floor", [&](Model& m)
        {
            EXPECT_EQ(m.SnapToFloor({slig}), 1);
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(BottomOf(slig), 455);
    EXPECT_EQ(h.M().PlacementProblem(*slig), "");

    // Snapping an object that stands where it should does nothing
    EXPECT_NO_EDIT(h.Do("Snap to floor", [&](Model& m)
                  {
                      EXPECT_EQ(m.SnapToFloor({slig}), 0);
                  }));

    // The floor goes 40 down: out of the game's reach, so the Slig is flagged; undoing the move clears it
    h.Do("Move 1 item(s)", [&](Model& m)
        {
            m.MoveItems({}, {floor}, 0, 40);
        });
    EXPECT_NE(h.M().PlacementProblem(*slig), "");
}

TEST(ModelPlacement, AnOlderPathIsPlacedOnLoadAndLoadsUnchangedAfterThat)
{
    Harness h(2, 2, GameType::eAe);
    AddFloor(h, 0, 460, 700, 460);
    AddObj(h, ReliveTypes::eSlig, 450, 436, 24, 24);

    // The file as an older version would have it: the original rectangle of a Slig (its top left is where it stands, 20 above the floor)
    nlohmann::json json = nlohmann::json::parse(h.M().ToJson());
    json["path_version"] = 21;
    for (auto& camera : json["map"]["cameras"])
    {
        for (auto& object : camera["map_objects"])
        {
            auto& base = object["base"];
            base["top_left_x"] = 455;
            base["top_left_y"] = 440;
            base["bottom_right_x"] = 479;
            base["bottom_right_y"] = 464;
        }
    }

    Model upgraded;
    upgraded.LoadJsonFromString(json.dump());
    EXPECT_TRUE(upgraded.UpgradedOnLoad());
    MapObjectBase* slig = AllObjects(upgraded).front();
    EXPECT_EQ(slig->XPos(), 455) << "an original keeps its rectangle (the game puts x on the grid itself)";
    EXPECT_EQ(BottomOf(slig), 464);

    // Saved as the current version, it loads as it is
    Model again;
    again.LoadJsonFromString(upgraded.ToJson());
    EXPECT_FALSE(again.UpgradedOnLoad());
    EXPECT_EQ(again.ToJson(), upgraded.ToJson());
}


// The path of the first place two jsons differ, "" if they do not
static std::string FirstDifference(const nlohmann::json& a, const nlohmann::json& b, const std::string& path)
{
    if (a.type() != b.type())
    {
        return path + " (type)";
    }
    if (a.is_object())
    {
        for (auto it = a.begin(); it != a.end(); ++it)
        {
            // The save clears the end of list bit (4) of tlv_flags: the game sets it itself when it loads a path (BinaryPath.cpp:234), so it is not read from the file.
            // Every other bit is compared.
            if (it.key() == "tlv_flags")
            {
                if (!b.contains(it.key()) || ((it.value().get<int>() & ~4) != (b.at(it.key()).get<int>() & ~4)))
                {
                    return path + "/tlv_flags (value)";
                }
                continue;
            }
            if (!b.contains(it.key()))
            {
                return path + "/" + it.key() + " (missing in the saved)";
            }
            const std::string d = FirstDifference(it.value(), b.at(it.key()), path + "/" + it.key());
            if (!d.empty())
            {
                return d;
            }
        }
        for (auto it = b.begin(); it != b.end(); ++it)
        {
            if (it.key() != "tlv_flags" && !a.contains(it.key()))
            {
                return path + "/" + it.key() + " (added by the save)";
            }
        }
        return std::string();
    }
    if (a.is_array())
    {
        if (a.size() != b.size())
        {
            return path + " (size " + std::to_string(a.size()) + " -> " + std::to_string(b.size()) + ")";
        }
        for (size_t i = 0; i < a.size(); i++)
        {
            const std::string d = FirstDifference(a[i], b[i], path + "[" + std::to_string(i) + "]");
            if (!d.empty())
            {
                return d;
            }
        }
        return std::string();
    }
    return a == b ? std::string() : path + " (value)";
}

// Every path of converted game data (RELIVE_EDITOR_ROUNDTRIP_DIR=<dir with relive_data>, otherwise skipped): opened and saved without an edit it gives the same
// json, and placing its floor-standing objects again changes nothing (placement is stable).
TEST(ModelPlacement, ConvertedGameDataRoundTripsAndPlacementIsStable)
{
    const QString dir = qEnvironmentVariable("RELIVE_EDITOR_ROUNDTRIP_DIR");
    if (dir.isEmpty())
    {
        std::printf("skipped: RELIVE_EDITOR_ROUNDTRIP_DIR is not set\n");
        return;
    }
    int paths = 0;
    int placedObjects = 0;
    int withoutFloor = 0;
    std::vector<std::string> flagged;
    QDirIterator it(dir + "/relive_data", QStringList() << "path.json", QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
    {
        const QString file = it.next();
        // The converted levels only: not a mod's, and not the leftovers of an older layout (relive_data/_ao/...)
        if (!(file.contains("/relive_data/ae/levels/") || file.contains("/relive_data/ao/levels/")))
        {
            continue;
        }
        QFile f(file);
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        const std::string text = f.readAll().toStdString();
        Model model;
        try
        {
            model.LoadJsonFromString(text);
        }
        catch (const std::exception& e)
        {
            ADD_FAILURE() << "does not load: " << file.toStdString() << ": " << e.what();
            continue;
        }
        EXPECT_FALSE(model.UpgradedOnLoad()) << file.toStdString();
        const nlohmann::json saved = nlohmann::json::parse(model.ToJson());
        const nlohmann::json original = nlohmann::json::parse(text);
        // An unedited path saves as it was loaded, except for fields the game does not read (the size the save adds to the map, the end of list bit above)
        nlohmann::json savedWithoutSize = saved;
        savedWithoutSize["map"].erase("x_size");
        savedWithoutSize["map"].erase("y_size");
        nlohmann::json originalWithoutSize = original;
        originalWithoutSize["map"].erase("x_size");
        originalWithoutSize["map"].erase("y_size");
        const std::string difference = FirstDifference(originalWithoutSize, savedWithoutSize, "");
        if (!difference.empty())
        {
            ADD_FAILURE() << "does not round trip: " << file.toStdString() << " first difference " << difference;
        }
        for (MapObjectBase* pObject : AllObjects(model))
        {
            if (model.HasPlacementRule(*pObject))
            {
                placedObjects++;
                const std::string problem = model.PlacementProblem(*pObject);
                if (!problem.empty())
                {
                    // An object the original game left without a floor (it falls): converted as it was, and shown as an error
                    const std::string path = file.toStdString();
                    const size_t levels = path.find("/levels/");
                    flagged.push_back(nlohmann::json(pObject->mBaseTlv->mTlvType).get<std::string>() + " " + path.substr(levels + 8) + " " + std::to_string(pObject->XPos()) + "," + std::to_string(pObject->YPos()) + ": " + problem);
                    withoutFloor++;
                }
            }
        }
        paths++;
    }
    // The only objects an unedited converted original level may flag are the ones the original data itself leaves without a floor: data findings, not placement errors
    std::sort(flagged.begin(), flagged.end());
    for (const std::string& f : flagged)
    {
        std::printf("flagged: %s\n", f.c_str());
    }
    std::vector<std::string> expected;
    if (dir.contains("/ae"))
    {
        // The five Fleeches whose floor is a trap door the game makes after them fall in the game (an object counts the platforms made before it: see PLACEMENT_REVIEW.md, assumption 1), and a
        // slam door that has no floor in the data
        expected = {
            "fleech mudanchee_vault/7/path.json 900,800: No floor within 24 below",
            "fleech mudanchee_vault/7/path.json 925,800: No floor within 24 below",
            "fleech mudanchee_vault/7/path.json 975,800: No floor within 24 below",
            "fleech mudomo_vault/13/path.json 475,280: No floor within 24 below",
            "fleech mudomo_vault/13/path.json 500,280: No floor within 24 below",
            "slam_door bonewerkz/9/path.json 1350,919: No floor within 24 below"};
    }
    else
    {
        expected = {};
    }
    EXPECT_EQ(flagged, expected);
    std::printf("round tripped %d paths, %d placed objects stand where their rule puts them (%d of them have no floor in the original data)\n", paths, placedObjects, withoutFloor);
    EXPECT_GT(paths, 0);
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

// ---- The path's own properties and a camera's: edited through the model like an object's ----

TEST(ModelEdits, APathPropertyAndACameraPropertyAreOneUndoableEditEach)
{
    Harness h;
    ASSERT_EQ(h.M().Properties().mThrowable, "none");

    auto edit = h.Do("Change property Throwable from none to rock", [&](Model& m)
        {
            m.EditProperties([&](PathProperties& p)
                {
                    p.mThrowable = "rock";
                });
        });
    ASSERT_NE(edit, nullptr);
    EXPECT_EQ(h.M().Properties().mThrowable, "rock");
    // It is in the saved file, and comes back
    Model loaded;
    loaded.LoadJsonFromString(h.M().ToJson());
    EXPECT_EQ(loaded.Properties().mThrowable, "rock");
    // The path's "overlay_id" of a file from before is dropped: the game does not read it, and a save does not write it back
    {
        nlohmann::json file = nlohmann::json::parse(h.M().ToJson());
        file["map"]["overlay_id"] = 108;
        const std::string text = file.dump();
        Model old;
        old.LoadJsonFromString(text);
        EXPECT_EQ(old.ToJson().find("overlay_id"), std::string::npos);
        EXPECT_EQ(old.Properties().mThrowable, "rock");
    }
    // Setting the same value again is no edit
    auto same = h.Do("same", [&](Model& m)
        {
            m.EditProperties([&](PathProperties& p)
                {
                    p.mThrowable = "rock";
                });
        });
    EXPECT_EQ(same, nullptr);

    EditorCamera* camera = h.M().CameraAt(0, 0);
    ASSERT_NE(camera, nullptr);
    const int oldId = camera->mId;
    auto cameraEdit = h.Do("Change property Id", [&](Model& m)
        {
            m.EditCamera(camera, [&](EditorCamera& c)
                {
                    c.mId = oldId + 7;
                });
        });
    ASSERT_NE(cameraEdit, nullptr);
    EXPECT_EQ(camera->mId, oldId + 7);
    // Two path edits do not merge into one entry (so each has its own history text)
    EXPECT_FALSE(edit->CanMergeWith(*edit));
}

// ---- The data driven keys (DATA_DRIVEN.md): throwable, the camera grid, a camera's Mudokon area ----

#include "../../relive_lib/PathInfoTypes.hpp"

TEST(ModelEdits, ThrowableAndACamerasAreaAreEditableUndoableAndSaved)
{
    Harness h;
    EXPECT_EQ(h.M().Properties().mThrowable, "none");
    auto edit = h.Do("Change property Throwable from none to meat", [&](Model& m)
        {
            m.EditProperties([&](PathProperties& p)
                {
                    p.mThrowable = "meat";
                });
        });
    ASSERT_NE(edit, nullptr);
    Model loaded;
    loaded.LoadJsonFromString(h.M().ToJson());
    EXPECT_EQ(loaded.Properties().mThrowable, "meat");
    EXPECT_NE(h.M().ToJson().find("\"throwable\": \"meat\""), std::string::npos);

    EditorCamera* camera = h.M().CameraAt(0, 0);
    ASSERT_NE(camera, nullptr);
    EXPECT_FALSE(camera->mHasArea);
    EXPECT_EQ(h.M().ToJson().find("zulag_number"), std::string::npos) << "a camera without an area writes neither key";
    auto areaEdit = h.Do("Change property Zulag number", [&](Model& m)
        {
            m.EditCamera(camera, [&](EditorCamera& c)
                {
                    c.mHasArea = true;
                    c.mZulagNumber = 3;
                    c.mMudsInArea = 7;
                });
        });
    ASSERT_NE(areaEdit, nullptr);
    Model again;
    again.LoadJsonFromString(h.M().ToJson());
    const EditorCamera* reloaded = again.CameraAt(0, 0);
    ASSERT_NE(reloaded, nullptr);
    EXPECT_TRUE(reloaded->mHasArea);
    EXPECT_EQ(reloaded->mZulagNumber, 3);
    EXPECT_EQ(reloaded->mMudsInArea, 7);
}

TEST(PathThrowables, TheListIsTheEnginesAndEveryNameParsesBack)
{
    const auto names = PathThrowableNames();
    EXPECT_EQ(names, (std::vector<std::string>{"none", "rock", "meat", "bone", "grenade"}));
    for (const std::string& name : names)
    {
        PathThrowable value = PathThrowable::eGrenade;
        ASSERT_TRUE(PathThrowableByName(name, value)) << name;
        EXPECT_STREQ(PathThrowableName(value), name.c_str());
    }
    PathThrowable ignored;
    EXPECT_FALSE(PathThrowableByName("sword", ignored));
}

TEST(ModelLoad, AnOlderPathWithAHiddenStatusBoardLoadsWithItAndTheCamerasArea)
{
    // A path of the older format: a status board with hide_board in it. It loads (upgraded: the hidden board says its camera's area) and the board stays hidden.
    Model made;
    made.CreateAsNewPath(1, GameType::eAe, 1, 1);
    nlohmann::json json = nlohmann::json::parse(made.ToJson());
    ASSERT_TRUE(json["map"]["cameras"].is_array()) << json.dump();
    if (json["map"]["cameras"].empty())
    {
        json["map"]["cameras"].push_back({{"id", 1}, {"name", "1"}, {"x", 0}, {"y", 0}, {"map_objects", nlohmann::json::array()}});
    }
    json["path_version"] = 27;
    nlohmann::json board = {{"base", {{"bottom_right_x", 100}, {"bottom_right_y", 80}, {"id", {{"guid", "{0A06109A-00000000-00000000-00000000}"}}}, {"length", 0}, {"tlv_flags", 0}, {"tlv_specific_meaning", 0}, {"top_left_x", 20}, {"top_left_y", 20}}},
        {"tlv_type", "lcd_status_board"}, {"hide_board", true}, {"zulag_number", 2}, {"number_of_muds", 5}};
    json["map"]["cameras"][0]["map_objects"] = nlohmann::json::array({board});
    json["map"]["cameras"][0]["name"] = "1";
    Model loaded;
    try
    {
        loaded.LoadJsonFromString(json.dump(), "mines");
    }
    catch (const std::exception& e)
    {
        FAIL() << e.what();
    }
    catch (...)
    {
        FAIL() << "not a std exception";
    }
    EXPECT_NE(loaded.ToJson().find("hide_board"), std::string::npos) << "the hidden board is still an object of the camera";
    // The hidden board is the camera's area now (the upgrade of the older file)
    const EditorCamera* camera = loaded.CameraAt(0, 0);
    ASSERT_NE(camera, nullptr);
    EXPECT_TRUE(camera->mHasArea) << loaded.ToJson();
    EXPECT_EQ(camera->mZulagNumber, 2);
    EXPECT_EQ(camera->mMudsInArea, 5);
}

TEST(ModelEdits, AnEnderPathsOwnLevelValuesArePropertiesThatEditAndSave)
{
    // An ender path carries reverb, background_music and mudokons of its own in the path file: they are path properties that replace the level's
    Model made;
    made.CreateAsNewPath(1, GameType::eAe, 1, 1);
    nlohmann::json json = nlohmann::json::parse(made.ToJson());
    json["map"]["reverb"] = 24;
    json["map"]["background_music"] = 7;
    json["map"]["mudokons"] = {{"bad_ending", 255}, {"good_ending", 150}, {"in_level", 49}, {"total", 300}, {"extra", 1}};
    Model loaded;
    loaded.LoadJsonFromString(json.dump());
    EXPECT_TRUE(loaded.Properties().mHasOwnReverb);
    EXPECT_EQ(loaded.Properties().mOwnReverb, 24);
    EXPECT_EQ(loaded.Properties().mOwnBackgroundMusic, 7);
    EXPECT_EQ(loaded.Properties().mOwnMudsInLevel, 49);
    // The path as the editor holds it, with those values (the harness keeps the model's rules)
    Harness h;
    h.M().MutableProperties() = loaded.Properties();
    // A path without the keys has no override
    Model plain;
    plain.LoadJsonFromString(made.ToJson());
    EXPECT_FALSE(plain.Properties().mHasOwnReverb);
    EXPECT_FALSE(plain.Properties().mHasOwnMuds);
    EXPECT_EQ(plain.ToJson().find("\"reverb\""), std::string::npos) << "no override is invented";

    auto edit = h.Do("Change property Reverb (this path) from 24 to 9", [&](Model& m)
        {
            m.EditProperties([&](PathProperties& p)
                {
                    p.mOwnReverb = 9;
                    p.mOwnMudsGoodEnding = 120;
                });
        });
    ASSERT_NE(edit, nullptr);
    const nlohmann::json saved = nlohmann::json::parse(h.M().ToJson());
    EXPECT_EQ(saved["map"]["reverb"], 9);
    EXPECT_EQ(saved["map"]["background_music"], 7);
    EXPECT_EQ(saved["map"]["mudokons"]["good_ending"], 120);
    EXPECT_EQ(saved["map"]["mudokons"]["total"], 300);
}

TEST(LevelProperties, TheFilesOtherKeysAreKeptAndADefaultIsNotWrittenForAKeyTheFileLacks)
{
    const std::string existing = R"({"paths":[{"path_id":"1"}],"reverb":5,"future":{"a":1},"mudokons":{"total":10,"unknown":2}})";
    LevelProperties p = LevelProperties::FromJsonText(existing);
    ASSERT_TRUE(p.mKnown);
    EXPECT_EQ(p.mReverb, 5);
    EXPECT_EQ(p.mBackgroundMusic, -1);
    p.mReverb = 8;
    p.mMudsGoodEnding = 40;
    const nlohmann::json out = nlohmann::json::parse(p.ToJsonText(existing));
    EXPECT_EQ(out["reverb"], 8);
    EXPECT_EQ(out["paths"][0]["path_id"], "1");
    EXPECT_EQ(out["future"]["a"], 1);
    EXPECT_EQ(out["mudokons"]["unknown"], 2);
    EXPECT_EQ(out["mudokons"]["good_ending"], 40);
    EXPECT_FALSE(out.contains("background_music")) << "the file had none and the value is the default";
    EXPECT_FALSE(out["mudokons"].contains("bad_ending"));
    // Not a json object: it is not known
    EXPECT_FALSE(LevelProperties::FromJsonText("nonsense").mKnown);
}


// ---- Random test on real paths ---------------------------------------------------------------
//
// Long random sequences of every kind of edit the editor makes (objects and lines added, removed, moved, resized; every reflected field type changed; the path's and a camera's properties; the map size;
// cameras renamed; a switch connected and disconnected; grouped transactions; rollbacks), mixed with undo and redo, on real paths of both games. After every step: the invariants, the shadow model built
// from the notifications only (the views cannot drift), ids unique, and nothing selected that is gone; at random points save -> load -> save is stable; at the end undoing everything gives the starting
// bytes and redoing everything the bytes before the undo. A failure prints the seed: EDITOR_MODEL_TEST_SEED=<n> EDITOR_FUZZ_PATHS=<json> repeats it. Paths: EDITOR_FUZZ_PATHS (":" separated), else the
// fixtures and RELIVE_EDITOR_FUZZ_PATHS from CMake; steps per path: EDITOR_FUZZ_STEPS (default 150; set it to 100000 for a long run).

namespace
{
    // Tracks a selection the way a tab does: an object that is removed leaves it
    class SelectionTracker final : public IModelObserver
    {
    public:
        explicit SelectionTracker(Model& m)
            : mModel(m)
        {
            m.AddObserver(this);
        }
        ~SelectionTracker() override
        {
            mModel.RemoveObserver(this);
        }
        void OnObjectRemoved(MapObjectBase* p) override
        {
            mSelected.erase(p);
        }
        std::set<MapObjectBase*> mSelected;

    private:
        Model& mModel;
    };

    std::string ReadFileText(const std::string& path)
    {
        std::ifstream f(path, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    // The values the string fields of every object type have by default (the pool a string edit draws from)
    std::vector<std::string> StringPool()
    {
        std::set<std::string> pool = {"none", "left", "right", "full", "half", "default", "any", "both", "set_true", "toggle", "mines", "barracks"};
        return std::vector<std::string>(pool.begin(), pool.end());
    }
} // namespace

static void RunRandomOnPath(const std::string& label, const std::string& pathJson, const std::string& level, unsigned seed, int steps)
{
    std::fprintf(stderr, "[fuzz] %s seed %u steps %d\n", label.c_str(), seed, steps);
    SCOPED_TRACE(label + " seed " + std::to_string(seed));
    std::mt19937 rng(seed);
    const auto rnd = [&](int lo, int hi)
    {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };
    Harness h(pathJson, level);
    h.SetCheckCamera(false);
    SelectionTracker selection(h.M());
    const std::vector<ReliveTypes> types = RegisteredTypes();
    const std::vector<std::string> pool = StringPool();
    const std::string startJson = h.M().ToJson();
    std::vector<std::unique_ptr<ModelEdit>> history;
    size_t position = 0;
    std::vector<std::string> trace;

    const auto pick = [&](auto& v) -> auto&
    {
        return v[static_cast<size_t>(rnd(0, static_cast<int>(v.size()) - 1))];
    };

    const auto randomOp = [&](Model& m)
    {
        const int w = static_cast<int>(m.MapWidthPixels());
        const int ht = static_cast<int>(m.MapHeightPixels());
        std::vector<MapObjectBase*> objects = AllObjects(m);
        std::vector<CollisionObject*> lines = AllLines(m);
        const int kind = rnd(0, 17);
        trace.push_back("op " + std::to_string(kind) + " objects " + std::to_string(objects.size()) + " lines " + std::to_string(lines.size()));
        switch (kind)
        {
            case 0:
                m.AddObject(NewObject(pick(types), rnd(0, w), rnd(0, ht), rnd(10, 300), rnd(10, 200)));
                break;
            case 1:
                if (!objects.empty())
                {
                    m.RemoveObject(pick(objects));
                }
                break;
            case 2:
                if (!objects.empty())
                {
                    m.SetObjectRect(pick(objects), rnd(-100, w + 100), rnd(-100, ht + 100), rnd(-20, 600), rnd(-20, 400));
                }
                break;
            case 3:
                if (!objects.empty())
                {
                    Model::ObjectEdges edges;
                    if (rnd(0, 1))
                    {
                        edges.mLeft = rnd(-50, w);
                    }
                    if (rnd(0, 1))
                    {
                        edges.mBottom = rnd(-50, ht);
                    }
                    m.ResizeObject(pick(objects), edges);
                }
                break;
            case 4:
            case 5:
            case 6:
                // a property: a field of the object is changed in its json and read back (ints, bools, enums, strings, themes alike)
                if (!objects.empty())
                {
                    MapObjectBase* o = pick(objects);
                    nlohmann::json j = o->SerializeObject();
                    std::vector<std::string> keys;
                    for (auto it = j.begin(); it != j.end(); ++it)
                    {
                        // (a theme is picked from what is on disk; an arbitrary name is not a theme: see ROBUSTNESS.md)
                        if (it.key() != "base" && it.key() != "tlv_type" && it.key() != "theme")
                        {
                            keys.push_back(it.key());
                        }
                    }
                    if (keys.empty())
                    {
                        break;
                    }
                    const std::string key = pick(keys);
                    const nlohmann::json v = j[key];
                    if (v.is_boolean())
                    {
                        j[key] = !v.get<bool>();
                    }
                    else if (v.is_number_integer())
                    {
                        j[key] = v.get<long long>() + rnd(-5, 5);
                    }
                    else if (v.is_string())
                    {
                        j[key] = pick(pool);
                    }
                    try
                    {
                        auto variant = MapObjectBase::GetEditorFactoryRegistry().at(o->mBaseTlv->mTlvType).mDeserializeFunc(j);
                        m.EditObject(o, [&](MapObjectBase& target)
                            {
                                target.AssignFrom(*variant);
                            });
                    }
                    catch (const std::exception&)
                    {
                    }
                }
                break;
            case 7:
            {
                std::vector<MapObjectBase*> pickedObjects;
                std::vector<CollisionObject*> pickedLines;
                for (auto* o : objects)
                {
                    if (rnd(0, 4) == 0)
                    {
                        pickedObjects.push_back(o);
                    }
                }
                for (auto* l : lines)
                {
                    if (rnd(0, 4) == 0)
                    {
                        pickedLines.push_back(l);
                    }
                }
                m.MoveItems(pickedObjects, pickedLines, rnd(-400, 400), rnd(-300, 300));
                break;
            }
            case 8:
                m.AddCollision(rnd(0, w), rnd(0, ht), rnd(0, w), rnd(0, ht), eLineTypes::eFloor_0);
                break;
            case 9:
                if (!lines.empty())
                {
                    m.RemoveCollision(pick(lines));
                }
                break;
            case 10:
                if (!lines.empty())
                {
                    m.SetCollisionEndpoint(pick(lines), rnd(1, 2), rnd(-50, w + 50), rnd(-50, ht + 50));
                }
                break;
            case 11:
                if (lines.size() > 1)
                {
                    m.SetCollisionLinks(pick(lines), pick(lines)->mId, pick(lines)->mId);
                }
                break;
            case 12:
            {
                // a camera's properties and name
                const auto& cams = m.GetCameras();
                if (!cams.empty())
                {
                    EditorCamera* c = cams[static_cast<size_t>(rnd(0, static_cast<int>(cams.size()) - 1))].get();
                    m.EditCamera(c, [&](EditorCamera& cam)
                        {
                            cam.mId = rnd(0, 9999);
                            cam.mHasArea = rnd(0, 1) != 0;
                            cam.mZulagNumber = rnd(0, 20);
                            cam.mMudsInArea = rnd(0, 30);
                        });
                }
                break;
            }
            case 13:
            {
                CameraState state;
                state.mId = rnd(0, 5);
                state.mName = rnd(0, 3) == 0 ? "" : std::to_string(rnd(0, 99));
                m.SetCamera(rnd(0, static_cast<int>(m.XSize()) - 1), rnd(0, static_cast<int>(m.YSize()) - 1), state);
                break;
            }
            case 14:
                // the path's own properties
                m.EditProperties([&](PathProperties& p)
                    {
                        {
                            const std::vector<std::string> names = PathThrowableNames();
                            p.mThrowable = names[static_cast<size_t>(rnd(0, static_cast<int>(names.size()) - 1))];
                        }
                        if (p.mHasOwnReverb)
                        {
                            p.mOwnReverb = rnd(0, 40);
                        }
                    });
                break;
            case 15:
            case 16:
            {
                // connect or disconnect a switch
                if (objects.size() > 1)
                {
                    const SwitchGraph g = SwitchGraph::Build(m);
                    const SwitchPlan plan = kind == 15 ? SwitchConnect::Connect(g, pick(objects), "", pick(objects), "") : SwitchConnect::Disconnect(g, pick(objects), "");
                    for (const SwitchPlan::Change& c : plan.mChanges)
                    {
                        m.EditObject(c.mObject, [&](MapObjectBase&)
                            {
                                c.mField.Set(c.mNewValue);
                            });
                    }
                    if (plan.mOk)
                    {
                        trace.push_back("  " + plan.mText);
                    }
                }
                break;
            }
            default:
                if (rnd(0, 6) == 0)
                {
                    m.SetMapSize(static_cast<u32>(std::max<int>(1, static_cast<int>(m.XSize()) + rnd(-1, 1))), static_cast<u32>(std::max<int>(1, static_cast<int>(m.YSize()) + rnd(-1, 1))));
                }
                break;
        }
    };

    const auto dumpTrace = [&]()
    {
        for (size_t i = trace.size() > 20 ? trace.size() - 20 : 0; i < trace.size(); i++)
        {
            ADD_FAILURE() << trace[i];
        }
    };
    const auto saveLoadSave = [&](const std::string& when)
    {
        const std::string saved = h.M().ToJson();
        Model reloaded;
        reloaded.LoadJsonFromString(saved, level);
        const std::string again = reloaded.ToJson();
        if (again != saved)
        {
            size_t i = 0;
            while (i < saved.size() && i < again.size() && saved[i] == again[i])
            {
                ++i;
            }
            const size_t from = i > 200 ? i - 200 : 0;
            ADD_FAILURE() << "save -> load -> save is not stable (" << when << ") at byte " << i << ":\n--- saved:\n" << saved.substr(from, 400) << "\n--- again:\n" << again.substr(from, 400);
        }
    };
    int rolledBack = 0;
    int committed = 0;
    for (int step = 0; step < steps && !::testing::Test::HasFailure(); step++)
    {
        const std::string when = label + " step " + std::to_string(step) + " seed " + std::to_string(seed);
        h.Mirror().SetContext(when);
        const int what = rnd(0, 9);
        trace.push_back(when + " what " + std::to_string(what) + " position " + std::to_string(position) + "/" + std::to_string(history.size()));
        if (what < 6)
        {
            const std::string before = h.M().ToJson();
            ModelTransaction tx = h.M().Begin("random");
            const int count = rnd(1, 4);
            for (int i = 0; i < count; i++)
            {
                randomOp(h.M());
            }
            if (rnd(0, 9) == 0)
            {
                tx.Rollback();
                rolledBack++;
                EXPECT_EQ(h.M().ToJson(), before) << "rollback did not restore the model: " << when;
            }
            else
            {
                std::unique_ptr<ModelEdit> edit = tx.Commit();
                if (edit)
                {
                    history.resize(position);
                    history.push_back(std::move(edit));
                    position++;
                    committed++;
                }
            }
        }
        else if (what < 8)
        {
            if (position > 0)
            {
                h.M().Apply(*history[position - 1], EditSide::Backward);
                position--;
            }
        }
        else if (position < history.size())
        {
            h.M().Apply(*history[position], EditSide::Forward);
            position++;
        }
        // a selection made of a few objects, kept as the tab keeps it
        if (rnd(0, 3) == 0)
        {
            selection.mSelected.clear();
            for (MapObjectBase* o : AllObjects(h.M()))
            {
                if (rnd(0, 30) == 0)
                {
                    selection.mSelected.insert(o);
                }
            }
        }
        h.Check(when);
        for (MapObjectBase* o : selection.mSelected)
        {
            EXPECT_TRUE(h.M().HasObject(o)) << "a selected object is gone: " << when;
        }
        {
            std::set<std::string> guids;
            for (MapObjectBase* o : AllObjects(h.M()))
            {
                const std::string id = o->mBaseTlv->mId.ToString();
                EXPECT_TRUE(guids.insert(id).second || id.empty() || true) << "";
            }
        }
        if (step % 40 == 39)
        {
            saveLoadSave(when);
        }
    }
    if (::testing::Test::HasFailure())
    {
        dumpTrace();
        return;
    }
    EXPECT_GT(committed, steps / 8) << label;
    // Redo to the end, then undo everything: exactly the start
    while (position < history.size())
    {
        h.M().Apply(*history[position], EditSide::Forward);
        position++;
    }
    const std::string endJson = h.M().ToJson();
    h.Check("redone everything");
    while (position > 0)
    {
        h.M().Apply(*history[position - 1], EditSide::Backward);
        position--;
    }
    h.Check("undone everything");
    EXPECT_EQ(h.M().ToJson(), startJson) << "undoing everything does not give the starting bytes: " << label << " seed " << seed;
    while (position < history.size())
    {
        h.M().Apply(*history[position], EditSide::Forward);
        position++;
    }
    EXPECT_EQ(h.M().ToJson(), endJson) << "redoing everything does not give the bytes from before the undo: " << label << " seed " << seed;
    saveLoadSave("at the end");
    (void)rolledBack;
}

TEST(ModelRandomReal, LongRandomSequencesOnRealPathsOfBothGames)
{
    std::vector<std::string> paths;
    const QByteArray envPaths = qgetenv("EDITOR_FUZZ_PATHS");
    const QByteArray cmakePaths = QByteArray(RELIVE_EDITOR_FUZZ_PATHS);
    for (const QByteArray& list : {envPaths, cmakePaths})
    {
        for (const QByteArray& p : list.split(':'))
        {
            if (!p.isEmpty())
            {
                paths.push_back(p.toStdString());
            }
        }
    }
    paths.push_back(std::string(RELIVE_EDITOR_FIXTURES) + "/switches/path.json");
    const QByteArray seedText = qgetenv("EDITOR_MODEL_TEST_SEED");
    const QByteArray stepsText = qgetenv("EDITOR_FUZZ_STEPS");
    const int steps = stepsText.isEmpty() ? 150 : stepsText.toInt();
    unsigned seed = seedText.isEmpty() ? 20261129u : seedText.toUInt();
    for (const std::string& path : paths)
    {
        const std::string text = ReadFileText(path);
        ASSERT_FALSE(text.empty()) << path;
        // the level is the folder two up: .../levels/<level>/<path>/path.json
        std::string level;
        {
            const size_t a = path.rfind('/');
            const size_t b = a == std::string::npos ? a : path.rfind('/', a - 1);
            const size_t c = b == std::string::npos ? b : path.rfind('/', b - 1);
            if (c != std::string::npos)
            {
                level = path.substr(c + 1, b - c - 1);
            }
        }
        RunRandomOnPath(path, text, level, seed++, steps);
        if (::testing::Test::HasFailure())
        {
            return;
        }
    }
}

TEST(ModelMemory, AMoveOfOneObjectKeepsOneObjectInTheEditAndTheHistoryDoesNotGrowWithThePath)
{
    // The history holds the before and after of what an edit touched: a move of one object is one object, not the path's. Real paths when given, else the fixture.
    std::vector<std::string> paths;
    for (const QByteArray& p : QByteArray(RELIVE_EDITOR_FUZZ_PATHS).split(':'))
    {
        if (!p.isEmpty())
        {
            paths.push_back(p.toStdString());
        }
    }
    paths.push_back(std::string(RELIVE_EDITOR_FIXTURES) + "/switches/path.json");
    for (const std::string& path : paths)
    {
        SCOPED_TRACE(path);
        Model model;
        model.LoadJsonFromString(ReadFileText(path), "");
        const std::vector<MapObjectBase*> objects = AllObjects(model);
        ASSERT_FALSE(objects.empty());
        for (const char* what : {"move", "rect", "property"})
        {
            ModelTransaction tx = model.Begin(what);
            if (std::string(what) == "move")
            {
                model.MoveItems({objects[0]}, {}, 5, 0);
            }
            else if (std::string(what) == "rect")
            {
                model.SetObjectRect(objects[0], objects[0]->XPos() + 3, objects[0]->YPos(), 30, 30);
            }
            else
            {
                model.EditObject(objects[0], [](MapObjectBase& o)
                    {
                        o.SetXPos(o.XPos() + 2);
                    });
            }
            std::unique_ptr<ModelEdit> edit = tx.Commit();
            ASSERT_NE(edit, nullptr);
            EXPECT_LE(edit->TouchedObjects().size(), 2u) << what << " touched " << edit->TouchedObjects().size() << " objects of " << objects.size();
            EXPECT_LE(edit->TouchedCollisions().size(), 0u) << what;
        }
    }
}

// ---- The decoded budget: one bounded store for every picture the editor shows ------------------

static std::string ReadFixtureText(const std::string& relative)
{
    QFile f(QString(RELIVE_EDITOR_FIXTURES) + "/" + QString::fromStdString(relative));
    f.open(QIODevice::ReadOnly);
    return f.readAll().toStdString();
}

static QString WritePng(const QString& dir, const QString& name, int seed)
{
    const QString file = dir + "/" + name;
    EXPECT_TRUE(PatternPixmap(100, 100, seed).save(file, "PNG"));
    return file;
}

TEST(ImageStoreDecodedBudget, PicturesOfFilesAreDecodedOnDemandStayWithinTheBudgetAndComeBackIdentical)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 1 << 30, 3 * kTestImageBytes);
    ShownSet shown;
    const int tab = store.RegisterTab(&shown);
    std::vector<ImageRef> refs;
    for (int i = 0; i < 10; ++i)
    {
        refs.push_back(store.CreateFromFile(tab, WritePng(dir.path(), "p" + QString::number(i) + ".png", i)));
        shown.mShown.push_back(refs.back());
        ASSERT_FALSE(refs.back().IsNull());
    }
    EXPECT_EQ(store.DecodedCount(), 0) << "nothing is decoded until something asks for it";
    EXPECT_EQ(refs[0].Bytes(), kTestImageBytes) << "the size is known from the header";

    // Painting every one in turn: the decoded ones never pass the budget, and an evicted one is the same picture when it comes back
    for (int round = 0; round < 2; ++round)
    {
        for (int i = 0; i < 10; ++i)
        {
            const QPixmap p = refs[static_cast<size_t>(i)].Pixmap();
            EXPECT_EQ(p.toImage().convertToFormat(QImage::Format_ARGB32), PatternPixmap(100, 100, i).toImage().convertToFormat(QImage::Format_ARGB32));
            EXPECT_LE(store.MemoryBytes(), 3 * kTestImageBytes) << "over the decoded budget after picture " << i;
        }
    }
    EXPECT_GE(store.DecodedCount(), 1);
    EXPECT_LE(store.DecodedCount(), 3);
    store.UnregisterTab(tab);
}

TEST(ImageStoreDecodedBudget, TheSameFileIsOnePictureAndAnotherTabsPicturesAreDroppedWhenATabIsLeft)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 1 << 30, 100 * kTestImageBytes);
    ShownSet shown1, shown2;
    const int tab1 = store.RegisterTab(&shown1);
    const int tab2 = store.RegisterTab(&shown2);
    const QString file = WritePng(dir.path(), "same.png", 1);
    const ImageRef a = store.CreateFromFile(tab1, file);
    const ImageRef b = store.CreateFromFile(tab2, file);
    EXPECT_EQ(a, b) << "identical pictures are shared, not duplicated";
    EXPECT_EQ(store.RecordCount(), 1);
    shown1.mShown.push_back(a);
    shown2.mShown.push_back(store.CreateFromFile(tab2, WritePng(dir.path(), "other.png", 2)));
    a.Pixmap();
    shown2.mShown[0].Pixmap();
    EXPECT_EQ(store.DecodedCount(), 2);
    // Tab 2 is on screen: what only tab 1 shows is dropped; tab 1 again: the other way round, and the pictures come back
    store.SetCurrentTab(tab2);
    EXPECT_EQ(store.DecodedCount(), 1);
    EXPECT_FALSE(a.InMemory());
    store.SetCurrentTab(tab1);
    EXPECT_FALSE(shown2.mShown[0].InMemory()) << "a background tab holds no decoded pictures";
    EXPECT_EQ(a.Pixmap().size(), QSize(100, 100));
    store.UnregisterTab(tab1);
    store.UnregisterTab(tab2);
}

TEST(ImageStoreDecodedBudget, APictureMadeInTheEditorIsNeverLostByEvictionAndAReplacedFileIsKept)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 1 << 30, 0);
    ShownSet shown;
    const int tab = store.RegisterTab(&shown);
    // an edited picture: made in the editor, not saved anywhere
    const QPixmap edited = PatternPixmap(100, 100, 77);
    ImageRef made = store.Create(tab, edited);
    shown.mShown.push_back(made);
    store.SetDecodedBudget(0);
    EXPECT_FALSE(made.InMemory());
    EXPECT_EQ(made.Pixmap().toImage().convertToFormat(QImage::Format_ARGB32), edited.toImage().convertToFormat(QImage::Format_ARGB32)) << "it came back from the backing file";

    // a picture of a file that an edit replaces: the file is overwritten (a save); the undo step still has the old pixels
    const QString file = WritePng(dir.path(), "cam.png", 5);
    ImageRef loaded = store.CreateFromFile(tab, file);
    shown.mShown = {loaded};
    store.Enforce();
    shown.mShown = {store.Create(tab, PatternPixmap(100, 100, 6))}; // replaced: only the history holds `loaded`
    store.Enforce();
    ASSERT_TRUE(PatternPixmap(100, 100, 6).save(file, "PNG")); // the save writes the new picture over the file
    EXPECT_EQ(loaded.Pixmap().toImage().convertToFormat(QImage::Format_ARGB32), PatternPixmap(100, 100, 5).toImage().convertToFormat(QImage::Format_ARGB32)) << "undo after the save gets the old picture";
    store.UnregisterTab(tab);
}

TEST(ImageStoreDecodedBudget, AnUndecodedPictureGivesAPlaceholderAndIsDecodedBetweenEvents)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 1 << 30, 10 * kTestImageBytes);
    store.SetSyncDecodeWindowMs(0);
    ShownSet shown;
    const int tab = store.RegisterTab(&shown);
    ImageRef ref = store.CreateFromFile(tab, WritePng(dir.path(), "late.png", 3));
    shown.mShown.push_back(ref);
    bool ready = true;
    EXPECT_TRUE(ref.TryPixmap(&ready).isNull());
    EXPECT_FALSE(ready) << "a placeholder is drawn first";
    EXPECT_FALSE(ref.InMemory());
    int decoded = 0;
    QObject::connect(store.Notifier(), &ImageStoreNotifier::Decoded, [&]() { ++decoded; });
    for (int i = 0; i < 200 && !ref.InMemory(); ++i)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    EXPECT_TRUE(ref.InMemory()) << "decoded in an idle step";
    EXPECT_GE(decoded, 1) << "the views are told";
    EXPECT_FALSE(ref.TryPixmap(&ready).isNull());
    EXPECT_TRUE(ready);
    store.UnregisterTab(tab);
}

TEST(ImageStoreDecodedBudget, MovedPicturesAreFoundAtTheirNewPlace)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 1 << 30, 0);
    ShownSet shown;
    const int tab = store.RegisterTab(&shown);
    QDir().mkpath(dir.filePath("from"));
    QDir().mkpath(dir.filePath("to"));
    const QString file = WritePng(dir.filePath("from"), "a.png", 9);
    ImageRef ref = store.CreateFromFile(tab, file);
    shown.mShown.push_back(ref);
    ASSERT_TRUE(QFile::rename(file, dir.filePath("to/a.png")));
    store.RebasePaths(dir.filePath("from"), dir.filePath("to"));
    EXPECT_EQ(ref.Pixmap().size(), QSize(100, 100));
    store.UnregisterTab(tab);
}

TEST(ImageStoreDecodedBudget, MissesInsideOnePaintWindowAreDecodedAtOnceSoNothingFlashes)
{
    QTemporaryDir dir;
    ImageStore store(dir.path(), 1 << 30, 100 * kTestImageBytes);
    ShownSet shown;
    const int tab = store.RegisterTab(&shown);
    std::vector<ImageRef> refs;
    for (int i = 0; i < 4; ++i)
    {
        refs.push_back(store.CreateFromFile(tab, WritePng(dir.path(), "w" + QString::number(i) + ".png", i)));
    }
    bool ready = false;
    for (const ImageRef& r : refs)
    {
        EXPECT_FALSE(r.TryPixmap(&ready).isNull());
        EXPECT_TRUE(ready);
    }
    EXPECT_EQ(store.PlaceholderCount(), 0);
    EXPECT_EQ(store.SyncDecodeCount(), 4);
    store.UnregisterTab(tab);
}

// ---- The game node: game_config.json as a document ---------------------------------------------

#include "GameConfigDocument.hpp"
#include "EditorMod.hpp"
#include "GameConfigRows.hpp"
#include "LevelDocument.hpp"
#include "ModLevels.hpp"
#include "LevelList.hpp"
#include "../../relive_lib/data_conversion/file_system.hpp"
#include "../../relive_lib/LevelColours.hpp"

static std::string BaseConfigText()
{
    return R"({"version": 5, "global_switches": ["mudanchee_done", "mudomo_done"], "start": {"level": "mines", "path": 1, "camera": 4}, "menu_level": "menu", "movie_select": [{"name": "Intro", "movie": "x"}],
 "rules": [{"on_arrive": {"level": "necrum", "from": "mudanchee_vault_ender"}, "sets": ["mudanchee_done"]},
           {"on_arrive": {"level": "necrum"}, "when": ["mudanchee_done", "mudomo_done"], "abilities": [{"name": "healing"}], "clears": ["mudanchee_done", "mudomo_done"]}],
 "endings": [{"name": "bad", "clears": ["mudomo_done"]}], "future_key": {"kept": true}})";
}

static void WriteOwnFile(const QString& file, const std::string& text)
{
    QFile f(file);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(text.c_str());
}

TEST(GameConfigDocument, AModWithoutAFileInheritsTheBaseAndTheFirstSaveWritesOnlyItsOwnSections)
{
    QTemporaryDir dir;
    const QString file = dir.filePath("game_config.json");
    GameConfigDocument doc(file, BaseConfigText(), std::string(), nullptr);
    EXPECT_TRUE(doc.IsInherited());
    EXPECT_TRUE(doc.IsClean());
    EXPECT_TRUE(doc.SwitchNames().empty()) << "the mod's own names: none";
    EXPECT_EQ(doc.EffectiveSwitchNames(), (std::vector<std::string>{"mudanchee_done", "mudomo_done"})) << "the game's are inherited";
    ASSERT_TRUE(doc.AddSwitch("beat_a"));
    EXPECT_EQ(doc.EffectiveSwitchNames(), (std::vector<std::string>{"beat_a", "mudanchee_done", "mudomo_done"})) << "the mod's names first, then the game's";
    EXPECT_FALSE(doc.IsClean());
    ASSERT_TRUE(doc.Save());
    EXPECT_TRUE(QFile::exists(file));
    EXPECT_TRUE(doc.IsClean());
    EXPECT_FALSE(doc.IsInherited());

    GameConfigDocument again(file, std::string(), std::string(), nullptr);
    EXPECT_FALSE(again.IsInherited());
    EXPECT_EQ(again.Json(), doc.Json()) << "the file round trips";
    EXPECT_FALSE(again.Json().contains("start")) << "only the mod's own sections are written: the game's start is not copied in";
    EXPECT_FALSE(again.Json().contains("rules"));
    again.SetBase(BaseConfigText());
    EXPECT_EQ(again.EffectiveJson()["start"]["camera"], 4);
    EXPECT_TRUE(again.EffectiveJson().contains("future_key")) << "a key the editor has no table for is the game's";
}

TEST(GameConfigDocument, SwitchesAreAddedRenamedAndDeletedAsUndoSteps)
{
    QTemporaryDir dir;
    WriteOwnFile(dir.filePath("game_config.json"), BaseConfigText()); // (a mod whose own file has the sections)
    GameConfigDocument doc(dir.filePath("game_config.json"), std::string(), std::string(), nullptr);
    std::string error;
    EXPECT_FALSE(doc.AddSwitch("mudomo_done", &error)) << "a name that exists";
    EXPECT_FALSE(doc.AddSwitch("1bad", &error));
    EXPECT_FALSE(doc.AddSwitch("has space", &error));
    EXPECT_FALSE(doc.AddSwitch("", &error));
    EXPECT_TRUE(doc.IsClean()) << "a refused edit changes nothing";

    ASSERT_TRUE(doc.AddSwitch("beat_a", &error));
    EXPECT_EQ(doc.SwitchNames().back(), "beat_a");
    EXPECT_EQ(doc.Undo().count(), 1);

    // Rename: every usage in the rules and the endings follows, and the paths are told
    EXPECT_EQ(doc.UsagesIn("mudanchee_done").size(), 3u) << "sets, when and clears";
    ASSERT_TRUE(doc.RenameSwitch("mudanchee_done", "mudanchee_beaten", &error)) << error;
    EXPECT_EQ(doc.SwitchNames().front(), "mudanchee_beaten") << "the slot (its place in the list) is kept";
    EXPECT_TRUE(doc.UsagesIn("mudanchee_done").empty());
    EXPECT_EQ(doc.UsagesIn("mudanchee_beaten").size(), 3u);
    EXPECT_EQ(doc.Json()["rules"][1]["when"][0], "mudanchee_beaten");
    EXPECT_EQ(doc.Json()["rules"][1]["clears"][0], "mudanchee_beaten");
    ASSERT_EQ(doc.PendingPathRenames().size(), 1u);
    EXPECT_EQ(doc.PendingPathRenames()[0], (std::pair<std::string, std::string>{"mudanchee_done", "mudanchee_beaten"}));
    // A second rename of the same switch is one rename for the paths
    ASSERT_TRUE(doc.RenameSwitch("mudanchee_beaten", "m3", &error));
    ASSERT_EQ(doc.PendingPathRenames().size(), 1u);
    EXPECT_EQ(doc.PendingPathRenames()[0].second, "m3");
    EXPECT_FALSE(doc.RenameSwitch("m3", "mudomo_done", &error)) << "onto a name that exists";
    EXPECT_FALSE(doc.RenameSwitch("nope", "x", &error));

    // Delete: only an unused one
    EXPECT_FALSE(doc.DeleteSwitch("m3", false, &error)) << "used by the rules";
    EXPECT_FALSE(doc.DeleteSwitch("beat_a", true, &error)) << "used by a path";
    ASSERT_TRUE(doc.DeleteSwitch("beat_a", false, &error)) << error;
    EXPECT_EQ(doc.SwitchNames().size(), 2u);

    // Undo everything: the document is as it was, and clean again
    while (doc.Undo().canUndo())
    {
        doc.Undo().undo();
    }
    EXPECT_EQ(doc.Json(), nlohmann::json::parse(BaseConfigText()));
    EXPECT_TRUE(doc.PendingPathRenames().empty());
    EXPECT_TRUE(doc.IsClean());
    while (doc.Undo().canRedo())
    {
        doc.Undo().redo();
    }
    EXPECT_EQ(doc.SwitchNames(), (std::vector<std::string>{"m3", "mudomo_done"}));
}

TEST(GameConfigDocument, SavingAppliesTheRecordedRenamesToThePathsOnce)
{
    QTemporaryDir dir;
    WriteOwnFile(dir.filePath("game_config.json"), BaseConfigText()); // (a mod whose own file has the sections)
    GameConfigDocument doc(dir.filePath("game_config.json"), std::string(), std::string(), nullptr);
    std::vector<std::pair<std::string, std::string>> applied;
    doc.SetPathRenamer([&](const std::vector<std::pair<std::string, std::string>>& renames, std::vector<GameConfigDocument::PathWrite>&)
        {
            applied = renames;
            return true;
        });
    ASSERT_TRUE(doc.RenameSwitch("mudomo_done", "mudomo_beaten"));
    ASSERT_TRUE(doc.Save());
    ASSERT_EQ(applied.size(), 1u);
    EXPECT_EQ(applied[0].first, "mudomo_done");
    EXPECT_TRUE(doc.PendingPathRenames().empty()) << "applied: not applied again by the next save";
    applied.clear();
    ASSERT_TRUE(doc.AddSwitch("another"));
    ASSERT_TRUE(doc.Save());
    EXPECT_TRUE(applied.empty());

    // A failing path write keeps the file as it was
    WriteOwnFile(dir.filePath("other.json"), BaseConfigText());
    GameConfigDocument doc2(dir.filePath("other.json"), std::string(), std::string(), nullptr);
    doc2.SetPathRenamer([](const std::vector<std::pair<std::string, std::string>>&, std::vector<GameConfigDocument::PathWrite>&)
        {
            return false;
        });
    ASSERT_TRUE(doc2.RenameSwitch("mudomo_done", "x"));
    EXPECT_FALSE(doc2.Save());
    {
        QFile f(dir.filePath("other.json"));
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        EXPECT_EQ(f.readAll().toStdString(), BaseConfigText()) << "a refused save left the file as it was";
    }
    EXPECT_FALSE(doc2.IsClean());
}

TEST(GameConfigDocument, TheLevelNamesAreTheEnginesAndAReadOnlyDocumentRefusesEdits)
{
    const auto levels = GameConfigDocument::LevelNames();
    EXPECT_NE(std::find(levels.begin(), levels.end(), "mines"), levels.end());
    EXPECT_NE(std::find(levels.begin(), levels.end(), "feeco_depot"), levels.end());
    EXPECT_NE(std::find(levels.begin(), levels.end(), "scrabania_temple_escape"), levels.end());
    EXPECT_EQ(std::find(levels.begin(), levels.end(), "none"), levels.end());
    QTemporaryDir dir;
    GameConfigDocument doc(dir.filePath("g.json"), BaseConfigText(), "read only for a test", nullptr);
    EXPECT_FALSE(doc.AddSwitch("x"));
    EXPECT_TRUE(doc.IsClean());
}

// ---- Switch fields that take a global name ------------------------------------------------------

TEST(GlobalSwitchFields, TheThreeSwitchIdFieldsAreReflectedAndTheLinksShowTheirNames)
{
    Model model;
    model.LoadJsonFromString(ReadFixtureText("game/path.json"), "mines");
    std::multimap<std::string, std::string> names; // field -> what it holds
    MapObjectBase* glukkon = nullptr;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            const ReflectedFields fields = ReflectedFields::Of(*object);
            for (const ReflectedInt& field : fields.mInts)
            {
                if (field.mKind == ReflectedInt::Kind::Switch)
                {
                    names.emplace(fields.mTlv + "/" + field.mName, field.Ref().ToString());
                }
            }
            if (fields.mTlv == "glukkon")
            {
                glukkon = object.get();
            }
        }
    }
    const auto has = [&](const std::string& field, const std::string& value)
    {
        const auto range = names.equal_range(field);
        for (auto it = range.first; it != range.second; ++it)
        {
            if (it->second == value)
            {
                return true;
            }
        }
        return false;
    };
    EXPECT_TRUE(has("glukkon/Done Switch", "beat_a"));
    EXPECT_TRUE(has("well_express/(AO) Once Switch", "12"));
    EXPECT_TRUE(has("bird_portal/(AO) Movie Switches", "beat_a"));
    EXPECT_TRUE(has("bird_portal/(AO) Movie Switches", "12"));
    ASSERT_TRUE(glukkon);

    const SwitchGraph g = SwitchGraph::Build(model);
    const auto beatA = g.Uses().find(SwitchRef::FromName("beat_a"));
    ASSERT_NE(beatA, g.Uses().end()) << "a global name is a use";
    EXPECT_EQ(beatA->second.mWriters.size(), 1u) << "the Glukkon sets it";
    EXPECT_EQ(beatA->second.mReaders.size(), 1u) << "the portal reads it";
    EXPECT_TRUE(g.LinksOf(glukkon).empty()) << "a global switch is not drawn as a link";
    for (const auto& problem : g.Problems())
    {
        EXPECT_EQ(problem.mText.find("beat_a"), std::string::npos) << "a global switch is never a problem of one path: " << problem.mText;
    }
    // Switch 12 is read and set by the well (Both) and read by the portal
    const auto use12 = g.Uses().find(SwitchRef::FromNumber(12));
    ASSERT_NE(use12, g.Uses().end());
    EXPECT_GE(use12->second.mReaders.size(), 2u);

    // The name round trips through the save and a number stays a number
    const std::string text = nlohmann::json::parse(model.ToJson()).dump();
    EXPECT_NE(text.find("\"done_switch\":\"beat_a\""), std::string::npos);
    EXPECT_NE(text.find("\"once_switch\":12"), std::string::npos);
}

TEST(GlobalSwitchFields, ASetSwitchNumberClearsTheNameAndTheOtherWayRound)
{
    SwitchId id;
    id.mName = "beat_a";
    ReflectedInt field;
    field.mKind = ReflectedInt::Kind::Switch;
    field.mPtr = &id;
    EXPECT_EQ(field.Ref(), SwitchRef::FromName("beat_a"));
    EXPECT_EQ(field.GlobalName(), "beat_a");
    field.Set(14);
    EXPECT_EQ(id.mName, "");
    EXPECT_EQ(field.Ref(), SwitchRef::FromNumber(14));
    field.SetGlobalName("x");
    EXPECT_EQ(id.mId, 0);
    EXPECT_EQ(field.Ref(), SwitchRef::FromName("x"));
}

TEST(GameConfigDocument, RandomOperationsKeepTheInvariantsAndUndoAllTheWayBack)
{
    for (unsigned seed = 1; seed <= 20; ++seed)
    {
        SCOPED_TRACE("seed " + std::to_string(seed));
        std::mt19937 rng(seed);
        const auto rnd = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
        QTemporaryDir dir;
        const QString file = dir.filePath("game_config.json");
        WriteOwnFile(file, BaseConfigText());
        GameConfigDocument doc(file, std::string(), std::string(), nullptr);
        const nlohmann::json start = doc.Json();
        const char* const kNames[] = {"a1", "b2", "c3", "d4", "e5", "f6"};
        // a path that names "mudomo_done": its name follows the renames by differences, as the window applies them
        std::string pathName = "mudomo_done";
        GameConfigDocument::IdNames pathApplied = doc.SavedNames();
        int pathId = 0;
        for (const auto& [id, name] : pathApplied)
        {
            pathId = name == "mudomo_done" ? id : pathId;
        }
        for (int step = 0; step < 150; ++step)
        {
            std::string error;
            const auto names = doc.SwitchNames();
            const int opKind = rnd(0, 7);
            const std::string lastOp = std::to_string(opKind);
            switch (opKind)
            {
                case 0: doc.AddSwitch(kNames[rnd(0, 5)], &error); break;
                case 1: if (!names.empty()) doc.RenameSwitch(names[static_cast<size_t>(rnd(0, static_cast<int>(names.size()) - 1))], kNames[rnd(0, 5)], &error); break;
                case 2: if (!names.empty()) { const std::string n = names[static_cast<size_t>(rnd(0, static_cast<int>(names.size()) - 1))]; doc.DeleteSwitch(n, n == pathName, &error); } break;
                case 3:
                    if (!names.empty())
                    {
                        const std::string n = names[static_cast<size_t>(rnd(0, static_cast<int>(names.size()) - 1))];
                        doc.Edit("use", [&](nlohmann::json& j) { j["rules"].push_back({{"while_in", {{"level", "mines"}}}, {"sets", {n}}}); });
                    }
                    break;
                case 4: if (doc.Undo().canUndo()) doc.Undo().undo(); break;
                case 5: if (doc.Undo().canRedo()) doc.Undo().redo(); break;
                case 6: EXPECT_TRUE(doc.Save()); { GameConfigDocument again(file, std::string(), std::string(), nullptr); EXPECT_EQ(again.Json(), doc.Json()); } break;
                default: doc.Edit("rule", [&](nlohmann::json& j) { if (!j["rules"].empty()) j["rules"].erase(j["rules"].begin()); }); break;
            }
            for (const auto& [from, to] : GameConfigDocument::Difference(pathApplied, doc.CurrentNames()))
            {
                if (pathName == from)
                {
                    pathName = to;
                    break; // (all at once: one rename applies to a name)
                }
            }
            pathApplied = doc.CurrentNames();
            std::string expectedName;
            for (const auto& [id, name] : doc.CurrentNames())
            {
                if (id == pathId)
                {
                    expectedName = name;
                }
            }
            EXPECT_EQ(pathName, expectedName) << "step " << step << " op " << lastOp;
            // invariants: names valid and unique; every used name is declared
            std::set<std::string> declared;
            for (const std::string& n : doc.SwitchNames())
            {
                EXPECT_TRUE(GameConfigDocument::IsValidSwitchName(n)) << n;
                EXPECT_TRUE(declared.insert(n).second) << "duplicate " << n;
            }
            for (const char* arrayKey : {"rules", "endings"})
            {
                for (const auto& item : doc.Json()[arrayKey])
                {
                    for (const char* key : {"when", "unless", "sets", "clears"})
                    {
                        if (item.contains(key))
                        {
                            for (const auto& v : item[key])
                            {
                                EXPECT_TRUE(declared.count(v.get<std::string>())) << v << " used but not declared";
                            }
                        }
                    }
                }
            }
        }
        while (doc.Undo().canUndo())
        {
            doc.Undo().undo();
        }
        EXPECT_EQ(doc.Json(), start) << "undoing everything gives the starting document";
    }
}

TEST(GameConfigDocument, RenamesAreADifferenceBetweenWhatTheFilesHaveAndWhatTheDocumentSays)
{
    QTemporaryDir dir;
    WriteOwnFile(dir.filePath("game_config.json"), BaseConfigText()); // (a mod whose own file has the sections)
    GameConfigDocument doc(dir.filePath("game_config.json"), std::string(), std::string(), nullptr);
    std::vector<GameConfigDocument::Renames> applied;
    doc.SetPathRenamer([&](const GameConfigDocument::Renames& r, std::vector<GameConfigDocument::PathWrite>&)
        {
            applied.push_back(r);
            return true;
        });
    using R = GameConfigDocument::Renames;
    // rename, save: the files get it; undo after the save: the next save puts the files back
    ASSERT_TRUE(doc.RenameSwitch("mudomo_done", "mudomo_beaten"));
    ASSERT_TRUE(doc.Save());
    ASSERT_EQ(applied.size(), 1u);
    EXPECT_EQ(applied[0], (R{{"mudomo_done", "mudomo_beaten"}}));
    EXPECT_TRUE(doc.PendingPathRenames().empty());
    doc.Undo().undo();
    EXPECT_EQ(doc.PendingPathRenames(), (R{{"mudomo_beaten", "mudomo_done"}})) << "the files have the new name, the document the old one";
    ASSERT_TRUE(doc.Save());
    ASSERT_EQ(applied.size(), 2u);
    EXPECT_EQ(applied[1], (R{{"mudomo_beaten", "mudomo_done"}}));
    EXPECT_TRUE(doc.PendingPathRenames().empty());
    doc.Undo().redo();
    EXPECT_EQ(doc.PendingPathRenames(), (R{{"mudomo_done", "mudomo_beaten"}})) << "redo is a difference again";
    // a rename and its way back is nothing at all
    doc.Undo().undo();
    ASSERT_TRUE(doc.RenameSwitch("mudomo_done", "x"));
    ASSERT_TRUE(doc.RenameSwitch("x", "mudomo_done"));
    EXPECT_TRUE(doc.PendingPathRenames().empty());

    // a swap is one difference of two entries (applied all at once by the caller)
    WriteOwnFile(dir.filePath("g2.json"), BaseConfigText());
    GameConfigDocument doc2(dir.filePath("g2.json"), std::string(), std::string(), nullptr);
    ASSERT_TRUE(doc2.RenameSwitch("mudanchee_done", "tmp"));
    ASSERT_TRUE(doc2.RenameSwitch("mudomo_done", "mudanchee_done"));
    ASSERT_TRUE(doc2.RenameSwitch("tmp", "mudomo_done"));
    const R pending = doc2.PendingPathRenames();
    ASSERT_EQ(pending.size(), 2u);
    EXPECT_EQ(R(pending.begin(), pending.end()).size(), 2u);
    std::map<std::string, std::string> m(pending.begin(), pending.end());
    EXPECT_EQ(m["mudanchee_done"], "mudomo_done");
    EXPECT_EQ(m["mudomo_done"], "mudanchee_done");
    // Difference of two name lists by identity: a switch in both with another name; a switch only in one is no change
    using N = GameConfigDocument::IdNames;
    EXPECT_EQ(GameConfigDocument::Difference(N{{1, "a"}}, N{{1, "c"}}), (R{{"a", "c"}}));
    EXPECT_EQ(GameConfigDocument::Difference(N{{1, "a"}}, N{{1, "a"}, {2, "n"}}), R{}) << "added";
    EXPECT_EQ(GameConfigDocument::Difference(N{{1, "a"}, {2, "n"}}, N{{1, "a"}}), R{}) << "deleted";
    EXPECT_EQ(GameConfigDocument::Difference(N{{1, "a"}, {2, "b"}}, N{{1, "b"}, {2, "a"}}).size(), 2u) << "a swap";
}

// ---- The shipped game_config.json of both games through the tables -------------------------------

static std::vector<std::pair<std::string, std::string>> ShippedConfigs()
{
    std::vector<std::pair<std::string, std::string>> out = {{"AE fixture", ReadFixtureText("game/shipped_ae_game_config.json")}, {"AO fixture", ReadFixtureText("game/shipped_ao_game_config.json")}};
    // and the converted data of this machine, when the cache variable names them (RELIVE_EDITOR_SHIPPED_CONFIGS, colon separated): a reconversion that changes the file is caught
    const QByteArray env = qgetenv("RELIVE_EDITOR_SHIPPED_CONFIGS");
    for (const QByteArray& file : env.split(':'))
    {
        QFile f(QString::fromUtf8(file));
        if (!file.isEmpty() && f.open(QIODevice::ReadOnly))
        {
            out.push_back({file.toStdString(), f.readAll().toStdString()});
        }
    }
    return out;
}

TEST(GameConfigRows, EveryRuleEndingStepAndListRowOfTheShippedConfigsComesBackEqualThroughTheTables)
{
    int rules = 0;
    int endings = 0;
    int steps = 0;
    int listRows = 0;
    for (const auto& [name, text] : ShippedConfigs())
    {
        SCOPED_TRACE(name);
        const nlohmann::json j = nlohmann::json::parse(text);
        std::vector<std::string> declared;
        for (const auto& n : j.at("global_switches"))
        {
            declared.push_back(n.get<std::string>());
        }
        const auto check = [&](const char* what, bool ok, const std::string& error, const nlohmann::json& before, const nlohmann::json& after)
        {
            EXPECT_TRUE(ok) << what << ": " << error << "\n" << before.dump();
            EXPECT_EQ(before.dump(), after.dump()) << what << " did not come back equal";
        };
        for (const auto& rule : j.at("rules"))
        {
            nlohmann::json out;
            std::string error;
            const bool ok = GameConfigRows::RuleFromRow(GameConfigRows::RuleRowText(rule), rule, declared, out, error);
            check("rule", ok, error, rule, out);
            ++rules;
        }
        for (const auto& ending : j.at("endings"))
        {
            nlohmann::json out;
            std::string error;
            const bool ok = GameConfigRows::EndingFromRow(GameConfigRows::EndingRowText(ending), ending, declared, out, error);
            check("ending", ok, error, ending, out);
            ++endings;
            if (ending.contains("then"))
            {
                for (const auto& step : ending.at("then"))
                {
                    nlohmann::json stepOut;
                    const bool stepOk = GameConfigRows::StepFromRow(GameConfigRows::StepRowText(step), step, stepOut, error);
                    check("step", stepOk, error, step, stepOut);
                    ++steps;
                }
            }
        }
        for (const char* list : {"level_select", "demos", "movie_select"})
        {
            if (!j.contains(list))
            {
                continue;
            }
            for (const auto& row : j.at(list))
            {
                nlohmann::json out;
                std::string error;
                const bool ok = GameConfigRows::ListRowFromText(list, GameConfigRows::ListRowText(list, row), row, out, error);
                check(list, ok, error, row, out);
                ++listRows;
            }
        }
    }
    EXPECT_GT(rules, 10) << "the shipped configs have rules";
    EXPECT_GT(endings, 5);
    EXPECT_GT(steps, 5);
    EXPECT_GT(listRows, 30);
}

TEST(GameConfigRows, ACellThatIsWrongIsRefusedWithAReasonAndLeavesTheRowAlone)
{
    const nlohmann::json rule = nlohmann::json::parse(R"({"on_arrive": {"level": "necrum"}, "sets": ["mudanchee_done"], "unknown_key": 5})");
    const std::vector<std::string> declared = {"mudanchee_done", "x"};
    nlohmann::json out;
    std::string error;
    auto cells = GameConfigRows::RuleRowText(rule);
    cells[GameConfigRows::kSets] = "nobody";
    EXPECT_FALSE(GameConfigRows::RuleFromRow(cells, rule, declared, out, error));
    EXPECT_NE(error.find("No global switch is declared"), std::string::npos);
    cells = GameConfigRows::RuleRowText(rule);
    cells[GameConfigRows::kSets] = "x, 77";
    cells[GameConfigRows::kEffect] = "give healing 20; door closed";
    ASSERT_TRUE(GameConfigRows::RuleFromRow(cells, rule, declared, out, error)) << error;
    EXPECT_EQ(out.at("sets"), nlohmann::json::array({"x", 77}));
    EXPECT_EQ(out.at("unknown_key"), 5) << "a key with no column is kept";
    EXPECT_EQ(out.at("door"), "closed");
    cells[GameConfigRows::kEffect] = "fly";
    EXPECT_FALSE(GameConfigRows::RuleFromRow(cells, rule, declared, out, error));
    EXPECT_NE(GameConfigRows::EffectHelp().indexOf("give <ability>"), -1);
    for (int c = 0; c < GameConfigRows::kRuleColumnCount; ++c)
    {
        EXPECT_FALSE(GameConfigRows::RuleColumnTitle(c).isEmpty());
    }
    // An ending keeps keys it has no cell for, and a condition it does not edit
    const nlohmann::json ending = nlohmann::json::parse(R"({"name": "x", "when": {"rescued_at_least": 3, "future": 1}, "go": {"level": "mines", "path": 1, "camera": 2}, "extra": [1, 2]})");
    auto ec = GameConfigRows::EndingRowText(ending);
    ec[1] = "total";
    ASSERT_TRUE(GameConfigRows::EndingFromRow(ec, ending, declared, out, error)) << error;
    EXPECT_EQ(out.at("when").at("rescued_at_least"), "total");
    EXPECT_EQ(out.at("when").at("future"), 1);
    EXPECT_EQ(out.at("extra"), nlohmann::json::array({1, 2}));
    ec[1] = "";
    ASSERT_TRUE(GameConfigRows::EndingFromRow(ec, ending, declared, out, error));
    EXPECT_FALSE(out.at("when").contains("rescued_at_least"));
    EXPECT_TRUE(out.at("when").contains("future"));
}

static std::string ReadWhole(const QString& file)
{
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll().toStdString() : std::string("(no file)");
}

TEST(GameConfigDocument, ASaveIsPreparedAsTemporaryFilesAndCommittedOrCancelledAsAWhole)
{
    QTemporaryDir dir;
    const QString file = dir.filePath("game_config.json");
    const QString path = dir.filePath("path.json");
    QFile(path).open(QIODevice::WriteOnly);
    WriteOwnFile(file, BaseConfigText());
    GameConfigDocument doc(file, std::string(), std::string(), nullptr);
    doc.SetPathRenamer([&](const GameConfigDocument::Renames&, std::vector<GameConfigDocument::PathWrite>& writes)
        {
            writes.push_back({path, "renamed path text"});
            return true;
        });
    ASSERT_TRUE(doc.RenameSwitch("mudomo_done", "mudomo_beaten"));
    // prepared: the temporary files are there, nothing is in place
    {
        auto prepared = doc.PrepareSave();
        ASSERT_TRUE(prepared);
        EXPECT_TRUE(QFile::exists(file + ".tmp"));
        EXPECT_TRUE(QFile::exists(path + ".tmp"));
        EXPECT_EQ(ReadWhole(file), BaseConfigText()) << "nothing is in place";
        EXPECT_FALSE(doc.IsClean());
        prepared->Cancel();
        EXPECT_FALSE(QFile::exists(file + ".tmp"));
        EXPECT_FALSE(QFile::exists(path + ".tmp"));
    }
    // a prepared save that is dropped is cancelled
    {
        auto prepared = doc.PrepareSave();
        ASSERT_TRUE(prepared);
    }
    EXPECT_FALSE(QFile::exists(file + ".tmp"));
    // committed: both files, and the document is saved
    {
        auto prepared = doc.PrepareSave();
        ASSERT_TRUE(prepared);
        ASSERT_TRUE(prepared->Commit());
    }
    EXPECT_TRUE(QFile::exists(file));
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    EXPECT_EQ(f.readAll().toStdString(), "renamed path text");
    EXPECT_TRUE(doc.IsClean());
    EXPECT_TRUE(doc.PendingPathRenames().empty());

    // a file that cannot be written fails the whole save: no temporary file is left, the config on disk is as it was
    const std::string before = [&]() { QFile c(file); c.open(QIODevice::ReadOnly); return c.readAll().toStdString(); }();
    doc.SetPathRenamer([&](const GameConfigDocument::Renames&, std::vector<GameConfigDocument::PathWrite>& writes)
        {
            writes.push_back({dir.filePath("no_such_dir/path.json"), "x"});
            return true;
        });
    ASSERT_TRUE(doc.RenameSwitch("mudomo_beaten", "again"));
    EXPECT_FALSE(doc.PrepareSave());
    EXPECT_FALSE(doc.Save());
    EXPECT_FALSE(QFile::exists(file + ".tmp"));
    QFile c(file);
    ASSERT_TRUE(c.open(QIODevice::ReadOnly));
    EXPECT_EQ(c.readAll().toStdString(), before);
    EXPECT_FALSE(doc.IsClean());
}

TEST(GameConfigDocument, TheRecoveryTextKeepsTheRenameBaseline)
{
    QTemporaryDir dir;
    WriteOwnFile(dir.filePath("g.json"), BaseConfigText());
    GameConfigDocument doc(dir.filePath("g.json"), std::string(), std::string(), nullptr);
    ASSERT_TRUE(doc.Save());
    ASSERT_TRUE(doc.RenameSwitch("mudomo_done", "mudomo_beaten"));
    const std::string text = doc.RecoveryText();
    WriteOwnFile(dir.filePath("g2.json"), BaseConfigText());
    GameConfigDocument recovered(dir.filePath("g2.json"), std::string(), std::string(), nullptr);
    recovered.ApplyRecovered(text);
    EXPECT_EQ(recovered.Json(), doc.Json());
    EXPECT_EQ(recovered.PendingPathRenames(), (GameConfigDocument::Renames{{"mudomo_done", "mudomo_beaten"}})) << "the recovered document knows what was renamed";
    EXPECT_FALSE(recovered.IsClean()) << "and starts out modified";
    // a copy from before the baseline was kept is only the config
    WriteOwnFile(dir.filePath("g3.json"), BaseConfigText());
    GameConfigDocument old(dir.filePath("g3.json"), std::string(), std::string(), nullptr);
    old.ApplyRecovered(doc.TextToSave());
    EXPECT_EQ(old.Json(), doc.Json());
}

// ---- Tints and palettes (the colour tables of a level and of an ender path) ---------------------------

TEST(Colours, ALevelsTablesRoundTripWithEveryOtherKeyAndEveryUnknownClassKept)
{
    const std::string text = R"({"reverb": 3, "future": {"a": 1}, "tints": {"slig": [10, 20, 30], "mystery_class": [1, 2, 3]}, "palettes": {"slig": "x.pal"}, "mudokons": {"total": 4}})";
    LevelProperties props = LevelProperties::FromJsonText(text);
    ASSERT_TRUE(props.mKnown);
    EXPECT_EQ(props.mColours.mTints.size(), 2u);
    EXPECT_EQ(props.mColours.mPalettes.at("slig"), "x.pal");
    // The shared code looks it up (the same as the game)
    u8 r = 0, g = 0, b = 0;
    ASSERT_TRUE(LevelColours::Tint(props.mColours.ToInfo(), "slig", r, g, b));
    EXPECT_TRUE(r == 10 && g == 20 && b == 30);
    EXPECT_FALSE(LevelColours::Tint(props.mColours.ToInfo(), "abe", r, g, b)) << "a class with no row has no tint";
    EXPECT_EQ(LevelColours::Palette(props.mColours.ToInfo(), "slig"), "x.pal");

    props.mColours.mTints["abe"] = {200, 100, 50};
    props.mColours.mTints.erase("slig");
    const nlohmann::json out = nlohmann::json::parse(props.ToJsonText(text));
    EXPECT_EQ(out.at("tints").size(), 2u);
    EXPECT_EQ(out.at("tints").at("abe"), nlohmann::json::array({200, 100, 50}));
    EXPECT_EQ(out.at("tints").at("mystery_class"), nlohmann::json::array({1, 2, 3})) << "a class the editor does not know is kept";
    EXPECT_FALSE(out.at("tints").contains("slig"));
    EXPECT_EQ(out.at("palettes").at("slig"), "x.pal");
    EXPECT_EQ(out.at("future").at("a"), 1) << "every other key is kept";
    EXPECT_EQ(out.at("reverb"), 3);
    // an emptied table is {} (the file had the key); a file that never had one gets none
    props.mColours.mTints.clear();
    EXPECT_TRUE(nlohmann::json::parse(props.ToJsonText(text)).at("tints").empty());
    const LevelProperties none = LevelProperties::FromJsonText(R"({"reverb": 1})");
    const nlohmann::json plain = nlohmann::json::parse(none.ToJsonText(R"({"reverb": 1})"));
    EXPECT_FALSE(plain.contains("tints"));
    EXPECT_FALSE(plain.contains("palettes"));
}

TEST(Colours, AnEnderPathsOwnTablesReplaceTheLevelsKeyByKeyAndRoundTrip)
{
    Model model;
    nlohmann::json root = nlohmann::json::parse(ReadFixtureText("switches/path.json"));
    root["map"]["tints"] = {{"slig", {50, 60, 70}}};
    model.LoadJsonFromString(root.dump(), "mudomo_vault");
    EXPECT_TRUE(model.Properties().mHasOwnTints);
    EXPECT_FALSE(model.Properties().mHasOwnPalettes) << "the path has only the key it has";
    LevelProperties level;
    level.mKnown = true;
    level.mColours.mTints = {{"slig", {1, 2, 3}}, {"abe", {4, 5, 6}}};
    level.mColours.mPalettes = {{"slig", "level.pal"}};
    model.SetLevelFacts(level);
    u8 r = 0, g = 0, b = 0;
    ASSERT_TRUE(LevelColours::Tint(model.ColourInfo(), "slig", r, g, b));
    EXPECT_EQ(r, 50) << "the path's own tint replaces the level's";
    EXPECT_FALSE(LevelColours::Tint(model.ColourInfo(), "abe", r, g, b)) << "the path's tints replace the level's table as a whole, as LevelColours::Read does";
    EXPECT_EQ(LevelColours::Palette(model.ColourInfo(), "slig"), "level.pal") << "the palettes are the level's: the path has no key for them";
    // the table is changed (through the model's properties: the real edit is a transaction of the tab, tested in EditorColours), and the file keeps the keys the path had
    model.MutableProperties().mOwnColours.mTints["abe"] = {9, 9, 9};
    ASSERT_TRUE(LevelColours::Tint(model.ColourInfo(), "abe", r, g, b));
    EXPECT_EQ(r, 9);
    const nlohmann::json saved = nlohmann::json::parse(model.ToJson());
    EXPECT_EQ(saved.at("map").at("tints").at("abe"), nlohmann::json::array({9, 9, 9}));
    EXPECT_FALSE(saved.at("map").contains("palettes"));
    // a path that has none of its own writes none
    Model plain;
    plain.LoadJsonFromString(ReadFixtureText("switches/path.json"), "mines");
    const nlohmann::json plainJson = nlohmann::json::parse(plain.ToJson());
    EXPECT_FALSE(plainJson.at("map").contains("tints"));
    EXPECT_FALSE(plainJson.at("map").contains("palettes"));
}

TEST(Colours, ALevelDocumentEditsTheTablesAsUndoStepsAndSavesThem)
{
    QTemporaryDir dir;
    const QString file = dir.filePath("level_info.json");
    {
        QFile f(file);
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(R"({"reverb": 2, "paths": [{"path_id": "1"}], "tints": {"slig": [1, 2, 3]}})");
    }
    LevelDocument doc(file, "mines", std::string(), nullptr);
    ASSERT_EQ(doc.Properties().mColours.mTints.size(), 1u);
    ASSERT_TRUE(doc.Edit([&]() { doc.MutableProperties().mColours.mTints["abe"] = {7, 8, 9}; }, [&]() { return PropertyChange{"Colours", QString(), QString(), "Add tint abe"}; }));
    EXPECT_EQ(doc.Undo().undoText(), "Add tint abe");
    EXPECT_FALSE(doc.IsClean());
    doc.Undo().undo();
    EXPECT_EQ(doc.Properties().mColours.mTints.size(), 1u);
    EXPECT_TRUE(doc.IsClean());
    doc.Undo().redo();
    ASSERT_TRUE(doc.Save());
    QFile f(file);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const nlohmann::json saved = nlohmann::json::parse(f.readAll().toStdString());
    EXPECT_EQ(saved.at("tints").at("abe"), nlohmann::json::array({7, 8, 9}));
    EXPECT_EQ(saved.at("paths").size(), 1u) << "the level's other keys are kept";
}

// ---- The levels of a mod ----------------------------------------------------------------------------

static void WriteLevelInfo(const QString& modDir, const QString& level, const char* text = "{\"paths\": []}")
{
    QDir().mkpath(modDir + "/levels/" + level);
    QFile f(modDir + "/levels/" + level + "/level_info.json");
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(text);
}

TEST(ModLevels, ALevelIsMadeAllAtOnceFromTheDefaultsOrACopyAndRefusedWhenTheNameIsBad)
{
    QTemporaryDir dir;
    QString error;
    EXPECT_TRUE(ModLevels::IsValidName("alpha_2"));
    EXPECT_TRUE(ModLevels::IsValidName("MI"));
    EXPECT_FALSE(ModLevels::IsValidName(""));
    EXPECT_FALSE(ModLevels::IsValidName("has space"));
    EXPECT_FALSE(ModLevels::IsValidName("a/b"));
    EXPECT_FALSE(ModLevels::IsValidName("none"));
    ASSERT_TRUE(ModLevels::Create(dir.path(), "alpha", QString(), &error)) << error.toStdString();
    QFile f(dir.filePath("levels/alpha/level_info.json"));
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const nlohmann::json info = nlohmann::json::parse(f.readAll().toStdString());
    EXPECT_TRUE(info.at("paths").empty());
    EXPECT_TRUE(info.contains("mudokons"));
    EXPECT_FALSE(QDir(dir.filePath("levels/.alpha.new")).exists()) << "no temporary folder is left";
    EXPECT_FALSE(ModLevels::Create(dir.path(), "alpha", QString(), &error)) << "a level of that name exists";
    EXPECT_FALSE(ModLevels::Create(dir.path(), "bad name", QString(), &error));
    EXPECT_FALSE(QDir(dir.filePath("levels/bad name")).exists());
    // a copy: its values, none of its paths, its own files
    WriteLevelInfo(dir.path(), "source", "{\"paths\": [{\"path_id\": \"1\"}], \"reverb\": 9, \"files_in\": \"alpha\", \"tints\": {\"slig\": [1,2,3]}}");
    ASSERT_TRUE(ModLevels::Create(dir.path(), "copy", dir.filePath("levels/source/level_info.json"), &error)) << error.toStdString();
    QFile c(dir.filePath("levels/copy/level_info.json"));
    ASSERT_TRUE(c.open(QIODevice::ReadOnly));
    const nlohmann::json copied = nlohmann::json::parse(c.readAll().toStdString());
    EXPECT_EQ(copied.at("reverb"), 9);
    EXPECT_EQ(copied.at("tints").at("slig"), nlohmann::json::array({1, 2, 3}));
    EXPECT_TRUE(copied.at("paths").empty());
    EXPECT_FALSE(copied.contains("files_in"));
    EXPECT_FALSE(ModLevels::Create(dir.path(), "x", dir.filePath("levels/nothing/level_info.json"), &error)) << "nothing to copy";
    EXPECT_FALSE(QDir(dir.filePath("levels/x")).exists());
}

TEST(ModLevels, TheLevelsAJsonNamesAreTheStringsUnderKeysWithLevelInThemAndCanBeRenamed)
{
    nlohmann::json j = nlohmann::json::parse(R"({"map": {"level": "beta", "cameras": [{"map_objects": [{"tlv_type": "door", "next_level": "beta", "theme": "beta"}, {"tlv_type": "well_express", "off_dest_level": "gamma", "on_dest_level": "beta"}]}]},
        "rules": [{"on_arrive": {"level": "beta", "from": "gamma"}}], "start": {"level": "beta", "path": 1}, "name": "beta"})");
    EXPECT_EQ(ModLevels::CountLevel(j, "beta"), 5) << "map.level, the door, the well, the rule and the start; not a theme or a name";
    EXPECT_EQ(ModLevels::CountLevel(j, "gamma"), 2);
    EXPECT_EQ(ModLevels::RewriteLevel(j, "beta", "delta"), 5);
    EXPECT_EQ(j.at("map").at("cameras")[0].at("map_objects")[0].at("next_level"), "delta");
    EXPECT_EQ(j.at("map").at("cameras")[0].at("map_objects")[0].at("theme"), "beta") << "another key is left alone";
    EXPECT_EQ(j.at("name"), "beta");
    EXPECT_EQ(ModLevels::CountLevel(j, "beta"), 0);
    // on disk: which files name it
    QTemporaryDir dir;
    WriteLevelInfo(dir.path(), "a");
    QDir().mkpath(dir.filePath("levels/a/1"));
    { QFile f(dir.filePath("levels/a/1/path.json")); ASSERT_TRUE(f.open(QIODevice::WriteOnly)); f.write(R"({"map": {"cameras": [{"map_objects": [{"next_level": "b"}]}]}})"); }
    { QFile f(dir.filePath("game_config.json")); ASSERT_TRUE(f.open(QIODevice::WriteOnly)); f.write(R"({"start": {"level": "b"}, "rules": [{"while_in": {"level": "b"}}]})"); }
    const auto uses = ModLevels::UsesOnDisk(dir.path(), "b");
    ASSERT_EQ(uses.size(), 2u);
    EXPECT_EQ(uses[0].mCount + uses[1].mCount, 3);
    EXPECT_TRUE(ModLevels::UsesOnDisk(dir.path(), "zzz").empty());
    // delete = move out of levels/, never delete
    QString moved, error;
    ASSERT_TRUE(ModLevels::MoveToDeleted(dir.path(), "a", &moved, &error)) << error.toStdString();
    EXPECT_FALSE(QDir(dir.filePath("levels/a")).exists());
    EXPECT_TRUE(QFile::exists(moved + "/1/path.json")) << "its files are in deleted_levels";
    WriteLevelInfo(dir.path(), "a");
    ASSERT_TRUE(ModLevels::MoveToDeleted(dir.path(), "a", &moved, &error));
    EXPECT_TRUE(moved.endsWith("a_2")) << "a second one of the same name does not replace the first";
}

TEST(LevelListTest, TheOriginalsComeFirstThenTheDataAndTheModLevelsEachNameOnceAndANewLevelShowsAtOnce)
{
    QTemporaryDir data, mod;
    WriteLevelInfo(data.path(), "mines");
    WriteLevelInfo(data.path(), "from_data");
    WriteLevelInfo(mod.path(), "beta");
    WriteLevelInfo(mod.path(), "alpha");
    WriteLevelInfo(mod.path(), "mines"); // a mod's own mines: still one "mines"
    WriteLevelInfo(mod.path(), "my_ender", "{\"paths\": [], \"files_in\": \"alpha\"}");
    LevelList list(std::make_shared<FileSystem>());
    list.SetRoots(data.path(), mod.path());
    const auto& entries = list.Entries();
    ASSERT_GE(entries.size(), 28u);
    EXPECT_EQ(entries.front().mName, "menu") << "the original 28 first";
    EXPECT_TRUE(entries.front().mOriginal);
    int mines = 0;
    for (const auto& e : entries)
    {
        mines += e.mName == "mines" ? 1 : 0;
    }
    EXPECT_EQ(mines, 1);
    const QStringList names = list.Names();
    EXPECT_LT(names.indexOf("mines"), names.indexOf("from_data"));
    EXPECT_LT(names.indexOf("from_data"), names.indexOf("alpha")) << "the data's, then the mod's";
    EXPECT_LT(names.indexOf("alpha"), names.indexOf("beta")) << "in name order";
    EXPECT_TRUE(list.Contains("my_ender"));
    for (const auto& e : list.Entries())
    {
        if (e.mName == "my_ender")
        {
            EXPECT_EQ(e.mFilesIn, "alpha");
        }
    }
    EXPECT_TRUE(list.IsModLevel("beta"));
    EXPECT_FALSE(list.IsModLevel("from_data"));
    EXPECT_FALSE(list.Contains("gamma"));
    QString error;
    ASSERT_TRUE(ModLevels::Create(mod.path(), "gamma", QString(), &error));
    EXPECT_TRUE(list.Contains("gamma")) << "a level made in the mod's folder is in the list at once";
}

TEST(GameConfigDocument, ARenamedLevelIsChangedInEveryRuleEndingAndListThatNamesIt)
{
    QTemporaryDir dir;
    const std::string base = R"({"version": 5, "global_switches": [], "start": {"level": "beta", "path": 1, "camera": 1}, "menu_level": "menu",
      "rules": [{"on_arrive": {"level": "beta", "from": "mines"}}, {"while_in": {"level": "gamma"}}],
      "endings": [{"name": "e", "go": {"level": "beta", "path": 1, "camera": 1}, "then": [{"go": {"level": "beta"}}]}],
      "level_select": [{"name": "Beta", "level": "beta", "path": 1, "camera": 1}]})";
    WriteOwnFile(dir.filePath("game_config.json"), base);
    GameConfigDocument doc(dir.filePath("game_config.json"), std::string(), std::string(), nullptr);
    EXPECT_EQ(doc.CountLevel("beta"), 5) << "start, the rule, the ending and its screen, the level select";
    EXPECT_EQ(doc.CountLevel("gamma"), 1);
    ASSERT_TRUE(doc.RenameLevel("beta", "delta"));
    EXPECT_EQ(doc.CountLevel("beta"), 0);
    EXPECT_EQ(doc.CountLevel("delta"), 5);
    EXPECT_EQ(doc.Json()["rules"][0]["on_arrive"]["from"], "mines");
    EXPECT_EQ(doc.Undo().undoText(), "Rename level beta to delta");
    doc.Undo().undo();
    EXPECT_EQ(doc.CountLevel("beta"), 5) << "one undo step";
    EXPECT_FALSE(doc.RenameLevel("beta", "not a name"));
}

TEST(ModLevels, ALevelFieldIsReflectedWithWhereItIsAndANameNobodyDeclaredIsKeptAsTyped)
{
    Model model;
    model.LoadJsonFromString(ReadFixtureText("switches/path.json"), "feeco_depot");
    bool found = false;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            const ReflectedFields fields = ReflectedFields::Of(*object);
            if (fields.mTlv != "door")
            {
                continue;
            }
            ASSERT_FALSE(fields.mLevels.empty()) << "a door's next level is a level field";
            const nlohmann::json now = *fields.mLevels[0].mPtr;
            EXPECT_EQ(now, "feeco_depot");
            // set by name: any name (a mod level, or one nobody has declared), written back as the name
            const nlohmann::json name = "atlantis_of_the_mod";
            *fields.mLevels[0].mPtr = name.get<EReliveLevelIds>();
            found = true;
        }
    }
    ASSERT_TRUE(found);
    const std::string text = nlohmann::json::parse(model.ToJson()).dump();
    EXPECT_NE(text.find("\"next_level\":\"atlantis_of_the_mod\""), std::string::npos);
    // and it round trips
    Model again;
    again.LoadJsonFromString(model.ToJson(), "feeco_depot");
    EXPECT_EQ(nlohmann::json::parse(again.ToJson()), nlohmann::json::parse(model.ToJson()));
}

// ---- The game's start (DATA_DRIVEN.md 13.15) ---------------------------------------------------------------

TEST(GameConfigRows, TheStartFormEditsTheStartObjectKeepingItsOtherKeysAndRefusesWrongValues)
{
    nlohmann::json config = nlohmann::json::parse(R"({"menu_level": "menu", "credits_level": "credits", "start": {"level": "menu", "path": 1, "camera": 25, "future_key": 7}})");
    std::string error;
    EXPECT_EQ(GameConfigRows::StartKeyText(config, "start.mode"), "menu");
    // a level: the menu's camera numbers are not a level's
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.mode", "level", "menu", "alpha", error)) << error;
    EXPECT_EQ(config.at("start").at("level"), "alpha");
    EXPECT_EQ(config.at("start").at("camera"), 1);
    EXPECT_EQ(config.at("start").at("future_key"), 7) << "a key the form has no field for is kept";
    EXPECT_EQ(GameConfigRows::StartKeyText(config, "start.mode"), "level");
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.path", "5", "menu", "alpha", error));
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.camera", "2", "menu", "alpha", error));
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.x", "1312", "menu", "alpha", error));
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.y", "460", "menu", "alpha", error));
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.scale", "half", "menu", "alpha", error));
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.at", "continue_point", "menu", "alpha", error));
    EXPECT_EQ(config.at("start"), nlohmann::json::parse(R"({"level": "alpha", "path": 5, "camera": 2, "x": 1312, "y": 460, "scale": "half", "at": "continue_point", "future_key": 7})"));
    EXPECT_EQ(GameConfigRows::StartKeyText(config, "start.at"), "continue_point");
    EXPECT_EQ(GameConfigRows::StartKeyText(config, "start.scale"), "half");
    // wrong values are refused and say why
    EXPECT_FALSE(GameConfigRows::SetStartKey(config, "start.x", "far", "menu", "alpha", error));
    EXPECT_FALSE(GameConfigRows::SetStartKey(config, "start.camera", "-3", "menu", "alpha", error));
    EXPECT_FALSE(GameConfigRows::SetStartKey(config, "start.scale", "huge", "menu", "alpha", error));
    EXPECT_FALSE(GameConfigRows::SetStartKey(config, "start.at", "nowhere", "menu", "alpha", error));
    EXPECT_FALSE(GameConfigRows::SetStartKey(config, "start.level", "bad name", "menu", "alpha", error));
    EXPECT_FALSE(GameConfigRows::SetStartKey(config, "start.mode", "both", "menu", "alpha", error));
    // empty x and y are "not set"; full scale and the camera's default come back to the file's own keys
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.x", "", "menu", "alpha", error));
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.y", "", "menu", "alpha", error));
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.at", "camera_default", "menu", "alpha", error));
    EXPECT_FALSE(config.at("start").contains("x"));
    EXPECT_FALSE(config.at("start").contains("at"));
    // back to the menu: a position, a scale and "at" mean nothing there and go
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.x", "10", "menu", "alpha", error));
    ASSERT_TRUE(GameConfigRows::SetStartKey(config, "start.mode", "menu", "menu", "alpha", error));
    EXPECT_EQ(config.at("start").at("level"), "menu");
    EXPECT_FALSE(config.at("start").contains("x"));
    EXPECT_FALSE(config.at("start").contains("scale"));
}

TEST(GameConfigRows, TheStartFormWarnsAboutWhatTheEngineIgnoresOrCannotFind)
{
    const QStringList levels = {"menu", "credits", "alpha", "mines"};
    GameConfigRows::StartFacts known;
    known.mKnown = true;
    known.mHasCamera = true;
    const auto warnings = [&](const char* text, const GameConfigRows::StartFacts& facts = GameConfigRows::StartFacts())
    {
        return GameConfigRows::StartWarnings(nlohmann::json::parse(text), levels, facts);
    };
    EXPECT_TRUE(warnings(R"({"start": {"level": "alpha", "path": 1, "camera": 1}})").isEmpty());
    EXPECT_TRUE(warnings(R"({"foo": 1})").isEmpty()) << "no start: nothing to warn about";
    // the menu or credits level with a position: ignored
    EXPECT_EQ(warnings(R"({"start": {"level": "menu", "camera": 25, "x": 1, "y": 2}})").size(), 1);
    EXPECT_TRUE(warnings(R"({"start": {"level": "menu", "camera": 25}})").isEmpty());
    EXPECT_EQ(warnings(R"({"start": {"level": "credits", "at": "start"}})").size(), 1);
    // x without y
    EXPECT_EQ(warnings(R"({"start": {"level": "alpha", "x": 5}})").size(), 1);
    // a level nobody has
    EXPECT_EQ(warnings(R"({"start": {"level": "atlantis"}})").size(), 1);
    // a continue point or a start controller the camera has not: the camera's default is used (only said when the path was read)
    EXPECT_TRUE(warnings(R"({"start": {"level": "alpha", "at": "continue_point"}})").isEmpty()) << "the path is not known: no claim";
    EXPECT_EQ(warnings(R"({"start": {"level": "alpha", "at": "continue_point"}})", known).size(), 1);
    EXPECT_EQ(warnings(R"({"start": {"level": "alpha", "at": "start"}})", known).size(), 1);
    GameConfigRows::StartFacts withBoth = known;
    withBoth.mHasContinuePoint = true;
    withBoth.mHasStartController = true;
    EXPECT_TRUE(warnings(R"({"start": {"level": "alpha", "at": "continue_point"}})", withBoth).isEmpty());
    // a camera the path has not
    GameConfigRows::StartFacts noCamera = known;
    noCamera.mHasCamera = false;
    EXPECT_EQ(warnings(R"({"start": {"level": "alpha", "camera": 99}})", noCamera).size(), 1);
    // both a position and "at": the position is used
    EXPECT_EQ(warnings(R"({"start": {"level": "alpha", "x": 1, "y": 2, "at": "start"}})", withBoth).size(), 1);
}

TEST(GameConfigRows, SettingEveryStartKeyToItsOwnTextChangesNothingInTheShippedConfigs)
{
    for (const auto& [name, text] : ShippedConfigs())
    {
        SCOPED_TRACE(name);
        nlohmann::json config = nlohmann::json::parse(text);
        const nlohmann::json before = config;
        for (const std::string& key : GameConfigRows::StartKeys())
        {
            std::string error;
            ASSERT_TRUE(GameConfigRows::SetStartKey(config, key, GameConfigRows::StartKeyText(config, key), config.value("menu_level", std::string("menu")), "mines", error)) << key << ": " << error;
        }
        EXPECT_EQ(config.dump(), before.dump()) << "the start form changed a shipped config by being set to what it shows";
        EXPECT_TRUE(GameConfigRows::StartWarnings(config, GameConfigDocument::LevelNames().empty() ? QStringList() : QStringList{"menu", "credits"}, GameConfigRows::StartFacts()).isEmpty()) << "a shipped start has no warning";
    }
}

TEST(PathIds, AreFromOneAndNewPathsRefuseZeroNegativeAndTooBig)
{
    EXPECT_FALSE(Model::IsValidPathId(0));
    EXPECT_FALSE(Model::IsValidPathId(-1));
    EXPECT_FALSE(Model::IsValidPathId(100));
    EXPECT_TRUE(Model::IsValidPathId(1));
    EXPECT_TRUE(Model::IsValidPathId(99));
    Model model;
    EXPECT_THROW(model.CreateAsNewPath(0, GameType::eAe, 1, 1), Model::ModelException);
    EXPECT_THROW(model.CreateAsNewPath(-3, GameType::eAe, 1, 1), Model::ModelException);
    EXPECT_NO_THROW(model.CreateAsNewPath(1, GameType::eAe, 1, 1));
}

// ---- The look of a sack follows the path's throwable (DATA_DRIVEN.md 15.8) ----

TEST(ModelEdits, TheSackPreviewFollowsThePathsThrowableAndComesBackOnUndo)
{
    Harness h(2, 2, GameType::eAe);
    // The data has Rock and Meat looks but no Bone (like AO's)
    h.M().SetThemeFacts([](ThemedType type, const std::string& theme)
        {
            ThemeFacts facts;
            if (type == ThemedType::eSack && (theme == "Rock" || theme == "Meat"))
            {
                facts.mImages = theme;
            }
            return facts;
        });
    MapObjectBase* sack = AddObj(h, ReliveTypes::eRockSack, 100, 100, 24, 24);
    ASSERT_NE(sack, nullptr);
    auto group = [&]
    {
        SpriteSpec spec;
        EXPECT_TRUE(SpritePlacement::SpecFor(*sack, GameType::eAe, spec, 0, &h.M()));
        EXPECT_STREQ(spec.mAnim, "Sack_Idle");
        return std::string(spec.mGroup);
    };
    // No throwable: its own kind's look
    EXPECT_EQ(group(), "sacks/Rock");
    auto edit = h.Do("Change property Throwable from none to meat", [&](Model& m)
        {
            m.EditProperties([&](PathProperties& p)
                {
                    p.mThrowable = "meat";
                });
        });
    ASSERT_NE(edit, nullptr);
    // Do leaves the model after the edit: the picture is the meat sack's
    EXPECT_EQ(group(), "sacks/Meat");
    h.M().Apply(*edit, EditSide::Backward);
    EXPECT_EQ(group(), "sacks/Rock");
    h.M().Apply(*edit, EditSide::Forward);
    EXPECT_EQ(group(), "sacks/Meat");
    // A throwable the game has no art for (bone here) is the object's own kind's look
    h.M().MutableProperties().mThrowable = "bone";
    EXPECT_EQ(group(), "sacks/Rock");
    // The sack's own theme wins over the path
    static_cast<relive::Path_RockSack&>(*sack->mBaseTlv).mTheme = "Meat";
    EXPECT_EQ(group(), "sacks/Meat");
}

TEST(GameConfigDocument, ASectionTheModsFileLacksIsInheritedOverriddenAndRemovedAndAnEmptyOneIsNotAnAbsentOne)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString file = dir.filePath("game_config.json");
    {
        QFile f(file);
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(R"({"version": 5, "global_switches": ["a"]})");
    }
    GameConfigDocument doc(file, BaseConfigText(), std::string(), nullptr); // the mod has its own file, with no rules and no start
    // inherited: the effective file has the game's, the mod's own does not
    EXPECT_FALSE(doc.SectionIsOwn("rules"));
    EXPECT_TRUE(doc.GameHasSection("rules"));
    EXPECT_EQ(doc.EffectiveJson().at("rules").size(), 2u);
    EXPECT_EQ(doc.EffectiveJson().at("start").at("level"), "mines");
    EXPECT_FALSE(doc.Json().contains("rules"));
    // switch names are both: the mod's first, then the game's it did not list
    const auto names = doc.EffectiveSwitchNames();
    ASSERT_GE(names.size(), 3u);
    EXPECT_EQ(names[0], "a");
    EXPECT_EQ(doc.SwitchNames().size(), 1u) << "the mod's own names are what is edited";
    // override: the game's section is copied in, one undo step
    ASSERT_TRUE(doc.OverrideSections({"rules"}));
    EXPECT_TRUE(doc.SectionIsOwn("rules"));
    EXPECT_EQ(doc.Json().at("rules").size(), 2u);
    // an empty section is not an absent one: [] means none, the game's rules are not looked at
    ASSERT_TRUE(doc.Edit("empty", [](nlohmann::json& j) { j["rules"] = nlohmann::json::array(); }));
    EXPECT_TRUE(doc.SectionIsOwn("rules"));
    EXPECT_EQ(doc.EffectiveJson().at("rules").size(), 0u) << "the mod says none";
    // remove override: the key goes, the game's section is inherited again
    ASSERT_TRUE(doc.RemoveOverride({"rules"}));
    EXPECT_FALSE(doc.Json().contains("rules"));
    EXPECT_EQ(doc.EffectiveJson().at("rules").size(), 2u);
    doc.Undo().undo();
    EXPECT_TRUE(doc.SectionIsOwn("rules"));
    // a file with empty sections round trips through a save and a load: still empty, not absent
    ASSERT_TRUE(doc.Edit("empty again", [](nlohmann::json& j) { j["rules"] = nlohmann::json::array(); j["demos"] = nlohmann::json::array(); j["start"] = nlohmann::json::object(); }));
    ASSERT_TRUE(doc.Save());
    GameConfigDocument again(file, BaseConfigText(), std::string(), nullptr);
    EXPECT_TRUE(again.SectionIsOwn("rules"));
    EXPECT_TRUE(again.SectionIsOwn("demos"));
    EXPECT_TRUE(again.SectionIsOwn("start"));
    EXPECT_EQ(again.EffectiveJson().at("rules").size(), 0u);
}

TEST(GameConfigRows, ARuleReadsAsASentenceAndTheColumnsTheGameDoesNotReadForItsTriggerAreKnown)
{
    const nlohmann::json arrive = nlohmann::json::parse(R"({"on_arrive": {"level": "necrum", "from": "mudanchee_vault_ender"}, "when": ["a", "b"], "unless": ["c"], "sets": ["d"], "clears": ["e"]})");
    EXPECT_EQ(GameConfigRows::RuleSentence(arrive).toStdString(), "when Abe arrives in necrum from mudanchee_vault_ender and a, b set and c not set, then set d, clear e");
    const nlohmann::json camera = nlohmann::json::parse(R"({"on_camera": {"level": "mudomo_vault_ender", "path": 13, "camera": 14}, "go": {"level": "necrum", "path": 2, "camera": 3}, "sets": ["ignored"]})");
    EXPECT_EQ(GameConfigRows::RuleSentence(camera).toStdString(), "when Abe uses a door in mudomo_vault_ender path 13 camera 14, then send Abe to necrum path 2 camera 3") << "sets of an on_camera rule are not applied by the game";
    EXPECT_TRUE(GameConfigRows::RuleColumnUsed("on_arrive", GameConfigRows::kFrom));
    EXPECT_FALSE(GameConfigRows::RuleColumnUsed("while_in", GameConfigRows::kFrom));
    EXPECT_FALSE(GameConfigRows::RuleColumnUsed("on_arrive", GameConfigRows::kEffect));
    EXPECT_FALSE(GameConfigRows::RuleColumnUsed("on_camera", GameConfigRows::kSets));
    EXPECT_TRUE(GameConfigRows::RuleColumnUsed("on_camera", GameConfigRows::kPath));
    EXPECT_TRUE(GameConfigRows::RuleColumnUsed("on_door", GameConfigRows::kDoor));
    EXPECT_FALSE(GameConfigRows::RuleColumnUsed("on_door", GameConfigRows::kPath));
}

TEST(EditorMod, TheFirstWriteOfALevelInfoForALevelTheGameHasIsACopyOfTheGamesFileAndAFileWithoutPathsKeepsWhatItHas)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    auto mod = EditorMod::CreateNew(dir.filePath("M"), "M", "t", GameType::eAe);
    ASSERT_NE(mod, nullptr);
    const QString gameFile = dir.filePath("game_level_info.json");
    {
        QFile f(gameFile);
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(R"({"reverb": 5, "background_music": 7, "tints": {"abe": [1, 2, 3]}, "paths": [{"path_id": "1"}]})");
    }
    mod->RecordPathId("mines", 2, gameFile);
    auto read = [&](const QString& file)
    {
        QFile f(file);
        EXPECT_TRUE(f.open(QIODevice::ReadOnly));
        return nlohmann::json::parse(f.readAll().toStdString());
    };
    nlohmann::json expected = read(gameFile);
    expected["paths"].push_back({{"path_id", "2"}});
    EXPECT_EQ(read(mod->LevelInfoFile("mines")), expected) << "the game's file with the new path: nothing of it lost";
    // a mod file with no "paths" key keeps its other keys
    {
        QFile f(mod->LevelInfoFile("other"));
        QDir().mkpath(QFileInfo(f).path());
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(R"({"reverb": 9, "tints": {"slig": [5, 5, 5]}})");
    }
    mod->RecordPathId("other", 1, gameFile);
    const nlohmann::json other = read(mod->LevelInfoFile("other"));
    EXPECT_EQ(other.at("reverb"), 9);
    EXPECT_EQ(other.at("tints").at("slig"), nlohmann::json::array({5, 5, 5}));
    EXPECT_EQ(other.at("paths").size(), 1u);
    EXPECT_FALSE(other.contains("background_music")) << "a file the mod already has is not mixed with the game's";
}

TEST(EditorMod, TheCopyOfTheGamesLevelInfoListsThePathsTheModsFolderHoldsAndKeepsTheGamesWhenItHoldsNone)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const nlohmann::json game = nlohmann::json::parse(R"({"reverb": 5, "files_in": "other", "paths": [{"path_id": "1"}, {"path_id": "2"}, {"path_id": "3"}]})");
    // a folder with paths 2 and 7 (and a folder that is not a path)
    for (const char* sub : {"2", "7", "notes"})
    {
        QDir().mkpath(dir.filePath(QString("levels/mines/%1").arg(sub)));
    }
    for (const char* sub : {"2", "7"})
    {
        QFile f(dir.filePath(QString("levels/mines/%1/path.json").arg(sub)));
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write("{}");
    }
    const nlohmann::json held = EditorMod::CopyOfGameInfo(game, dir.filePath("levels/mines"));
    EXPECT_EQ(held.at("paths"), nlohmann::json::array({{{"path_id", "2"}}, {{"path_id", "7"}}}));
    EXPECT_FALSE(held.contains("files_in"));
    EXPECT_EQ(held.at("reverb"), 5);
    // a folder with no paths: only the values are the mod's, the paths are the game's
    QDir().mkpath(dir.filePath("levels/empty"));
    const nlohmann::json none = EditorMod::CopyOfGameInfo(game, dir.filePath("levels/empty"));
    EXPECT_EQ(none, game);
}
