#include "Tools/SampleStatistics.h"

#include <windows.h>
#include <bcrypt.h>

#pragma comment(lib, "bcrypt.lib")

namespace HarmonyMcp {

void SampleStatistics::NoteFrame(const String& data) {
    // Called on the writer thread, after the file is committed. Keep only
    // 32 bytes per distinct frame. A hashing failure must not lose evidence.
    unsigned char hash[32] = {};
    if (!complete || data.Length() > MAXDWORD ||
        BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
                   reinterpret_cast<PUCHAR>(const_cast<char*>(data.Data())),
                   static_cast<ULONG>(data.Length()), hash, sizeof(hash)) != 0) {
        complete = false;
        return;
    }
    for (const String& item : hashes) {
        if (item.Equals(reinterpret_cast<const char*>(hash), sizeof(hash))) {
            return;
        }
    }
    hashes.Push(String(reinterpret_cast<const char*>(hash), sizeof(hash)));
}

void SampleStatistics::Append(JsonValue& result, const JsonValue& samples, bool frames) const {
    const int64_t elapsed = result.GetInteger("elapsedMs");
    const size_t count = samples.Count();
    JsonValue stats = JsonValue::NewObject();
    stats.SetInteger("requestedIntervalMs", result.GetInteger("intervalMs"));
    if (elapsed > 0) {
        stats.Set("averageRate", JsonValue::FromDouble(1000.0 * static_cast<double>(count) / static_cast<double>(elapsed)));
    }
    Array<int64_t> gaps;
    int64_t graphics = 0, snapshots = 0, capture = 0, write = 0, query = 0, wait = 0, hashing = 0;
    int64_t longIntervals = 0;
    if (count) {
        stats.SetInteger("firstSampleMs", samples.ItemAt(0).GetInteger("tMs"));
    }
    for (size_t i = 0; i < count; ++i) {
        const JsonValue& sample = samples.ItemAt(i);
        if (i) {
            const int64_t gap = sample.GetInteger("tMs") - samples.ItemAt(i - 1).GetInteger("tMs");
            // Maximum 600 samples. Insertion sort avoids a dependency on a
            // platform-specific comparator and runs after recording stops.
            if (gap > 100 && gap > 2 * result.GetInteger("intervalMs")) {
                ++longIntervals;
            }
            gaps.Push(gap);
            size_t index = gaps.Count() - 1;
            while (index > 0 && gaps[index - 1] > gap) {
                gaps[index] = gaps[index - 1];
                --index;
            }
            gaps[index] = gap;
        }
        capture += sample.GetInteger("captureMs");
        write += sample.GetInteger("writeMs");
        wait += sample.GetInteger("writerWaitMs");
        hashing += sample.GetInteger("hashMs");
        query += sample.GetInteger("queryMs");
        const String backend = sample.GetText("backend");
        graphics += backend == "graphics" ? 1 : 0;
        snapshots += backend == "printWindow" ? 1 : 0;
    }
    if (!gaps.IsEmpty()) {
        const size_t n = gaps.Count();
        const double span = static_cast<double>(samples.ItemAt(count - 1).GetInteger("tMs") - samples.ItemAt(0).GetInteger("tMs"));
        stats.Set("actualIntervalMs", JsonValue::FromDouble(span / static_cast<double>(n)));
        stats.SetInteger("minIntervalMs", gaps[0]);
        stats.SetInteger("p50IntervalMs", gaps[(n * 50 - 1) / 100]);
        stats.SetInteger("p95IntervalMs", gaps[(n * 95 - 1) / 100]);
        stats.SetInteger("p99IntervalMs", gaps[(n * 99 - 1) / 100]);
        stats.SetInteger("maxIntervalMs", gaps.Last());
        stats.SetInteger("longIntervals", longIntervals);
    }
    if (frames) {
        stats.SetInteger("captureTimeMs", capture);
        stats.SetInteger("writeTimeMs", write);
        stats.SetInteger("writerWaitMs", wait);
        stats.SetInteger("hashTimeMs", hashing);
        // queueDepth is kept for readers of the first 0.2.3 candidate.
        const int64_t capacity = result.GetText("source") == "emulator" || graphics + snapshots > 0 ? 1 : 0;
        stats.SetInteger("queueDepth", capacity);
        stats.SetInteger("writerCapacity", capacity);
        JsonValue backends = JsonValue::NewObject();
        backends.SetInteger("graphics", graphics);
        backends.SetInteger("printWindow", snapshots);
        backends.SetInteger("device", static_cast<int64_t>(count) - graphics - snapshots);
        stats.Set("backendStats", Move(backends));
        stats.SetBoolean("hashesComplete", complete);
        if (complete) {
            stats.SetInteger("uniqueFrames", static_cast<int64_t>(hashes.Count()));
            stats.SetInteger("duplicateFrames", static_cast<int64_t>(count - hashes.Count()));
            if (elapsed > 0) {
                stats.Set("effectiveRate", JsonValue::FromDouble(1000.0 * static_cast<double>(hashes.Count()) / static_cast<double>(elapsed)));
            }
        }
    } else {
        stats.SetInteger("queryTimeMs", query);
    }
    result.Set("statistics", Move(stats));
}

}  // namespace HarmonyMcp
