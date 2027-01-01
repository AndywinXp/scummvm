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

#include "video/quicktime/codecs/svq3_decoder.h"

#include "common/util.h"

namespace QuickTime {

namespace {

int median(int a, int b, int c) {
	return MAX(MIN(a, b), MIN(MAX(a, b), c));
}

int floorDivide(int value, int divisor) {
	return value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor);
}

// How many sixths of a pixel a vector of each precision has in a unit
const int kSixthsPerUnit[3] = {6, 3, 2};

// The longest vector, in the units of its precision. A block that moved this far lies outside every
// picture the decoder accepts, so the limit changes no pixel; it keeps the arithmetic of damaged
// streams within the range of the numbers.
const int kMaxVector = 1 << 15;

int limitVector(int vector) {
	return CLIP(vector, -kMaxVector, kMaxVector);
}

// The macroblock types of P pictures give the size of the blocks that moved together; B pictures
// that predict directly use the sizes of the same macroblock of the next reference.
void directBlockSize(uint8 partition, int &width, int &height) {
	static const uint8 kSizes[8][2] = {{16, 16}, {16, 16}, {8, 16}, {16, 8}, {8, 8}, {4, 8}, {8, 4}, {4, 4}};
	const uint8 *size = kSizes[partition < 8 ? partition : 0];
	width = size[0];
	height = size[1];
}

// The pixels of a block of a reference plane, with the pixels beyond the edges as the nearest ones
// inside. The filters read a pixel more to the right and below than the block has.
void predictBlock(const byte *plane, int stride, int planeWidth, int planeHeight, int x, int y, int width, int height, Svq3Filter filter,
		byte *dst, int dstPitch) {
	if (x >= 0 && y >= 0 && x + width + 1 <= planeWidth && y + height + 1 <= planeHeight) {
		svq3Interpolate(plane + y * stride + x, stride, dst, dstPitch, width, height, filter);
		return;
	}

	byte window[17 * 17];
	const int windowWidth = width + 1;
	for (int row = 0; row <= height; row++) {
		const byte *line = plane + CLIP(y + row, 0, planeHeight - 1) * stride;
		for (int column = 0; column <= width; column++)
			window[row * windowWidth + column] = line[CLIP(x + column, 0, planeWidth - 1)];
	}

	svq3Interpolate(window, windowWidth, dst, dstPitch, width, height, filter);
}

} // End of anonymous namespace

int Svq3Decoder::sixthsToPixels(int vector) {
	return vector < 0 ? (vector - 2) / 6 : (vector + 3) / 6;
}

int Svq3Decoder::eighthsToPixels(int vector) {
	return vector < 0 ? (vector - 23) / 48 : (vector + 24) / 48;
}

int Svq3Decoder::divideOrZero(int value, int divisor) {
	// Two references with the same frame number have no distance in time to scale by
	return divisor ? value / divisor : 0;
}

int Svq3Decoder::toPrecision(int sixths, int precision) {
	// A vector predicted in sixths of a pixel, as the coded vectors of the precision count: in
	// whole pixels, in halves or in thirds
	switch (precision) {
	case kFullPixel:
		return sixthsToPixels(sixths);
	case kHalfPixel:
		return sixthsToPixels(2 * sixths);
	default:
		return (sixths >= 0 ? sixths + 1 : sixths) / 2;
	}
}

