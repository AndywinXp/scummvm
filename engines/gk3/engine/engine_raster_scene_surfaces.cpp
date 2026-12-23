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
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vector3.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/soft_bake_state.h"
#include "gk3/graphics/soft_light_tables.h"
#include "gk3/graphics/soft_polygon.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const float kFixedPointScale = 65536.0f;
static const float kRoundingBias = 0.5f;
static const float kPixelsPerChunk = 8.0f;

SoftRasterState *Gk3Engine::getRasterState() {
	if (!_rasterState)
		_rasterState = new SoftRasterState();

	return _rasterState;
}

void Gk3Engine::releaseRasterState() {
	delete _rasterState;
	_rasterState = nullptr;
}

void Gk3Engine::setupView() {
	SoftRasterState *raster = getRasterState();
	ModelDrawState *state = getModelDrawState();

	if (raster->sceneDepth)
		return;

	*static_cast<SoftRasterBlock *>(raster) = SoftRasterBlock();

	state->meshLightingMode = 0;
	state->modelLightColor = Vec3::zero;
	state->modelAmbientRange = 0.0f;
	state->meshBaseColor = Vec3::zero;
	state->lightRayDirection = Vec3::zero;
	state->lighting2x = false;
	state->wireframeColor = 0;
	state->lodDistance = 0.0f;
	state->lodLevel = 0.0f;
	state->softMipLevel = 0;
	state->currentTexture = nullptr;

	GCamera *camera = getCamera();
	int32 width;
	int32 height;

	camera->getViewport(&width, &height, nullptr, nullptr, nullptr);
	raster->frustumPlanes = camera->getClipPlanes();
	state->nearClipZ = -raster->frustumPlanes[0].distance;
	raster->farClipZ = raster->frustumPlanes[1].distance;
	raster->viewportRight = _viewportOrigin.x + width;
	raster->viewportLeft = _viewportOrigin.x;
	raster->viewportTop = _viewportOrigin.y;
	raster->viewportBottom = _viewportOrigin.y + height;
	raster->softRowOffsets = _softRowOffsets;
	raster->softViewportWidth = _clipRect.right - _clipRect.left;
	raster->softViewportHeight = _clipRect.bottom - _clipRect.top;
	raster->softRowPitchBytes = raster->softRowOffsets[1];
	raster->softRowPitchPixels = raster->softRowPitchBytes / 2;
	state->viewMatrix = *camera->getTransform();
	raster->curSceneShadeMode = _renderOptions->getSceneShadeMode();
	state->curModelShadeMode = _renderOptions->getModelShadeMode();

	const Vec3 *shadowLight = getShadowLightPosition();
	Vector3 direction;

	direction.x = -shadowLight->x;
	direction.y = -shadowLight->y;
	direction.z = -shadowLight->z;
	direction.normalize();
	raster->negShadowLightPosNormalized.x = direction.x;
	raster->negShadowLightPosNormalized.y = direction.y;
	raster->negShadowLightPosNormalized.z = direction.z;

	if (fabs(raster->negShadowLightPosNormalized.y) < 0.000001f)
		raster->negShadowLightPosNormalized.y = 0.000001f;

	float depthScale = raster->farClipZ * 0.99998999f / (raster->farClipZ - state->nearClipZ);

	raster->viewportHalfWidth = width >> 1;
	raster->viewportHalfHeight = height >> 1;
	raster->projDepthScale = depthScale;
	raster->projDepthBias = -(depthScale * state->nearClipZ);
	raster->projHalfWidth = width >> 1;
	raster->projHalfHeight = height >> 1;
	raster->projCenterX = raster->viewportLeft + raster->projHalfWidth;
	raster->projCenterY = raster->viewportTop + raster->projHalfHeight;

	if (_softwareRenderer) {
		raster->projDepthScale = raster->projDepthScale * 65535.0f;
		raster->projDepthBias = raster->projDepthBias * 65535.0f;
	}
}

void Gk3Engine::unprojectScreenPoint(const Point *screenPoint, Vec3 *outNear, Vec3 *outFar) {
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();
	Matrix4x3 viewToWorld;

	g_engine->setupView();
	viewToWorld.m00 = 2147483600.0f;
	g_engine->getCameraViewToWorld(&viewToWorld);
	outNear->x = (screenPoint->x - raster->viewportHalfWidth - raster->viewportLeft) * state->nearClipZ / raster->viewportHalfWidth;
	outNear->y = (raster->viewportHalfHeight + raster->viewportTop - screenPoint->y) * state->nearClipZ / raster->viewportHalfHeight;
	outNear->z = state->nearClipZ;
	outFar->x = raster->farClipZ * outNear->x / state->nearClipZ;
	outFar->y = raster->farClipZ * outNear->y / state->nearClipZ;
	outFar->z = raster->farClipZ;
	viewToWorld.transformPoints(&outNear->x, &outNear->x, 1, 12);
	viewToWorld.transformPoints(&outFar->x, &outFar->x, 1, 12);
}

