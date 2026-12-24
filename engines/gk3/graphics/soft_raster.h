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

#ifndef GK3_GRAPHICS_SOFT_RASTER_H
#define GK3_GRAPHICS_SOFT_RASTER_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/math_types.h"
#include "gk3/graphics/geometry_support.h"

namespace Gk3 {

struct GSceneSWSurfaceRecord;
class GTexture;

struct SoftBakeState {
	SoftBakeState() : bakeU(0), bakeBlueStep(0), bakeGreenStep(0), bakeRedStep(0), bakeBlue(0), bakeGreen(0), bakeRed(0), bakeLastColumn(0), bakeLastRow(0),
		bakeTextureRow(nullptr), bakeLightRow(nullptr), bakeTextureBits(nullptr), bakeTextureMaskV(0), bakeTextureMaskU(0), bakeLightPitch(0), bakeTexturePitch(0),
		bakeTextureHeight(0), bakeTextureWidth(0), bakeDestHeight(0), bakeDestWidth(0), bakeLightHeight(0), bakeLightWidth(0),
		bakeCellHeightLog2(0), bakeCellHeight(0), bakeCellWidthLog2(0), bakeCellWidth(0) {
	}

	int32 bakeU;
	int32 bakeBlueStep;
	int32 bakeGreenStep;
	int32 bakeRedStep;
	int32 bakeBlue;
	int32 bakeGreen;
	int32 bakeRed;
	int32 bakeLastColumn;
	int32 bakeLastRow;
	const uint16 *bakeTextureRow;
	const uint16 *bakeLightRow;
	const uint16 *bakeTextureBits;
	int32 bakeTextureMaskV;
	int32 bakeTextureMaskU;
	int32 bakeLightPitch;
	int32 bakeTexturePitch;
	int32 bakeTextureHeight;
	int32 bakeTextureWidth;
	int32 bakeDestHeight;
	int32 bakeDestWidth;
	int32 bakeLightHeight;
	int32 bakeLightWidth;
	int32 bakeCellHeightLog2;
	int32 bakeCellHeight;
	int32 bakeCellWidthLog2;
	int32 bakeCellWidth;
};

class SoftLightTables {
public:
	SoftLightTables();

	void buildTables(float gamma);

	const uint32 *getRedTable() const { return _red; }
	const uint32 *getGreenTable() const { return _green; }
	const uint32 *getBlueTable() const { return _blue; }
	float getGamma() const { return _gamma; }
	int32 getFullLightRow() const { return _fullLightRow; }

private:
	uint32 _red[4096];
	uint32 _green[4096];
	uint32 _blue[4096];
	float _gamma;
	int32 _fullLightRow;
};

class SoftMultiplyTables {
public:
	SoftMultiplyTables();

	void build();

	const uint32 *getRedTable() const { return _red; }
	const uint32 *getGreenTable() const { return _green; }
	const uint32 *getBlueTable() const { return _blue; }

private:
	uint32 _red[1024];
	uint32 _green[1024];
	uint32 _blue[1024];
};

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

enum SoftSpanMode {
	kSpanModeLit = 0,
	kSpanModeLitColorKey = 1,
	kSpanModeOpaque = 2,
	kSpanModeColorKey = 3,
	kSpanModeShadow = 4
};

enum SoftScanlineMode {
	kScanlineModeTextured = 0,
	kScanlineModeBlended = 1
};

enum SoftAffineRowsMode {
	kAffineRowsModeOpaque = 0,
	kAffineRowsModeColorKey = 1
};

struct SoftRasterBlock {
	SoftRasterBlock() : softBackBufferBits(nullptr), softDepthBufferBits(nullptr), softTextureBits(nullptr), softTextureWidth(0), softTextureHeight(0), softTextureMaskU(0), softTextureMaskV(0), softTextureWidthLog2(0),
		softViewportWidth(0), softViewportHeight(0), softRowPitchBytes(0), softRowPitchPixels(0), softRowOffsets(nullptr), frustumPlanes(nullptr), farClipZ(0.0f), softFlatColor(0),
		viewportLeft(0), viewportTop(0), viewportRight(0), viewportBottom(0), viewportHalfWidth(0), viewportHalfHeight(0),
		projDepthScale(0.0f), projDepthBias(0.0f), projCenterX(0.0f), projCenterY(0.0f), projHalfWidth(0.0f), projHalfHeight(0.0f),
		curSceneShadeMode(0), sceneDepth(0), softExtentsLeft(0), softExtentsTop(0), softExtentsRight(0), softExtentsBottom(0) {
		sceneEyePos.x = 0.0f;
		sceneEyePos.y = 0.0f;
		sceneEyePos.z = 0.0f;
		negShadowLightPosNormalized.x = 0.0f;
		negShadowLightPosNormalized.y = 0.0f;
		negShadowLightPosNormalized.z = 0.0f;
	}

