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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/soft_polygon.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const float kFixedPointScale = 65536.0f;
static const float kRoundingBias = 0.5f;

void Gk3Engine::reserveScanBuffers(int32 maxSpans, int32 maxEdges, int32 maxVertices, int32 maxPolygons) {
	SoftScanState *scan = &g_engine->getRasterState()->scan;
	int32 height = g_engine->getScreenHeight();

	if (!scan->edgeBuckets)
		scan->edgeBuckets = new int32[height]();

	if (!scan->polygonStartBuckets)
		scan->polygonStartBuckets = new int32[height]();

	if (!scan->polygonEndBuckets)
		scan->polygonEndBuckets = new int32[height]();

	if (maxVertices > 0)
		scan->vertices.reserve((uint32)maxVertices);

	if (maxPolygons > 0)
		scan->polygons.reserve((uint32)maxPolygons);

	if (maxEdges > 0)
		scan->edges.reserve((uint32)maxEdges);

	if (maxSpans > 0)
		scan->spans.reserve((uint32)maxSpans);
}

void Gk3Engine::resizeScanBuffers(int32 maxSpans, int32 maxEdges, int32 maxVertices, int32 maxPolygons) {
	SoftScanState *scan = &g_engine->getRasterState()->scan;

	scan->vertices.clear();

	if (maxVertices > 0)
		scan->vertices.reserve((uint32)maxVertices);

	scan->polygons.clear();

	if (maxPolygons > 0)
		scan->polygons.reserve((uint32)maxPolygons);

	scan->edges.clear();

	if (maxEdges > 0)
		scan->edges.reserve((uint32)maxEdges);

	scan->spans.clear();

	if (maxSpans > 0)
		scan->spans.reserve((uint32)maxSpans);
}

void Gk3Engine::freeScanBuffers() {
	SoftScanState *scan = &g_engine->getRasterState()->scan;

	delete[] scan->edgeBuckets;
	delete[] scan->polygonStartBuckets;
	delete[] scan->polygonEndBuckets;
	scan->edgeBuckets = nullptr;
	scan->polygonStartBuckets = nullptr;
	scan->polygonEndBuckets = nullptr;
	scan->vertices.clear();
	scan->polygons.clear();
	scan->edges.clear();
	scan->spans.clear();
}

void Gk3Engine::beginScanFrame() {
	SoftScanState *scan = &g_engine->getRasterState()->scan;
	int32 height = g_engine->getScreenHeight();

	if (!scan->edgeBuckets || !scan->polygonStartBuckets || !scan->polygonEndBuckets) {
		warning("Gk3Engine::beginScanFrame(): the scan buffers are not reserved");
		return;
	}

	for (int32 i = 0; i < height; i++) {
		scan->edgeBuckets[i] = -1;
		scan->polygonStartBuckets[i] = -1;
		scan->polygonEndBuckets[i] = -1;
	}

	if (scan->vertices.size() != 0 && scan->maxVertices < scan->vertices.size())
		scan->maxVertices = scan->vertices.size();

	if (scan->polygons.size() != 0 && scan->maxPolygons < scan->polygons.size())
		scan->maxPolygons = scan->polygons.size();

	if (scan->edges.size() != 0 && scan->maxEdges < scan->edges.size())
		scan->maxEdges = scan->edges.size();

	if (scan->spans.size() != 0 && scan->maxSpans < scan->spans.size())
		scan->maxSpans = scan->spans.size();

	scan->vertices.resize(0);
	scan->polygons.resize(0);
	scan->edges.resize(0);
	scan->spans.resize(0);
	scan->vertexCount = 0;
	scan->polygonCount = 0;
}