int32 Gk3Engine::beginScene() {
	SoftRasterState *raster = getRasterState();
	if (!raster->sceneDepth) {
		setupView();
		raster->statTrianglesDrawn = 0;
		raster->statTrianglesSubmitted = 0;
		raster->statSurfacesBuilt = 0;

		if (_softwareRenderer) {
			initBlendMasks();
			return ++raster->sceneDepth;
		}

		beginSceneHardware();
	}

	return ++raster->sceneDepth;
}

void Gk3Engine::endScene() {
	SoftRasterState *raster = getRasterState();
	if (raster->sceneDepth > 0 && !--raster->sceneDepth) {
		if (_softwareRenderer)
			endSceneSoftware();
		else
			endSceneHardware();
	}
}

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

void Gk3Engine::drawSurfacePolygons(SoftPolygon *polygon) {
	SoftRasterState *raster = g_engine->getRasterState();
	SoftScanState *scan = &raster->scan;

	scan->spanMaxU = (int32)((uint32)raster->softTextureWidth << 16) - 1;
	scan->spanMaxV = (int32)((uint32)raster->softTextureHeight << 16) - 1;

	for (; polygon; polygon = polygon->nextInSurface)
		drawPolygonSpans(polygon);
}

void Gk3Engine::drawPolygonSpans(SoftPolygon *polygon) {
	SoftScanState *scan = &g_engine->getRasterState()->scan;

	setupPolygonGradients(polygon);

	while (polygon->firstSpanEdge >= 0) {
		SoftEdge *edge = &scan->edges[polygon->firstSpanEdge];

		drawEdgeSpans(edge);
		polygon->firstSpanEdge = scan->edges[polygon->firstSpanEdge].next;
	}
}

void Gk3Engine::setupPolygonGradients(SoftPolygon *polygon) {
	SoftRasterState *raster = g_engine->getRasterState();
	SoftScanState *scan = &raster->scan;
	GVertex *first = scan->vertices.begin() + polygon->firstVertex;
	GVertex *end = first + polygon->vertexCount;
	const GSceneSurface *surface = polygon->surfaceRecord->surface;

	if (surface) {
		float scaleU = (float)raster->softTextureWidth * surface->lightMapUScale;
		float scaleV = (float)raster->softTextureHeight * surface->lightMapVScale;

		for (GVertex *vertex = first; vertex < end; vertex++) {
			vertex->u = (surface->lightMapU0 + vertex->u) * scaleU * vertex->rhw;
			vertex->v = (vertex->v + surface->lightMapV0) * scaleV * vertex->rhw;
		}
	} else {
		for (GVertex *vertex = first; vertex < end; vertex++) {
			vertex->u = (float)raster->softTextureWidth * vertex->rhw * vertex->u;
			vertex->v = (float)raster->softTextureHeight * vertex->v * vertex->rhw;
		}
	}

	float area = 0.0f;

	scan->planeDzDx = 0.0f;
	scan->planeDrhwDx = 0.0f;
	scan->planeDvDx = 0.0f;
	scan->planeDuDx = 0.0f;

	for (const GVertex *vertex = first; vertex < end; vertex++) {
		const GVertex *following = vertex + 1;
		if (following >= end)
			following = first;

		float deltaY = vertex->y - following->y;

		scan->planeDuDx = (vertex->u + following->u) * deltaY + scan->planeDuDx;
		scan->planeDvDx = (vertex->v + following->v) * deltaY + scan->planeDvDx;
		scan->planeDrhwDx = (vertex->rhw + following->rhw) * deltaY + scan->planeDrhwDx;
		scan->planeDzDx = (vertex->z + following->z) * deltaY + scan->planeDzDx;
		area = (vertex->x - following->x) * (vertex->y + following->y) + area;
	}

	float inverseArea = -1.0f / area;

	scan->planeDuDx = scan->planeDuDx * inverseArea;
	scan->planeDvDx = scan->planeDvDx * inverseArea;
	scan->planeDrhwDx = scan->planeDrhwDx * inverseArea;
	scan->planeDzDx = scan->planeDzDx * inverseArea;
	scan->spanRhwStep8 = scan->planeDrhwDx * kPixelsPerChunk;
	scan->spanUStep8 = scan->planeDuDx * kPixelsPerChunk;
	scan->spanVStep8 = scan->planeDvDx * kPixelsPerChunk;

	float depthStep = scan->planeDzDx * kFixedPointScale;

	scan->spanDepthStep = floatToInt32(depthStep);
}

