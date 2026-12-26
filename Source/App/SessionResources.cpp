#include "App/SessionResources.h"

#include "Adapters/EmulatorClient.h"
#include "Tools/ToolSupport.h"

#include <windows.h>
#include <objbase.h>

namespace HarmonyMcp {

SessionResources::SessionResources() {
    GUID value = {};
    if (SUCCEEDED(CoCreateGuid(&value))) {
        const auto* bytes = reinterpret_cast<const unsigned char*>(&value);
        for (size_t i = 0; i < sizeof(value); ++i) {
            id.Append(String::Format("%02x", static_cast<unsigned>(bytes[i])));
        }
    }
}

void SessionResources::TrackStart(const String& key, const String& instance, const LocalDeviceIdentity& listener) {
    MutexLock lock(mutex);
    for (auto& record : records) {
        if (record.key == key && record.kind == "startedDevice") {
            record.instance = instance;
            record.listener = listener;
            record.startedAt = GetTickCount64();
            return;
        }
    }
}

// Refresh on explicit inventory requests. Never hold the registry mutex during I/O.
// The device then instance lock order matches startup and stop operations.
void SessionResources::RefreshStarted(const Configuration& configuration, const Event* cancellation) {
    Array<String> keys;
    {
        MutexLock lock(mutex);
        for (const auto& record : records) {
            if (!record.instance.IsEmpty()) {
                keys.Push(record.key);
            }
        }
    }
    const uint64_t deadline = GetTickCount64() + 2500;
    for (const auto& key : keys) {
        SystemLock device(DeviceLockName(key));
        if (device.Lock(0, cancellation) != LockOutcome::Locked) {
            continue;
        }
        String name;
        LocalDeviceIdentity listener;
        uint64_t since = 0;
        {
            MutexLock lock(mutex);
            for (const auto& record : records) {
                if (record.key == key) {
                    name = record.instance;
                    listener = record.listener;
                    since = record.startedAt;
                    break;
                }
            }
        }
        String problem;
        int64_t port = 0;
        if (name.IsEmpty() || !key.StartsWith("127.0.0.1:") || !key.Substring(10).ParseInteger(port) ||
            port < 1 || port > 65535 || listener.Verify(problem) ||
            (!listener.ProcessId() && GetTickCount64() - since < 30000)) {
            continue;
        }
        SystemLock instance(EmulatorLockName(name));
        if (instance.Lock(0, cancellation) != LockOutcome::Locked) {
            continue;
        }
        Array<EmulatorInstance> entries;
        const uint64_t now = GetTickCount64();
        if (now >= deadline || !EmulatorClient(configuration, cancellation).ListInstances(
            entries, problem, static_cast<uint32_t>(deadline - now))) {
            return;
        }
        size_t matches = 0;
        bool stopped = false;
        for (const auto& item : entries) {
            if (item.name == name) {
                ++matches;
                stopped = item.runningKnown && !item.running;
            }
        }
        if (matches == 1 && stopped && LoopbackPortUnused(static_cast<uint16_t>(port))) {
            Forget(key);
        }
    }
}

void SessionResources::Describe(JsonValue& result) {
    MutexLock lock(mutex);
    result.SetText("sessionId", id);
    JsonValue entries = JsonValue::NewArray();
    for (const auto& record : records) {
        JsonValue item = JsonValue::NewObject();
        item.SetText("kind", record.kind);
        item.SetText("name", record.name);
        entries.Push(Move(item));
    }
    result.Set("resources", Move(entries));
}

void SessionResources::Forget(const String& key) {
    MutexLock lock(mutex);
    for (size_t i = 0; i < records.Count(); ++i) {
        if (records[i].key == key) {
            records.RemoveAt(i);
            return;
        }
    }
}

bool SessionClaim::Begin(const String& key, const String& kind, const String& name) {
    if (!session) {
        return true;
    }
    MutexLock lock(session->mutex);
    for (const auto& record : session->records) {
        if (record.key == key) {
            return record.kind == kind && record.name == name;
        }
    }
    SessionResources::Record record;
    if (session->records.Count() >= 256 || !record.lease.Acquire(key)) {
        return false;
    }
    record.key = key;
    record.kind = kind;
    record.name = name;
    session->records.Push(Move(record));
    added = key;
    return true;
}

SessionClaim::~SessionClaim() {
    if (!added.IsEmpty()) {
        session->Forget(added);
    }
}

}  // namespace HarmonyMcp