void Svq3Decoder::predictMotion(const BlockGrid<uint8> &refs, const BlockGrid<Motion> &motion, int x, int y, int width, int height, int &mvx, int &mvy) const {
	const int column = x / 4;
	const int row = y / 4;
	const int span = width / 4;

	// The neighbours are the blocks to the left, above, above and to the right and above and to the
	// left, when they have been decoded.
	const bool hasLeft = refs.at(column - 1, row) != 0;
	const bool hasAbove = refs.at(column, row - 1) != 0;
	const bool hasAboveRight = refs.at(column + span, row - 1) != 0;
	const bool hasAboveLeft = refs.at(column - 1, row - 1) != 0;
	const Motion &left = motion.at(column - 1, row);
	const Motion &above = motion.at(column, row - 1);
	const Motion &aboveRight = motion.at(column + span, row - 1);
	const Motion &aboveLeft = motion.at(column - 1, row - 1);

	int predictedX, predictedY;
	if (!hasLeft) {
		if (!hasAbove || !hasAboveRight) {
			predictedX = predictedY = 0;
		} else {
			predictedX = median(0, above.x, aboveRight.x);
			predictedY = median(0, above.y, aboveRight.y);
		}
	} else if (!hasAbove) {
		predictedX = left.x;
		predictedY = left.y;
	} else if (hasAboveRight) {
		predictedX = median(left.x, above.x, aboveRight.x);
		predictedY = median(left.y, above.y, aboveRight.y);
	} else if (!hasAboveLeft) {
		predictedX = left.x;
		predictedY = left.y;
	} else {
		predictedX = median(left.x, above.x, aboveLeft.x);
		predictedY = median(left.y, above.y, aboveLeft.y);
	}

	// The block stays inside the picture
	mvx = CLIP(6 * x + predictedX, 0, 6 * (_alignedWidth - width)) - 6 * x;
	mvy = CLIP(6 * y + predictedY, 0, 6 * (_alignedHeight - height)) - 6 * y;
}

void Svq3Decoder::fillMotion(BlockGrid<Motion> &motion, BlockGrid<uint8> &refs, int x, int y, int width, int height, int mvx, int mvy, int ref) {
	Motion vector;
	vector.x = mvx;
	vector.y = mvy;
	for (int row = 0; row < height / 4; row++) {
		for (int column = 0; column < width / 4; column++) {
			motion.at(x / 4 + column, y / 4 + row) = vector;
			refs.at(x / 4 + column, y / 4 + row) = (uint8)ref;
		}
	}
}

void Svq3Decoder::fillBlock(int x, int y, int width, int height, int ref) {
	fillMotion(_forwardMotion, _forwardRefs, x, y, width, height, 0, 0, ref);
	fillMotion(_backwardMotion, _backwardRefs, x, y, width, height, 0, 0, ref);
}

void Svq3Decoder::compensate(const Picture &reference, int x, int y, int width, int height, int mvx, int mvy, int precision, byte *luma,
		int lumaPitch, byte *cb, byte *cr, int chromaPitch) const {
	// The vector is a number of whole pixels and a fraction of a pixel in each direction
	int divisions = 1;
	if (precision == kHalfPixel)
		divisions = 2;
	else if (precision == kThirdPixel)
		divisions = 3;

	const int wholeX = floorDivide(mvx, divisions);
	const int wholeY = floorDivide(mvy, divisions);
	const Svq3Filter filter = divisions == 1 ? kSvq3FilterCopy : svq3FilterAt(mvx - divisions * wholeX, mvy - divisions * wholeY, divisions);
	predictBlock(reference.plane[0].data(), _lumaStride, _alignedWidth, _alignedHeight, x + wholeX, y + wholeY, width, height, filter, luma,
		lumaPitch);

	// The chroma planes have half the size: the block moves half as far, rounded towards zero, and
	// with the same filter.
	const int chromaX = x / 2 + wholeX / 2;
	const int chromaY = y / 2 + wholeY / 2;
	predictBlock(reference.plane[1].data(), _chromaStride, _alignedWidth / 2, _alignedHeight / 2, chromaX, chromaY, width / 2, height / 2, filter, cb,
		chromaPitch);
	predictBlock(reference.plane[2].data(), _chromaStride, _alignedWidth / 2, _alignedHeight / 2, chromaX, chromaY, width / 2, height / 2, filter, cr,
		chromaPitch);
}

void Svq3Decoder::compensateFull(const Picture &reference, int x, int y, int width, int height, int mvx, int mvy) {
	compensate(reference, x, y, width, height, mvx, mvy, kFullPixel, currentPlane(0) + y * _lumaStride + x, _lumaStride,
		currentPlane(1) + (y / 2) * _chromaStride + x / 2, currentPlane(2) + (y / 2) * _chromaStride + x / 2, _chromaStride);
}

bool Svq3Decoder::decodeMotionBlocks(int x, int y, int width, int height, int precision) {
	const int unit = kSixthsPerUnit[precision];
	for (int offsetY = 0; offsetY < 16; offsetY += height) {
		for (int offsetX = 0; offsetX < 16; offsetX += width) {
			const int blockX = x + offsetX;
			const int blockY = y + offsetY;

			// The change of the vector comes first for the vertical direction
			const int deltaY = _bits.readSignedCode();
			const int deltaX = _bits.readSignedCode();
			int predictedX, predictedY;
			predictMotion(_refs, _motion, blockX, blockY, width, height, predictedX, predictedY);
			const int mvx = limitVector(deltaX + toPrecision(predictedX, precision));
			const int mvy = limitVector(deltaY + toPrecision(predictedY, precision));
			compensate(*_past, blockX, blockY, width, height, mvx, mvy, precision, currentPlane(0) + blockY * _lumaStride + blockX, _lumaStride,
				currentPlane(1) + (blockY / 2) * _chromaStride + blockX / 2, currentPlane(2) + (blockY / 2) * _chromaStride + blockX / 2, _chromaStride);
			fillMotion(_motion, _refs, blockX, blockY, width, height, unit * mvx, unit * mvy, precision + 1);
		}
	}

	return !_bits.overrun();
}

void Svq3Decoder::averageInto(int x, int y, int width, int height, const Prediction &first, const Prediction &second) {
	byte *luma = currentPlane(0) + y * _lumaStride + x;
	for (int row = 0; row < height; row++) {
		for (int column = 0; column < width; column++)
			luma[row * _lumaStride + column] = (byte)((first.luma[row * width + column] + second.luma[row * width + column] + 1) >> 1);
	}

	for (int plane = 1; plane < 3; plane++) {
		byte *chroma = currentPlane(plane) + (y / 2) * _chromaStride + x / 2;
		const byte *a = plane == 1 ? first.cb : first.cr;
		const byte *b = plane == 1 ? second.cb : second.cr;
		for (int row = 0; row < height / 2; row++) {
			for (int column = 0; column < width / 2; column++)
				chroma[row * _chromaStride + column] = (byte)((a[row * (width / 2) + column] + b[row * (width / 2) + column] + 1) >> 1);
		}
	}
}

void Svq3Decoder::predictDirect(int x, int y) {
	int width, height;
	directBlockSize(_partitions[(y / 16) * _columns + x / 16], width, height);
	for (int offsetY = 0; offsetY < 16; offsetY += height) {
		for (int offsetX = 0; offsetX < 16; offsetX += width) {
			const int blockX = x + offsetX;
			const int blockY = y + offsetY;

			// The block moved by the vector it has in the next reference, which is as far away from
			// the older one as the two references are from each other. The picture lies between
			// them, so the vector is scaled by the time that passed since the older reference for
			// the one that looks back, and by the time that is left until the newer one for the
			// other.
			const Motion &next = _motion.at(blockX / 4, blockY / 4);
			const int vectorX = 8 * next.x;
			const int vectorY = 8 * next.y;
			const int span = _distanceBetween;
			const int sinceOlder = _distanceToCurrent;
			const int sinceNewer = _distanceToCurrent - _distanceBetween;
			const int maxX = 2 * (_alignedWidth - width) + 32;
			const int maxY = 2 * (_alignedHeight - height) + 32;

			// In half pixels, a block that reaches at most 16 pixels out of the picture
			const int forwardX = CLIP(2 * blockX + eighthsToPixels(2 * divideOrZero(sinceOlder * vectorX, span)), -32, maxX) - 2 * blockX;
			const int forwardY = CLIP(2 * blockY + eighthsToPixels(2 * divideOrZero(sinceOlder * vectorY, span)), -32, maxY) - 2 * blockY;
			const int backwardX = CLIP(2 * blockX + eighthsToPixels(2 * divideOrZero(sinceNewer * vectorX, span)), -32, maxX) - 2 * blockX;
			const int backwardY = CLIP(2 * blockY + eighthsToPixels(2 * divideOrZero(sinceNewer * vectorY, span)), -32, maxY) - 2 * blockY;

			Prediction before, after;
			compensate(*_past, blockX, blockY, width, height, forwardX, forwardY, kHalfPixel, before.luma, width, before.cb, before.cr, width / 2);
			compensate(*_future, blockX, blockY, width, height, backwardX, backwardY, kHalfPixel, after.luma, width, after.cb, after.cr, width / 2);
			fillMotion(_forwardMotion, _forwardRefs, blockX, blockY, width, height, 3 * forwardX, 3 * forwardY, 2);
			fillMotion(_backwardMotion, _backwardRefs, blockX, blockY, width, height, 3 * backwardX, 3 * backwardY, 2);
			averageInto(blockX, blockY, width, height, after, before);
		}
	}
}