void Gk3Engine::drawEdgeSpans(SoftEdge *edge) {
	SoftScanState *scan = &g_engine->getRasterState()->scan;
	const GVertex *top = scan->vertices.begin() + edge->topVertex;
	const GVertex *bottom = scan->vertices.begin() + edge->bottomVertex;

	scan->spanBaseVertex = top;
	scan->edgeDeltaX = bottom->x - top->x;
	scan->edgeDeltaY = bottom->y - top->y;
	scan->edgeDeltaU = bottom->u - top->u;
	scan->edgeDeltaV = bottom->v - top->v;
	scan->edgeDeltaRhw = bottom->rhw - top->rhw;
	scan->edgeDeltaZ = bottom->z - top->z;

	while (edge->xOrFirstSpan >= 0) {
		const SoftSpan *span = &scan->spans[edge->xOrFirstSpan];

		drawSpanPerspective(span);
		edge->xOrFirstSpan = span->next;
	}
}

void Gk3Engine::drawSpanPerspective(const SoftSpan *span) {
	SoftRasterState *raster = g_engine->getRasterState();
	SoftScanState *scan = &raster->scan;
	const GVertex *base = scan->spanBaseVertex;
	int32 textureWidth = raster->softTextureWidth;
	const uint16 *texture = raster->softTextureBits;

	float spanY = (float)span->y;
	float spanX = (float)(int16)span->x;
	float edgeFraction = (spanY - base->y) / scan->edgeDeltaY;
	float edgeX = scan->edgeDeltaX * edgeFraction;
	float offsetX = (spanX - base->x) - edgeX;
	float edgeU = edgeFraction * scan->edgeDeltaU;
	float edgeV = edgeFraction * scan->edgeDeltaV;
	float edgeRhw = edgeFraction * scan->edgeDeltaRhw;
	float edgeZ = edgeFraction * scan->edgeDeltaZ;
	float gradientV = offsetX * scan->planeDvDx;
	float gradientRhw = offsetX * scan->planeDrhwDx;
	float gradientZ = offsetX * scan->planeDzDx;
	float gradientU = offsetX * scan->planeDuDx;
	float coordV = gradientV + (edgeV + base->v);
	float coordRhw = gradientRhw + (edgeRhw + base->rhw);
	float depthStart = (edgeZ + base->z) + gradientZ;
	float coordU = gradientU + (edgeU + base->u);
	int32 startZ = floatToInt32(depthStart);

	int32 destOffset = 2 * span->x + raster->softRowOffsets[span->y];
	uint16 *frame = (uint16 *)((byte *)raster->softBackBufferBits + destOffset);
	int32 length = span->length;
	int32 pixelsLeft = length;

	float scale = kFixedPointScale / coordRhw;
	int32 texU = floatToInt32(scale * coordU);
	int32 texV = floatToInt32(scale * coordV);

	coordRhw = coordRhw + scan->spanRhwStep8;

	float nextScale = kFixedPointScale / coordRhw;

	if (texU < 0)
		texU = 0;

	if (texU > scan->spanMaxU)
		texU = scan->spanMaxU;

	if (texV < 0)
		texV = 0;

	if (texV > scan->spanMaxV)
		texV = scan->spanMaxV;

	while (true) {
		scale = nextScale;

		int32 index = (texV >> 16) * textureWidth + (texU >> 16);

		if (pixelsLeft <= 1) {
			*frame = texture[index];
			break;
		}

		coordU = coordU + scan->spanUStep8;
		coordV = coordV + scan->spanVStep8;

		int32 nextU = floatToInt32(coordU * scale);
		int32 nextV = floatToInt32(coordV * scale);

		if (nextU < 0)
			nextU = 0;

		if (nextU > scan->spanMaxU)
			nextU = scan->spanMaxU;

		if (nextV < 0)
			nextV = 0;

		if (nextV > scan->spanMaxV)
			nextV = scan->spanMaxV;

		float followingRhw = coordRhw + scan->spanRhwStep8;
		int32 stepU = (nextU - texU) >> 3;
		if (stepU < 0)
			stepU++;

		int32 stepV = (nextV - texV) >> 3;
		if (stepV < 0)
			stepV++;

		int32 texelStep = (stepV >> 16) * textureWidth + (stepU >> 16);
		int32 texelStepWithCarry = texelStep + textureWidth;
		uint32 fractionU = (uint32)stepU << 16;
		uint32 fractionV = (uint32)stepV << 16;
		uint32 accumulatedU = (uint32)texU << 16;
		uint32 accumulatedV = (uint32)texV << 16;
		int32 count = pixelsLeft < 8 ? pixelsLeft : 8;

		if (pixelsLeft >= 8) {
			coordRhw = followingRhw;
			nextScale = kFixedPointScale / followingRhw;
		}

		for (int32 i = 0; i < count; i++) {
			frame[i] = texture[index];

			uint32 sumV = accumulatedV + fractionV;
			bool carryV = sumV < accumulatedV;

			accumulatedV = sumV;

			uint32 sumU = accumulatedU + fractionU;
			bool carryU = sumU < accumulatedU;

			accumulatedU = sumU;
			index += (carryV ? texelStepWithCarry : texelStep) + (carryU ? 1 : 0);
		}

		if (pixelsLeft < 8)
			break;

		frame += 8;
		texU = nextU;
		texV = nextV;
		pixelsLeft -= 8;
		if (pixelsLeft <= 0)
			break;
	}

	uint16 *depth = (uint16 *)((byte *)raster->softDepthBufferBits + destOffset);
	uint32 zFixed = (uint32)startZ << 16;
	uint32 zStep = (uint32)scan->spanDepthStep;

	for (int32 i = 0; i < length; i++) {
		depth[i] = (uint16)(zFixed >> 16);
		zFixed += zStep;
	}
}

