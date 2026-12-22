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

#ifndef GK3_GRAPHICS_SOFT_SCAN_STATE_H
#define GK3_GRAPHICS_SOFT_SCAN_STATE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/soft_polygon.h"

namespace Gk3 {

struct SoftScanState {
	SoftScanState() : edgeBuckets(nullptr), polygonStartBuckets(nullptr), polygonEndBuckets(nullptr), vertexCount(0), polygonCount(0), y(0),
		maxVertices(0), maxPolygons(0), maxEdges(0), maxSpans(0),
		planeDzDx(0.0f), planeDrhwDx(0.0f), planeDvDx(0.0f), planeDuDx(0.0f), spanRhwStep8(0.0f), spanUStep8(0.0f), spanVStep8(0.0f), spanDepthStep(0), spanMaxU(0), spanMaxV(0),
		spanBaseVertex(nullptr), edgeDeltaX(0.0f), edgeDeltaY(0.0f), edgeDeltaU(0.0f), edgeDeltaV(0.0f), edgeDeltaRhw(0.0f), edgeDeltaZ(0.0f) {
	}

	~SoftScanState() {
		delete[] edgeBuckets;
		delete[] polygonStartBuckets;
		delete[] polygonEndBuckets;
	}

	SoftScanState(const SoftScanState &) = delete;
	SoftScanState &operator=(const SoftScanState &) = delete;

	int32 *edgeBuckets;
	int32 *polygonStartBuckets;
	int32 *polygonEndBuckets;
	Common::Array<GVertex> vertices;
	Common::Array<SoftPolygon> polygons;
	Common::Array<SoftEdge> edges;
	Common::Array<SoftSpan> spans;
	int32 vertexCount;
	int32 polygonCount;
	int32 y;
	SoftPolygon activeSentinel;
	uint32 maxVertices;
	uint32 maxPolygons;
	uint32 maxEdges;
	uint32 maxSpans;

	float planeDzDx;
	float planeDrhwDx;
	float planeDvDx;
	float planeDuDx;
	float spanRhwStep8;
	float spanUStep8;
	float spanVStep8;
	int32 spanDepthStep;
	int32 spanMaxU;
	int32 spanMaxV;
	const GVertex *spanBaseVertex;
	float edgeDeltaX;
	float edgeDeltaY;
	float edgeDeltaU;
	float edgeDeltaV;
	float edgeDeltaRhw;
	float edgeDeltaZ;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_SOFT_SCAN_STATE_H