void Svq3Decoder::predictSingle(int x, int y, int deltaX, int deltaY, int precision, bool backward) {
	BlockGrid<Motion> &motion = backward ? _backwardMotion : _forwardMotion;
	BlockGrid<uint8> &refs = backward ? _backwardRefs : _forwardRefs;
	int predictedX, predictedY;
	predictMotion(refs, motion, x, y, 16, 16, predictedX, predictedY);
	const int mvx = limitVector(deltaX + toPrecision(predictedX, precision));
	const int mvy = limitVector(deltaY + toPrecision(predictedY, precision));
	compensate(backward ? *_future : *_past, x, y, 16, 16, mvx, mvy, precision, currentPlane(0) + y * _lumaStride + x, _lumaStride,
		currentPlane(1) + (y / 2) * _chromaStride + x / 2, currentPlane(2) + (y / 2) * _chromaStride + x / 2, _chromaStride);

	// The direction that is not used has no vector, but counts as decoded
	fillMotion(motion, refs, x, y, 16, 16, kSixthsPerUnit[precision] * mvx, kSixthsPerUnit[precision] * mvy, precision + 1);
	fillMotion(backward ? _forwardMotion : _backwardMotion, backward ? _forwardRefs : _backwardRefs, x, y, 16, 16, 0, 0, precision + 1);
}

void Svq3Decoder::predictBoth(int x, int y, int forwardX, int forwardY, int backwardX, int backwardY, int precision) {
	int predictedForwardX, predictedForwardY, predictedBackwardX, predictedBackwardY;
	predictMotion(_forwardRefs, _forwardMotion, x, y, 16, 16, predictedForwardX, predictedForwardY);
	predictMotion(_backwardRefs, _backwardMotion, x, y, 16, 16, predictedBackwardX, predictedBackwardY);
	const int fwdX = limitVector(forwardX + toPrecision(predictedForwardX, precision));
	const int fwdY = limitVector(forwardY + toPrecision(predictedForwardY, precision));
	const int bwdX = limitVector(backwardX + toPrecision(predictedBackwardX, precision));
	const int bwdY = limitVector(backwardY + toPrecision(predictedBackwardY, precision));

	Prediction before, after;
	compensate(*_future, x, y, 16, 16, bwdX, bwdY, precision, after.luma, 16, after.cb, after.cr, 8);
	compensate(*_past, x, y, 16, 16, fwdX, fwdY, precision, before.luma, 16, before.cb, before.cr, 8);
	const int unit = kSixthsPerUnit[precision];
	fillMotion(_forwardMotion, _forwardRefs, x, y, 16, 16, unit * fwdX, unit * fwdY, precision + 1);
	fillMotion(_backwardMotion, _backwardRefs, x, y, 16, 16, unit * bwdX, unit * bwdY, precision + 1);
	averageInto(x, y, 16, 16, after, before);
}

} // End of namespace QuickTime