void Gk3Engine::bakeCacheLevelLightmapped(GSceneSWCacheLevel *entry, GSurface *lightMap, GTexture *texture, int level, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	Point size;

	bake->bakeLightWidth = lightMap->getWidth();
	bake->bakeLightHeight = lightMap->getHeight();
	bake->bakeLightPitch = lightMap->getPitch() >> 1;
	texture->getMipSize(&size, level);
	bake->bakeTextureWidth = size.x;
	bake->bakeTextureHeight = size.y;
	bake->bakeTexturePitch = texture->getMipPitch(level) >> 1;

	const uint16 *lightBits = (const uint16 *)lightMap->lock(1);
	const uint16 *textureBits = (const uint16 *)texture->lockMipBits(level);

	modulateTextureByLightmap(entry, textureBits, lightBits, uvOrigin);
	lightMap->unlock();
	texture->unlockMipBits(level);
}

void Gk3Engine::modulateTextureByLightmap(GSceneSWCacheLevel *dest, const uint16 *textureBits, const uint16 *lightBits, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;

	if (bake->bakeLightWidth <= 0 || bake->bakeLightHeight <= 0) {
		warning("Gk3Engine::modulateTextureByLightmap(): empty light map");
		return;
	}

	int32 cellWidth = (int32)(((int64)dest->width << 16) / bake->bakeLightWidth);
	int32 cellHeight = (int32)(((int64)dest->height << 16) / bake->bakeLightHeight);

	bake->bakeCellWidth = cellWidth;
	bake->bakeCellHeight = cellHeight;

	if (cellWidth == 0 || ((cellWidth - 1) & cellWidth) != 0 || cellHeight == 0 || ((cellHeight - 1) & cellHeight) != 0 || cellWidth < 0x10000 || cellHeight < 0x10000) {
		modulateTextureByLightmapBilinear(dest, textureBits, lightBits, uvOrigin);
		return;
	}

	bake->bakeTextureBits = textureBits;
	bake->bakeDestWidth = dest->width;
	bake->bakeDestHeight = dest->height;
	bake->bakeCellWidth = cellWidth >> 16;
	bake->bakeCellHeight = cellHeight >> 16;
	bake->bakeCellWidthLog2 = highestSetBit((uint32)bake->bakeCellWidth);
	bake->bakeCellHeightLog2 = highestSetBit((uint32)bake->bakeCellHeight);

	int32 startU = floatToInt32((float)bake->bakeTextureWidth * uvOrigin->x);
	int32 textureV = floatToInt32((float)bake->bakeTextureHeight * uvOrigin->y);
	uint16 *pixels = dest->pixels;

	bake->bakeTextureMaskU = bake->bakeTextureWidth - 1;
	bake->bakeTextureMaskV = bake->bakeTextureHeight - 1;

	for (int32 row = 0; row < bake->bakeLightHeight; row++) {
		int32 textureU = startU;

		bake->bakeLightRow = lightBits + bake->bakeLightPitch * row;
		bake->bakeLastRow = (row + 1 == bake->bakeLightHeight) ? 1 : 0;

		for (int32 column = 0; column < bake->bakeLightWidth; column++) {
			bake->bakeLastColumn = (column + 1 == bake->bakeLightWidth) ? 1 : 0;
			bakeLightmapCell(pixels, textureU, textureV);
			textureU += bake->bakeCellWidth;
			pixels += bake->bakeCellWidth;
			bake->bakeLightRow++;
		}

		textureV += bake->bakeCellHeight;
		pixels += bake->bakeDestWidth * (bake->bakeCellHeight - 1);
	}
}

