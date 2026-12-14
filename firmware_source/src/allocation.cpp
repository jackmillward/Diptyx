/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright © 2026 Keith Packard
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this
 * software and associated documentation files (the "Software"), to deal in the Software
 * without restriction, including without limitation the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons
 * to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or
 * substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR
 * PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE
 * FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

#include "allocation.h"

#include <atomic>
#include <cstdlib>
#include <new>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "memory";

static Memory::Releaser releasers[4];
static int releaserCount = 0;
static int busy = 0;                          // Busy guards held, on the main task
static TaskHandle_t mainTask = nullptr;
static std::atomic<uint32_t> countdown{0};    // allocations until an injected failure
static std::atomic<bool> mainOnly{false};
static std::atomic<uint32_t> failed{0};
static std::atomic<uint32_t> allocated{0};   // operator new's calls, for tests

void Memory::onShortage(Releaser releaser)
{
    if (releaserCount < (int)(sizeof releasers / sizeof releasers[0])) releasers[releaserCount++] = releaser;
}

bool Memory::release()
{
    if (xTaskGetCurrentTaskHandle() != mainTask || busy) return false;
    bool freed = false;
    for (int i = 0; i < releaserCount; i++) freed |= releasers[i]();
    return freed;
}

void *Memory::allocate(size_t bytes)
{
    void *p = malloc(bytes);
    if (!p && bytes && release()) p = malloc(bytes);
    return p;
}

// A realloc that fails leaves the block as it was, so it is asked for again; GCC takes the
// second call for a use after the first freed it.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wuse-after-free"
void *Memory::reallocate(void *old, size_t bytes)
{
    void *p = realloc(old, bytes);
    if (!p && bytes && release()) p = realloc(old, bytes);
    return p;
}
#pragma GCC diagnostic pop

// For stb_image, which is C (lib/stb_image/src/stb_image.c).
extern "C" void *memoryAllocate(size_t bytes) { return Memory::allocate(bytes); }
extern "C" void *memoryReallocate(void *p, size_t bytes) { return Memory::reallocate(p, bytes); }

Memory::Busy::Busy() { if (xTaskGetCurrentTaskHandle() == mainTask) busy++; }
Memory::Busy::~Busy() { if (xTaskGetCurrentTaskHandle() == mainTask) busy--; }

void Memory::failAfter(uint32_t count) { mainOnly = false; countdown = count; }
void Memory::failOnMainTask(uint32_t count) { mainOnly = true; countdown = count; }
uint32_t Memory::failures() { return failed; }
uint32_t Memory::allocations() { return allocated; }
void Memory::setMainTask() { mainTask = xTaskGetCurrentTaskHandle(); }

void Memory::report(const char *where, const char *what) noexcept
{
    ESP_LOGE(TAG, "%s: %s; PSRAM %u free, largest %u; internal %u free", where, what,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}

// Whether this allocation is the one a test asked to fail.
static bool injected()
{
    if (!countdown.load(std::memory_order_relaxed)) return false;
    if (mainOnly && xTaskGetCurrentTaskHandle() != mainTask) return false;
    return countdown.fetch_sub(1) == 1;
}

// The replaceable allocation functions. libstdc++'s own new calls malloc and, failing, a
// new-handler; these do the same with Memory's releasers in its place, and say which
// allocation failed, its size and caller, before throwing. Its nothrow new calls the
// throwing one inside a try, so it needs no replacing, but is replaced anyway so that
// nothing depends on that.
static void *allocate(std::size_t size, void *caller)
{
    if (size == 0) size = 1;
    allocated.fetch_add(1, std::memory_order_relaxed);
    bool test = injected();
    while (!test) {
        if (void *block = malloc(size)) return block;
        if (!Memory::release()) break;
    }
    failed++;
    ESP_LOGE(TAG, "%s allocation of %u bytes failed, from %p; PSRAM %u free, largest %u",
             test ? "test: injected" : "out of memory:", (unsigned)size, caller,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
    throw std::bad_alloc();
}

void *operator new(std::size_t size) { return allocate(size, __builtin_return_address(0)); }
void *operator new[](std::size_t size) { return allocate(size, __builtin_return_address(0)); }
void *operator new(std::size_t size, const std::nothrow_t &) noexcept
{
    try { return allocate(size, __builtin_return_address(0)); } catch (...) { return nullptr; }
}
void *operator new[](std::size_t size, const std::nothrow_t &) noexcept
{
    try { return allocate(size, __builtin_return_address(0)); } catch (...) { return nullptr; }
}
void operator delete(void *block) noexcept { free(block); }
void operator delete[](void *block) noexcept { free(block); }
void operator delete(void *block, std::size_t) noexcept { free(block); }
void operator delete[](void *block, std::size_t) noexcept { free(block); }
void operator delete(void *block, const std::nothrow_t &) noexcept { free(block); }
void operator delete[](void *block, const std::nothrow_t &) noexcept { free(block); }
