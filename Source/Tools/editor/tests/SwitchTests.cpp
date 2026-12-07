// The switch roles (what the game does with each switch field), and the links the editor computes from them.

#include "Model.hpp"
#include "SwitchGraph.hpp"
#include "SwitchRoles.hpp"
#include "EditorCamera.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "../../relive_lib/data_conversion/EnumSerialization.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <set>
#include <sstream>

static std::string ReadFixture(const std::string& relative)
{
    std::ifstream f(std::string(RELIVE_EDITOR_FIXTURES) + "/" + relative, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

TEST(SwitchRoles, EveryFieldNamedLikeASwitchInEitherGameHasARoleAndEveryRoleHasAField)
{
    std::set<std::pair<std::string, std::string>> reflected;
    std::vector<std::string> missing;
    for (auto& [type, funcs] : MapObjectBase::GetEditorFactoryRegistry())
    {
        if (!funcs.mNewFunc)
        {
            continue;
        }
        auto object = funcs.mNewFunc();
        const ReflectedFields fields = ReflectedFields::Of(*object);
        for (const std::string& list : fields.mSwitchLists)
        {
            reflected.insert({fields.mTlv, list});
        }
        for (const ReflectedInt& i : fields.mInts)
        {
            reflected.insert({fields.mTlv, i.mName});
            if (SwitchRoles::LooksLikeSwitchField(i.mName) && !SwitchRoles::Find(fields.mTlv, i.mName))
            {
                missing.push_back(fields.mTlv + " / " + i.mName);
            }
        }
    }
    for (const std::string& m : missing)
    {
        ADD_FAILURE() << "no switch role for " << m << " (add it to Source/Tools/audit/roles/switch_roles_data.py and run gen_switch_roles.py)";
    }
    for (const SwitchRoleEntry& e : SwitchRoles::All())
    {
        EXPECT_TRUE(reflected.count({e.mTlv, e.mLabel})) << "a role for a field that is not there: " << e.mTlv << " / " << e.mLabel;
        EXPECT_NE(std::string(e.mSource), "") << e.mTlv << " / " << e.mLabel << " has no source line";
    }
}

// The data side made every TLV switch field a SwitchId (a number or a global name): each is reflected through the SwitchId overload (the name-or-number widget), keeps its role, and nothing that has a switch role is a plain integer
TEST(SwitchRoles, EverySwitchIdFieldHasARoleAndNoFieldWithASwitchRoleIsStillAPlainInteger)
{
    int switchFields = 0;
    std::vector<std::string> problems;
    for (auto& [type, funcs] : MapObjectBase::GetEditorFactoryRegistry())
    {
        if (!funcs.mNewFunc)
        {
            continue;
        }
        auto object = funcs.mNewFunc();
        const ReflectedFields fields = ReflectedFields::Of(*object);
        std::set<std::string> switchLabels;
        for (const ReflectedInt& i : fields.mInts)
        {
            if (i.mKind == ReflectedInt::Kind::Switch)
            {
                switchLabels.insert(i.mName);
            }
        }
        for (const std::string& list : fields.mSwitchLists)
        {
            switchLabels.insert(list);
        }
        switchFields += static_cast<int>(switchLabels.size());
        for (const std::string& label : switchLabels)
        {
            const SwitchRoleEntry* role = SwitchRoles::Find(fields.mTlv, label);
            if (!role)
            {
                problems.push_back(fields.mTlv + " / " + label + ": a SwitchId field with no role");
            }
            else if (role->mRole == SwitchRole::NotAnId)
            {
                problems.push_back(fields.mTlv + " / " + label + ": a SwitchId field whose role says it is not a switch id");
            }
        }
        for (const ReflectedInt& i : fields.mInts)
        {
            const SwitchRoleEntry* role = SwitchRoles::Find(fields.mTlv, i.mName);
            if (role && role->mRole != SwitchRole::NotAnId && i.mKind != ReflectedInt::Kind::Switch && !switchLabels.count(i.mName))
            {
                problems.push_back(fields.mTlv + " / " + i.mName + ": has a switch role but is visited as a plain integer");
            }
        }
    }
    for (const std::string& p : problems)
    {
        ADD_FAILURE() << p;
    }
    EXPECT_GE(switchFields, 100) << "the data side has 110 switch fields in 66 structs";
}

TEST(SwitchRoles, TheEnginesIdsAndTheValueTypeBehave)
{
    EXPECT_TRUE(SwitchRef::FromNumber(0).IsNone());
    EXPECT_TRUE(SwitchRef::FromNumber(1).IsNone());
    EXPECT_FALSE(SwitchRef::FromNumber(2).IsNone());
    EXPECT_FALSE(SwitchRef::FromName("tomb_done").IsNone());
    EXPECT_TRUE(SwitchRef::FromName("tomb_done").IsGlobal());
    EXPECT_EQ(SwitchRef::FromNumber(12).ToString(), "12");
    EXPECT_NE(SwitchRoles::GameSetId(100), "");
    EXPECT_EQ(SwitchRoles::GameSetId(12), "");
    const SwitchRoleEntry* lever = SwitchRoles::Find("lever", "Switch ID");
    ASSERT_NE(lever, nullptr);
    EXPECT_EQ(lever->mRole, SwitchRole::Writes);
    const SwitchRoleEntry* door = SwitchRoles::Find("door", "Switch ID");
    ASSERT_NE(door, nullptr);
    EXPECT_EQ(door->mRole, SwitchRole::Both);
}

static MapObjectBase* FindObject(Model& model, const std::string& tlv, int doorOrX = -1)
{
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            const ReflectedFields f = ReflectedFields::Of(*object);
            if (f.mTlv == tlv && (doorOrX < 0 || object->XPos() == doorOrX))
            {
                return object.get();
            }
        }
    }
    return nullptr;
}

