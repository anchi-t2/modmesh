/*
 * Copyright (c) 2026, An-Chi Liu <phy.tiger@gmail.com>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * - Redistributions of source code must retain the above copyright notice,
 *   this list of conditions and the following disclaimer.
 * - Redistributions in binary form must reproduce the above copyright notice,
 *   this list of conditions and the following disclaimer in the documentation
 *   and/or other materials provided with the distribution.
 * - Neither the name of the copyright holder nor the names of its contributors
 *   may be used to endorse or promote products derived from this software
 *   without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include <modmesh/pilot/ViewTransform2d.hpp>

namespace
{

constexpr double EPS = 1e-9;

TEST(ViewTransform2dTest, identityRoundTrip)
{
    modmesh::ViewTransform2dFp64 v;
    double sx = 0.0;
    double sy = 0.0;
    v.screen_from_world(3.5, -2.25, sx, sy);
    // identity (zoom=1, pan=0) flips Y because of the +Y-up convention.
    EXPECT_DOUBLE_EQ(sx, 3.5);
    EXPECT_DOUBLE_EQ(sy, 2.25);

    double wx = 0.0;
    double wy = 0.0;
    v.world_from_screen(sx, sy, wx, wy);
    EXPECT_DOUBLE_EQ(wx, 3.5);
    EXPECT_DOUBLE_EQ(wy, -2.25);
}

TEST(ViewTransform2dTest, panTranslatesScreen)
{
    modmesh::ViewTransform2dFp64 v;
    v.pan(100.0, 50.0);
    double sx = 0.0;
    double sy = 0.0;
    v.screen_from_world(0.0, 0.0, sx, sy);
    EXPECT_DOUBLE_EQ(sx, 100.0);
    EXPECT_DOUBLE_EQ(sy, 50.0);
}

TEST(ViewTransform2dTest, zoomScalesAroundOrigin)
{
    modmesh::ViewTransform2dFp64 v;
    v.zoom_at(2.0, 0.0, 0.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 2.0);

    double sx = 0.0;
    double sy = 0.0;
    v.screen_from_world(1.0, 1.0, sx, sy);
    EXPECT_DOUBLE_EQ(sx, 2.0);
    EXPECT_DOUBLE_EQ(sy, -2.0);
}

TEST(ViewTransform2dTest, zoomKeepsCursorWorldCoordinateFixed)
{
    modmesh::ViewTransform2dFp64 v;
    v.pan(120.0, 80.0);
    v.zoom_at(1.5, 200.0, 175.0);

    // The world coordinate that was under the cursor before the zoom should
    // still be under the cursor after the zoom.
    double anchor_world_x_before = 0.0;
    double anchor_world_y_before = 0.0;
    {
        modmesh::ViewTransform2dFp64 prior;
        prior.pan(120.0, 80.0);
        prior.world_from_screen(200.0, 175.0, anchor_world_x_before, anchor_world_y_before);
    }
    double anchor_world_x_after = 0.0;
    double anchor_world_y_after = 0.0;
    v.world_from_screen(200.0, 175.0, anchor_world_x_after, anchor_world_y_after);

    EXPECT_NEAR(anchor_world_x_before, anchor_world_x_after, EPS);
    EXPECT_NEAR(anchor_world_y_before, anchor_world_y_after, EPS);
}

TEST(ViewTransform2dTest, repeatedZoomCompounds)
{
    modmesh::ViewTransform2dFp64 v;
    v.zoom_at(2.0, 100.0, 100.0);
    v.zoom_at(2.0, 100.0, 100.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 4.0);

    // The cursor world coordinate (which is (100, -100) at zoom=1, pan=0
    // because the +Y flip turns screen y=100 into world y=-100) must
    // continue to map to (100, 100) on screen.
    double sx = 0.0;
    double sy = 0.0;
    v.screen_from_world(100.0, -100.0, sx, sy);
    EXPECT_NEAR(sx, 100.0, EPS);
    EXPECT_NEAR(sy, 100.0, EPS);
}

TEST(ViewTransform2dTest, zoomAtRejectsNonPositive)
{
    modmesh::ViewTransform2dFp64 v;
    v.set_zoom(3.0);
    v.zoom_at(0.0, 10.0, 10.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 3.0);
    v.zoom_at(-1.0, 10.0, 10.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 3.0);
}

TEST(ViewTransform2dTest, resetReturnsToIdentity)
{
    modmesh::ViewTransform2dFp64 v;
    v.pan(50.0, 70.0);
    v.zoom_at(3.0, 0.0, 0.0);
    v.reset();
    EXPECT_DOUBLE_EQ(v.pan_x(), 0.0);
    EXPECT_DOUBLE_EQ(v.pan_y(), 0.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 1.0);
}

TEST(ViewTransform2dTest, zoomAtRejectsNonFinite)
{
    modmesh::ViewTransform2dFp64 v;
    v.set_zoom(2.0);
    v.zoom_at(std::numeric_limits<double>::infinity(), 5.0, 5.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 2.0);
    v.zoom_at(std::numeric_limits<double>::quiet_NaN(), 5.0, 5.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 2.0);
}

TEST(ViewTransform2dTest, zoomAtClampedHonorsBounds)
{
    modmesh::ViewTransform2dFp64 v;
    v.set_zoom(10.0);
    v.zoom_at_clamped(5.0, 0.0, 0.0, /*min_zoom*/ 0.1, /*max_zoom*/ 20.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 20.0);
}

