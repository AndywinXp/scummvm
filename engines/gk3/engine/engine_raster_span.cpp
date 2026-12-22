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

#include "gk3/gk3.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/soft_polygon.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const float kFixedPointScale = 65536.0f;
static const float kPixelsPerChunk = 8.0f;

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

} // End of namespace Gk3
