#pragma once

#include "Core/Json.h"

namespace HarmonyMcp {

// Statistics describe completed samples, not the display refresh rate.
class SampleStatistics {
public:
    void NoteFrame(const String& data);
    void Append(JsonValue& result, const JsonValue& samples, bool frames) const;
private:
    Array<String> hashes;
    bool complete = true;
};

}  // namespace HarmonyMcp
