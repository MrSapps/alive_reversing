#pragma once

#include <cstddef>
#include <memory>
#include <string>

class IConnection
{
public:
    virtual ~IConnection() = default;

    virtual bool Read(void* buffer, size_t len) = 0;
    virtual bool Write(const void* buffer, size_t len) = 0;
};

class IServer
{
public:
    virtual ~IServer() = default;

    // Call before WaitForClient once. False if the server can't take clients
    virtual bool Listen() = 0;

    // Blocks until a client connects, returns a connected endpoint. Null after Interrupt, or on an error
    virtual std::unique_ptr<IConnection> WaitForClient() = 0;

    // From another thread: WaitForClient returns null, and so does any wait after it, and the reads of the connections
    // it made fail (a client that stops sending doesn't hold up a shutdown)
    virtual void Interrupt() = 0;
};

class IClient
{
public:
    virtual ~IClient() = default;

    // Connect to endpoint and return a connected endpoint, doesn't block
    virtual std::unique_ptr<IConnection> Connect() = 0;
};