void Gk3Engine::bakeLightmapCell(uint16 *destRow, int32 u, int32 v) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	int32 nextColumn = bake->bakeLastColumn == 0 ? 1 : 0;
	int32 rowDelta = bake->bakeLastRow == 0 ? bake->bakeLightPitch : 0;
	const uint16 *lightRow = bake->bakeLightRow;
	uint32 current = lightRow[0];
	uint32 right = lightRow[nextColumn];
	uint32 below = lightRow[rowDelta];
	uint32 belowRight = lightRow[rowDelta + nextColumn];

	if (current == right && right == below && below == belowRight) {
		if (current == 0x07E0)
			return;

		bake->bakeBlue = (int32)((current & 0x1F) << 7);
		bake->bakeRed = (int32)((current >> 4) & 0xF80);
		bake->bakeGreen = (int32)(2 * (current & 0x7E0));

		for (int32 row = 0; row < bake->bakeCellHeight; row++) {
			int32 textureRow = bake->bakeTextureMaskV & v;

			bake->bakeTextureRow = bake->bakeTextureBits + bake->bakeTexturePitch * textureRow;
			bake->bakeU = u;
			bakeFlatLightRow(destRow, bake->bakeCellWidth);
			v = textureRow + 1;
			destRow += bake->bakeDestWidth;
		}

		return;
	}

	int32 blue0 = (int32)((current & 0x1F) << 7);
	int32 green1 = (int32)(2 * (right & 0x7E0));
	int32 blue1 = (int32)((right & 0x1F) << 7);
	int32 red0 = (int32)((current >> 4) & 0xF80);
	int32 green0 = (int32)(2 * (current & 0x7E0));
	int32 red1 = (int32)((right >> 4) & 0xF80);
	int32 leftRedStep = ((int32)((below >> 4) & 0xF80) - red0) >> bake->bakeCellHeightLog2;
	int32 leftGreenStep = ((int32)(2 * (below & 0x7E0)) - green0) >> bake->bakeCellHeightLog2;
	int32 leftBlueStep = ((int32)((below & 0x1F) << 7) - blue0) >> bake->bakeCellHeightLog2;
	int32 rightRedStep = ((int32)((belowRight >> 4) & 0xF80) - red1) >> bake->bakeCellHeightLog2;
	int32 rightGreenStep = ((int32)(2 * (belowRight & 0x7E0)) - green1) >> bake->bakeCellHeightLog2;
	int32 rightBlueStep = ((int32)((belowRight & 0x1F) << 7) - blue1) >> bake->bakeCellHeightLog2;

	for (int32 row = 0; row < bake->bakeCellHeight; row++) {
		int32 textureRow = bake->bakeTextureMaskV & v;

		bake->bakeRed = red0;
		bake->bakeGreen = green0;
		bake->bakeRedStep = (red1 - red0) >> bake->bakeCellWidthLog2;
		bake->bakeGreenStep = (green1 - green0) >> bake->bakeCellWidthLog2;
		bake->bakeBlue = blue0;
		bake->bakeBlueStep = (blue1 - blue0) >> bake->bakeCellWidthLog2;
		bake->bakeTextureRow = bake->bakeTextureBits + bake->bakeTexturePitch * textureRow;
		bake->bakeU = u;
		bakeGradientLightRow(destRow);
		red0 += leftRedStep;
		green0 += leftGreenStep;
		blue0 += leftBlueStep;
		red1 += rightRedStep;
		green1 += rightGreenStep;
		blue1 += rightBlueStep;
		v = textureRow + 1;
		destRow += bake->bakeDestWidth;
	}
}