void Gk3Engine::resolveVisibleSpans() {
	SoftRasterState *raster = g_engine->getRasterState();
	SoftScanState *scan = &raster->scan;
	SoftPolygon *sentinel = &scan->activeSentinel;

	if (!scan->edgeBuckets || !scan->polygonStartBuckets || !scan->polygonEndBuckets) {
		warning("Gk3Engine::resolveVisibleSpans(): the scan buffers are not reserved");
		return;
	}

	*sentinel = SoftPolygon();
	sentinel->leftX = (int32)((uint32)raster->viewportLeft << 16);
	sentinel->rightX = (int32)((uint32)raster->viewportRight << 16);
	sentinel->nextActive = sentinel;
	sentinel->prevActive = sentinel;
	sentinel->sortKey = 0xFFFFFFFF;
	scan->y = raster->viewportTop;

	int32 bottom = raster->viewportBottom;

	activateEdgesAtScanline();

	while (true) {
		SoftPolygon *nextActive = sentinel->nextActive;
		int32 startIndex = scan->polygonStartBuckets[scan->y];
		while (startIndex >= 0) {
			SoftPolygon *starting = &scan->polygons[startIndex];
			while (starting->leftX < nextActive->leftX) {
				if (nextActive == sentinel) {
					warning("Gk3Engine::resolveVisibleSpans(): polygon starts left of the viewport");
					break;
				}

				nextActive = nextActive->nextActive;
			}

			starting->nextActive = nextActive;
			starting->prevActive = nextActive->prevActive;
			starting->prevActive->nextActive = starting;
			starting->nextActive->prevActive = starting;
			nextActive = starting->nextActive;
			startIndex = starting->nextStarting;
		}

		SoftPolygon *pending = sentinel->prevActive;
		SoftPolygon *covering = sentinel;
		int32 xStart = (int32)((uint32)raster->viewportLeft << 16);

		sentinel->nextCovering = nullptr;

		while (true) {
			while (covering && covering->rightX <= xStart)
				covering = covering->nextCovering;

			if (!covering) {
				if (pending == sentinel)
					break;

				covering = pending;
				covering->nextCovering = nullptr;
				pending = pending->prevActive;
			}

			SoftPolygon *current = covering;
			int32 limit = current->rightX;
			bool restart = false;

			while (pending != sentinel) {
				int32 pendingLeft = pending->leftX;
				if (pendingLeft >= limit)
					break;

				int32 pendingRight = pending->rightX;
				if (pendingRight < pendingLeft) {
					pending = pending->prevActive;
					continue;
				}

				if (pending->sortKey < current->sortKey) {
					if (pending->leftX > xStart) {
						emitSpan(current, xStart, pending->leftX);
						xStart = pending->leftX;
					}

					pending->nextCovering = covering;
					covering = pending;
					pending = pending->prevActive;
					restart = true;
					break;
				}

				if (pendingRight >= limit) {
					SoftPolygon *following = current->nextCovering;
					SoftPolygon *previous = current;

					while (following) {
						if (following->sortKey >= pending->sortKey)
							break;

						previous = following;
						following = following->nextCovering;
					}

					pending->nextCovering = following;
					previous->nextCovering = pending;
				}

				pending = pending->prevActive;
			}

			if (restart)
				continue;

			emitSpan(current, xStart, limit);
			xStart = limit;
			covering = covering->nextCovering;
		}

		int32 endIndex = scan->polygonEndBuckets[scan->y];
		while (endIndex >= 0) {
			SoftPolygon *ending = &scan->polygons[endIndex];

			ending->nextActive->prevActive = ending->prevActive;
			ending->prevActive->nextActive = ending->nextActive;
			endIndex = ending->nextEnding;
		}

		scan->y++;
		if (scan->y >= bottom)
			break;

		for (SoftPolygon *active = sentinel->prevActive; active != sentinel; active = active->prevActive) {
			active->leftX += active->leftDx;
			active->rightX += active->rightDx;
		}

		activateEdgesAtScanline();

		int32 rightLimit = (int32)((uint32)raster->viewportRight << 16);
		SoftPolygon *sorting = sentinel->prevActive;
		while (sorting != sentinel) {
			SoftPolygon *before = sorting->prevActive;

			// the clamp compares the 16.16 position with the unshifted viewport edge
			if (sorting->leftX < raster->viewportLeft)
				sorting->leftX = raster->viewportLeft;
			else if (sorting->leftX > rightLimit)
				sorting->leftX = rightLimit;

			if (sorting->rightX < raster->viewportLeft)
				sorting->rightX = raster->viewportLeft;
			else if (sorting->rightX > rightLimit)
				sorting->rightX = rightLimit;

			while (sorting->leftX < sorting->nextActive->leftX) {
				SoftPolygon *following = sorting->nextActive;
				if (following == sentinel)
					break;

				following->prevActive = sorting->prevActive;
				sorting->prevActive->nextActive = sorting->nextActive;

				SoftPolygon *afterFollowing = following->nextActive;

				sorting->prevActive = following;
				sorting->nextActive = afterFollowing;
				afterFollowing->prevActive = sorting;
				sorting->prevActive->nextActive = sorting;
			}

			sorting = before;
		}
	}
}