	uint16 *softBackBufferBits;
	uint16 *softDepthBufferBits;
	const uint16 *softTextureBits;
	int32 softTextureWidth;
	int32 softTextureHeight;
	int32 softTextureMaskU;
	int32 softTextureMaskV;
	int32 softTextureWidthLog2;
	int32 softViewportWidth;
	int32 softViewportHeight;
	int32 softRowPitchBytes;
	int32 softRowPitchPixels;
	const int32 *softRowOffsets;
	const Plane *frustumPlanes;
	float farClipZ;
	Vec3 sceneEyePos;
	uint16 softFlatColor;
	Vec3 negShadowLightPosNormalized;
	int32 viewportLeft;
	int32 viewportTop;
	int32 viewportRight;
	int32 viewportBottom;
	int32 viewportHalfWidth;
	int32 viewportHalfHeight;
	float projDepthScale;
	float projDepthBias;
	float projCenterX;
	float projCenterY;
	float projHalfWidth;
	float projHalfHeight;
	int32 curSceneShadeMode;
	int32 sceneDepth;
	int32 softExtentsLeft;
	int32 softExtentsTop;
	int32 softExtentsRight;
	int32 softExtentsBottom;
};

struct SoftRasterState : public SoftRasterBlock {
	SoftRasterState() : statTrianglesDrawn(0), statTrianglesSubmitted(0), statSurfacesBuilt(0),
		flatLeftX(0), flatLeftZ(0), flatRightX(0), flatDzDx(0), flatDzDy(0), flatLeftDxDy(0), flatRightDxDy(0),
		leftEdgeX(0), rightEdgeX(0), leftEdgeDxDy(0), rightEdgeDxDy(0), leftEdgeZ(0.0f), leftEdgeDzDy(0.0f), leftEdgeDuOverZDy(0.0f), leftEdgeDvOverZDy(0.0f), leftEdgeDrhwDy(0.0f),
		leftEdgeUOverZ(0.0f), leftEdgeVOverZ(0.0f), leftEdgeRhw(0.0f), spanDzDx(0), spanDuOverZDx8(0.0f), spanDvOverZDx8(0.0f), spanDrhwDx8(0.0f),
		softTexU(0), softTexV(0), spanDuDx(0), spanDvDx(0), spanZFixed(0), spanFrame(nullptr), spanDepth(nullptr), spanMode(kSpanModeLit), scanlineMode(kScanlineModeTextured),
		tintRowRed(nullptr), tintRowGreen(nullptr), tintRowBlue(nullptr), softColorKey(0), softHalveMask(0), magentaColorKeyPixel(0),
		affineLeftX(0), affineRightX(0), affineLeftU(0), affineLeftV(0), affineLeftZ(0), affineLeftDxDy(0), affineRightDxDy(0), affineLeftDuDy(0), affineLeftDvDy(0), affineLeftDzDy(0),
		affineDuDx(0), affineDvDx(0), affineDzDx(0), affineUMask(0), affineVMask(0), affineUShift(0), affineVShift(0), affineTexIndexShift(0), affineRowsMode(kAffineRowsModeOpaque),
		affineLightRedRow(nullptr), affineLightGreenRow(nullptr), affineLightBlueRow(nullptr),
		shadowTexture(nullptr), shadowTextureSize(0), shadowClearColor(0), shadowWhitePixel(0), shadowGreyPixel(0), shadowUvMin(0.0f), shadowUvMax(0.0f),
		shadowLeftEdgeX(0), shadowLeftEdgeSlope(0), shadowRightEdgeX(0), shadowRightEdgeSlope(0) {
		for (int32 i = 0; i < 129; i++)
			shadowRowOffsets[i] = 0;
	}

	int32 statTrianglesDrawn;
	int32 statTrianglesSubmitted;
	int32 statSurfacesBuilt;

	int32 flatLeftX;
	int32 flatLeftZ;
	int32 flatRightX;
	int32 flatDzDx;
	int32 flatDzDy;
	int32 flatLeftDxDy;
	int32 flatRightDxDy;

	int32 leftEdgeX;
	int32 rightEdgeX;
	int32 leftEdgeDxDy;
	int32 rightEdgeDxDy;
	float leftEdgeZ;
	float leftEdgeDzDy;
	float leftEdgeDuOverZDy;
	float leftEdgeDvOverZDy;
	float leftEdgeDrhwDy;
	float leftEdgeUOverZ;
	float leftEdgeVOverZ;
	float leftEdgeRhw;
	int32 spanDzDx;
	float spanDuOverZDx8;
	float spanDvOverZDx8;
	float spanDrhwDx8;
	int32 softTexU;
	int32 softTexV;
	int32 spanDuDx;
	int32 spanDvDx;
	uint32 spanZFixed;
	uint16 *spanFrame;
	uint16 *spanDepth;
	int32 spanMode;
	int32 scanlineMode;
	const uint32 *tintRowRed;
	const uint32 *tintRowGreen;
	const uint32 *tintRowBlue;
	uint16 softColorKey;
	uint16 softHalveMask;
	uint16 magentaColorKeyPixel;

	int32 affineLeftX;
	int32 affineRightX;
	int32 affineLeftU;
	int32 affineLeftV;
	uint32 affineLeftZ;
	int32 affineLeftDxDy;
	int32 affineRightDxDy;
	int32 affineLeftDuDy;
	int32 affineLeftDvDy;
	int32 affineLeftDzDy;
	int32 affineDuDx;
	int32 affineDvDx;
	int32 affineDzDx;
	uint32 affineUMask;
	uint32 affineVMask;
	int32 affineUShift;
	int32 affineVShift;
	int32 affineTexIndexShift;
	int32 affineRowsMode;
	const uint32 *affineLightRedRow;
	const uint32 *affineLightGreenRow;
	const uint32 *affineLightBlueRow;

	GTexture *shadowTexture;
	int32 shadowTextureSize;
	uint32 shadowClearColor;
	uint32 shadowWhitePixel;
	uint32 shadowGreyPixel;
	int32 shadowRowOffsets[129];
	float shadowUvMin;
	float shadowUvMax;
	int32 shadowLeftEdgeX;
	int32 shadowLeftEdgeSlope;
	int32 shadowRightEdgeX;
	int32 shadowRightEdgeSlope;

	SoftScanState scan;
	SoftBakeState bake;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_SOFT_RASTER_H