TEST(SwitchGraph, ALeverLinksToTheDoorAndTheControllerAndUnconnectedIdsAreProblems)
{
    Model model;
    model.LoadJsonFromString(ReadFixture("switches/path.json"), "feeco_depot");
    const SwitchGraph g = SwitchGraph::Build(model);
    MapObjectBase* lever = FindObject(model, "lever");
    MapObjectBase* controller = FindObject(model, "multi_switch_controller");
    MapObjectBase* door1 = FindObject(model, "door", 300);
    MapObjectBase* door2 = FindObject(model, "door", 400);
    ASSERT_TRUE(lever && controller && door1 && door2);

    // Switch 12: the lever writes it (set true), the door (which also writes its own id) and the controller read it
    const auto& uses = g.Uses();
    const auto use12 = uses.find(SwitchRef::FromNumber(12));
    ASSERT_NE(use12, uses.end());
    ASSERT_EQ(use12->second.mWriters.size(), 2u) << "the lever, and the door that also sets its own switch";
    EXPECT_EQ(use12->second.mReaders.size(), 2u);
    const auto links = g.LinksOf(lever);
    ASSERT_EQ(links.size(), 2u);
    for (const auto& link : links)
    {
        EXPECT_EQ(link.mWriter->mObject, lever);
        EXPECT_EQ(link.mWriter->mOperation, "set_true");
        EXPECT_EQ(link.mWriter->mId, SwitchRef::FromNumber(12));
    }
    // The controller reads 12 and 13 and writes 20 (toggle) that the second door reads
    bool controllerToDoor2 = false;
    for (const auto& link : g.LinksOf(controller))
    {
        if (link.mWriter->mObject == controller && link.mReader->mObject == door2)
        {
            controllerToDoor2 = true;
            EXPECT_EQ(link.mWriter->mOperation, "toggle");
            EXPECT_EQ(link.mWriter->mId, SwitchRef::FromNumber(20));
        }
    }
    EXPECT_TRUE(controllerToDoor2);
    // Ids 0 and 1 are not switches: the controller's unused inputs (1) and the doors with no switch (0) make no use
    EXPECT_EQ(uses.count(SwitchRef::FromNumber(0)), 0u);
    EXPECT_EQ(uses.count(SwitchRef::FromNumber(1)), 0u);
    // Problems: 30 is set by a foot switch and read by nothing, 99 is read by the status light and set by nothing
    std::set<std::string> problems;
    for (const auto& p : g.Problems())
    {
        problems.insert(p.mId.ToString());
    }
    EXPECT_TRUE(problems.count("30"));
    EXPECT_TRUE(problems.count("99"));
    EXPECT_FALSE(problems.count("12"));
    EXPECT_FALSE(problems.count("20"));
    EXPECT_FALSE(problems.count("13")) << "the foot switch 13 is read by the controller";
    // The lowest free id skips the used ones
    EXPECT_EQ(g.LowestFreeId(), 2);
    // The whole path's links
    EXPECT_GE(g.AllLinks().size(), 4u);
}

