// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef OSM_ALLOCATIONCOUNTER_H
#define OSM_ALLOCATIONCOUNTER_H

// Counts heap allocations made through operator new while counting is on,
// for the "no allocation after warm-up" tests (ARCHITECTURE §5: the charts
// allocate nothing per frame once their buffers have grown).
//
// It replaces the global allocation functions, so include it in exactly one
// source file of a test executable. Every non-aligned form is replaced, so
// that each allocation is freed by the matching function (a library may
// allocate with one form and free with another; AddressSanitizer reports a
// mismatch otherwise). The aligned forms (std::align_val_t) are left to the
// library: they are allocated and freed as a pair, and are not counted.

#include <atomic>
#include <cstdlib>
#include <new>

namespace osmtest {

inline std::atomic<bool> g_countAllocations {false};
inline std::atomic<long> g_allocations {0};

// Counts the allocations made while it exists.
class AllocationCounter
{
public:
    AllocationCounter()
    {
        g_allocations = 0;
        g_countAllocations = true;
    }
    ~AllocationCounter()
    {
        g_countAllocations = false;
    }
    long count() const
    {
        return g_allocations.load();
    }
};

inline void *countedAllocation(std::size_t size) noexcept
{
    if (g_countAllocations.load(std::memory_order_relaxed)) {
        g_allocations.fetch_add(1, std::memory_order_relaxed);
    }
    return std::malloc(size ? size : 1);
}

} // namespace osmtest

void *operator new(std::size_t size)
{
    if (void *p = osmtest::countedAllocation(size)) {
        return p;
    }
    throw std::bad_alloc();
}

void *operator new[](std::size_t size)
{
    if (void *p = osmtest::countedAllocation(size)) {
        return p;
    }
    throw std::bad_alloc();
}

void *operator new(std::size_t size, const std::nothrow_t &) noexcept
{
    return osmtest::countedAllocation(size);
}

void *operator new[](std::size_t size, const std::nothrow_t &) noexcept
{
    return osmtest::countedAllocation(size);
}

void operator delete(void *p) noexcept
{
    std::free(p);
}

void operator delete[](void *p) noexcept
{
    std::free(p);
}

void operator delete(void *p, std::size_t) noexcept
{
    std::free(p);
}

void operator delete[](void *p, std::size_t) noexcept
{
    std::free(p);
}

void operator delete(void *p, const std::nothrow_t &) noexcept
{
    std::free(p);
}

void operator delete[](void *p, const std::nothrow_t &) noexcept
{
    std::free(p);
}

#endif // OSM_ALLOCATIONCOUNTER_H
