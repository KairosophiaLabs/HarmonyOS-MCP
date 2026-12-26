#pragma once

#include <stdint.h>

#include "Core/String.h"
#include "Core/Thread.h"

namespace HarmonyMcp {

// Cross-thread ownership for one stdio server process. The kernel drops
// a non-inheritable lease even if the process exits without shutting down.
class DeviceLease {
public:
    DeviceLease() = default;
    DeviceLease(const DeviceLease& other);
    DeviceLease& operator=(const DeviceLease& other);
    ~DeviceLease();
    bool Acquire(const String& serial);
    void Release();
private:
    struct Entry;
    Entry* entry = nullptr;
    static Entry* head;
    static Mutex mutex;
};

enum class LockOutcome { Locked, TimedOut, Cancelled, Failed };

// A lock that all processes of the signed-in user share by its name. It belongs to the thread that locked it;
// Windows frees it when that process ends.
class SystemLock {
public:
    explicit SystemLock(const String& name);
    SystemLock(const SystemLock&) = delete;
    SystemLock& operator=(const SystemLock&) = delete;
    ~SystemLock();                              // unlocks
    LockOutcome Lock(uint32_t timeoutMilliseconds, const Event* cancellation) noexcept;   // cancellation may be nullptr
    void Unlock() noexcept;                     // does nothing when not locked
    uint32_t SystemError() const noexcept;      // GetLastError value after Failed
private:
    String device;
    DeviceLease lease;
    void* handle;
    bool locked;
    uint32_t systemError;
};

}  // namespace HarmonyMcp
