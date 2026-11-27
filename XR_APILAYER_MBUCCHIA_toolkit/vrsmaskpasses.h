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

// Pure (no graphics API) helpers for the VRS mask generation, kept separate so they can be unit tested.

#include <array>
#include <cstddef>

namespace toolkit::graphics::vrs {

    // One compute dispatch drawing the foveation rings into a shading rate mask.
    struct MaskPass {
        size_t target; // Index of the mask texture: 0..ViewCount-1 = per-eye masks, ViewCount = combined mask.
        size_t eye;    // Index into the per-eye shading parameters (gaze, rates): 0..ViewCount.
    };

    template <size_t ViewCount>
    struct MaskPassList {
        std::array<MaskPass, ViewCount * 2> passes{};
        size_t count{0};

        const MaskPass* begin() const {
            return passes.data();
        }
        const MaskPass* end() const {
            return passes.data() + count;
        }
    };

    // Returns the passes needed to fill the ViewCount + 1 masks.
    // - Each per-eye mask gets the rings of its own eye.
    // - The combined mask (used when the app renders both eyes into one target) gets:
    //   - with eye tracking: the rings of every eye (each eye has its own gaze point);
    //   - without eye tracking: the rings of the "combined" parameter set (index ViewCount).
    // Every returned `eye` is <= ViewCount, so it is a valid index into arrays of size ViewCount + 1.
    template <size_t ViewCount>
    constexpr MaskPassList<ViewCount> GetMaskPasses(bool usingEyeTracking) {
        MaskPassList<ViewCount> list;
        for (size_t eye = 0; eye < ViewCount; eye++) {
            list.passes[list.count++] = {eye, eye};
        }
        if (usingEyeTracking) {
            for (size_t eye = 0; eye < ViewCount; eye++) {
                list.passes[list.count++] = {ViewCount, eye};
            }
        } else {
            list.passes[list.count++] = {ViewCount, ViewCount};
        }
        return list;
    }

} // namespace toolkit::graphics::vrs