void Gk3Engine::activateEdgesAtScanline() {
	SoftScanState *scan = &g_engine->getRasterState()->scan;
	int32 next = scan->edgeBuckets[scan->y];
	while (next >= 0) {
		SoftEdge *edge = &scan->edges[next];
		SoftPolygon *polygon = &scan->polygons[edge->polygon];

		if (edge->xOrFirstSpan >= 0) {
			polygon->rightDx = edge->dx;
			polygon->rightX = edge->xOrFirstSpan;
		} else {
			polygon->leftDx = edge->dx;
			polygon->leftX = -edge->xOrFirstSpan;
			polygon->leftEdge = next;
		}

		edge->xOrFirstSpan = -1;
		next = edge->next;
	}
}

GVertex *Gk3Engine::allocScanVertices(int32 count) {
	SoftScanState *scan = &g_engine->getRasterState()->scan;
	uint32 needed = scan->vertexCount + count;
	while (scan->vertices.size() < needed)
		scan->vertices.push_back(GVertex());

	if (needed < scan->vertices.size())
		scan->vertices.resize(needed);

	return scan->vertices.begin() + scan->vertexCount;
}

void Gk3Engine::addScanPolygon(int32 vertexCount, GSceneSWSurfaceRecord *record, uint32 sortKey) {
	SoftScanState *scan = &g_engine->getRasterState()->scan;
	int32 height = g_engine->getScreenHeight();

	if (!scan->edgeBuckets || !scan->polygonStartBuckets || !scan->polygonEndBuckets) {
		warning("Gk3Engine::addScanPolygon(): the scan buffers are not reserved");
		return;
	}

	const GVertex *base = scan->vertices.begin() + scan->vertexCount;

	for (int32 i = 0; i < vertexCount; i++) {
		int32 row = floatToInt32(base[i].y + kRoundingBias);
		if (row < 0 || row > height) {
			warning("Gk3Engine::addScanPolygon(): polygon vertex outside the scan buckets");
			return;
		}
	}

	int32 leftXEntry = 0;
	int32 minRow = 0x7FFFFFFF;
	int32 maxRow = -2147483647;
	int32 edgeCountBefore = (int32)scan->edges.size();
	uint32 polygonsNeeded = scan->polygonCount + 1;
	while (scan->polygons.size() < polygonsNeeded)
		scan->polygons.push_back(SoftPolygon());

	if (polygonsNeeded < scan->polygons.size())
		scan->polygons.resize(polygonsNeeded);

	int32 polygonIndex = scan->polygonCount;
	SoftPolygon *polygon = &scan->polygons[polygonIndex];

	for (int32 i = 0; i < vertexCount; i++) {
		int32 next = i + 1;

		if (next == vertexCount)
			next = 0;

		const GVertex *first = &base[i];
		const GVertex *second = &base[next];
		int32 firstRow = floatToInt32(first->y + kRoundingBias);
		int32 secondRow = floatToInt32(second->y + kRoundingBias);
		if (firstRow == secondRow)
			continue;

		int32 edgeIndex = (int32)scan->edges.size();

		scan->edges.push_back(SoftEdge());

		SoftEdge *edge = &scan->edges[edgeIndex];
		int32 bucketRow;

		if (secondRow >= firstRow) {
			edge->topVertex = scan->vertexCount + i;
			edge->bottomVertex = scan->vertexCount + next;

			float slope = (second->x - first->x) / (second->y - first->y);
			float startX = (((float)firstRow + kRoundingBias - first->y) * slope + first->x) * kFixedPointScale;
			int32 startFixed = floatToInt32(startX);
			if (startFixed < 1)
				startFixed = 1;

			edge->xOrFirstSpan = startFixed;
			edge->dx = floatToInt32(slope * kFixedPointScale);
			bucketRow = firstRow;
		} else {
			edge->topVertex = scan->vertexCount + next;
			edge->bottomVertex = scan->vertexCount + i;

			float slope = (first->x - second->x) / (first->y - second->y);
			float startX = (((float)secondRow + kRoundingBias - second->y) * slope + second->x) * kFixedPointScale;
			int32 startFixed = floatToInt32(startX);
			if (startFixed < 1)
				startFixed = 1;

			edge->xOrFirstSpan = -startFixed;
			edge->dx = floatToInt32(slope * kFixedPointScale);

			if (secondRow < minRow) {
				minRow = secondRow;
				leftXEntry = startFixed;
			}

			if (firstRow > maxRow)
				maxRow = firstRow;

			bucketRow = secondRow;
		}

		edge->polygon = polygonIndex;
		edge->next = scan->edgeBuckets[bucketRow];
		scan->edgeBuckets[bucketRow] = edgeIndex;
	}

	if (edgeCountBefore == (int32)scan->edges.size())
		return;

	*polygon = SoftPolygon();
	polygon->leftX = leftXEntry;
	polygon->firstVertex = scan->vertexCount;
	polygon->vertexCount = vertexCount;
	polygon->sortKey = sortKey;
	polygon->firstSpanEdge = -1;
	polygon->surfaceRecord = record;

	int32 following = scan->polygonStartBuckets[minRow];
	int32 previous = -1;

	while (following >= 0) {
		SoftPolygon *other = &scan->polygons[following];

		if (leftXEntry > other->leftX)
			break;

		previous = following;
		following = other->nextStarting;
	}

	if (previous < 0)
		scan->polygonStartBuckets[minRow] = polygonIndex;
	else
		scan->polygons[previous].nextStarting = polygonIndex;

	polygon->nextStarting = following;
	polygon->nextEnding = scan->polygonEndBuckets[maxRow - 1];
	scan->polygonEndBuckets[maxRow - 1] = polygonIndex;
	scan->polygonCount++;
	scan->vertexCount += vertexCount;
}

