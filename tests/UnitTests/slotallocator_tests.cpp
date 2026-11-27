// MIT License
//
// Copyright(c) 2022-2023 Matthieu Bucchianeri
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files(the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions :
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

// Tests for the D3D12 descriptor / GPU timer slot allocator (fix for leaked descriptors, taskPlan R-8 / H9).

#include "test.h"

#include <set>

#include "slotallocator.h"

using toolkit::utilities::SlotAllocator;

TEST_CASE("SlotAllocator hands out unique indices up to capacity, then reports exhaustion") {
    SlotAllocator slots(4, 0);
    std::set<uint32_t> seen;
    for (int i = 0; i < 4; i++) {
        const auto index = slots.allocate();
        CHECK(index.has_value());
        if (index) {
            CHECK(*index < 4u);
            CHECK(seen.insert(*index).second);
        }
    }
    CHECK(!slots.allocate().has_value());
    CHECK_EQ(slots.inUse(), 4u);
    CHECK_EQ(slots.highWaterMark(), 4u);
}

TEST_CASE("SlotAllocator without reuse delay reuses a freed index immediately") {
    SlotAllocator slots(2, 0);
    const auto a = slots.allocate();
    const auto b = slots.allocate();
    CHECK(!slots.allocate().has_value());
    CHECK(slots.free(*a));
    const auto c = slots.allocate();
    CHECK(c.has_value());
    CHECK_EQ(*c, *a);
    CHECK_EQ(slots.highWaterMark(), 2u);
    (void)b;
}

TEST_CASE("SlotAllocator delays reuse until enough epochs have passed") {
    SlotAllocator slots(1, 3);
    const auto a = slots.allocate();
    CHECK(slots.free(*a));
    CHECK_EQ(slots.inUse(), 0u);

    // Still referenced by in-flight command lists: not reusable yet.
    CHECK(!slots.allocate().has_value());
    slots.advanceEpoch();
    CHECK(!slots.allocate().has_value());
    slots.advanceEpoch();
    CHECK(!slots.allocate().has_value());
    slots.advanceEpoch();

    const auto b = slots.allocate();
    CHECK(b.has_value());
    CHECK_EQ(*b, *a);
}

TEST_CASE("SlotAllocator repeated create/destroy cycles never exceed capacity (swapchain recreation)") {
    // Models the leak: before the fix, every recreation consumed new descriptors.
    constexpr uint32_t capacity = 8;
    constexpr uint64_t delay = 2;
    SlotAllocator slots(capacity, delay);
    for (int cycle = 0; cycle < 1000; cycle++) {
        uint32_t held[3];
        for (auto& h : held) {
            const auto index = slots.allocate();
            CHECK(index.has_value());
            if (!index) {
                return;
            }
            h = *index;
        }
        for (auto h : held) {
            CHECK(slots.free(h));
        }
        for (uint64_t i = 0; i < delay; i++) {
            slots.advanceEpoch();
        }
    }
    CHECK(slots.highWaterMark() <= capacity);
    CHECK_EQ(slots.inUse(), 0u);
}

TEST_CASE("SlotAllocator rejects double free and out-of-range free") {
    SlotAllocator slots(2, 0);
    const auto a = slots.allocate();
    CHECK(slots.free(*a));
    CHECK(!slots.free(*a));
    CHECK(!slots.free(2));
    CHECK(!slots.free(12345));
    CHECK_EQ(slots.inUse(), 0u);
}

TEST_CASE("SlotAllocator reset clears all state") {
    SlotAllocator slots(2, 5);
    slots.allocate();
    slots.allocate();
    slots.reset(3, 0);
    CHECK_EQ(slots.capacity(), 3u);
    CHECK_EQ(slots.inUse(), 0u);
    CHECK_EQ(slots.highWaterMark(), 0u);
    for (int i = 0; i < 3; i++) {
        CHECK(slots.allocate().has_value());
    }
    CHECK(!slots.allocate().has_value());
}

TEST_CASE("SlotAllocator with zero capacity never allocates") {
    SlotAllocator slots;
    CHECK(!slots.allocate().has_value());
    CHECK(!slots.free(0));
}

TEST_CASE("SlotAllocator high water mark bounds the GPU timer query range") {
    // D3D12 resolves queries [0, highWaterMark * 2); this must never exceed MaxGpuTimers * 2.
    constexpr uint32_t maxGpuTimers = 256;
    SlotAllocator slots(maxGpuTimers, 32);
    for (uint32_t i = 0; i < maxGpuTimers + 10; i++) {
        slots.allocate();
    }
    CHECK(slots.highWaterMark() * 2 <= maxGpuTimers * 2);
}