TEST(SwitchGraph, IsAPureViewOfTheModel)
{
    Model model;
    model.LoadJsonFromString(ReadFixture("switches/path.json"), "feeco_depot");
    const std::string before = model.ToJson();
    const SwitchGraph g = SwitchGraph::Build(model);
    EXPECT_GT(g.Endpoints().size(), 5u);
    EXPECT_EQ(model.ToJson(), before);
}

#include "LinkTargets.hpp"

TEST(LinkTargets, ADoorsExitIsFoundInTheSamePathAnotherPathOrIsBroken)
{
    Model model;
    model.LoadJsonFromString(ReadFixture("switches/path.json"), "feeco_depot");
    TargetResolver resolver([](const std::string& level, int path, bool& fromMod) -> std::string
        {
            fromMod = true;
            return level == "feeco_depot" && path == 4 ? std::string(RELIVE_EDITOR_FIXTURES) + "/switches/other/path.json" : std::string();
        });

    // Door 1 (x 300): camera 2 of this path, door 7
    MapObjectBase* door1 = FindObject(model, "door", 300);
    ASSERT_NE(door1, nullptr);
    auto targets = LinkTargets::Of(*door1);
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(LinkTargets::Describe(targets[0], "feeco_depot", 3), "-> p3 c2 door 7");
    ResolvedTarget r = resolver.Resolve(targets[0], model);
    EXPECT_EQ(r.mResult, ResolvedTarget::Result::Found) << r.mMessage;
    EXPECT_TRUE(r.mSamePath);
    EXPECT_TRUE(r.mHasObject);
    EXPECT_EQ(r.mObjectX, 400);
    EXPECT_EQ(r.mCameraX, 1);

    // Door 2 (x 330): path 4, camera 5, door 3 - in another file
    targets = LinkTargets::Of(*FindObject(model, "door", 330));
    EXPECT_EQ(LinkTargets::Describe(targets[0], "feeco_depot", 3), "-> p4 c5 door 3");
    r = resolver.Resolve(targets[0], model);
    EXPECT_EQ(r.mResult, ResolvedTarget::Result::Found) << r.mMessage;
    EXPECT_FALSE(r.mSamePath);
    EXPECT_FALSE(r.mFile.empty());
    EXPECT_EQ(r.mObjectX, 40);

    // Door 4 (x 360): no path 77
    r = resolver.Resolve(LinkTargets::Of(*FindObject(model, "door", 360))[0], model);
    EXPECT_EQ(r.mResult, ResolvedTarget::Result::NoPath);
    EXPECT_FALSE(r.mMessage.empty());

    // Door 5 (x 20): camera 2 is there but has no door 99: broken
    r = resolver.Resolve(LinkTargets::Of(*FindObject(model, "door", 20))[0], model);
    EXPECT_EQ(r.mResult, ResolvedTarget::Result::NoObject);
    EXPECT_NE(r.mMessage.find("99"), std::string::npos);

    // An express well has two exits (enabled, disabled); a local well has points
    const auto well = LinkTargets::Of(*FindObject(model, "well_express"));
    ASSERT_EQ(well.size(), 2u);
    EXPECT_EQ(well[0].mLabel, "enabled");
    r = resolver.Resolve(well[0], model);
    EXPECT_EQ(r.mResult, ResolvedTarget::Result::Found) << r.mMessage;
    EXPECT_EQ(r.mObjectTlv, "well_local") << "the well with Other Well ID 5 in camera 1";
    const auto local = LinkTargets::Of(*FindObject(model, "well_local"));
    ASSERT_EQ(local.size(), 2u);
    EXPECT_TRUE(local[0].mHasPoint);
    // The lever has no exit
    EXPECT_TRUE(LinkTargets::Of(*FindObject(model, "lever")).empty());
}

#include "SwitchConnect.hpp"

