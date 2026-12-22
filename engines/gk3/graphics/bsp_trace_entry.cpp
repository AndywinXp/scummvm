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

#include "gk3/graphics/bsp_trace_entry.h"

namespace Gk3 {

BspTraceEntry::BspTraceEntry() : kind(0), node(0), start(Vec3::zero), end(Vec3::zero), side(0) {
}

BspTraceEntry::BspTraceEntry(int nodeIndex, const Vec3 *segmentStart, const Vec3 *segmentEnd) : kind(1), node(nodeIndex), start(*segmentStart), end(*segmentEnd), side(0) {
}

BspTraceEntry::BspTraceEntry(int nodeIndex, const Vec3 *hitPoint, int planeSide) : kind(0), node(nodeIndex), start(*hitPoint), end(Vec3::zero), side(planeSide) {
}

} // End of namespace Gk3