void Gk3Engine::emitSpan(SoftPolygon *polygon, int32 xStart, int32 xEnd) {
	SoftRasterState *raster = g_engine->getRasterState();
	SoftScanState *scan = &raster->scan;
	int32 end = (xEnd + 0x7FFF) >> 16;
	int32 start = (xStart + 0x7FFF) >> 16;
	int32 length = end - start;
	if (length < 1 || start < raster->viewportLeft || start > raster->viewportRight || end < raster->viewportLeft || end > raster->viewportRight)
		return;

	if (!polygon->surfaceRecord) {
		uint32 index = ((uint32)raster->softRowOffsets[scan->y] >> 1) + start;

		fillWords16(&raster->softDepthBufferBits[index], 0xFFFFFFFF, length);
		fillWords16(&raster->softBackBufferBits[index], 0, length);
		return;
	}

	SoftEdge *edge = &scan->edges[polygon->leftEdge];
	int32 spanIndex = (int32)scan->spans.size();

	scan->spans.push_back(SoftSpan());

	SoftSpan *span = &scan->spans[spanIndex];

	span->x = start;
	span->y = scan->y;
	span->length = length;
	span->next = edge->xOrFirstSpan;
	edge->xOrFirstSpan = spanIndex;

	if (span->next < 0) {
		edge->next = polygon->firstSpanEdge;
		polygon->firstSpanEdge = polygon->leftEdge;

		if (edge->next < 0) {
			polygon->nextInSurface = polygon->surfaceRecord->firstPolygon;
			polygon->surfaceRecord->firstPolygon = polygon;
		}
	}
}

} // End of namespace Gk3
