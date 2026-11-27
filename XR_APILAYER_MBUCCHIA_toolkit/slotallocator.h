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

#pragma once

// Pure (no graphics API) fixed-capacity index allocator, kept separate so it can be unit tested.

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace toolkit::utilities {

    // Hands out indices in [0, capacity) and takes them back.
    //
    // A freed index is not reused immediately: the GPU may still execute command lists that reference it. It becomes
    // available again once advanceEpoch() has been called `reuseDelay` times after the free (call advanceEpoch() once
    // per submitted command list).
    //
    // Not thread-safe; callers serialize access.
    class SlotAllocator {
      public:
        SlotAllocator() = default;
        SlotAllocator(uint32_t capacity, uint64_t reuseDelay) {
            reset(capacity, reuseDelay);
        }

        void reset(uint32_t capacity, uint64_t reuseDelay) {
            m_capacity = capacity;
            m_reuseDelay = reuseDelay;
            m_highWaterMark = 0;
            m_inUse = 0;
            m_epoch = 0;
            m_available.clear();
            m_retired.clear();
            m_allocated.assign(capacity, false);
        }

        // Returns std::nullopt when every index is in use (or still waiting to be reused).
        std::optional<uint32_t> allocate() {
            uint32_t index;
            if (!m_available.empty()) {
                index = m_available.back();
                m_available.pop_back();
            } else if (m_highWaterMark < m_capacity) {
                index = m_highWaterMark++;
            } else {
                return std::nullopt;
            }
            m_allocated[index] = true;
            m_inUse++;
            return index;
        }

        // Returns false (and does nothing) for an index that is out of range or not currently allocated.
        bool free(uint32_t index) {
            if (index >= m_capacity || !m_allocated[index]) {
                return false;
            }
            m_allocated[index] = false;
            m_inUse--;
            if (m_reuseDelay == 0) {
                m_available.push_back(index);
            } else {
                m_retired.push_back({index, m_epoch});
            }
            return true;
        }

        void advanceEpoch() {
            m_epoch++;
            while (!m_retired.empty() && m_epoch - m_retired.front().epoch >= m_reuseDelay) {
                m_available.push_back(m_retired.front().index);
                m_retired.pop_front();
            }
        }

        uint32_t capacity() const {
            return m_capacity;
        }

        uint32_t inUse() const {
            return m_inUse;
        }

        // Number of distinct indices ever handed out; every index ever allocated is < highWaterMark().
        uint32_t highWaterMark() const {
            return m_highWaterMark;
        }

      private:
        struct Retired {
            uint32_t index;
            uint64_t epoch;
        };

        uint32_t m_capacity{0};
        uint64_t m_reuseDelay{0};
        uint32_t m_highWaterMark{0};
        uint32_t m_inUse{0};
        uint64_t m_epoch{0};
        std::vector<uint32_t> m_available;
        std::deque<Retired> m_retired;
        std::vector<bool> m_allocated;
    };

} // namespace toolkit::utilities
