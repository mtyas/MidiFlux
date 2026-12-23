#pragma once

#include <cstdint>

/** Counts memory allocations made by the current thread while it exists, to check that audio-thread code
    makes none. Uses the system allocator's logging hook, so it only counts on macOS and reads 0 elsewhere. */
#if defined(__APPLE__)
extern "C" void (*malloc_logger)(uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t result, uint32_t framesToSkip);

class AllocationCounter
{
public:
    AllocationCounter() { total() = 0; malloc_logger = &log; }
    ~AllocationCounter() { malloc_logger = nullptr; }
    int count() const { return total(); }

private:
    static int& total() { static thread_local int value = 0; return value; }
    static void log(uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
    {
        constexpr uint32_t allocationFlag = 2;
        if ((type & allocationFlag) != 0)
            ++total();
    }
};
#else
class AllocationCounter
{
public:
    int count() const { return 0; }
};
#endif
