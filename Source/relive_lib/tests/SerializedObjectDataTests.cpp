// A record a save holds is as long as the struct was when it was written. A struct that has grown since (members are added at its end) still
// reads such a record: the old members as they were written, the new ones at their defaults, and the record after it is found where it is.

#include "SerializedObjectData.hpp"
#include "SaveStateBase.hpp"
#include <gtest/gtest.h>

struct OldMeatRecord final : public SaveStateBase
{
    OldMeatRecord()
        : SaveStateBase(ReliveTypes::eMeat, sizeof(*this))
    { }
    s32 mFirst;
};

struct NewMeatRecord final : public SaveStateBase
{
    NewMeatRecord()
        : SaveStateBase(ReliveTypes::eMeat, sizeof(*this))
    { }
    s32 mFirst;
    s32 mAddedLater;
    s32 mAddedLaterWithADefault = 7;
};

TEST(SerializedObjectData, ARecordOfAnOlderShorterStructIsReadIntoTheNewOne)
{
    SerializedObjectData data;

    OldMeatRecord old;
    old.mFirst = 1234;
    data.Write(old);

    NewMeatRecord next;
    next.mFirst = 55;
    next.mAddedLater = 66;
    next.mAddedLaterWithADefault = 77;
    data.Write(next);

    data.ReadRewind();

    const NewMeatRecord* pFirst = data.ReadTmpPtr<NewMeatRecord>();
    EXPECT_EQ(pFirst->mType, ReliveTypes::eMeat);
    EXPECT_EQ(pFirst->mSize, sizeof(NewMeatRecord));
    EXPECT_EQ(pFirst->mFirst, 1234);
    EXPECT_EQ(pFirst->mAddedLater, 0);
    EXPECT_EQ(pFirst->mAddedLaterWithADefault, 7);

    // The record after it is read from where the short one ended, and the first one read is still there
    ASSERT_TRUE(data.CanRead());
    const NewMeatRecord* pSecond = data.ReadTmpPtr<NewMeatRecord>();
    EXPECT_EQ(pSecond->mSize, sizeof(NewMeatRecord));
    EXPECT_EQ(pSecond->mFirst, 55);
    EXPECT_EQ(pSecond->mAddedLater, 66);
    EXPECT_EQ(pSecond->mAddedLaterWithADefault, 77);
    EXPECT_EQ(pFirst->mFirst, 1234);
    EXPECT_FALSE(data.CanRead());
}

TEST(SerializedObjectData, ARecordOfTheSameSizeIsReadAsItIs)
{
    SerializedObjectData data;

    NewMeatRecord written;
    written.mFirst = 1;
    written.mAddedLater = 2;
    written.mAddedLaterWithADefault = 3;
    data.Write(written);
    data.ReadRewind();

    const NewMeatRecord* pRead = data.ReadTmpPtr<NewMeatRecord>();
    EXPECT_EQ(pRead->mFirst, 1);
    EXPECT_EQ(pRead->mAddedLater, 2);
    EXPECT_EQ(pRead->mAddedLaterWithADefault, 3);
    EXPECT_FALSE(data.CanRead());
}
