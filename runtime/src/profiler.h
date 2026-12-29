// Sampling profiler (Windows; no-op elsewhere). See profiler.cpp.
#pragma once

namespace cbgh::profiler
{
    void Start(double seconds);     // 0 = until Toggle()
    void Toggle();                  // F10
    void StartFromEnv();            // CBGH_PROFILE=<seconds>[,<delay>]
}