TEST(SwitchConnect, ConnectPicksTheWritersIdOrAFreeOneAndDisconnectGivesTheFieldItsDefault)
{
    Model model;
    model.LoadJsonFromString(ReadFixture("switches/path.json"), "feeco_depot");
    const SwitchGraph g = SwitchGraph::Build(model);
    MapObjectBase* foot30 = FindObject(model, "foot_switch", 170);
    MapObjectBase* lever = FindObject(model, "lever");
    MapObjectBase* doorNone = FindObject(model, "door", 330);
    MapObjectBase* doorNone2 = FindObject(model, "door", 360);
    MapObjectBase* light = FindObject(model, "status_light");
    MapObjectBase* door1 = FindObject(model, "door", 300);
    ASSERT_TRUE(foot30 && lever && doorNone && doorNone2 && light && door1);

    // The writer has an id (30): the reader's Switch ID gets it (a door has several switch fields: the label says which)
    SwitchPlan p = SwitchConnect::Connect(g, foot30, "", doorNone, "");
    EXPECT_FALSE(p.mOk) << "a door reads several fields: ask which";
    p = SwitchConnect::Connect(g, foot30, "", doorNone, "Switch ID");
    ASSERT_TRUE(p.mOk) << p.mError;
    EXPECT_EQ(p.mText, "Connect Foot Switch to Door via switch 30");
    ASSERT_EQ(p.mChanges.size(), 1u);
    EXPECT_EQ(p.mChanges[0].mObject, doorNone);
    EXPECT_EQ(p.mChanges[0].mNewValue, 30);
    // A door (both) with no id as the writer and a reader that has one (the status light, 99): the writer takes 99, nothing else changes
    p = SwitchConnect::Connect(g, doorNone, "Switch ID", light, "Input Switch ID");
    ASSERT_TRUE(p.mOk) << p.mError;
    ASSERT_EQ(p.mChanges.size(), 1u);
    EXPECT_EQ(p.mChanges[0].mObject, doorNone);
    EXPECT_EQ(p.mChanges[0].mNewValue, 99);
    // Neither has an id: the lowest free one for both
    p = SwitchConnect::Connect(g, doorNone, "Switch ID", doorNone2, "Switch ID");
    ASSERT_TRUE(p.mOk) << p.mError;
    EXPECT_EQ(p.mId, 2);
    EXPECT_EQ(p.mChanges.size(), 2u);
    EXPECT_EQ(p.mText, "Connect Door to Door via switch 2");
    // Already connected, itself, and a lever has nothing to read
    EXPECT_FALSE(SwitchConnect::Connect(g, lever, "", door1, "Switch ID").mOk);
    EXPECT_FALSE(SwitchConnect::Connect(g, lever, "", lever, "").mOk);
    EXPECT_FALSE(SwitchConnect::Connect(g, door1, "Switch ID", lever, "").mOk);

    // Disconnect: the Switch ID of door 1 (12) goes back to what a new door has (0); the hub ids (1) are not connections
    p = SwitchConnect::Disconnect(g, door1, "");
    ASSERT_TRUE(p.mOk) << p.mError;
    EXPECT_EQ(p.mText, "Disconnect Door from switch 12");
    ASSERT_EQ(p.mChanges.size(), 1u);
    EXPECT_EQ(p.mChanges[0].mNewValue, 0);
    EXPECT_FALSE(SwitchConnect::Disconnect(g, doorNone, "").mOk);
    EXPECT_EQ(SwitchConnect::WriterFields(g, lever), (std::vector<std::string>{"Switch ID"}));
}

