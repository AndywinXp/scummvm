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

#include "video/quicktime/modern/matte.h"

#include "common/endian.h"
#include "common/util.h"
#include "graphics/surface.h"

#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The picture of one bit as the original keeps it in memory: every row is a whole number of 32 bit
// words, the leftmost pixel in the top bit of the first word.
class BitRows {
public:
	BitRows(const Graphics::Surface &indices) : _wordsPerRow((indices.w + 31) / 32), _words((uint)(_wordsPerRow * indices.h), 0) {
		for (int y = 0; y < indices.h; y++) {
			for (int x = 0; x < indices.w; x++) {
				if (*(const byte *)indices.getBasePtr(x, y))
					_words[(uint)(y * _wordsPerRow + (x >> 5))] |= 0x80000000u >> (x & 31);
			}
		}
	}

	// A word of a row counted from its first word; a word past the end of a row is the first of the
	// next one. The original reads these words, and the bits after the last pixel of a row, from
	// the memory of the picture, which its erase does not touch, so a picture that was made in used
	// memory can have other bits there. A new picture holds zeros: they are read as zeros here, as
	// are the words before the first row and after the last one.
	uint32 word(int row, int index) const {
		const int flat = row * _wordsPerRow + index;
		return flat >= 0 && flat < (int)_words.size() ? _words[(uint)flat] : 0;
	}

private:
	int _wordsPerRow;
	Common::Array<uint32> _words;
};

// The word of 32 pixels that starts shift pixels after the start of a word of the picture, or
// before it when the shift is negative. The pixels that come from the neighbouring word are shifted
// in with its sign, so a neighbour that starts with a set pixel sets all the pixels of this word
// that come before it.
uint32 alignedWord(const BitRows &rows, int row, int index, int shift) {
	if (shift > 0)
		return (rows.word(row, index) << shift) | (uint32)((int32)rows.word(row, index + 1) >> (32 - shift));

	if (shift == 0)
		return rows.word(row, index);

	return (rows.word(row, index - 1) << (32 + shift)) | (uint32)((int32)rows.word(row, index) >> -shift);
}

// The pixels of a picture of one size that go to each pixel of one of another size: a first pixel
// and a count
struct Run {
	int first;
	int count;
};

Common::Array<Run> runs(int from, int to) {
	Common::Array<Run> list;
	Run run;

	if (to >= from) {
		for (int i = 0; i < to; i++) {
			run.first = ((2 * i + 1) * from - 1) / (2 * to);
			run.count = 1;
			list.push_back(run);
		}

		return list;
	}

	// A walk that adds twice the size of the destination for each pixel taken, and takes twice the
	// size of the source for each pixel of the destination
	int phase = to - 2 * from;
	run.first = 0;
	for (int i = 0; i < to; i++) {
		run.count = 0;
		do {
			phase += 2 * to;
			run.count++;
		} while (phase <= 0);

		list.push_back(run);
		run.first += run.count;
		phase -= 2 * from;
	}

	return list;
}

// Copy the matte into a picture of one bit with the dither flag, through the region. The rows that
// are copied are as many as the picture has less one, from the start line: the copy stretches them
// by a row.
void ditherMatte(Graphics::Surface &bits, const Matte &matte, Common::Rect from, const Region *region, Version version) {
	const int width = matte.bounds.width();
	const int height = matte.bounds.height();

	// The matte is a picture of 8 bit gray, the table with white first: its light is 255 minus the
	// value of a pixel. A matte with colours is copied from its colours.
	Graphics::Surface gray;
	byte grayTable[256 * 3];
	TransferSource source;

	if (!matte.colors.empty()) {
		gray.create(width, height, Graphics::PixelFormat::createFormatRGB24());
		for (int y = 0; y < height; y++)
			memcpy(gray.getBasePtr(0, y), matte.colors.data() + y * width * 3, width * 3);

		source = TransferSource(gray);
	} else {
		gray.create(width, height, Graphics::PixelFormat::createFormatCLUT8());
		for (int y = 0; y < height; y++)
			memcpy(gray.getBasePtr(0, y), matte.alpha.data() + y * width, width);

		for (int i = 0; i < 256; i++)
			grayTable[i * 3] = grayTable[i * 3 + 1] = grayTable[i * 3 + 2] = (byte)(255 - i);

		source = TransferSource(gray, 8, grayTable, 256);
	}

	static const byte kBlackAndWhite[2 * 3] = {255, 255, 255, 0, 0, 0};

	TransferOptions options;
	options.mode.mode = kModeDitherCopy;
	options.path = kPathCopyBits;
	options.clip = region;

	const Common::Rect all(bits.w, bits.h);
	from.translate(-matte.bounds.left, -matte.bounds.top);

	// A part of one row leaves no row to copy and the original copies nothing, without an error
	if (!from.isEmpty())
		transferRect(source, from, TransferTarget(bits, 1, kBlackAndWhite, 2), all, options, version);

	gray.free();
}

} // End of anonymous namespace

