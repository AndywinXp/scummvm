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

#ifndef GK3_GRAPHICS_SOFT_POLYGON_H
#define GK3_GRAPHICS_SOFT_POLYGON_H

#include "common/scummsys.h"

namespace Gk3 {

struct GSceneSWSurfaceRecord;

struct SoftPolygon {
	SoftPolygon() : sortKey(0), firstSpanEdge(0), nextStarting(0), prevActive(nullptr), nextActive(nullptr), leftX(0), leftDx(0), rightX(0), rightDx(0),
		nextCovering(nullptr), nextEnding(0), leftEdge(0), surfaceRecord(nullptr), nextInSurface(nullptr), firstVertex(0), vertexCount(0) {
	}

	uint32 sortKey;
	int32 firstSpanEdge;
	int32 nextStarting;
	SoftPolygon *prevActive;
	SoftPolygon *nextActive;
	int32 leftX;
	int32 leftDx;
	int32 rightX;
	int32 rightDx;
	SoftPolygon *nextCovering;
	int32 nextEnding;
	int32 leftEdge;
	GSceneSWSurfaceRecord *surfaceRecord;
	SoftPolygon *nextInSurface;
	int32 firstVertex;
	int32 vertexCount;
};

struct SoftEdge {
	SoftEdge() : next(0), polygon(0), topVertex(0), bottomVertex(0), xOrFirstSpan(0), dx(0) {
	}

	int32 next;
	int32 polygon;
	int32 topVertex;
	int32 bottomVertex;
	int32 xOrFirstSpan;
	int32 dx;
};

struct SoftSpan {
	SoftSpan() : x(0), y(0), length(0), next(0) {
	}

	int32 x;
	int32 y;
	int32 length;
	int32 next;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_SOFT_POLYGON_H