// A field that was a number before the SwitchId adoption (a door's Switch ID, a lever's) takes a name like the three first ones: it becomes a global use, is no link, and a number next to it still links
TEST(SwitchGraph, AFormerlyNumericFieldCanNameAGlobalSwitchAndANumberStillLinks)
{
    Model model;
    model.LoadJsonFromString(ReadFixture("switches/path.json"), "feeco_depot");
    MapObjectBase* door1 = FindObject(model, "door", 300);
    ASSERT_TRUE(door1);
    const ReflectedFields fields = ReflectedFields::Of(*door1);
    const ReflectedInt* doorSwitch = fields.Int("Switch ID");
    ASSERT_TRUE(doorSwitch);
    ASSERT_EQ(doorSwitch->mKind, ReflectedInt::Kind::Switch);
    EXPECT_EQ(doorSwitch->Ref(), SwitchRef::FromNumber(12)) << "the door reads switch 12 as before";
    doorSwitch->SetGlobalName("story_done");
    const SwitchGraph g = SwitchGraph::Build(model);
    const auto use = g.Uses().find(SwitchRef::FromName("story_done"));
    ASSERT_NE(use, g.Uses().end());
    EXPECT_FALSE(use->second.mReaders.empty());
    EXPECT_TRUE(g.LinksOf(door1).empty()) << "a name is a tag, not a link";
    // the lever still links to the other door that reads 12
    MapObjectBase* lever = FindObject(model, "lever");
    ASSERT_TRUE(lever);
    EXPECT_FALSE(g.LinksOf(lever).empty());
    // and the name is written back as a string, the number as a number
    EXPECT_NE(nlohmann::json::parse(model.ToJson()).dump().find("\"switch_id\":\"story_done\""), std::string::npos);
}

TEST(LinkTargets, OnlyABirdPortalAbeWalksThroughHasAnExit)
{
    // The fixture's portal is a worker portal: the game never reads its exit, so there is none to tag, link or warn about
    const std::string worker = ReadFixture("sprites/bird_portal_path.json");
    ASSERT_NE(worker.find("\"portal_type\": \"worker\""), std::string::npos);
    for (const char* type : {"worker", "shrykull", "abe", "mud_teleport"})
    {
        std::string text = worker;
        text.replace(text.find("\"portal_type\": \"worker\""), 23, std::string("\"portal_type\": \"") + type + "\"");
        Model model;
        model.LoadJsonFromString(text, "mines");
        MapObjectBase* portal = FindObject(model, "bird_portal", 300);
        ASSERT_NE(portal, nullptr) << type;
        const bool uses = std::string(type) == "abe" || std::string(type) == "mud_teleport";
        EXPECT_EQ(!LinkTargets::Of(*portal).empty(), uses) << type;
    }
}

TEST(LinkTargets, TheBirdPortalExitRuleIsTheSameInAO)
{
    // AO's portal is the same TLV struct (AliveLibAO/BirdPortal.cpp:35-39 reads the same exit, :445-446 the same worker/shrykull cut): the fixture as an AO path
    std::string ao = ReadFixture("sprites/bird_portal_path.json");
    ao.replace(ao.find("\"game\": \"AE\""), 12, "\"game\": \"AO\"");
    for (const char* type : {"worker", "abe"})
    {
        std::string text = ao;
        text.replace(text.find("\"portal_type\": \"worker\""), 23, std::string("\"portal_type\": \"") + type + "\"");
        Model model;
        model.LoadJsonFromString(text, "monsaic_lines");
        ASSERT_EQ(model.Game(), GameType::eAo);
        MapObjectBase* portal = FindObject(model, "bird_portal", 300);
        ASSERT_NE(portal, nullptr) << type;
        EXPECT_EQ(!LinkTargets::Of(*portal).empty(), std::string(type) == "abe") << type;
    }
}

TEST(PulleyPairs, EveryLiftOfAPathFindsThePulleyOverItAndAPulleyNoLiftFindsHasNone)
{
    Model model;
    model.LoadJsonFromString(ReadFixture("sprites/pulley_path.json"), "barracks");
    const PulleyPairs& pairs = model.Pulleys();
    int lifts = 0, found = 0, orphanPulleys = 0;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& o : camera->mMapObjects)
        {
            if (o->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
            {
                ++lifts;
                const auto* end = pairs.ForLift(o.get());
                found += end && end->mHasPulley ? 1 : 0;
                ASSERT_NE(end, nullptr);
                EXPECT_EQ(end->mRopes.mTop, 118 - 19) << "the ropes start 19 above the pulley's top";
            }
            else if (o->mBaseTlv->mTlvType == ReliveTypes::ePulley)
            {
                orphanPulleys += pairs.LiftsOf(o.get()).empty() ? 1 : 0;
            }
        }
    }
    EXPECT_EQ(lifts, 2);
    EXPECT_EQ(found, 2);
    EXPECT_EQ(orphanPulleys, 1) << "the pulley at x 330 is not over any platform";
}
