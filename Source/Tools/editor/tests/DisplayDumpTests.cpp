// The "where the game will put it" rules (relive_lib/data_conversion/DisplayPlacement.*), and the sprite anchors, checked against every row of the spawn dump.
//
//   RELIVE_EDITOR_ORIGINAL_DATA = the untouched converted data (the directory holding ae/relive_data and ao/relive_data)
//   RELIVE_EDITOR_SPAWN_DUMP    = the directory with the dump's ae_*.tsv and ao_*.tsv (one line per object the game made)
//
// Skipped (passes without running anything) when either is not set. Prints one line per type and class: rows, matches, mismatches, and lists the mismatches.

#include "Model.hpp"
#include "SpritePlacement.hpp"
#include <gtest/gtest.h>
#include <QDir>
#include "../../../relive_lib/data_conversion/file_system.hpp"
#include <QFile>
#include <QStringList>
#include <cstdio>
#include <map>
#include <set>


struct DumpRow final
{
    std::string mLevel;
    int mPath = 0;
    std::string mTlvId;
    std::string mTlvType;
    std::string mClass;
    std::string mX;
    std::string mY;
    std::string mScale;
    std::string mFacing;
    std::string mAnim;
    std::string mFile;
};

static std::vector<DumpRow> ReadDump(const QString& dir, const QString& prefix)
{
    std::vector<DumpRow> rows;
    const QStringList files = QDir(dir).entryList(QStringList() << (prefix + "_*.tsv"), QDir::Files, QDir::Name);
    for (const QString& name : files)
    {
        QFile f(dir + "/" + name);
        if (!f.open(QIODevice::ReadOnly))
        {
            continue;
        }
        const QList<QByteArray> lines = f.readAll().split('\n');
        QList<QByteArray> header;
        for (int i = 0; i < lines.size(); i++)
        {
            if (lines[i].isEmpty())
            {
                continue;
            }
            const QList<QByteArray> cols = lines[i].split('\t');
            if (i == 0)
            {
                header = cols;
                continue;
            }
            std::map<std::string, std::string> r;
            for (int c = 0; c < cols.size() && c < header.size(); c++)
            {
                r[header[c].toStdString()] = cols[c].toStdString();
            }
            DumpRow row;
            row.mLevel = r["level"];
            row.mPath = std::atoi(r["path"].c_str());
            row.mTlvId = r["tlv_id"];
            row.mTlvType = r["tlv_type"];
            row.mClass = r["class"];
            row.mX = r["x"];
            row.mY = r["y"];
            row.mScale = r["scale"];
            row.mFacing = r["facing"];
            row.mAnim = r["anim"];
            row.mFile = name.toStdString();
            rows.push_back(row);
        }
    }
    return rows;
}

static std::string Fixed4(double v)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.4f", v);
    return buf;
}

// The classes that are children of another object (their position is not the TLV's object's): left out of the sprite check
static bool IsChildClass(const std::string& c)
{
    static const std::set<std::string> children = {"Rope", "MotionDetectorLaser", "AO::MotionDetectorLaser", "FlameSparks", "AO::FlameSparks", "BoomMachinePipe", "Particle", "SnoozeParticle",
                                                   "AO::Bells", "AO::BeeSwarm", "AO::Claw", "AO::DoorLight", "AO::LightEffect"};
    return children.count(c) != 0;
}

