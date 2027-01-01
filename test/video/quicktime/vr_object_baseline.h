/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef TEST_VIDEO_QUICKTIME_VR_OBJECT_BASELINE_H
#define TEST_VIDEO_QUICKTIME_VR_OBJECT_BASELINE_H

// The numbers that the original engine gave for three objects of the real samples at the three
// releases: the limits and constraints of the view, and the angles that it read back after the
// views 45/5/35, -/-3/- and 300/2/25 (pan, tilt, field of view in degrees; '-' leaves it).

namespace QuickTimeVrObjectTest {

/**
 * One run of the original engine on a movie: what it answered for the limits,
 * the constraints and three set views.
 */
struct BaselineRow {
	const char *name;
	int release;           // 3, 4 or 5 for 3.0, 4.1.2 and 5.02.
	float limits[6];       // Pan, tilt and field of view: minimum and maximum, in degrees as a host reads them.
	float constraints[6];
	int errors[9];         // The answers of the three views: pan, tilt and field of view for each.
	float readBack[9];     // What the three views read back after them.
	float first[3];        // The view of the first picture.
};

static const BaselineRow kBaseline[] = {
	{"skull", 3,
		{0.0f, 360.0f, -79.9999847f, 79.9999847f, 7.99998474f, 63.9999847f},
		{0.0f, 360.0f, -79.9999847f, 79.9999847f, 7.99998474f, 63.9999847f},
		{0, 0, 0, 0, 0, 0, 0, 0, 0},
		{45.0f, 4.99998474f, 34.9999847f, 45.0f, -3.0f, 34.9999847f,
		 300.0f, 1.99998474f, 25.0f},
		{9.15527344e-05f, 8.88877869f, 63.9999847f}},
	{"skull", 4,
		{0.0f, 360.0f, -79.9999847f, 79.9999847f, 7.99998474f, 63.9999847f},
		{0.0f, 360.0f, -79.9999847f, 79.9999847f, 7.99998474f, 63.9999847f},
		{0, 0, 0, 0, 0, 0, 0, 0, 0},
		{45.0f, 4.99998474f, 34.9999847f, 45.0f, -3.0f, 34.9999847f,
		 300.0f, 1.99998474f, 25.0f},
		{9.15527344e-05f, 8.88877869f, 63.9999847f}},
	{"skull", 5,
		{0.0f, 360.0f, -79.9999847f, 79.9999847f, 7.99998474f, 63.9999847f},
		{0.0f, 360.0f, -79.9999847f, 79.9999847f, 7.99998474f, 63.9999847f},
		{0, 0, 0, 0, 0, 0, 0, 0, 0},
		{45.0f, 4.99998474f, 34.9999847f, 45.0f, -3.0f, 34.9999847f,
		 300.0f, 1.99998474f, 25.0f},
		{9.15527344e-05f, 8.88877869f, 63.9999847f}},
	{"chapel", 3,
		{0.0f, 360.0f, 0.0f, 90.0f, 22.5f, 360.0f},
		{0.0f, 360.0f, 0.0f, 90.0f, 22.5f, 360.0f},
		{0, 0, 0, 0, -30541, 0, 0, 0, 0},
		{45.0f, 4.99998474f, 34.9999847f, 45.0f, 0.0f, 34.9999847f,
		 300.0f, 1.99998474f, 25.0f},
		{168.000092f, 53.9998932f, 360.0f}},
	{"chapel", 4,
		{0.0f, 360.0f, 0.0f, 90.0f, 22.5f, 360.0f},
		{0.0f, 360.0f, 0.0f, 90.0f, 22.5f, 360.0f},
		{0, 0, 0, 0, -30541, 0, 0, 0, 0},
		{45.0f, 4.99998474f, 34.9999847f, 45.0f, 0.0f, 34.9999847f,
		 300.0f, 1.99998474f, 25.0f},
		{168.000092f, 53.9998932f, 360.0f}},
	{"chapel", 5,
		{0.0f, 360.0f, 0.0f, 90.0f, 22.5f, 360.0f},
		{0.0f, 360.0f, 0.0f, 90.0f, 22.5f, 360.0f},
		{0, 0, 0, 0, -30541, 0, 0, 0, 0},
		{45.0f, 4.99998474f, 34.9999847f, 45.0f, 0.0f, 34.9999847f,
		 300.0f, 1.99998474f, 25.0f},
		{168.000092f, 53.9998932f, 360.0f}},
	{"The_Cube", 3,
		{0.0f, 360.0f, -360.0f, 0.0f, 7.99998474f, 63.9999847f},
		{0.0f, 360.0f, -360.0f, 0.0f, 7.99998474f, 63.9999847f},
		{0, 0, 0, 0, 0, 0, 0, 0, 0},
		{45.0f, -355.0f, 34.9999847f, 45.0f, -3.0f, 34.9999847f,
		 300.0f, -358.0f, 25.0f},
		{337.500122f, -22.5000916f, 63.9999847f}},
	{"The_Cube", 4,
		{0.0f, 360.0f, -360.0f, 0.0f, 7.99998474f, 63.9999847f},
		{0.0f, 360.0f, -360.0f, 0.0f, 7.99998474f, 63.9999847f},
		{0, 0, 0, 0, 0, 0, 0, 0, 0},
		{45.0f, -355.0f, 34.9999847f, 45.0f, -3.0f, 34.9999847f,
		 300.0f, -358.0f, 25.0f},
		{337.500122f, -22.5000916f, 63.9999847f}},
	{"The_Cube", 5,
		{0.0f, 360.0f, -360.0f, 0.0f, 7.99998474f, 63.9999847f},
		{0.0f, 360.0f, -360.0f, 0.0f, 7.99998474f, 63.9999847f},
		{0, 0, 0, 0, 0, 0, 0, 0, 0},
		{45.0f, -355.0f, 34.9999847f, 45.0f, -3.0f, 34.9999847f,
		 300.0f, -358.0f, 25.0f},
		{337.500122f, -22.5000916f, 63.9999847f}}
};

} // End of namespace QuickTimeVrObjectTest

#endif