TEST(ViewTransform2dTest, zoomAtClampedNoOpAtMaxLeavesPanUntouched)
{
    modmesh::ViewTransform2dFp64 v;
    v.pan(50.0, 70.0);
    v.set_zoom(100.0);
    double const pan_x_before = v.pan_x();
    double const pan_y_before = v.pan_y();
    // Already at max; another zoom-in must not move pan or zoom.
    v.zoom_at_clamped(2.0, 200.0, 175.0, /*min_zoom*/ 0.01, /*max_zoom*/ 100.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 100.0);
    EXPECT_DOUBLE_EQ(v.pan_x(), pan_x_before);
    EXPECT_DOUBLE_EQ(v.pan_y(), pan_y_before);
}

TEST(ViewTransform2dTest, zoomAtClampedNoOpAtMinLeavesPanUntouched)
{
    modmesh::ViewTransform2dFp64 v;
    v.pan(50.0, 70.0);
    v.set_zoom(0.01);
    double const pan_x_before = v.pan_x();
    double const pan_y_before = v.pan_y();
    v.zoom_at_clamped(0.5, 200.0, 175.0, /*min_zoom*/ 0.01, /*max_zoom*/ 100.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 0.01);
    EXPECT_DOUBLE_EQ(v.pan_x(), pan_x_before);
    EXPECT_DOUBLE_EQ(v.pan_y(), pan_y_before);
}

TEST(ViewTransform2dTest, zoomAtClampedAnchorsAtClampedBoundary)
{
    // Step from near-max into the clamp; the cursor world coordinate must
    // stay pinned even though the zoom request was truncated.
    modmesh::ViewTransform2dFp64 v;
    v.pan(120.0, 80.0);
    v.set_zoom(50.0);
    double anchor_x = 200.0;
    double anchor_y = 175.0;
    double world_x_before = 0.0;
    double world_y_before = 0.0;
    v.world_from_screen(anchor_x, anchor_y, world_x_before, world_y_before);
    v.zoom_at_clamped(1000.0, anchor_x, anchor_y, /*min_zoom*/ 0.01, /*max_zoom*/ 100.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 100.0);
    double world_x_after = 0.0;
    double world_y_after = 0.0;
    v.world_from_screen(anchor_x, anchor_y, world_x_after, world_y_after);
    EXPECT_NEAR(world_x_before, world_x_after, EPS);
    EXPECT_NEAR(world_y_before, world_y_after, EPS);
}

TEST(ViewTransform2dTest, zoomAtClampedRejectsNonFiniteOrBadBounds)
{
    modmesh::ViewTransform2dFp64 v;
    v.set_zoom(2.0);
    v.zoom_at_clamped(std::numeric_limits<double>::infinity(), 0.0, 0.0, 0.1, 10.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 2.0);
    v.zoom_at_clamped(2.0, 0.0, 0.0, std::numeric_limits<double>::quiet_NaN(), 10.0);
    EXPECT_DOUBLE_EQ(v.zoom(), 2.0);
    v.zoom_at_clamped(2.0, 0.0, 0.0, 5.0, 1.0); // max < min
    EXPECT_DOUBLE_EQ(v.zoom(), 2.0);
    v.zoom_at_clamped(2.0, 0.0, 0.0, 0.0, 10.0); // min not > 0
    EXPECT_DOUBLE_EQ(v.zoom(), 2.0);
}

} // unnamed namespace

// vim: set ff=unix fenc=utf8 et sw=4 ts=4 sts=4:
