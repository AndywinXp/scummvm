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

#include "common/array.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/vr/cubic_raster.h"

namespace QuickTimeVr {

namespace {

const int kNoEdge = -1;

int32 add32(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

// The faces and the edges that the scan conversion works on. The edges are kept in lists that run
// through their `next` members: the ones that start at a row still to come, and the ones that cross
// the row now.
class ScanConverter {
public:
	ScanConverter(Common::Array<CubicEdge> &edges, const CubicTexture *textures, const CubicFaceSetup *setups, const CubicKernel &kernel,
	              const CubicTarget &target);

	void run();

private:
	Common::Array<CubicEdge> &_edges;
	const CubicTexture *_textures;
	const CubicFaceSetup *_setups;
	const CubicKernel &_kernel;
	const CubicTarget &_target;
	int _pending;
	int _active;

	CubicEdge &edge(int index) { return _edges[index]; }

	void sortByStartRow();
	void removeDuplicates();
	void insertActive(int index);
	int *slotBefore(int index);
	bool groupByOwner();
	void drawRows(int rowCount);
	void drawPair(int left, int right);
};

ScanConverter::ScanConverter(Common::Array<CubicEdge> &edges, const CubicTexture *textures, const CubicFaceSetup *setups, const CubicKernel &kernel,
		const CubicTarget &target)
		: _edges(edges), _textures(textures), _setups(setups), _kernel(kernel), _target(target), _pending(kNoEdge), _active(kNoEdge) {
}

bool startsBefore(const CubicEdge &a, const CubicEdge &b) {
	if (a.row != b.row)
		return a.row < b.row;

	if (a.x != b.x)
		return a.x < b.x;

	return a.dx < b.dx;
}

// Edges that start together stay in the order they were made, so every edge is put behind the ones
// that are not after it.
void ScanConverter::sortByStartRow() {
	Common::Array<int> order;

	for (uint i = 0; i < _edges.size(); i++) {
		uint place = order.size();

		while (place > 0 && startsBefore(_edges[i], _edges[order[place - 1]]))
			place--;

		order.insert_at(place, (int)i);
	}

	for (uint i = 0; i < order.size(); i++)
		_edges[order[i]].next = i + 1 < order.size() ? order[i + 1] : kNoEdge;

	_pending = order.empty() ? kNoEdge : order[0];
}

// Two edges of a face that are the same cancel: both leave the list.
void ScanConverter::removeDuplicates() {
	int *slot = &_pending;

	while (*slot != kNoEdge) {
		CubicEdge &current = edge(*slot);
		int nextIndex = current.next;

		if (nextIndex == kNoEdge)
			break;

		const CubicEdge &next = edge(nextIndex);

		if (current.row == next.row && current.endRow == next.endRow && current.x == next.x && current.dx == next.dx && current.owner == next.owner)
			*slot = next.next;
		else
			slot = &current.next;
	}
}

// An edge that is equal to others goes behind them.
void ScanConverter::insertActive(int index) {
	int *slot = &_active;

	for (int other = _active; other != kNoEdge; other = edge(other).next) {
		if (edge(index).x < edge(other).x || (edge(index).x == edge(other).x && edge(index).dx < edge(other).dx))
			break;

		slot = &edge(other).next;
	}

	edge(index).next = *slot;
	*slot = index;
}

// The place of the list that holds the index of an edge: the head of the list or the `next` of the
// edge before it.
int *ScanConverter::slotBefore(int index) {
	int *slot = &_active;

	for (int other = _active; other != kNoEdge; other = edge(other).next) {
		if (other == index)
			break;

		slot = &edge(other).next;
	}

	return slot;
}

// Bring the edges of one face next to each other, in pairs. An edge without a partner ends the
// drawing.
bool ScanConverter::groupByOwner() {
	int first = _active;

	if (first == kNoEdge)
		return true;

	for (;;) {
		int second = edge(first).next;

		if (second == kNoEdge)
			return false;

		int owner = edge(first).owner;

		if (owner != edge(second).owner) {
			for (;;) {
				int following = edge(second).next;

				if (following == kNoEdge)
					return false;

				if (owner == edge(following).owner) {
					edge(second).next = edge(following).next;
					edge(following).next = edge(first).next;
					edge(first).next = following;
					break;
				}

				second = following;
			}
		}

		first = edge(edge(first).next).next;
		if (first == kNoEdge)
			return true;
	}
}

// Draw the run between two edges of a face at the row they are at, and move both edges down one
// row.
void ScanConverter::drawPair(int leftIndex, int rightIndex) {
	CubicEdge &left = edge(leftIndex);
	CubicEdge &right = edge(rightIndex);
	const CubicTexture &texture = _textures[left.owner];
	const CubicFaceSetup &setup = _setups[left.owner];

	uint32 firstColumn = (uint32)add32(left.x, 0xFFFF) >> 16;
	int32 subpixel = (int32)((firstColumn << 16) - (uint32)left.x);
	int32 pixelCount = (right.x >> 16) - (int32)firstColumn + 1;
	int32 row = left.row;

	if (row < 0 || row >= _target.height || firstColumn >= (uint32)_target.width)
		pixelCount = 0;
	else if (pixelCount > _target.width - (int32)firstColumn)
		pixelCount = _target.width - (int32)firstColumn;

	CubicSpan span;

	span.source = texture.pixels;
	span.rowBytes = texture.rowBytes;
	span.textureWidth = texture.width;
	span.textureHeight = texture.height;
	span.spanScale = setup.spanScale;
	span.bias = _kernel.bias;
	span.pixelsLeft = pixelCount;
	span.dudx = setup.gradient.dudx;
	span.dvdx = setup.gradient.dvdx;
	span.dwdx = setup.gradient.dwdx;
	span.dest = nullptr;
	span.segmentLength = 0;
	span.segmentStartU = 0;
	span.segmentStartV = 0;
	span.segmentEndU = 0;
	span.segmentEndV = 0;
	span.firstDifferenceU = 0;
	span.firstDifferenceV = 0;
	span.secondDifferenceU = 0;
	span.secondDifferenceV = 0;
	span.u = 0;
	span.v = 0;
	span.w = 0;

	if (pixelCount > 0) {
		span.u = add32(left.u, QuickTime::mulFixed16(subpixel, span.dudx));
		span.v = add32(left.v, QuickTime::mulFixed16(subpixel, span.dvdx));
		span.w = add32(left.w, QuickTime::mulFixed16(subpixel, span.dwdx));
		span.dest = _target.pixels + (intptr)row * _target.rowBytes + (intptr)firstColumn * _kernel.bytes;
	}

	left.x = add32(left.x, left.dx);
	left.row += 1;
	left.u = add32(left.u, left.du);
	left.v = add32(left.v, left.dv);
	left.w = add32(left.w, left.dw);
	right.x = add32(right.x, right.dx);
	right.row += 1;
	right.u = add32(right.u, right.du);
	right.v = add32(right.v, right.dv);
	right.w = add32(right.w, right.dw);

	if (pixelCount > 0)
		cubicDrawSpan(_kernel, span);
}

void ScanConverter::drawRows(int rowCount) {
	for (int i = 0; i < rowCount; i++) {
		int left = _active;

		while (left != kNoEdge) {
			int right = edge(left).next;

			if (right == kNoEdge)
				break;

			// The pair is drawn from the left edge to the right one: the edges may have crossed
			// since the last row.
			if (edge(right).x < edge(left).x) {
				edge(left).next = edge(right).next;
				edge(right).next = left;
				*slotBefore(left) = right;

				int swapped = left;

				left = right;
				right = swapped;
			}

			drawPair(left, right);
			left = edge(right).next;
		}
	}

}

void ScanConverter::run() {
	for (uint i = 0; i < _edges.size(); i++)
		_edges[i].next = i + 1 < _edges.size() ? (int)i + 1 : kNoEdge;

	sortByStartRow();
	removeDuplicates();

	if (_pending == kNoEdge)
		return;

	int row = edge(_pending).row;

	for (;;) {
		if (_pending == kNoEdge && _active == kNoEdge)
			return;

		// The edges that end at or before this row leave.
		int *slot = &_active;

		while (*slot != kNoEdge) {
			if (row < edge(*slot).endRow)
				slot = &edge(*slot).next;
			else
				*slot = edge(*slot).next;
		}

		// The edges that start here join, in the order of their x.
		int nextStartRow = 0x7FFFFFFF;

		while (_pending != kNoEdge) {
			if (edge(_pending).row > row) {
				nextStartRow = edge(_pending).row;
				break;
			}

			int started = _pending;

			_pending = edge(_pending).next;
			insertActive(started);
		}

		int firstEndRow = 0x7FFFFFFF;

		for (int e = _active; e != kNoEdge; e = edge(e).next)
			firstEndRow = MIN(firstEndRow, edge(e).endRow);

		int nextRow = nextStartRow >= firstEndRow ? firstEndRow : nextStartRow;

		if (!groupByOwner() || (uint32)nextRow >= 0x7FFFFFFFu)
			return;

		if (nextRow > row)
			drawRows(nextRow - row);

		row = nextRow;
	}
}

} // End of anonymous namespace

bool cubicRenderFaces(const CubicTexture *textures, const CubicMatrix *projections, uint faceCount, CubicSampling sampling, const CubicTarget &target) {
	CubicKernel kernel;

	if (!cubicChooseKernel(target.kind, sampling, kernel))
		return false;

	if (target.pixels == nullptr || target.width <= 0 || target.height <= 0)
		return false;

	Common::Array<CubicFaceSetup> setups;
	Common::Array<CubicEdge> edges;
	CubicEdge faceEdges[kCubicMaxVertices];

	setups.resize(faceCount);
	for (uint face = 0; face < faceCount; face++) {
		if (textures[face].pixels == nullptr || textures[face].width <= 0 || textures[face].height <= 0)
			continue;

		int created = cubicBuildEdges(textures[face], projections[face], target.width, target.height, (int)face, setups[face], faceEdges);

		if (created >= 2) {
			for (int i = 0; i < created; i++)
				edges.push_back(faceEdges[i]);
		}
	}

	if (edges.size() >= 2) {
		ScanConverter converter(edges, textures, setups.data(), kernel, target);

		converter.run();
	}

	return true;
}

} // End of namespace QuickTimeVr