void Gk3Engine::bakeFlatLightRow(uint16 *destRow, int32 count) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	const uint32 *blueRow = lightTables->getBlueTable() + 64 * ((uint32)bake->bakeBlue >> 6);
	const uint32 *redRow = lightTables->getRedTable() + 64 * ((uint32)bake->bakeRed >> 6);
	const uint32 *greenRow = lightTables->getGreenTable() + 64 * ((uint32)bake->bakeGreen >> 6);

	for (; count > 0; count--) {
		uint32 texel = bake->bakeTextureRow[bake->bakeU & bake->bakeTextureMaskU];

		*destRow = (uint16)(greenRow[(texel >> 5) & 0x3F] | redRow[(texel >> 10) & 0x3E] | blueRow[2 * (texel & 0x1F)]);
		destRow++;
		bake->bakeU++;
	}
}

void Gk3Engine::bakeGradientLightRow(uint16 *destRow) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	int32 u = bake->bakeU;

	for (int32 i = 0; i < bake->bakeCellWidth; i++) {
		u = u & bake->bakeTextureMaskU;

		uint32 texel = bake->bakeTextureRow[u];
		uint32 blueIndex = ((uint32)bake->bakeBlue & 0xFC0) | (2 * (texel & 0x1F));
		uint32 greenIndex = ((uint32)bake->bakeGreen & 0xFC0) | ((texel & 0x7E0) >> 5);
		uint32 redIndex = ((uint32)bake->bakeRed & 0xFC0) | ((texel & 0xF800) >> 10);

		bake->bakeBlue += bake->bakeBlueStep;
		bake->bakeGreen += bake->bakeGreenStep;
		bake->bakeRed += bake->bakeRedStep;
		u++;
		*destRow = (uint16)(lightTables->getBlueTable()[blueIndex] | lightTables->getGreenTable()[greenIndex] | lightTables->getRedTable()[redIndex]);
		destRow++;
	}
}

