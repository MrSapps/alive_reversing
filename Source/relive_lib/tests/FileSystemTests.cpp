// Unit tests for FileSystem (data_conversion/file_system.hpp) and relive::Mods, which reads
// mod directories through it. Plain gtest, no Qt - both are already Qt-free (relive_lib can't
// depend on Qt; that's the editor's own EditorMod's job - see EditorMod.hpp's own comment on the
// split), so these run directly against the real filesystem via <filesystem> for scratch temp
// directories, same idiom GridPlacementTests.cpp uses for pure-math coverage elsewhere in this
// repo, just backed by real disk I/O instead of in-memory values here.

#include "data_conversion/file_system.hpp"
#include "Mods.hpp"

#include "ScratchDir.hpp"

#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <algorithm>

#if !_WIN32
    #include <csignal>
    #include <sys/resource.h>
#endif

namespace fs = std::filesystem;

TEST(FileSystem, SaveThenLoadToStringRoundTrips)
{
    ScratchDir dir;
    FileSystem sut;

    const std::string filePath = dir.SubPath("hello.txt");
    const std::string contents = "hello, world";
    const std::vector<u8> data(contents.begin(), contents.end());

    ASSERT_TRUE(sut.Save(filePath.c_str(), data));
    EXPECT_EQ(sut.LoadToString(filePath.c_str()), contents);
}

TEST(FileSystem, SaveThenLoadToVecRoundTrips)
{
    ScratchDir dir;
    FileSystem sut;

    const std::string filePath = dir.SubPath("data.bin");
    const std::vector<u8> data = {1, 2, 3, 4, 250, 251, 252, 0};

    ASSERT_TRUE(sut.Save(filePath.c_str(), data));
    EXPECT_EQ(sut.LoadToVec(filePath.c_str()), data);
}

TEST(FileSystem, SaveReplacesTheFileAndLeavesNothingBesideIt)
{
    ScratchDir dir;
    FileSystem sut;

    const std::string filePath = dir.SubPath("save.json");
    ASSERT_TRUE(sut.Save(filePath.c_str(), std::vector<u8>(100, 'a')));
    ASSERT_TRUE(sut.Save(filePath.c_str(), std::vector<u8>(50, 'b')));

    EXPECT_EQ(sut.LoadToString(filePath.c_str()), std::string(50, 'b'));
    EXPECT_EQ(std::distance(fs::directory_iterator(dir.Path()), fs::directory_iterator{}), 1);
}

TEST(FileSystem, SaveSaysWhenThePlaceCannotBeWritten)
{
    ScratchDir dir;
    FileSystem sut;

    EXPECT_FALSE(sut.Save(dir.SubPath("no_such_dir/save.json").c_str(), std::vector<u8>{1}));

    fs::create_directory(dir.SubPath("a_directory.json"));
    EXPECT_FALSE(sut.Save(dir.SubPath("a_directory.json").c_str(), std::vector<u8>{1}));
    EXPECT_TRUE(fs::is_directory(dir.SubPath("a_directory.json")));
}

#if !_WIN32
// A disk that is full: no file may get larger than this while it lives
class FullDisk final
{
public:
    explicit FullDisk(rlim_t maxFileSize)
    {
        mOldHandler = ::signal(SIGXFSZ, SIG_IGN);
        ::getrlimit(RLIMIT_FSIZE, &mOldLimit);
        rlimit limit = mOldLimit;
        limit.rlim_cur = maxFileSize;
        ::setrlimit(RLIMIT_FSIZE, &limit);
    }

    ~FullDisk()
    {
        ::setrlimit(RLIMIT_FSIZE, &mOldLimit);
        ::signal(SIGXFSZ, mOldHandler);
    }

    FullDisk(const FullDisk&) = delete;
    FullDisk& operator=(const FullDisk&) = delete;

private:
    rlimit mOldLimit = {};
    void (*mOldHandler)(int) = nullptr;
};

TEST(FileSystem, SaveThatDoesNotFitKeepsTheOldFileAndSaysSo)
{
    ScratchDir dir;
    FileSystem sut;

    const std::string filePath = dir.SubPath("save.json");
    const std::string old(5000, 'a');
    ASSERT_TRUE(sut.Save(filePath.c_str(), std::vector<u8>(old.begin(), old.end())));

    bool saved = true;
    {
        FullDisk disk(10000);
        saved = sut.Save(filePath.c_str(), std::vector<u8>(1024 * 1024, 'b'));
    }

    EXPECT_FALSE(saved);
    EXPECT_EQ(sut.LoadToString(filePath.c_str()), old);
    EXPECT_EQ(std::distance(fs::directory_iterator(dir.Path()), fs::directory_iterator{}), 1);
}

TEST(FileSystem, SaveWritesThroughALinkAndToADevice)
{
    ScratchDir dir;
    FileSystem sut;

    const std::string filePath = dir.SubPath("relive.ini");
    const std::string linkPath = dir.SubPath("link.ini");
    ASSERT_TRUE(sut.Save(filePath.c_str(), std::vector<u8>{'a'}));
    fs::create_symlink(filePath, linkPath);
    ASSERT_TRUE(sut.Save(linkPath.c_str(), std::vector<u8>{'b'}));
    EXPECT_TRUE(fs::is_symlink(linkPath));
    EXPECT_EQ(sut.LoadToString(filePath.c_str()), "b");

    EXPECT_TRUE(sut.Save("/dev/null", std::vector<u8>{'a'}));
    // Small enough that only the close can fail
    if (fs::exists("/dev/full"))
    {
        EXPECT_FALSE(sut.Save("/dev/full", std::vector<u8>{'a'}));
    }
}

TEST(FileSystem, SaveLeavesAReadOnlyFileAlone)
{
    ScratchDir dir;
    FileSystem sut;

    const std::string filePath = dir.SubPath("relive.ini");
    ASSERT_TRUE(sut.Save(filePath.c_str(), std::vector<u8>{'a'}));
    fs::permissions(filePath, fs::perms::owner_read);
    EXPECT_FALSE(sut.Save(filePath.c_str(), std::vector<u8>{'b'}));
    EXPECT_EQ(sut.LoadToString(filePath.c_str()), "a");
}
#endif

TEST(FileSystem, LoadToStringOfMissingFileReturnsEmpty)
{
    ScratchDir dir;
    FileSystem sut;
    EXPECT_EQ(sut.LoadToString(dir.SubPath("does_not_exist.txt").c_str()), "");
}

TEST(FileSystem, FileExistsReflectsActualState)
{
    ScratchDir dir;
    FileSystem sut;
    const std::string filePath = dir.SubPath("present.txt");

    EXPECT_FALSE(sut.FileExists(filePath.c_str()));
    ASSERT_TRUE(sut.Save(filePath.c_str(), std::vector<u8>{1}));
    EXPECT_TRUE(sut.FileExists(filePath.c_str()));
}

TEST(FileSystem, CreateDirectoryThenDirectoryExists)
{
    ScratchDir dir;
    FileSystem sut;
    const std::string subDir = dir.SubPath("nested/child");

    EXPECT_FALSE(sut.DirectoryExists(subDir.c_str()));

    FileSystem::Path path;
    path.Append(dir.Path()).Append("nested").Append("child");
    sut.CreateDirectory(path);

    EXPECT_TRUE(sut.DirectoryExists(subDir.c_str()));
}

TEST(FileSystem, EnumerateSubDirectoriesListsOnlyDirectoriesNotFiles)
{
    ScratchDir dir;
    FileSystem sut;

    fs::create_directories(fs::path(dir.Path()) / "SubA");
    fs::create_directories(fs::path(dir.Path()) / "SubB");
    {
        std::ofstream f(fs::path(dir.Path()) / "not_a_dir.txt");
        f << "x";
    }

    std::vector<std::string> found;
    sut.EnumerateSubDirectories(dir.Path().c_str(), [&](const char_type* name, u32)
    {
        found.push_back(name);
    });

    std::sort(found.begin(), found.end());
    EXPECT_EQ(found, (std::vector<std::string>{"SubA", "SubB"}));
}

TEST(FileSystem, EnumerateSubDirectoriesOfEmptyDirectoryFindsNothing)
{
    ScratchDir dir;
    FileSystem sut;

    std::vector<std::string> found;
    sut.EnumerateSubDirectories(dir.Path().c_str(), [&](const char_type* name, u32)
    {
        found.push_back(name);
    });

    EXPECT_TRUE(found.empty());
}

namespace
{
    void WriteModInfo(const ScratchDir& dir, const std::string& modDirName, const std::string& name, const std::string& author, const std::string& targetGame)
    {
        fs::create_directories(fs::path(dir.Path()) / modDirName);
        std::ofstream f(fs::path(dir.Path()) / modDirName / "modinfo.json");
        f << "{\"name\":\"" << name << "\",\"author\":\"" << author << "\",\"target_game\":\"" << targetGame << "\"}";
    }
}

TEST(Mods, EnumerateModsFindsValidModsAndSkipsDirectoriesWithoutModInfo)
{
    ScratchDir dir;
    FileSystem fileSystem;

    WriteModInfo(dir, "ModA", "Alpha Mod", "Alice", "AO");
    WriteModInfo(dir, "ModB", "Beta Mod", "Bob", "AE");
    fs::create_directories(fs::path(dir.Path()) / "NotAMod"); // no modinfo.json

    relive::Mods sut(fileSystem);
    sut.EnumerateMods(dir.Path());

    const relive::Mod* byDir = sut.FindByDirOrModName("ModA");
    ASSERT_NE(byDir, nullptr);
    EXPECT_EQ(byDir->mName, "Alpha Mod");
    EXPECT_EQ(byDir->mAuthor, "Alice");
    EXPECT_EQ(byDir->mTargetGame, "AO");

    const relive::Mod* byName = sut.FindByDirOrModName("Beta Mod");
    ASSERT_NE(byName, nullptr);
    EXPECT_EQ(byName->mDirectory, "ModB");
    EXPECT_EQ(byName->mTargetGame, "AE");

    EXPECT_EQ(sut.FindByDirOrModName("NotAMod"), nullptr);
}

TEST(Mods, FindByDirOrModNameOfUnknownNameReturnsNull)
{
    ScratchDir dir;
    FileSystem fileSystem;
    relive::Mods sut(fileSystem);
    sut.EnumerateMods(dir.Path());

    EXPECT_EQ(sut.FindByDirOrModName("DoesNotExist"), nullptr);
}

TEST(Mods, EnumerateModsClearsPreviousResultsOnRepeatedCalls)
{
    ScratchDir dir;
    FileSystem fileSystem;
    WriteModInfo(dir, "ModA", "Alpha Mod", "Alice", "AO");

    relive::Mods sut(fileSystem);
    sut.EnumerateMods(dir.Path());
    ASSERT_NE(sut.FindByDirOrModName("ModA"), nullptr);

    // Re-enumerating a now-empty directory should drop the previously found mod, not just add
    // to it - EnumerateMods is "here's what's there now", not "append whatever's new".
    ScratchDir emptyDir;
    sut.EnumerateMods(emptyDir.Path());
    EXPECT_EQ(sut.FindByDirOrModName("ModA"), nullptr);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
