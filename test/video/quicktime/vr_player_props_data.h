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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_PROPS_DATA_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_PROPS_DATA_H

// What the original answered to a script of interaction property calls on three movies of the
// folder of the movies at three releases: one word for each set call (the error) and for each get
// call (the error, a slash and the value).

namespace QuickTimeVrPlayerPropsData {

static const char *const kScript =
	"clock 1000\n"
	"idle\n"
	"getprop 1\n"
	"getprop 2\n"
	"getprop 3\n"
	"getprop 4\n"
	"getprop 5\n"
	"getprop 6\n"
	"getprop 101\n"
	"getprop 102\n"
	"getprop 103\n"
	"setprop 1 5\n"
	"getprop 1\n"
	"setprop 2 45\n"
	"getprop 2\n"
	"setprop 3 10\n"
	"getprop 3\n"
	"setprop 3 0\n"
	"setprop 3 11\n"
	"setprop 3 1\n"
	"getprop 3\n"
	"setprop 4 10\n"
	"getprop 4\n"
	"setprop 4 0\n"
	"setprop 4 11\n"
	"setprop 4 1\n"
	"getprop 4\n"
	"setprop 4 7\n"
	"getprop 4\n"
	"getprop 3\n"
	"setprop 5 1\n"
	"getprop 5\n"
	"setprop 77 1\n"
	"setprop 0x80000001 0\n"
	"getprop 1\n"
	"setprop 0x80000002 0\n"
	"getprop 2\n"
	"setprop 0x80000003 0\n"
	"getprop 3\n"
	"setprop 0x80000004 0\n"
	"getprop 4\n"
	"setprop 0x80000005 0\n"
	"setprop 0x80000066 0\n"
	"setprop 0x80000067 0\n"
	"setprop 101 1\n"
	"getprop 101\n"
	"setprop 101 0\n"
	"setprop 102 1\n"
	"getprop 102\n"
	"setprop 102 0.001\n"
	"getprop 102\n"
	"setprop 102 2\n"
	"getprop 102\n"
	"setprop 0x80000066 0\n"
	"getprop 102\n"
	"setprop 103 1\n"
	"getprop 103\n"
	"setprop 103 2\n"
	"getprop 103\n"
	"setprop 103 3\n"
	"getprop 103\n"
	"setprop 0x80000067 0\n"
	"getprop 103\n"
	"getprop 0x80000001\n"
	"getprop 0x80000003\n"
	"getprop 0x80000004\n"
	"getprop 0x80000066\n";

// QTVR3: panoramas and an object, a panorama is shown
static const char *const kMixed[3] = {
	"0/2 0/30 0/5 0/5 -30547/0 -30547/0 -30547/0 -30547/0 -30547/0 0 0/5 0 0/45 0 0/10 0 0 0 0/1 0 0/0 0 "
	"0 0 0/0 0 0/0 0/1 0 -30547/0 0 0 0/2 0 0/30 0 0/5 0 0/5 0 0 0 0 -30547/0 0 0 -30547/0 0 -30547/0 0 "
	"-30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0/2 0/5 0/5 -30547/0",
	"0/2 0/30 0/5 0/5 -30547/0 -30547/0 -30547/0 -30547/0 -30547/0 0 0/5 0 0/45 0 0/10 0 0 0 0/1 0 0/10 0 "
	"0 0 0/1 0 0/7 0/1 0 -30547/0 0 0 0/2 0 0/30 0 0/5 0 0/5 0 0 0 0 -30547/0 0 0 -30547/0 0 -30547/0 0 "
	"-30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0/2 0/5 0/5 -30547/0",
	"0/2 0/30 0/5 0/5 -30547/0 -30547/0 -30547/0 -30547/0 -30547/0 0 0/5 0 0/45 0 0/10 0 0 0 0/1 0 0/10 0 "
	"0 0 0/1 0 0/7 0/1 0 -30547/0 0 0 0/2 0 0/30 0 0/5 0 0/5 0 0 0 0 -30547/0 0 0 -30547/0 0 -30547/0 0 "
	"-30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0 -30547/0 0/2 0/5 0/5 -30547/0"
};

// QTVR1: panoramas only
static const char *const kPanoramas[3] = {
	"0/2 0/30 0/5 0/5 -30547/0 -30547/0 -30547/0 -30547/0 -30547/0 0 0/5 0 0/45 0 0/10 -50 -50 0 0/1 0 "
	"0/0 -50 -50 0 0/0 0 0/0 0/1 0 -30547/0 -30547 0 0/2 0 0/30 0 0/5 0 0/5 0 -30547 -30547 -30547 "
	"-30547/0 -30547 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 "
	"-30547 -30547/0 -30547 -30547/0 -30547 -30547/0 0/2 0/5 0/5 -30547/0",
	"0/2 0/30 0/5 0/5 -30547/0 -30547/0 -30547/0 -30547/0 -30547/0 0 0/5 0 0/45 0 0/10 -50 -50 0 0/1 0 "
	"0/10 -50 -50 0 0/1 0 0/7 0/1 0 -30547/0 -30547 0 0/2 0 0/30 0 0/5 0 0/5 0 -30547 -30547 -30547 "
	"-30547/0 -30547 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 "
	"-30547 -30547/0 -30547 -30547/0 -30547 -30547/0 0/2 0/5 0/5 -30547/0",
	"0/2 0/30 0/5 0/5 -30547/0 -30547/0 -30547/0 -30547/0 -30547/0 0 0/5 0 0/45 0 0/10 -50 -50 0 0/1 0 "
	"0/10 -50 -50 0 0/1 0 0/7 0/1 0 -30547/0 -30547 0 0/2 0 0/30 0 0/5 0 0/5 0 -30547 -30547 -30547 "
	"-30547/0 -30547 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 -30547 -30547/0 "
	"-30547 -30547/0 -30547 -30547/0 -30547 -30547/0 0/2 0/5 0/5 -30547/0"
};

// skull: an object only
static const char *const kObjects[3] = {
	"-50/5 -30547/0 -30547/0 0/5 -30547/0 -30547/0 0/0 0/180 0/2 -30547 -50/5 -30547 -30547/0 -30547 "
	"-30547/0 -30547 -30547 -30547 -30547/0 0 0/10 -50 -50 0 0/1 0 0/7 -30547/0 0 -30547/0 -30547 -50 "
	"-50/5 -30547 -30547/0 -30547 -30547/0 -50 0/5 0 -50 -50 0 0/1 0 0 0/57.2957764 -30549 0/0.999984741 "
	"0 0/114.591553 -50 0/180 -50 0/1 -50 0/2 -50 0/2 -50 0/2 -50/5 -30547/0 0/5 0/3.14159274",
	"0/5 -30547/0 -30547/0 0/5 -30547/0 -30547/0 0/0 0/3.14159274 0/2 0 0/5 -30547 -30547/0 -30547 "
	"-30547/0 -30547 -30547 -30547 -30547/0 0 0/10 -50 -50 0 0/1 0 0/7 -30547/0 0 -30547/0 -30547 0 0/5 "
	"-30547 -30547/0 -30547 -30547/0 0 0/5 0 0 0 0 0/1 0 0 0/0.0174532924 -30549 0/0.0174532924 0 "
	"0/0.0349065848 0 0/3.14159274 0 0/1 0 0/2 -50 0/2 0 0/2 0/5 -30547/0 0/5 0/3.14159274",
	"0/5 -30547/0 -30547/0 0/5 -30547/0 -30547/0 0/0 0/180 0/2 0 0/5 -30547 -30547/0 -30547 -30547/0 "
	"-30547 -30547 -30547 -30547/0 0 0/10 -50 -50 0 0/1 0 0/7 -30547/0 0 -30547/0 -30547 0 0/5 -30547 "
	"-30547/0 -30547 -30547/0 0 0/5 0 0 0 0 0/1 0 -30549 0/0.999984741 -30549 0/0.999984741 0 "
	"0/1.99998474 0 0/180 0 0/1 0 0/2 -50 0/2 0 0/2 0/5 -30547/0 0/5 0/3.14159274"
};

// A walk between a panorama and an object of QTVR3 with calls in between: what is kept of a setting
// and what each kind of node does with it.
static const char *const kWalkScript =
	"clock 1000\n"
	"idle\n"
	"setprop 4 8\n"
	"getprop 4\n"
	"node 6\n"
	"idle\n"
	"getprop 4\n"
	"setprop 4 3\n"
	"getprop 4\n"
	"setprop 4 11\n"
	"setprop 3 5\n"
	"getprop 3\n"
	"getprop 101\n"
	"setprop 101 1\n"
	"getprop 101\n"
	"setprop 102 2\n"
	"getprop 102\n"
	"node back\n"
	"idle\n"
	"getprop 4\n"
	"getprop 3\n"
	"getprop 102\n"
	"node 6\n"
	"idle\n"
	"getprop 4\n"
	"getprop 101\n"
	"getprop 102\n";

static const char *const kWalk[3] = {
	"0 0/5 n0 0/5 0 0/3 -50 -30547 -30547/0 0/0 -30547 0/1 -30547 0/114.591553 n0 0/5 0/5 -30547/0 n0 0/5 "
	"0/0 0/180",
	"0 0/8 n0 0/5 0 0/3 -50 -30547 -30547/0 0/0 -30547 0/1 -30547 0/0.0349065848 n0 0/3 0/5 -30547/0 n0 "
	"0/5 0/0 0/3.14159274",
	"0 0/8 n0 0/5 0 0/3 -50 -30547 -30547/0 0/0 -30547 0/1 -30547 0/1.99998474 n0 0/3 0/5 -30547/0 n0 0/5 "
	"0/0 0/180"
};

} // End of namespace QuickTimeVrPlayerPropsData

#endif