void Gk3Engine::modulateTextureByLightmapBilinear(GSceneSWCacheLevel *dest, const uint16 *textureBits, const uint16 *lightBits, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	int32 startU = floatToInt32((float)bake->bakeTextureWidth * uvOrigin->x);
	int32 textureV = floatToInt32((float)bake->bakeTextureHeight * uvOrigin->y);
	int32 maskU = bake->bakeTextureWidth - 1;
	int32 maskV = bake->bakeTextureHeight - 1;
	int32 destWidth = dest->width;
	int32 destHeight = dest->height;

	if (destWidth == 0 || destHeight == 0) {
		warning("Gk3Engine::modulateTextureByLightmapBilinear(): empty destination");
		return;
	}

	int32 stepX = (int32)(((int64)bake->bakeLightWidth << 16) / destWidth);
	int32 stepY = (int32)(((int64)bake->bakeLightHeight << 16) / destHeight);
	uint16 *pixels = dest->pixels;
	int32 lightY = -32768;

	for (int32 row = 0; row < destHeight; row++) {
		int32 textureRow = textureV & maskV;
		const uint16 *textureRowBits = textureBits + bake->bakeTexturePitch * textureRow;
		int32 firstRow = lightY >> 16;
		int32 secondRow = firstRow + 1;

		if (firstRow < 0)
			firstRow = 0;

		if (secondRow > bake->bakeLightHeight - 1)
			secondRow = bake->bakeLightHeight - 1;

		int32 fractionY = lightY & 0xFFFF;
		int32 inverseFractionY = 0x10000 - fractionY;
		const uint16 *lightRowFirst = lightBits + bake->bakeLightPitch * firstRow;
		const uint16 *lightRowSecond = lightBits + bake->bakeLightPitch * secondRow;
		int32 lightX = -32768;
		int32 textureU = startU;

		for (int32 column = 0; column < destWidth; column++) {
			int32 maskedU = textureU & maskU;
			uint32 texel = textureRowBits[maskedU];
			int32 firstColumn = lightX >> 16;
			int32 secondColumn = firstColumn + 1;

			if (firstColumn < 0)
				firstColumn = 0;

			if (secondColumn > bake->bakeLightWidth - 1)
				secondColumn = bake->bakeLightWidth - 1;

			int32 fractionX = lightX & 0xFFFF;
			int32 inverseFractionX = 0x10000 - fractionX;
			uint32 c00 = lightRowFirst[firstColumn];
			uint32 c01 = lightRowFirst[secondColumn];
			uint32 c10 = lightRowSecond[firstColumn];
			uint32 c11 = lightRowSecond[secondColumn];
			int32 lightRed;
			int32 lightGreen;
			int32 lightBlue;

			if (c00 == c01 && c01 == c10 && c10 == c11) {
				lightRed = (int32)((c00 >> 10) & 0x3E);
				lightGreen = (int32)((c00 >> 5) & 0x3F);
				lightBlue = (int32)((c00 & 0x1F) << 1);
			} else {
				int32 topRed;
				int32 topGreen;
				int32 topBlue;
				int32 bottomRed;
				int32 bottomGreen;
				int32 bottomBlue;

				if (c00 != c01) {
					topRed = (int32)((((c00 >> 10) & 0x3E) * inverseFractionX + ((c01 >> 10) & 0x3E) * fractionX) >> 16);
					topGreen = (int32)((((c00 >> 5) & 0x3F) * inverseFractionX + ((c01 >> 5) & 0x3F) * fractionX) >> 16);
					topBlue = (int32)(((((c00 & 0x1F) << 1) * inverseFractionX) + (((c01 & 0x1F) << 1) * fractionX)) >> 16);
				} else {
					topRed = (int32)((c00 >> 10) & 0x3E);
					topGreen = (int32)((c00 >> 5) & 0x3F);
					topBlue = (int32)((c00 & 0x1F) << 1);
				}

				if (c10 != c11) {
					bottomRed = (int32)((((c10 >> 10) & 0x3E) * inverseFractionX + ((c11 >> 10) & 0x3E) * fractionX) >> 16);
					bottomGreen = (int32)((((c10 >> 5) & 0x3F) * inverseFractionX + ((c11 >> 5) & 0x3F) * fractionX) >> 16);
					bottomBlue = (int32)(((((c10 & 0x1F) << 1) * inverseFractionX) + (((c11 & 0x1F) << 1) * fractionX)) >> 16);
				} else {
					bottomRed = (int32)((c10 >> 10) & 0x3E);
					bottomGreen = (int32)((c10 >> 5) & 0x3F);
					bottomBlue = (int32)((c10 & 0x1F) << 1);
				}

				lightRed = (bottomRed * fractionY + topRed * inverseFractionY) >> 16;
				lightGreen = (bottomGreen * fractionY + topGreen * inverseFractionY) >> 16;
				lightBlue = (bottomBlue * fractionY + topBlue * inverseFractionY) >> 16;
			}

			uint32 greenIndex = ((texel >> 5) & 0x3F) + ((uint32)lightGreen << 6);
			uint32 redIndex = ((texel >> 10) & 0x3E) + ((uint32)lightRed << 6);
			uint32 blueIndex = 2 * ((texel & 0x1F) + ((uint32)lightBlue << 5));

			*pixels = (uint16)(lightTables->getGreenTable()[greenIndex] | lightTables->getRedTable()[redIndex] | lightTables->getBlueTable()[blueIndex]);
			pixels++;
			lightX += stepX;
			textureU = maskedU + 1;
		}

		textureV = textureRow + 1;
		lightY += stepY;
	}
}

void Gk3Engine::bakeCacheLevelSolidLight(GSceneSWCacheLevel *entry, GTexture *texture, int level, const Vec2 *uvOrigin, uint32 color) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	Point size;

	texture->getMipSize(&size, level);
	bake->bakeTextureWidth = size.x;
	bake->bakeTextureHeight = size.y;
	bake->bakeTexturePitch = texture->getMipPitch(level) >> 1;

	const uint16 *textureBits = (const uint16 *)texture->lockMipBits(level);

	modulateTextureBySolidLight(entry, textureBits, uvOrigin, color);
	texture->unlockMipBits(level);
}

void Gk3Engine::modulateTextureBySolidLight(GSceneSWCacheLevel *dest, const uint16 *textureBits, const Vec2 *uvOrigin, uint32 color) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;

	bake->bakeBlue = (int32)(((color >> 16) & 0xFC) << 4);
	bake->bakeRed = (int32)((color & 0xFC) << 4);
	bake->bakeGreen = (int32)(((color >> 8) & 0xFC) << 4);

	int32 startU = floatToInt32((float)bake->bakeTextureWidth * uvOrigin->x);
	int32 textureV = floatToInt32((float)bake->bakeTextureHeight * uvOrigin->y);
	uint16 *destRow = dest->pixels;

	bake->bakeTextureMaskU = bake->bakeTextureWidth - 1;
	bake->bakeTextureMaskV = bake->bakeTextureHeight - 1;

	for (int32 row = 0; row < dest->height; row++) {
		bake->bakeU = startU;
		bake->bakeTextureRow = textureBits + bake->bakeTexturePitch * (bake->bakeTextureMaskV & textureV);
		bakeFlatLightRow(destRow, dest->width);
		destRow += dest->width;
		textureV++;
	}
}