bool MatteMask::ofSequence(const Matte &matte, const Common::Rect &source, const Common::Rect &destination, int startLine, const Region *clip,
		const Common::Rect &surface, int pixelShift, Version version, Region &shown) {
	shown.clear();
	if (source.isEmpty() || matte.isEmpty())
		return true;

	// A picture that is scaled has its bits resampled, which the first release cannot do: it draws
	// nothing
	const bool scaled = destination.width() != source.width() || destination.height() != source.height();
	if (scaled && version < kVersion4_12)
		return true;

	// The clip is given to the copy of the matte in the coordinates of the bits
	Region inBits;
	if (clip) {
		inBits = *clip;
		if (scaled)
			inBits.map(destination, Common::Rect(source.width(), source.height()));
		else
			inBits.offset(-destination.left, -destination.top);
	}

	Graphics::Surface bits;
	bits.create(source.width(), source.height(), Graphics::PixelFormat::createFormatCLUT8());
	memset(bits.getPixels(), 0, bits.pitch * bits.h);
	ditherMatte(bits, matte, Common::Rect(matte.bounds.left, startLine, matte.bounds.right, startLine + bits.h - 1), clip ? &inBits : nullptr, version);

	Common::Rect drawn = destination;
	drawn.clip(surface);
	if (drawn.isEmpty()) {
		bits.free();
		return true;
	}

	if (scaled) {
		// The bits are stretched as a picture is. A pixel that is enlarged takes the bit that its
		// centre falls in; a pixel that is reduced takes the first row of the rows that it covers,
		// and a bit if one of the columns that it covers has one
		const Common::Array<Run> across = runs(bits.w, destination.width());
		const Common::Array<Run> down = runs(bits.h, destination.height());
		const int stride = (drawn.width() + 7) / 8;
		Common::Array<byte> stretched((uint)(stride * drawn.height()), 0);

		for (int y = 0; y < drawn.height(); y++) {
			const int fromY = down[(uint)(y + drawn.top - destination.top)].first;

			for (int x = 0; x < drawn.width(); x++) {
				const Run &columns = across[(uint)(x + drawn.left - destination.left)];
				for (int i = 0; i < columns.count; i++) {
					if (*(const byte *)bits.getBasePtr(columns.first + i, fromY)) {
						stretched[(uint)(y * stride + (x >> 3))] |= (byte)(0x80 >> (x & 7));
						break;
					}
				}
			}
		}

		bits.free();
		shown.setBitmap(stretched.data(), stride, drawn);
		return true;
	}

	const BitRows rows(bits);
	bits.free();

	// The words of the bits are read in groups of 32 pixels that start at a word of the surface;
	// the part of the first group before the drawn pixels is not drawn
	const int startBit = drawn.left << pixelShift;
	const int groupLeft = (startBit & ~31) >> pixelShift;
	const int leading = drawn.left - groupLeft;
	const int maskLeft = drawn.left - destination.left;
	const int shift = (maskLeft & 31) - leading;
	const int firstWord = maskLeft >> 5;
	const int left = leading;
	const int right = drawn.right - groupLeft;
	const int groups = (right >> 5) - (left >> 5);
	uint32 firstMask = 0xFFFFFFFFu >> (left & 31);
	uint32 lastMask = ~(0xFFFFFFFFu >> (right & 31));

	if (!groups) {
		firstMask &= lastMask;
		lastMask = 0;
	}

	const int rowBytes = (drawn.width() + 7) / 8;
	Common::Array<byte> picked((uint)(rowBytes * drawn.height()), 0);

	for (int y = 0; y < drawn.height(); y++) {
		const int row = y + drawn.top - destination.top;

		for (int group = 0; group <= groups; group++) {
			uint32 word = alignedWord(rows, row, firstWord + group, shift);
			if (group == 0)
				word &= firstMask;

			if (group == groups && groups > 0)
				word &= lastMask;

			for (int i = 0; i < 32; i++) {
				const int x = groupLeft + group * 32 + i - drawn.left;
				if ((word & (0x80000000u >> i)) && x >= 0 && x < drawn.width())
					picked[(uint)(y * rowBytes + (x >> 3))] |= (byte)(0x80 >> (x & 7));
			}
		}
	}

	shown.setBitmap(picked.data(), rowBytes, drawn);
	return true;
}

void MatteMask::ofImage(const Matte &matte, const Common::Rect &source, const Common::Rect &destination, const Region *clip, Version version, Region &shown) {
	shown.clear();
	if (source.isEmpty() || matte.isEmpty())
		return;

	Graphics::Surface bits;
	bits.create(source.width(), source.height(), Graphics::PixelFormat::createFormatCLUT8());
	memset(bits.getPixels(), 0, bits.pitch * bits.h);
	ditherMatte(bits, matte, matte.bounds, nullptr, version);

	const int rowBytes = (bits.w + 7) / 8;
	Common::Array<byte> packed((uint)(rowBytes * bits.h), 0);
	for (int y = 0; y < bits.h; y++) {
		for (int x = 0; x < bits.w; x++) {
			if (*(const byte *)bits.getBasePtr(x, y))
				packed[(uint)(y * rowBytes + (x >> 3))] |= (byte)(0x80 >> (x & 7));
		}
	}

	const Common::Rect own(bits.w, bits.h);
	bits.free();
	shown.setBitmap(packed.data(), rowBytes, own);
	shown.map(own, destination);

	if (clip)
		shown.intersectWith(*clip);
}

void MatteMask::paintBlack(const TransferTarget &target, const Region &shown) {
	const Common::Rect area = shown.bounds();
	uint32 black = 0;

	if (target.isIndexed()) {
		// The entry of the colour table with the least light
		int least = 0x7FFFFFFF;
		for (uint i = 0; i < target.paletteSize; i++) {
			const int light = target.palette[i * 3] * 77 + target.palette[i * 3 + 1] * 150 + target.palette[i * 3 + 2] * 29;
			if (light < least) {
				least = light;
				black = i;
			}
		}
	} else {
		black = target.surface->format.RGBToColor(0, 0, 0);
	}

	for (int y = area.top; y < area.bottom; y++) {
		for (int x = area.left; x < area.right; x++) {
			int end = x;
			while (end < area.right && shown.contains(end, y))
				end++;

			if (end > x) {
				fillRect(target, Common::Rect(x, y, end, y + 1), black);
				x = end;
			}
		}
	}
}

} // End of namespace QuickTimeModern