// What each display rule is checked against: the dump's class for the type (the object the rule places)
static bool DisplayClass(bool ae, const std::string& type, const std::string& cls)
{
    static const std::map<std::string, std::set<std::string>> aeMap = {
        {"moving_bomb", {"MovingBomb"}}, {"flying_slig", {"FlyingSlig"}}, {"paramite_web_line", {"ParamiteWebLine"}}, {"fleech", {"Fleech"}}, {"trap_door", {"TrapDoor"}},
        {"lift_point", {"LiftPoint"}}, {"drill", {"Drill"}}, {"pull_ring_rope", {"PullRingRope"}}, {"security_door", {"SecurityDoor"}}, {"glukkon_switch", {"GlukkonSwitch"}},
        {"motion_detector", {"MotionDetector"}}, {"door_flame", {"DoorFlame", "FlameSparks"}}, {"dove", {"Dove"}}};
    static const std::map<std::string, std::set<std::string>> aoMap = {
        {"moving_bomb", {"AO::MovingBomb"}}, {"bat", {"AO::Bat"}}, {"sling_mudokon", {"AO::SlingMudokon"}}, {"trap_door", {"TrapDoor"}}, {"lift_point", {"AO::LiftPoint"}},
        {"pull_ring_rope", {"AO::PullRingRope"}}, {"security_door", {"AO::SecurityDoor"}}, {"motion_detector", {"AO::MotionDetector"}}, {"meat_saw", {"AO::MeatSaw"}},
        {"door_flame", {"AO::DoorFlame", "AO::FlameSparks"}}, {"dove", {"Dove"}}};
    const auto& m = ae ? aeMap : aoMap;
    const auto it = m.find(type);
    return it != m.end() && it->second.count(cls) != 0;
}

struct Tally final
{
    int mRows = 0;
    int mMatches = 0;
    int mRuntime = 0;
    std::vector<std::string> mMismatches;
    // Scale, facing and animation of the sprite against the dump's columns (rows where the dump has a value)
    int mScaleRows = 0;
    std::vector<std::string> mScaleMismatches;
    int mFacingRows = 0;
    std::vector<std::string> mFacingMismatches;
    int mAnimRows = 0;
    std::vector<std::string> mAnimMismatches;
};

