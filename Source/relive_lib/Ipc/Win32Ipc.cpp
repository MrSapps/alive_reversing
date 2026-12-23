#ifdef _WIN32

#include "Ipc.hpp"
#include "IpcTransportInterfaces.hpp"
#include "../logger.hpp"

#include <windows.h>

static constexpr const char* kPipePathStr = "\\\\.\\pipe\\relive_pipe";

static std::wstring Utf8ToWide(const std::string& s)
{
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring ws(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, ws.data(), len);
    return ws;
}

// Waits for an overlapped operation on handle to finish, or for stopEvent (the server was interrupted, see
// Win32Server::Interrupt), which cancels it. The bytes it moved are in transferred. False if interrupted or failed
static bool FinishOverlapped(HANDLE handle, OVERLAPPED& ov, BOOL started, HANDLE stopEvent, DWORD& transferred)
{
    if (!started && ::GetLastError() != ERROR_IO_PENDING)
    {
        return false;
    }

    if (stopEvent)
    {
        HANDLE events[2] = {ov.hEvent, stopEvent};
        if (::WaitForMultipleObjects(2, events, FALSE, INFINITE) != WAIT_OBJECT_0)
        {
            ::CancelIoEx(handle, &ov);
            // The operation's buffer and OVERLAPPED are in use until it's done
            ::GetOverlappedResult(handle, &ov, &transferred, TRUE);
            return false;
        }
    }
    return ::GetOverlappedResult(handle, &ov, &transferred, TRUE) != FALSE;
}

// Owns an event for OVERLAPPED's use
class OverlappedEvent final
{
public:
    OverlappedEvent()
    {
        mOverlapped.hEvent = ::CreateEventW(NULL, TRUE, FALSE, NULL);
    }

    ~OverlappedEvent()
    {
        if (mOverlapped.hEvent)
        {
            ::CloseHandle(mOverlapped.hEvent);
        }
    }

    // Ready for another operation
    OVERLAPPED& Get()
    {
        HANDLE hEvent = mOverlapped.hEvent;
        mOverlapped = {};
        mOverlapped.hEvent = hEvent;
        ::ResetEvent(hEvent);
        return mOverlapped;
    }

    bool Valid() const
    {
        return mOverlapped.hEvent != NULL;
    }

private:
    OVERLAPPED mOverlapped = {};
};

class Win32Connection final : public IConnection
{
public:
    // Owns h. A server's pipe is overlapped and stopEvent (not owned) interrupts its reads; a client's is neither
    Win32Connection(HANDLE h, bool isServer, HANDLE stopEvent)
        : mHandle(h)
        , mIsServer(isServer)
        , mStopEvent(stopEvent)
    {
    }

    ~Win32Connection() override
    {
        if (mIsServer)
        {
            ::FlushFileBuffers(mHandle);
            ::DisconnectNamedPipe(mHandle);
        }
        ::CloseHandle(mHandle);
    }

    bool Read(void* buffer, size_t len) override
    {
        size_t totalBytesRead = 0;
        while (totalBytesRead < len)
        {
            DWORD bytesRead = 0;
            BOOL result = FALSE;
            if (mIsServer)
            {
                OVERLAPPED& ov = mEvent.Get();
                result = ::ReadFile(mHandle, static_cast<char*>(buffer) + totalBytesRead, static_cast<DWORD>(len - totalBytesRead), NULL, &ov);
                result = FinishOverlapped(mHandle, ov, result, mStopEvent, bytesRead) ? TRUE : FALSE;
            }
            else
            {
                result = ::ReadFile(mHandle, static_cast<char*>(buffer) + totalBytesRead, static_cast<DWORD>(len - totalBytesRead), &bytesRead, NULL);
            }

            if (!result || bytesRead == 0)
            {
                LOG_ERROR("ReadFile failed GLE %d", ::GetLastError());
                return false;
            }
            totalBytesRead += bytesRead;
        }
        return true;
    }

