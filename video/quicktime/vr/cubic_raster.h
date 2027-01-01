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

#ifndef VIDEO_QUICKTIME_VR_CUBIC_RASTER_H
#define VIDEO_QUICKTIME_VR_CUBIC_RASTER_H

#include "common/scummsys.h"

#include "video/quicktime/vr/cubic_math.h"
#include "video/quicktime/vr/tiles.h"

/**
 * @file
 * The part of the cubic panorama view that draws: the six faces are projected
 * as polygons, cut to the picture, cut into edges and scan converted in 16.16
 * fixed point, and every row of every face is sampled by a kernel that
 * interpolates the perspective division in segments.
 */

namespace QuickTimeVr {

/**
 * The picture of one face. The memory holds one more row and one more column
 * than the picture has: the pixels that the bilinear sampling reads past it.
 */
struct CubicTexture {
	const byte *pixels; // The first pixel of the first row.
	int rowBytes;
	int width;
	int height;

	CubicTexture() : pixels(nullptr), rowBytes(0), width(0), height(0) {}
};

struct CubicTarget {
	byte *pixels; // The first pixel of the first row.
	int rowBytes;
	int width;
	int height;
	PixelKind kind;

	CubicTarget() : pixels(nullptr), rowBytes(0), width(0), height(0), kind(kPixelNone) {}
};

/** How a pixel of the view is taken from a face. */
enum CubicSampling {
	kSamplingNearest = 0,
	kSamplingBilinear = 1,    // Four pixels weighted in sixteenths.
	kSamplingNearestHigh = 2  // The nearest pixel at the highest quality, rounded another way.
};

/** A corner of a polygon in the homogeneous coordinates of the picture. */
struct CubicVertex {
	float x;
	float y;
	float w;
};

/**
 * The number of corners a face gives and the most that cutting it to the
 * picture can leave.
 */
enum {
	kCubicFaceCorners = 4,
	kCubicMaxVertices = 16
};

/**
 * Cut a polygon to the rectangle 0 <= x < width, 0 <= y < height.
 *
 * @param vertices  The corners; they are replaced by those of the cut polygon.
 * @param count     The number of corners; 0 when the polygon is outside.
 */
void cubicClipPolygon(CubicVertex *vertices, int &count, int width, int height);

/** An edge of a polygon, stepped from row to row. */
struct CubicEdge {
	int next;    // The next edge of the list, -1 at its end.
	int row;
	int endRow;  // The row after its last one.
	int32 x;     // 16.16.
	int32 dx;
	int32 u;
	int32 du;
	int32 v;
	int32 dv;
	int32 w;
	int32 dw;
	int owner;   // The face that the edge belongs to.
};

/**
 * How the position in the texture changes over the picture: the gradients of u,
 * v and w with respect to x and y, and their values at the origin, in fixed
 * point.
 */
struct CubicGradient {
	int32 dudx;
	int32 dvdx;
	int32 dwdx;
	int32 dudy;
	int32 dvdy;
	int32 dwdy;
	int32 u0;
	int32 v0;
	int32 w0;
};

/** What a face needs to draw its rows. */
struct CubicFaceSetup {
	CubicGradient gradient;
	int32 spanScale;  // How long the segments of a row are for the perspective at hand.
};

/**
 * Make the edges of a face. The face is projected by a matrix and cut to the
 * picture; its edges are returned in the order they make the polygon, from the
 * highest corner on.
 *
 * @param projection  The matrix from the picture to the face.
 * @param width       The width of the picture that is drawn.
 * @param height      The height of the picture that is drawn.
 * @param owner       The number of the face, stored in the edges.
 * @param setup       Receives the gradients of the face.
 * @param edges       Receives the edges; room for kCubicMaxVertices.
 * @return the number of edges, 0 when the face is outside the picture
 */
int cubicBuildEdges(const CubicTexture &texture, const CubicMatrix &projection, int width, int height, int owner, CubicFaceSetup &setup, CubicEdge *edges);

/**
 * The length that a run of pixels is interpolated over, for the gradient of the
 * perspective division of a face.
 */
double cubicSpanLength(float dx, float dy, float dz);

/** The state of a run of pixels that a kernel draws. */
struct CubicSpan {
	const byte *source;     // The first pixel of the face.
	int rowBytes;
	int textureWidth;       // The size of the face; the memory has one more row and column.
	int textureHeight;
	int32 spanScale;
	int32 bias;             // Added to the position in the texture before it is cut to a pixel.
	byte *dest;
	int32 pixelsLeft;
	int32 dudx;
	int32 u;
	int32 dvdx;
	int32 v;
	int32 dwdx;
	int32 w;
	int32 segmentLength;
	int32 segmentStartU;
	int32 segmentStartV;
	int32 segmentEndU;
	int32 segmentEndV;
	int32 firstDifferenceU;
	int32 firstDifferenceV;
	int32 secondDifferenceU;
	int32 secondDifferenceV;
};

/**
 * A way to draw one pixel from the face: how many bytes it has, and whether
 * four neighbours are blended.
 */
struct CubicKernel {
	PixelKind kind;   // The layout that the blend works on.
	int bytes;        // The bytes of a pixel, in the face and in the picture.
	bool blend;
	int32 bias;
};

/**
 * Choose how to draw a layout at a sampling.
 *
 * The original has no kernel for the highest quality of the layouts that start
 * with the alpha byte and draws nothing there; the layouts of 16 bits with the
 * high byte first and of 24 bits would be drawn with a kernel of another width
 * by its table, and are drawn with their own here.
 *
 * @param kind      The layout of the faces and of the picture.
 * @return false when the layout is not drawn at that sampling
 */
bool cubicChooseKernel(PixelKind kind, CubicSampling sampling, CubicKernel &kernel);

/**
 * Draw the pixels of a run: the first one exactly, the others in segments over
 * which the perspective division is interpolated by a quadratic.
 */
void cubicDrawSpan(const CubicKernel &kernel, CubicSpan &span);

/**
 * Draw the faces into a picture.
 *
 * @param projections  The matrix of every face that maps the picture to it.
 * @param target       Where the picture goes. A pixel that no face covers is left as it is.
 * @return false when the layout of the target cannot be drawn at that sampling
 */
bool cubicRenderFaces(const CubicTexture *textures, const CubicMatrix *projections, uint faceCount, CubicSampling sampling, const CubicTarget &target);

} // End of namespace QuickTimeVr

#endif
