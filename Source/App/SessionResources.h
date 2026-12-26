#pragma once

#include "Core/Json.h"
#include "Core/PortOwner.h"
#include "Core/SystemLock.h"

namespace HarmonyMcp {

struct Configuration;

// One instance per stdio server. Keep only resources created by this session.
// No persistent ownership file, PID lookup or deletion of external resources.
class SessionResources {
public:
    SessionResources();
    void Describe(JsonValue& result);
    void TrackStart(const String& key, const String& instance, const LocalDeviceIdentity& listener);
    void RefreshStarted(const Configuration& configuration, const Event* cancellation);
    void Forget(const String& key);
private:
    friend class SessionClaim;
    struct Record {
        String key;
        String kind;
        String name;
        DeviceLease lease;
        String instance;
        LocalDeviceIdentity listener;
        uint64_t startedAt = 0;
    };
    Mutex mutex;
    Array<Record> records;
    String id;
};

// The caller already holds the operation's device or instance mutex.
// A failed operation rolls back its new claim, leaving old claims untouched.
class SessionClaim {
public:
    explicit SessionClaim(SessionResources* owner) : session(owner) {}
    SessionClaim(const SessionClaim&) = delete;
    SessionClaim& operator=(const SessionClaim&) = delete;
    ~SessionClaim();
    bool Begin(const String& key, const String& kind, const String& name);
    void Commit() { added.Clear(); }
private:
    SessionResources* session;
    String added;
};

}  // namespace HarmonyMcp
