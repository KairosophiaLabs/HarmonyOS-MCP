#include "TestFramework.h"

#include "App/SessionResources.h"
#include "Core/SystemLock.h"
#include "Tools/SampleStatistics.h"

#include <windows.h>

namespace HarmonyMcp {

TEST_CASE(SessionClaimsRollbackAndKeepEarlierOwner) {
    SessionResources session;
    JsonValue info = JsonValue::NewObject();
    session.Describe(info);
    REQUIRE(!info.GetText("sessionId").IsEmpty());
    REQUIRE(info.Find("resources"));
    CHECK_INTEGER(info.Find("resources")->Count(), 0);
    {
        SessionClaim rollback(&session);
        CHECK(rollback.Begin("forward pair", "portRule", "first"));
    }
    session.Describe(info);
    CHECK_INTEGER(info.Find("resources")->Count(), 0);
    {
        SessionClaim create(&session);
        REQUIRE(create.Begin("forward pair", "portRule", "first"));
        create.Commit();
        SessionClaim same(&session);
        CHECK(same.Begin("forward pair", "portRule", "first"));
        SessionClaim mismatch(&session);
        CHECK(!mismatch.Begin("forward pair", "portRule", "other"));
    }
    session.Describe(info);
    CHECK_INTEGER(info.Find("resources")->Count(), 1);
    session.Forget("forward pair");
    session.Describe(info);
    CHECK_INTEGER(info.Find("resources")->Count(), 0);
}

TEST_CASE(DeviceLeaseRejectsForeignOwnerAndAllowsRecovery) {
    HANDLE blocker = CreateEventW(nullptr, TRUE, FALSE, L"Local\\HarmonyMcp-DeviceSession-occupied-test");
    REQUIRE(blocker != nullptr);
    DeviceLease first;
    CHECK(!first.Acquire("occupied-test"));
    SystemLock lock("HarmonyMcp-Device-occupied-test");
    CHECK(lock.Lock(0, nullptr) == LockOutcome::TimedOut);
    CloseHandle(blocker);
    REQUIRE(lock.Lock(0, nullptr) == LockOutcome::Locked);
    REQUIRE(first.Acquire("occupied-test"));
    DeviceLease copy(first);
    lock.Unlock();
    first.Release();
    HANDLE held = OpenEventW(SYNCHRONIZE, FALSE, L"Local\\HarmonyMcp-DeviceSession-occupied-test");
    REQUIRE(held != nullptr);
    CloseHandle(held);
    copy.Release();
    HANDLE released = OpenEventW(SYNCHRONIZE, FALSE, L"Local\\HarmonyMcp-DeviceSession-occupied-test");
    CHECK(released == nullptr);
    if (released) {
        CloseHandle(released);
    }
}

TEST_CASE(SamplingMeasuresPercentilesAndNonAdjacentDuplicateFrames) {
    SampleStatistics metrics;
    JsonValue out = JsonValue::NewObject();
    out.SetInteger("intervalMs", 25);
    out.SetInteger("elapsedMs", 1000);
    JsonValue frames = JsonValue::NewArray();
    for (int i = 0; i < 101; ++i) {
        JsonValue frame = JsonValue::NewObject();
        frame.SetInteger("tMs", i == 100 ? 999 : 5 + i * 5);
        frame.SetInteger("writeMs", 2);
        frame.SetInteger("captureMs", 3);
        frame.SetText("backend", i % 2 ? "graphics" : "printWindow");
        frames.Push(Move(frame));
        metrics.NoteFrame(i % 2 ? String("a\0c", 3) : String("a\0b", 3));
    }
    metrics.Append(out, frames, true);
    const JsonValue* stats = out.Find("statistics");
    REQUIRE(stats && stats->Find("backendStats"));
    CHECK_INTEGER(stats->GetInteger("p50IntervalMs"), 5);
    CHECK_INTEGER(stats->GetInteger("p95IntervalMs"), 5);
    CHECK_INTEGER(stats->GetInteger("p99IntervalMs"), 5);
    CHECK_INTEGER(stats->GetInteger("maxIntervalMs"), 499);
    CHECK_INTEGER(stats->GetInteger("longIntervals"), 1);
    CHECK_INTEGER(stats->GetInteger("uniqueFrames"), 2);
    CHECK_INTEGER(stats->GetInteger("duplicateFrames"), 99);
    CHECK_INTEGER(stats->GetInteger("writerCapacity"), 1);
    CHECK_INTEGER(stats->GetInteger("queueDepth"), 1);
    CHECK_INTEGER(stats->GetInteger("writeTimeMs"), 202);
    CHECK_INTEGER(stats->GetInteger("captureTimeMs"), 303);
    CHECK_INTEGER(stats->Find("backendStats")->GetInteger("graphics"), 50);
    CHECK_INTEGER(stats->GetInteger("averageRate"), 101);
    CHECK_INTEGER(stats->GetInteger("effectiveRate"), 2);
}

TEST_CASE(SamplingNeverInventsIntervalsOrRates) {
    SampleStatistics metrics;
    JsonValue out = JsonValue::NewObject();
    JsonValue samples = JsonValue::NewArray();
    metrics.Append(out, samples, false);
    REQUIRE(out.Find("statistics"));
    CHECK(!out.Find("statistics")->Find("averageRate"));
    CHECK(!out.Find("statistics")->Find("minIntervalMs"));
    JsonValue sample = JsonValue::NewObject();
    sample.SetInteger("tMs", 100);
    sample.SetInteger("queryMs", 40);
    samples.Push(Move(sample));
    metrics.Append(out, samples, false);
    const JsonValue* stats = out.Find("statistics");
    REQUIRE(stats);
    CHECK(!stats->Find("p99IntervalMs"));
    CHECK(!stats->Find("uniqueFrames"));
    CHECK_INTEGER(stats->GetInteger("queryTimeMs"), 40);
    CHECK_INTEGER(stats->GetInteger("firstSampleMs"), 100);
}

}  // namespace HarmonyMcp
