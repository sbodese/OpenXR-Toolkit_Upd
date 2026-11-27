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

// Tests for the VRS mask pass planning (fix for the out-of-bounds read in vrs.cpp, taskPlan R-1 / H1).

#include "test.h"

#include "vrsmaskpasses.h"

using toolkit::graphics::vrs::GetMaskPasses;

namespace {
    // Same layout as vrs.cpp: 2 eyes, arrays of ViewCount + 1 parameter sets and masks.
    constexpr size_t ViewCount = 2;

    template <size_t N>
    void CheckAllIndicesInBounds(const toolkit::graphics::vrs::MaskPassList<N>& list) {
        for (const auto& pass : list) {
            CHECK(pass.target <= N); // mask[N + 1]
            CHECK(pass.eye <= N);    // m_gazeLocation[N + 1], m_Rates[N + 1]
        }
    }
} // namespace

TEST_CASE("VRS mask passes stay in bounds without eye tracking") {
    const auto list = GetMaskPasses<ViewCount>(false);
    CheckAllIndicesInBounds(list);
}

TEST_CASE("VRS mask passes stay in bounds with eye tracking") {
    const auto list = GetMaskPasses<ViewCount>(true);
    CheckAllIndicesInBounds(list);
}

TEST_CASE("VRS mask passes without eye tracking: one pass per mask, combined mask uses combined parameters") {
    const auto list = GetMaskPasses<ViewCount>(false);
    CHECK_EQ(list.count, size_t(3));
    CHECK_EQ(list.passes[0].target, size_t(0));
    CHECK_EQ(list.passes[0].eye, size_t(0));
    CHECK_EQ(list.passes[1].target, size_t(1));
    CHECK_EQ(list.passes[1].eye, size_t(1));
    CHECK_EQ(list.passes[2].target, size_t(2));
    CHECK_EQ(list.passes[2].eye, size_t(2));
}

TEST_CASE("VRS mask passes with eye tracking: combined mask gets both eyes") {
    const auto list = GetMaskPasses<ViewCount>(true);
    CHECK_EQ(list.count, size_t(4));
    CHECK_EQ(list.passes[0].target, size_t(0));
    CHECK_EQ(list.passes[0].eye, size_t(0));
    CHECK_EQ(list.passes[1].target, size_t(1));
    CHECK_EQ(list.passes[1].eye, size_t(1));
    CHECK_EQ(list.passes[2].target, size_t(2));
    CHECK_EQ(list.passes[2].eye, size_t(0));
    CHECK_EQ(list.passes[3].target, size_t(2));
    CHECK_EQ(list.passes[3].eye, size_t(1));
}

TEST_CASE("VRS mask passes: every mask is written at least once") {
    for (const bool eyeTracking : {false, true}) {
        bool written[ViewCount + 1] = {};
        for (const auto& pass : GetMaskPasses<ViewCount>(eyeTracking)) {
            written[pass.target] = true;
        }
        for (size_t i = 0; i <= ViewCount; i++) {
            CHECK(written[i]);
        }
    }
}

TEST_CASE("VRS mask passes: pass count fits the constant buffers (cbShading[ViewCount * 2 + 2])") {
    CHECK(GetMaskPasses<ViewCount>(false).count <= ViewCount * 2 + 2);
    CHECK(GetMaskPasses<ViewCount>(true).count <= ViewCount * 2 + 2);
}

// Compile-time check that the planning is usable in constant expressions.
static_assert(GetMaskPasses<2>(true).count == 4);
static_assert(GetMaskPasses<2>(false).count == 3);
