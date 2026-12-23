#include "BotDriver.hpp"
#include "logger.hpp"

// IBotDriver::MakeAe of a build without Exodus' bot (RELIVE_BOT_EXODUS=OFF): a driver that does nothing but say so. A script's "bot" command
// leaves it stuck with the reason, so the waits end at once and expect_bot fails with the reason.
class NoExodusDriver final : public IBotDriver
{
public:
    bool ProfileOk(const std::string&, std::string& error) override
    {
        error = kWhy;
        return false;
    }
    void Start(const std::string&) override
    {
        LOG_ERROR("[bot] %s", kWhy);
        mStuck = true;
    }
    void Stop() override
    {
        mStuck = false;
    }
    void Turn(BaseMap&, bool) override
    {
    }
    bool OracleTrying() override
    {
        return false;
    }

    State GetState() override
    {
        return mStuck ? State::eStuck : State::eIdle;
    }
    std::string Why() override
    {
        return kWhy;
    }
    std::string Report() override
    {
        return kWhy;
    }
    std::string ReportWithOracle() override
    {
        return kWhy;
    }
    std::string InputsText() override
    {
        return std::string();
    }
    std::string LogText() override
    {
        return std::string();
    }
    std::string Trace() override
    {
        return std::string();
    }
    void StartTrace() override
    {
    }
    s32 Restores() override
    {
        return 0;
    }
    s32 Deaths() override
    {
        return 0;
    }
    bool OnErrandBackTo(s32, s32) override
    {
        return false;
    }
    AbeNow Abe() override
    {
        return AbeNow();
    }

    void GoTo(s32, s32, bool) override
    {
    }
    void Do(const std::vector<std::string>&, u32) override
    {
    }
    bool PilotBusy() override
    {
        return false;
    }
    bool PilotDone() override
    {
        return true;
    }
    std::string PilotWhy() override
    {
        return kWhy;
    }

    bool NavDump(BaseMap&, bool, std::string& text) override
    {
        text = kWhy;
        return false;
    }
    bool OracleClean(bool, std::string& why) override
    {
        why = kWhy;
        return false;
    }
    AskStatus Ask(BaseMap&, bool, const std::vector<std::string>&, const std::string&, const std::function<std::string(const std::string&)>&, s32&, std::string&,
                  std::string& error) override
    {
        error = kWhy;
        return AskStatus::eFailed;
    }

private:
    static constexpr const char* kWhy = "built without Exodus' bot (RELIVE_BOT_EXODUS=OFF)";
    bool mStuck = false;
};

std::unique_ptr<IBotDriver> IBotDriver::MakeAe()
{
    return std::make_unique<NoExodusDriver>();
}