TEST(DisplayPlacementDump, EveryRuleMatchesEveryRowOfTheSpawnDump)
{
    const QString data = qEnvironmentVariable("RELIVE_EDITOR_ORIGINAL_DATA");
    const QString dump = qEnvironmentVariable("RELIVE_EDITOR_SPAWN_DUMP");
    if (data.isEmpty() || dump.isEmpty())
    {
        std::printf("skipped: RELIVE_EDITOR_ORIGINAL_DATA and RELIVE_EDITOR_SPAWN_DUMP are not both set\n");
        return;
    }

    FileSystem fs;
    std::map<std::string, Tally> displayTally;
    std::map<std::string, Tally> spriteTally;
    std::map<std::string, double> spriteMaxDy;
    // The original (version 21) data has no overlay_id: AE Barracks doors of overlay 108 paths cannot be told then; converted data (version 24) has it
    bool noOverlayId = false;
    for (const bool ae : {true, false})
    {
        const std::string game = ae ? "ae" : "ao";
        const std::vector<DumpRow> rows = ReadDump(dump, QString::fromStdString(game));
        ASSERT_FALSE(rows.empty()) << "no " << game << "_*.tsv in " << dump.toStdString();

        std::string loadedKey;
        std::unique_ptr<Model> pModel = std::make_unique<Model>();
        std::map<std::string, MapObjectBase*> byId;
        for (const DumpRow& row : rows)
        {
            const bool display = DisplayClass(ae, row.mTlvType, row.mClass);
            // (A Greeter's MotionDetector is made by the Greeter, from its position)
            const bool sprite = !IsChildClass(row.mClass) && !(row.mTlvType == "greeter" && row.mClass == "MotionDetector");
            if (!display && !sprite)
            {
                continue;
            }
            const std::string key = game + "/" + row.mLevel + "/" + std::to_string(row.mPath);
            if (key != loadedKey)
            {
                loadedKey = key;
                byId.clear();
                pModel = std::make_unique<Model>();
                Model& model = *pModel;
                // The themes' animations are the converted data's (the original path files have no themes: the model gives them the ones the old code did): the directory next to the original
                {
                    const std::string root = (QDir(data).absoluteFilePath(QStringLiteral("../") + QString::fromStdString(game)) + "/relive_data/" + QString::fromStdString(game)).toStdString();
                    if (!QDir(QString::fromStdString(root)).exists())
                    {
                        // Without them every themed row (lifts, doors, trap doors...) fails with a wrong position: say what is wrong instead
                        ADD_FAILURE() << "The theme facts are read from <RELIVE_EDITOR_ORIGINAL_DATA>/../" << game << "/relive_data/" << game << ", which is not there (" << root
                                      << "): RELIVE_EDITOR_ORIGINAL_DATA must be a directory whose sibling " << game << " is the converted data of the same conversion";
                        return;
                    }
                    pModel->SetThemeFacts([&fs, root](ThemedType type, const std::string& theme)
                    {
                        return Themes::ReadFacts(fs, {root}, type, theme);
                    });
                }
                const QString file = data + "/" + QString::fromStdString(game) + "/relive_data/" + QString::fromStdString(game) + "/levels/" + QString::fromStdString(row.mLevel) + "/" +
                                     QString::number(row.mPath) + "/path.json";
                pModel->LoadJsonFromFile(file.toStdString());
                if (ae && pModel->OverlayId() < 0)
                {
                    noOverlayId = true;
                }
                for (const auto& camera : pModel->GetCameras())
                {
                    for (const auto& object : camera->mMapObjects)
                    {
                        byId[object->mBaseTlv->mId.ToString()] = object.get();
                    }
                }
            }
            const auto found = byId.find(row.mTlvId);
            if (found == byId.end() || row.mX == "-" || row.mY == "-")
            {
                continue;
            }
            Model& model = *pModel;
            MapObjectBase& object = *found->second;
            const GameType gameType = ae ? GameType::eAe : GameType::eAo;

            if (display)
            {
                const DisplayPlacement::Spot spot = model.DisplaySpot(object);
                Tally& t = displayTally[game + " " + row.mTlvType + " / " + row.mClass];
                // A hanging Fleech only (the others are placed by the saved rectangle)
                const bool skip = row.mTlvType == "fleech" && !static_cast<const relive::Path_Fleech&>(*object.mBaseTlv).mHanging;
                if (!skip)
                {
                    t.mRows++;
                    if (spot.mOutcome == DisplayPlacement::Outcome::eRuntime)
                    {
                        t.mRuntime++;
                    }
                    else if (spot.mOutcome == DisplayPlacement::Outcome::eAt && Fixed4(spot.X()) == row.mX && Fixed4(spot.Y()) == row.mY)
                    {
                        t.mMatches++;
                    }
                    else
                    {
                        t.mMismatches.push_back(row.mTlvId + " " + key + " dump (" + row.mX + ", " + row.mY + ") rule (" + Fixed4(spot.X()) + ", " + Fixed4(spot.Y()) + ") outcome " + std::to_string(static_cast<int>(spot.mOutcome)) + " " + spot.mReason);
                    }
                }
            }
            if (sprite)
            {
                SpriteSpec spec;
                const EditorCamera* pCamera = model.CameraForObject(object);
                const int cameraLeft = pCamera ? pCamera->mX * static_cast<int>(model.CameraGridWidth()) : 0;
                if (SpritePlacement::SpecFor(object, gameType, spec, cameraLeft, &model))
                {
                    Tally& t = spriteTally[game + " " + row.mTlvType + " / " + row.mClass];
                    t.mRows++;
                    const double dx = spec.mObjX - std::atof(row.mX.c_str());
                    const double dy = spec.mObjY - std::atof(row.mY.c_str());
                    if (row.mScale != "-")
                    {
                        t.mScaleRows++;
                        if (std::abs(spec.mScale - std::atof(row.mScale.c_str())) > 0.0051)
                        {
                            t.mScaleMismatches.push_back(row.mTlvId + " dump " + row.mScale + " sprite " + Fixed4(spec.mScale));
                        }
                    }
                    if (row.mFacing == "left" || row.mFacing == "right")
                    {
                        t.mFacingRows++;
                        if (spec.mFlipX != (row.mFacing == "left"))
                        {
                            t.mFacingMismatches.push_back(row.mTlvId + " dump " + row.mFacing + " sprite flip " + (spec.mFlipX ? "yes" : "no"));
                        }
                    }
                    if (row.mAnim != "-")
                    {
                        t.mAnimRows++;
                        if (row.mAnim != spec.mAnim)
                        {
                            t.mAnimMismatches.push_back(row.mTlvId + " dump " + row.mAnim + " sprite " + spec.mAnim);
                        }
                    }
                    // x exactly; y to the fixed point cut of the game's ray (a raycast ends up to ~0.6 above the line: Collisions.cpp:252-259)
                    if (std::abs(dx) < 0.0006 && std::abs(dy) < (row.mTlvType == "door" ? 1.1 : 1.0))
                    {
                        t.mMatches++;
                        spriteMaxDy[game + " " + row.mTlvType + " / " + row.mClass] = std::max(spriteMaxDy[game + " " + row.mTlvType + " / " + row.mClass], std::abs(dy));
                    }
                    else
                    {
                        t.mMismatches.push_back(row.mTlvId + " " + key + " dump (" + row.mX + ", " + row.mY + ") sprite anchor (" + Fixed4(spec.mObjX) + ", " + Fixed4(spec.mObjY) + ")");
                    }
                }
            }
        }
    }

    int displayRows = 0;
    int displayMismatches = 0;
    std::printf("\nDISPLAY RULES (type / class: rows, exact matches, run time, mismatches)\n");
    for (const auto& entry : displayTally)
    {
        const Tally& t = entry.second;
        std::printf("  %-44s rows %4d  match %4d  runtime %3d  mismatch %3d\n", entry.first.c_str(), t.mRows, t.mMatches, t.mRuntime, static_cast<int>(t.mMismatches.size()));
        for (const std::string& m : t.mMismatches)
        {
            std::printf("      MISMATCH %s\n", m.c_str());
        }
        displayRows += t.mRows;
        displayMismatches += static_cast<int>(t.mMismatches.size());
    }
    int spriteRows = 0;
    int spriteMismatches = 0;
    std::printf("\nSPRITE ANCHORS (type / class: rows, anchor on the dump's x exactly and y within 1)\n");
    for (const auto& entry : spriteTally)
    {
        const Tally& t = entry.second;
        std::printf("  %-44s rows %4d  match %4d  mismatch %3d  max |dy| of matches %.3f\n", entry.first.c_str(), t.mRows, t.mMatches, static_cast<int>(t.mMismatches.size()), spriteMaxDy[entry.first]);
        std::printf("      scale: %d rows, %zu differ; facing: %d rows, %zu differ; animation: %d rows, %zu differ\n", t.mScaleRows, t.mScaleMismatches.size(), t.mFacingRows, t.mFacingMismatches.size(), t.mAnimRows, t.mAnimMismatches.size());
        for (const auto* list : {&t.mScaleMismatches, &t.mFacingMismatches, &t.mAnimMismatches})
        {
            for (size_t i = 0; i < std::min<size_t>(list->size(), 2); i++)
            {
                std::printf("      DIFFERS %s\n", (*list)[i].c_str());
            }
        }
        const size_t shown = std::min<size_t>(t.mMismatches.size(), 6);
        for (size_t i = 0; i < shown; i++)
        {
            std::printf("      MISMATCH %s\n", t.mMismatches[i].c_str());
        }
        if (t.mMismatches.size() > shown)
        {
            std::printf("      ... and %zu more\n", t.mMismatches.size() - shown);
        }
        spriteRows += t.mRows;
        // Known: Door (AE barracks paths with overlay 108 have no +14 hack, which the path data does not say; AO's ray ends up to 1.08 above the floor) and Scrab (its x is
        // left + 12 snapped in the game, which the placed rectangle's middle does not reproduce for every row). Anything else must match.
        // Only the AE Barracks doors of overlay 108 (no +14 adjustment) are not knowable from the original (version 21) data, which has no overlay_id; converted data (version 26) has it.
        const bool known = entry.first.rfind("ae door", 0) == 0 && noOverlayId;
        if (!known)
        {
            spriteMismatches += static_cast<int>(t.mMismatches.size());
        }
    }
    std::printf("\ndisplay: %d rows, %d mismatches; sprites: %d rows, %d mismatches\n", displayRows, displayMismatches, spriteRows, spriteMismatches);
    EXPECT_GT(displayRows, 0);
    EXPECT_EQ(displayMismatches, 0);
    EXPECT_EQ(spriteMismatches, 0);
}