    bool Write(const void* buffer, size_t len) override
    {
        DWORD bytesWritten = 0;
        BOOL result = FALSE;
        if (mIsServer)
        {
            OVERLAPPED& ov = mEvent.Get();
            result = ::WriteFile(mHandle, buffer, static_cast<DWORD>(len), NULL, &ov);
            result = FinishOverlapped(mHandle, ov, result, mStopEvent, bytesWritten) ? TRUE : FALSE;
        }
        else
        {
            result = ::WriteFile(mHandle, buffer, static_cast<DWORD>(len), &bytesWritten, NULL);
        }

        if (!result || bytesWritten != len)
        {
            LOG_ERROR("WriteFile failed GLE %d", ::GetLastError());
            return false;
        }
        return true;
    }

private:
    HANDLE mHandle = INVALID_HANDLE_VALUE;
    bool mIsServer = false;
    HANDLE mStopEvent = NULL;
    OverlappedEvent mEvent;
};

class Win32Server final : public IServer
{
public:
    explicit Win32Server(const std::string& serverPath)
    {
        mServerPath = Utf8ToWide(serverPath);
        // Manual reset: once set, every wait after it returns too
        mStopEvent = ::CreateEventW(NULL, TRUE, FALSE, NULL);
    }

    ~Win32Server() override
    {
        if (mStopEvent)
        {
            ::CloseHandle(mStopEvent);
        }
    }

    bool Listen() override
    {
        // WaitForClient makes the pipe each time
        return mStopEvent != NULL && mConnectEvent.Valid();
    }

    std::unique_ptr<IConnection> WaitForClient() override
    {
        HANDLE hPipe = ::CreateNamedPipeW(
            mServerPath.c_str(),
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            16,
            4096, 4096,
            0,
            NULL);

        if (hPipe == INVALID_HANDLE_VALUE)
        {
            LOG_ERROR("CreateNamedPipeW failed GLE %d", ::GetLastError());
            return nullptr;
        }

        OVERLAPPED& ov = mConnectEvent.Get();
        const BOOL connected = ::ConnectNamedPipe(hPipe, &ov);
        // A client that connected between the pipe being made and ConnectNamedPipe is connected already
        if (!connected && ::GetLastError() != ERROR_PIPE_CONNECTED)
        {
            DWORD unused = 0;
            if (!FinishOverlapped(hPipe, ov, connected, mStopEvent, unused))
            {
                LOG_ERROR("ConnectNamedPipe failed or was interrupted GLE %d", ::GetLastError());
                ::CloseHandle(hPipe);
                return nullptr;
            }
        }
        return std::make_unique<Win32Connection>(hPipe, true, mStopEvent);
    }

    void Interrupt() override
    {
        ::SetEvent(mStopEvent);
    }

private:
    std::wstring mServerPath;
    HANDLE mStopEvent = NULL;
    OverlappedEvent mConnectEvent;
};

class Win32Client final : public IClient
{
public:
    explicit Win32Client(const std::string& serverPath)
    {
        mServerPath = Utf8ToWide(serverPath);
    }

    std::unique_ptr<IConnection> Connect() override
    {
        HANDLE h = ::CreateFileW(
            mServerPath.c_str(),
            GENERIC_READ | GENERIC_WRITE,
            0,
            NULL,
            OPEN_EXISTING,
            0,
            NULL);

        if (h == INVALID_HANDLE_VALUE)
        {
            LOG_ERROR("CreateFileW failed GLE %d", ::GetLastError());
            return nullptr;
        }

        return std::make_unique<Win32Connection>(h, false, NULL);
    }
private:
    std::wstring mServerPath;
};

std::unique_ptr<IServer> MakeIpcServer()
{
    return std::make_unique<Win32Server>(kPipePathStr);
}

std::unique_ptr<IClient> MakeIpcClient()
{
    return std::make_unique<Win32Client>(kPipePathStr);
}



#endif // _WIN32
