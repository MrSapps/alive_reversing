#ifndef _WIN32

#include "Ipc.hpp"
#include "IpcTransportInterfaces.hpp"
#include "../logger.hpp"

#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string>
#include <cstring>

static constexpr const char* kSocketPath = "/tmp/relive_ipc.sock";

// The game's own descriptors aren't handed down to the programs it starts (POSIX: no pipe2/accept4/SOCK_CLOEXEC).
// A write to a socket the other side has closed fails instead of raising SIGPIPE, which would end the process
static void SetSocketOptions(int fd)
{
    if (fd >= 0)
    {
        ::fcntl(fd, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
        const int on = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
    }
}

#ifdef MSG_NOSIGNAL
static constexpr int kSendFlags = MSG_NOSIGNAL;
#else
static constexpr int kSendFlags = 0;
#endif

// Waits until fd can be read, or wakeFd can (the server was interrupted, see UnixServer::Interrupt). wakeFd -1 is none.
// False if interrupted or on an error
static bool WaitReadable(int fd, int wakeFd)
{
    pollfd fds[2] = {{fd, POLLIN, 0}, {wakeFd, POLLIN, 0}};
    const nfds_t count = wakeFd >= 0 ? 2 : 1;
    for (;;)
    {
        if (::poll(fds, count, -1) < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            LOG_ERROR("poll failed %d", errno);
            return false;
        }
        if (count == 2 && fds[1].revents != 0)
        {
            return false;
        }
        // A hang up or error is read as one, which fails
        return true;
    }
}

class UnixConnection final : public IConnection
{
public:
    // Owns fd. wakeFd (not owned) interrupts the reads, -1 for none
    UnixConnection(int fd, int wakeFd)
        : mSocket(fd)
        , mWakeFd(wakeFd)
    {
    }

    ~UnixConnection() override
    {
        ::close(mSocket);
    }

    bool Read(void* buffer, size_t len) override
    {
        size_t totalBytesRead = 0;
        while (totalBytesRead < len)
        {
            if (!WaitReadable(mSocket, mWakeFd))
            {
                return false;
            }

            ssize_t readBytes = ::read(mSocket,
                                       static_cast<u8*>(buffer) + totalBytesRead,
                                       len - totalBytesRead);
            if (readBytes < 0 && errno == EINTR)
            {
                continue;
            }
            if (readBytes <= 0)
            {
                LOG_ERROR("Read failed %d", errno);
                return false;
            }
            totalBytesRead += static_cast<size_t>(readBytes);
        }
        return true;
    }

    bool Write(const void* buffer, size_t len) override
    {
        size_t totalBytesWritten = 0;
        while (totalBytesWritten < len)
        {
            ssize_t written = ::send(mSocket, static_cast<const u8*>(buffer) + totalBytesWritten, len - totalBytesWritten, kSendFlags);
            if (written < 0 && errno == EINTR)
            {
                continue;
            }
            if (written <= 0)
            {
                LOG_ERROR("Write failed %d", errno);
                return false;
            }
            totalBytesWritten += static_cast<size_t>(written);
        }
        return true;
    }

private:
    int mSocket = -1;
    int mWakeFd = -1;
};

class UnixServer final : public IServer
{
public:
    explicit UnixServer(const std::string& serverPath)
     : mServerPath(serverPath)
    {
        mSocket = ::socket(AF_UNIX, SOCK_STREAM, 0);
        if (mSocket < 0)
        {
            LOG_ERROR("socket failed %d", errno);
        }
        SetSocketOptions(mSocket);

        if (::pipe(mWakePipe) < 0)
        {
            LOG_ERROR("pipe failed %d", errno);
            mWakePipe[0] = -1;
            mWakePipe[1] = -1;
        }
        ::fcntl(mWakePipe[0], F_SETFD, FD_CLOEXEC);
        ::fcntl(mWakePipe[1], F_SETFD, FD_CLOEXEC);
    }

    ~UnixServer() override
    {
        for (int fd : {mSocket, mWakePipe[0], mWakePipe[1]})
        {
            if (fd >= 0)
            {
                ::close(fd);
            }
        }
    }

    bool Listen() override
    {
        if (mSocket < 0 || mWakePipe[0] < 0)
        {
            return false;
        }

        sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        if (mServerPath.size() >= sizeof(addr.sun_path))
        {
            LOG_ERROR("Socket path %s is too long", mServerPath.c_str());
            return false;
        }
        std::strcpy(addr.sun_path, mServerPath.c_str());

        if (::bind(mSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
        {
            if (errno == EADDRINUSE)
            {
                if (::unlink(mServerPath.c_str()) < 0 && errno != ENOENT)
                {
                    LOG_ERROR("Delete of %s failed with %d", mServerPath.c_str(), errno);
                    return false;
                }

                if (::bind(mSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
                {
                    LOG_ERROR("Socket bind attempt 2 failed %d", errno);
                    return false;
                }
            }
            else
            {
                LOG_ERROR("Socket bind failed %d", errno);
                return false;
            }
        }

        if (::listen(mSocket, 1) < 0)
        {
            LOG_ERROR("Socket listen failed %d", errno);
            return false;
        }
        LOG_INFO("IPC server listening %s", mServerPath.c_str());
        return true;
    }

    std::unique_ptr<IConnection> WaitForClient() override
    {
        for (;;)
        {
            if (!WaitReadable(mSocket, mWakePipe[0]))
            {
                return nullptr;
            }

            const int clientFd = ::accept(mSocket, nullptr, nullptr);
            if (clientFd < 0)
            {
                // The client gave up before it was taken, or a signal: wait for the next
                if (errno == EINTR || errno == ECONNABORTED)
                {
                    continue;
                }
                LOG_ERROR("accept failed %d", errno);
                return nullptr;
            }
            SetSocketOptions(clientFd);
            LOG_INFO("New IPC client connected");
            return std::make_unique<UnixConnection>(clientFd, mWakePipe[0]);
        }
    }

    void Interrupt() override
    {
        // Never read, so the pipe stays readable: every wait after this one returns too
        const u8 wake = 1;
        while (::write(mWakePipe[1], &wake, 1) < 0 && errno == EINTR)
        {
        }
    }

private:
    std::string mServerPath;
    int mSocket = -1;
    // [0] is waited on with the socket, Interrupt writes to [1]
    int mWakePipe[2] = {-1, -1};
};

class UnixClient final : public IClient
{
public:
    explicit UnixClient(const std::string& serverPath)
     : mServerPath(serverPath)
    {
    }

    std::unique_ptr<IConnection> Connect() override
    {
        // A socket of its own for each connection, which owns it
        const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0)
        {
            LOG_ERROR("socket failed %d", errno);
            return nullptr;
        }
        SetSocketOptions(fd);

        sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        if (mServerPath.size() >= sizeof(addr.sun_path))
        {
            LOG_ERROR("Socket path %s is too long", mServerPath.c_str());
            ::close(fd);
            return nullptr;
        }
        std::strcpy(addr.sun_path, mServerPath.c_str());

        if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
        {
            LOG_ERROR("Connect to %s failed %d", mServerPath.c_str(), errno);
            ::close(fd);
            return nullptr;
        }
        LOG_INFO("Connected to %s", mServerPath.c_str());
        return std::make_unique<UnixConnection>(fd, -1);
    }

private:
    std::string mServerPath;
};

std::unique_ptr<IServer> MakeIpcServer()
{
    return std::make_unique<UnixServer>(kSocketPath);
}

std::unique_ptr<IClient> MakeIpcClient()
{
    return std::make_unique<UnixClient>(kSocketPath);
}

#endif // !_WIN32
