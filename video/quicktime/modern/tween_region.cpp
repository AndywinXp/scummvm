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

#include "video/quicktime/modern/tween_types.h"

#include "common/endian.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

typedef QuickTime::AtomContainer::Atom Atom;

const OSType kTagRegion = MKTAG('q', 'd', 'r', 'g');
const OSType kTagPicture = MKTAG('P', 'I', 'C', 'T');

// The error of a tween that has none of the pictures that it needs
const ComponentResult kAtomNotFound = -2101;

// The size of the two rectangles of the data atom: where the region is at the start and where it is
// at the end
const uint32 kRectsSize = 16;

// A rectangle from its sides, whether or not they are in order: a rectangle that is turned inside
// out is an empty one
Common::Rect makeRect(int left, int top, int right, int bottom) {
	Common::Rect rect;
	rect.left = (int16)left;
	rect.top = (int16)top;
	rect.right = (int16)right;
	rect.bottom = (int16)bottom;
	return rect;
}

// A rectangle as the file holds it: top, left, bottom and right, 16 bit numbers
Common::Rect readRect(const byte *data) {
	return makeRect((int16)READ_BE_UINT16(data + 2), (int16)READ_BE_UINT16(data), (int16)READ_BE_UINT16(data + 6), (int16)READ_BE_UINT16(data + 4));
}

/**
 * The region tween: a QuickDraw region that moves and is scaled from one rectangle to another. The
 * tween atom holds the region ('qdrg'); the data atom holds the rectangle that the region is in and
 * the one that it goes to. A picture ('PICT') in place of the region is drawn by the original into
 * a one bit picture of the size of the rectangle, and the pixels that it hit are the region; what it
 * draws does not reach that picture, so the region is empty (a picture with a bitmap in it stops the
 * original). The rectangle must have a size, as a picture of that size is made.
 */
class RegionTweener : public Tweener {
public:
	RegionTweener() : _hasRegion(false), _hasPicture(false), _hasRects(false) {}

	ComponentResult initialize(const QuickTime::AtomContainer &container, Atom tweenAtom, Atom dataAtom) override {
		_hasRegion = false;
		_hasPicture = false;
		_hasRects = false;

		const Atom regionAtom = container.findChildById(tweenAtom, kTagRegion, 1);
		const Atom pictureAtom = container.findChildById(tweenAtom, kTagPicture, 1);
		if (!regionAtom && !pictureAtom)
			return kAtomNotFound;

		uint32 size = 0;

		// The picture is the one that counts when both are there
		if (pictureAtom) {
			_hasPicture = true;
		} else {
			const byte *data = container.dataOf(regionAtom, size);
			if (!data)
				return kParamErr;

			Common::Array<byte> bytes;
			bytes.resize(size);
			memcpy(bytes.data(), data, size);
			decodeQuickDrawRegion(bytes, _region);
			_hasRegion = true;
		}

		const byte *rects = dataAtom ? container.dataOf(dataAtom, size) : nullptr;
		if (rects && size >= kRectsSize) {
			_from = readRect(rects);
			_to = readRect(rects + 8);
			_hasRects = true;
		}

		return kNoErr;
	}

	ComponentResult doTween(Fixed percent, TweenOutput &output) override {
		if ((!_hasRegion && !_hasPicture) || !_hasRects)
			return kParamErr;

		const Common::Rect bounds = makeRect(_from.left + fixMul(_to.left - _from.left, percent), _from.top + fixMul(_to.top - _from.top, percent),
			_from.right + fixMul(_to.right - _from.right, percent), _from.bottom + fixMul(_to.bottom - _from.bottom, percent));

		Region region = _region;
		if (_hasPicture) {
			// The picture is made as large as the rectangle, and what it draws is the region
			if (bounds.isEmpty())
				return kParamErr;

			region.clear();
		} else if (bounds.isEmpty() && !_from.isEmpty()) {
			// A region that is put into an empty rectangle is empty
			region.clear();
		} else {
			region.map(_from, bounds);
		}

		// The answer is the number of rectangles and then the rectangles
		Common::Array<Common::Rect> rects;
		region.rects(rects);

		Common::Array<int32> numbers;
		numbers.push_back((int32)rects.size());
		for (uint i = 0; i < rects.size(); i++) {
			numbers.push_back(rects[i].left);
			numbers.push_back(rects[i].top);
			numbers.push_back(rects[i].right);
			numbers.push_back(rects[i].bottom);
		}

		output.set(numbers.data(), numbers.size() * sizeof(int32));
		return kNoErr;
	}

private:
	Region _region;
	bool _hasRegion;
	bool _hasPicture;
	Common::Rect _from;
	Common::Rect _to;
	bool _hasRects;
};

} // End of anonymous namespace

Tweener *createRegionTweener() {
	return new RegionTweener();
}

} // End of namespace QuickTimeModern