void Gk3Engine::bakeCacheLevelUnlit(GSceneSWCacheLevel *entry, GTexture *texture, int level, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	Point size;

	texture->getMipSize(&size, level);
	bake->bakeTextureWidth = size.x;
	bake->bakeTextureHeight = size.y;
	bake->bakeTexturePitch = texture->getMipPitch(level) >> 1;

	const uint16 *textureBits = (const uint16 *)texture->lockMipBits(level);

	convertTextureUnlit(entry, textureBits, uvOrigin);
	texture->unlockMipBits(level);
}

void Gk3Engine::convertTextureUnlit(GSceneSWCacheLevel *dest, const uint16 *textureBits, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	int32 startU = floatToInt32((float)bake->bakeTextureWidth * uvOrigin->x);
	int32 textureV = floatToInt32((float)bake->bakeTextureHeight * uvOrigin->y);
	int32 maskU = bake->bakeTextureWidth - 1;
	int32 maskV = bake->bakeTextureHeight - 1;
	int32 fullLightOffset = lightTables->getFullLightRow() * 64;
	uint16 *pixels = dest->pixels;

	for (int32 row = 0; row < dest->height; row++) {
		int32 textureRow = textureV & maskV;
		const uint16 *textureRowBits = textureBits + bake->bakeTexturePitch * textureRow;
		int32 textureU = startU;

		for (int32 column = 0; column < dest->width; column++) {
			textureU = textureU & maskU;

			uint32 texel = textureRowBits[textureU];

			*pixels = (uint16)(lightTables->getGreenTable()[fullLightOffset + ((texel >> 5) & 0x3F)] | lightTables->getRedTable()[fullLightOffset + ((texel >> 10) & 0x3E)] | lightTables->getBlueTable()[fullLightOffset + 2 * (texel & 0x1F)]);
			pixels++;
			textureU++;
		}

		textureV = textureRow + 1;
	}
}

void Gk3Engine::resampleBitsUnlit(GSceneSWCacheLevel *dest, const uint16 *sourceBits) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	int32 destWidth = dest->width;
	int32 destHeight = dest->height;

	if (destWidth == 0 || destHeight == 0) {
		warning("Gk3Engine::resampleBitsUnlit(): empty destination");
		return;
	}

	int32 stepX = (int32)(((int64)bake->bakeTextureWidth << 16) / destWidth);
	int32 stepY = (int32)(((int64)bake->bakeTextureHeight << 16) / destHeight);
	int32 fullLightOffset = lightTables->getFullLightRow() * 64;
	uint16 *pixels = dest->pixels;
	int32 sourceY = 0;

	for (int32 row = 0; row < destHeight; row++) {
		const uint16 *sourceRow = sourceBits + (sourceY >> 16) * bake->bakeTexturePitch;
		int32 sourceX = 0;

		for (int32 column = 0; column < destWidth; column++) {
			uint32 texel = sourceRow[sourceX >> 16];

			*pixels = (uint16)(lightTables->getBlueTable()[fullLightOffset + 2 * (texel & 0x1F)] | lightTables->getRedTable()[fullLightOffset + ((texel >> 10) & 0x3E)] | lightTables->getGreenTable()[fullLightOffset + ((texel >> 5) & 0x3F)]);
			pixels++;
			sourceX += stepX;
		}

		sourceY += stepY;
	}
}

void Gk3Engine::resampleTextureMipUnlit(GSceneSWCacheLevel *entry, GTexture *texture, int level) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	Point size;

	texture->getMipSize(&size, level);
	bake->bakeTextureWidth = size.x;
	bake->bakeTextureHeight = size.y;
	bake->bakeTexturePitch = texture->getMipPitch(level) >> 1;

	const uint16 *sourceBits = (const uint16 *)texture->lockMipBits(level);

	resampleBitsUnlit(entry, sourceBits);
	texture->unlockMipBits(level);
}

void Gk3Engine::resampleSurfaceUnlit(GSceneSWCacheLevel *entry, GSurface *surface) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;

	bake->bakeTextureWidth = surface->getWidth();
	bake->bakeTextureHeight = surface->getHeight();
	bake->bakeTexturePitch = surface->getPitch() >> 1;

	const uint16 *sourceBits = (const uint16 *)surface->lock(1);

	resampleBitsUnlit(entry, sourceBits);
	surface->unlock();
}

} // End of namespace Gk3
