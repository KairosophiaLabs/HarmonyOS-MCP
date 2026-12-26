#include "Core/SystemLock.h"

#include "Core/WideString.h"

#include <windows.h>

namespace HarmonyMcp {

struct DeviceLease::Entry {
    String serial;
    HANDLE handle;
    size_t users;
    Entry* next;
};

DeviceLease::Entry* DeviceLease::head = nullptr;
Mutex DeviceLease::mutex;

DeviceLease::DeviceLease(const DeviceLease& other) : entry(other.entry) {
    if (entry) {
        MutexLock lock(mutex);
        ++entry->users;
    }
}

DeviceLease& DeviceLease::operator=(const DeviceLease& other) {
    if (entry != other.entry) {
        Release();
        MutexLock lock(mutex);
        entry = other.entry;
        if (entry) {
            ++entry->users;
        }
    }
    return *this;
}

DeviceLease::~DeviceLease() {
    Release();
}

bool DeviceLease::Acquire(const String& serial) {
    if (serial.IsEmpty()) {
        return false;
    }
    MutexLock lock(mutex);
    if (entry) {
        return entry->serial == serial;
    }
    for (Entry* p = head; p; p = p->next) {
        if (p->serial == serial) {
            entry = p;
            ++p->users;
            return true;
        }
    }
    // The namespace is independent of cacheRoot. Do not open or signal
    // another server's event. A foreign handle always means contention.
    const WideString key(String("Local\\HarmonyMcp-DeviceSession-") + serial.Replace("\\", "/"));
    SetLastError(ERROR_SUCCESS);
    HANDLE handle = CreateEventExW(nullptr, key.Data(), CREATE_EVENT_MANUAL_RESET, SYNCHRONIZE);
    if (!handle) {
        return false;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(handle);
        return false;
    }
    entry = new Entry{serial, handle, 1, head};
    head = entry;
    return true;
}

void DeviceLease::Release() {
    if (!entry) {
        return;
    }
    MutexLock lock(mutex);
    if (--entry->users == 0) {
        Entry** link = &head;
        while (*link != entry) {
            link = &(*link)->next;
        }
        *link = entry->next;
        CloseHandle(entry->handle);
        delete entry;
    }
    entry = nullptr;
}

SystemLock::SystemLock(const String& name) : handle(nullptr), locked(false), systemError(0) {
    const String prefix("HarmonyMcp-Device-");
    const String emulator("HarmonyMcp-Emulator-");
    if (name.StartsWith(prefix)) {
        device = name.Substring(prefix.Length());
    } else if (name.StartsWith(emulator)) {
        // Spaces are not valid in an HDC serial. Keep resource keys disjoint.
        device = String("instance ") + name.Substring(emulator.Length());
    }
    // Windows allows a backslash only after the prefix.
    const WideString wideName(String("Local\\") + name.Replace(String("\\"), String("/")));
    // SYNCHRONIZE is all the lock needs. More would fail for a lock that a process with higher rights created.
    handle = CreateMutexExW(nullptr, wideName.Data(), 0, SYNCHRONIZE);
    if (handle == nullptr) {
        systemError = static_cast<uint32_t>(GetLastError());
    }
}

SystemLock::~SystemLock() {
    Unlock();
    if (handle != nullptr) {
        CloseHandle(static_cast<HANDLE>(handle));
    }
}

LockOutcome SystemLock::Lock(uint32_t timeoutMilliseconds, const Event* cancellation) noexcept {
    if (locked) {
        return LockOutcome::Locked;
    }
    if (handle == nullptr) {
        return LockOutcome::Failed;
    }
    HANDLE handles[2] = {nullptr, nullptr};
    DWORD handleCount = 0;
    if (cancellation != nullptr) {
        // The first signaled handle wins, so a cancelled call never takes the lock.
        handles[handleCount] = static_cast<HANDLE>(cancellation->Handle());
        ++handleCount;
    }
    const DWORD lockIndex = handleCount;
    handles[handleCount] = static_cast<HANDLE>(handle);
    ++handleCount;
    const DWORD waited = WaitForMultipleObjects(handleCount, handles, FALSE, timeoutMilliseconds);
    if (waited == WAIT_TIMEOUT) {
        return LockOutcome::TimedOut;
    }
    // Abandoned: the owner ended without unlocking. The lock is ours then.
    if (waited == WAIT_OBJECT_0 + lockIndex || waited == WAIT_ABANDONED_0 + lockIndex) {
        if (!device.IsEmpty() && !lease.Acquire(device)) {
            ReleaseMutex(static_cast<HANDLE>(handle));
            return LockOutcome::TimedOut;
        }
        locked = true;
        return LockOutcome::Locked;
    }
    if (cancellation != nullptr && waited == WAIT_OBJECT_0) {
        return LockOutcome::Cancelled;
    }
    systemError = static_cast<uint32_t>(GetLastError());
    return LockOutcome::Failed;
}

void SystemLock::Unlock() noexcept {
    if (!locked) {
        return;
    }
    ReleaseMutex(static_cast<HANDLE>(handle));
    locked = false;
    lease.Release();
}

uint32_t SystemLock::SystemError() const noexcept {
    return systemError;
}

}  // namespace HarmonyMcp
