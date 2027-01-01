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

// The tables keep the products and sums apart: a compiler must not fuse them into one rounding.
#ifdef _MSC_VER
#pragma fp_contract(off)
#else
#pragma STDC FP_CONTRACT OFF
#endif

#include "video/quicktime/vr/numerics.h"

#include "video/quicktime/vr/warp_column.h"

namespace QuickTimeVr {

namespace {

uint32 floatBits(float value) {
	union {
		float f;
		uint32 bits;
	} converter;
	converter.f = value;
	return converter.bits;
}

// Bytes after the first image, which a blend of the last row may read past the end of the rows.
const int kImageSlack = 16;

// How many times at most the pan is turned round the image to bring it inside.
const int kMaxTurns = 4096;

bool isFinite(float value) {
	return value - value == 0.0f;
}

// Round to the nearest integer, half away from zero, with the sum rounded to a float.
int32 roundToInteger(double value) {
	const double rounded = value < 0.0 ? value - 0.5 : value + 0.5;
	return ftol32((double)(float)rounded);
}

// A tilt that is not a number is not negligible.
bool tiltIsNegligible(float tilt) {
	const double value = (double)tilt;
	return !(value > 0.001) && !(value < -0.001) && value == value;
}

// A picture with the full correction of a tilted view is drawn in two passes.
bool needsTwoPasses(const PanoWarpPacket &packet) {
	const double tilt = (double)packet.tilt;
	return packet.projectionKind == 2 && !(!(tilt >= 0.001) && tilt > -0.001);
}

// The length that a span of spanRows pixels from `start` is cut to for its last pixel to be in a
// row of rowPixels pixels.
int32 shortenToRow(int32 spanRows, int32 start, uint32 rowPixels) {
	const int64 limit = (int64)rowPixels - (int64)start + 1;
	const int64 shortened = (int64)spanRows < limit ? (int64)spanRows : limit;
	return (int32)(shortened - 1);
}

} // End of anonymous namespace

ColumnWarp::ColumnWarp(QuickTime::Version version) {
}

void ColumnWarp::columnTables(const PanoWarpPacket &packet, int width, int height, Common::Array<int32> &scale, Common::Array<int32> &position) {
	scale.resize(width);
	position.resize(width);

	float halfHorizontal = packet.halfHorizontalFieldOfView;
	if (!tiltIsNegligible(packet.tilt) && packet.projectionKind == 2) {
		// A tilted view: the half field of view across is narrowed by the ratio of the cosines of
		// the half field of view and of the tilt moved by it
		const double tilt = (double)packet.tilt;
		const double sum = 0.0 < tilt ? (double)packet.tilt + (double)packet.halfFieldOfView : (double)packet.tilt - (double)packet.halfFieldOfView;
		const float absoluteSum = (float)fabs(sum);
		const float cosHalfFieldOfView = (float)cos((double)packet.halfFieldOfView);
		const float cosRatio = (float)((double)cosHalfFieldOfView / cos((double)absoluteSum));
		halfHorizontal = (float)atan2(tan((double)packet.halfHorizontalFieldOfView) * (double)cosRatio, 1.0);
	}

	if (packet.projectionKind == 0) {
		// A column is one step from the one before, and the scale is one
		const int32 step = ftol32((double)packet.horizontalScale / (double)(width - 1) * (double)halfHorizontal * 131072.0 + 0.5);
		uint32 current = 0;
		for (int column = 0; column < width; column++) {
			position[column] = (int32)current;
			scale[column] = 0x10000;
			current += (uint32)step;
		}

		return;
	}

	// The left half of the columns from the angle of each ray, the right half mirrored from the
	// left one
	const float positionScale = (float)((double)packet.horizontalScale * 65536.0);
	const int half = (width + 1) >> 1;
	const double negativeTangent = -tan((double)halfHorizontal);
	float angle = (float)negativeTangent;
	const float angleStep = (float)(negativeTangent / (double)(1 - width) * 2.0);

	for (int column = 0; column < half; column++) {
		position[column] = ftol32((atan2((double)angle, 1.0) + (double)halfHorizontal) * (double)positionScale);
		scale[column] = ftol32(1.0 / sqrt((double)angle * (double)angle + 1.0) * 65536.0);
		angle = (float)((double)angleStep + (double)angle);
	}

	const int32 axis = (int32)(2u * (uint32)position[half - 1]);
	for (int column = 0; column < width - half; column++) {
		position[half + column] = (int32)((uint32)axis - (uint32)position[half - 1 - column]);
		scale[half + column] = scale[half - 1 - column];
	}
}

float ColumnWarp::rowTable(const PanoWarpPacket &packet, int width, int height, Common::Array<int32> &table) {
	const double tilt = (double)packet.tilt;
	const float tanBottom = packet.tanBottom;
	const float tanTop = packet.tanTop;
	float topScale;     // the scale at the top edge of the view
	float bottomScale;  // the scale at the bottom edge of the view
	float topEdge;      // the tangent of the top edge, scaled
	float bottomEdge;   // the tangent of the bottom edge, scaled
	float tiltRise;     // how much the tilt lifts the far edge of the view

	if ((int32)floatBits(packet.tilt) > 0) {
		const float topDistance = (float)sqrt((double)tanTop * (double)tanTop + 1.0);
		const float chord = (float)(sin((double)packet.halfFieldOfView) * (double)topDistance * 2.0);
		topEdge = tanTop;
		topScale = 1.0f;
		tiltRise = (float)(sin(fabs(tilt)) * (double)chord);
		bottomScale = (float)((double)tiltRise + 1.0);
		bottomEdge = (float)((double)bottomScale * (double)tanBottom);
	} else {
		const float bottomDistance = (float)sqrt((double)tanBottom * (double)tanBottom + 1.0);
		const float chord = (float)(sin((double)packet.halfFieldOfView) * (double)bottomDistance * 2.0);
		bottomScale = 1.0f;
		tiltRise = (float)(sin(fabs(tilt)) * (double)chord);
		bottomEdge = tanBottom;
		topScale = (float)((double)tiltRise + 1.0);
		topEdge = (float)((double)topScale * (double)tanTop);
	}

	const double lastRow = (double)(height - 1);
	const double tangentRange = (double)tanTop - (double)tanBottom;
	const float numeratorStep = (float)(((double)topEdge - (double)bottomEdge) / tangentRange);
	const float denominatorStep = (float)(((double)topScale - (double)bottomScale) / lastRow);
	const float numeratorStart = (float)(lastRow / tangentRange * (double)topEdge);
	const float rowOffset = (float)(lastRow * ((double)tanTop / tangentRange));

	table.resize(height);
	double numerator = (double)numeratorStart;
	double denominator = (double)topScale;

	for (int row = 0; row < height; row++) {
		int32 entry = ftol32(((double)rowOffset - numerator / denominator) * 65536.0 + 0.5);
		if (entry < 0)
			entry = 0;

		table[row] = entry;
		numerator = numerator - (double)numeratorStep;
		denominator = denominator - (double)denominatorStep;
	}

	return (float)((double)width / ((1.0 + (double)tiltRise) * (double)(2 * height)) * (double)tiltRise);
}

bool ColumnWarp::render(const PanoWarpPacket &packet, Graphics::ManagedSurface &destination, const Common::Rect &area) {
	const PixelKind kind = packet.canvasKind;
	const ColumnKernels *kernels = columnKernels(kind);

	if (!kernels || destination.format.bytesPerPixel != kernels->bytes || !packet.canvas)
		return false;

	if (area.isEmpty() || area.left < 0 || area.top < 0 || area.right > destination.w || area.bottom > destination.h)
		return false;

	if (packet.canvasExtentX <= 0 || packet.canvasExtentY <= 0 || (int64)packet.canvasRowBytes < (int64)packet.canvasExtentX * kernels->bytes ||
	    (int64)packet.canvasRowBytes * packet.canvasExtentY > 0x7FFFFFFF)
		return false;

	if (!isFinite(packet.horizontalScale) || !isFinite(packet.projectionHeight) || !isFinite(packet.tanHalfTiltRange) || !isFinite(packet.halfTiltRange) ||
	    !isFinite(packet.halfHorizontalFieldOfView) || !isFinite(packet.halfFieldOfView) || !isFinite(packet.tiltCenter) || !isFinite(packet.tilt) ||
	    !isFinite(packet.tanTop) || !isFinite(packet.tanBottom) || !isFinite(packet.panPixel) || !isFinite(packet.visibleHalfWidth) || packet.imageHeight <= 0)
		return false;

	if (area.width() < 2 || area.height() < 2)
		return true;

	Band band;
	band.packet = &packet;
	band.kernels = kernels;
	band.width = area.width();
	band.height = area.height();
	band.bytes = kernels->bytes;
	band.quality = packet.imagingQuality;

	columnTables(packet, band.width, band.height, _columnScale, _columnPosition);

	byte *destinationBase = (byte *)destination.getBasePtr(area.left, area.top);
	if (!needsTwoPasses(packet))
		return drawColumns(band, destinationBase, destination.pitch);

	// The first pass draws an image of the size of the picture, with rows padded to four bytes
	const int32 imageRowBytes = ((band.width * band.bytes * 8 + 31) >> 3) & ~3;
	_image.resize((uint)imageRowBytes * (uint)band.height + kImageSlack);
	memset(&_image[0], 0, _image.size());

	if (!drawColumns(band, &_image[0], imageRowBytes))
		return false;

	return drawRows(band, &_image[0], imageRowBytes, destinationBase, destination.pitch);
}

// The first pass: every column of the picture is read along a row of the canvas.
bool ColumnWarp::drawColumns(const Band &bandIn, byte *target, int32 targetRowBytes) {
	const PanoWarpPacket &packet = *bandIn.packet;
	Band band = bandIn;
	const int32 rowBytes = packet.canvasRowBytes;
	const int32 extentY = packet.canvasExtentY;

	band.rowSpan = (int32)((uint32)rowBytes * (uint32)extentY);
	band.canvasWidthFixed = (int32)((uint32)packet.canvasExtentX << 16);

	// The row of the canvas that the first column is read from; the next ones are the rows before
	// it
	int64 firstRow = (int32)((uint32)(_columnPosition[band.width - 1] >> 16) * (uint32)rowBytes);

	if (floatBits(packet.tiltCenter) > 0x80000000u)
		band.tileStart = ftol32(((double)packet.tileOffsetX - (double)packet.imageWidth + (double)packet.projectionHeight) * 65536.0);
	else
		band.tileStart = (int32)((uint32)packet.tileOffsetX << 16);

	const double panDifference = (double)packet.panPixel - (double)packet.visibleHalfWidth;
	float pan = (float)panDifference;

	if (!(panDifference >= 0.0)) {
		const float imageHeight = (float)packet.imageHeight;
		double wrapped = (double)pan;
		int turns = 0;

		do
			wrapped = wrapped + (double)imageHeight;
		while (wrapped < 0.0 && ++turns < kMaxTurns);

		if (wrapped < 0.0)
			return false;

		pan = (float)wrapped;
	}

	firstRow += (int32)((uint32)(ftol32((double)pan) % extentY) * (uint32)rowBytes);
	while (firstRow >= band.rowSpan)
		firstRow -= band.rowSpan;

	while (firstRow < 0)
		firstRow += band.rowSpan;

	band.firstRow = firstRow;

	// How a column steps through the canvas, and where the view is in the projection
	const float halfProjection = (float)(((double)packet.projectionHeight - 1.0) * 0.5);
	double factor;
	if (packet.projectionKind) {
		band.rowStep = ftol32(((double)packet.tanTop - (double)packet.tanBottom) / (double)packet.tanHalfTiltRange / (double)(band.height - 1) *
		                      (double)halfProjection * 65536.0 + 0.5);
		factor = (double)packet.tanTop / (double)packet.tanHalfTiltRange;
	} else {
		band.rowStep = ftol32((double)packet.halfFieldOfView / (double)packet.halfTiltRange * 2.0 / (double)(band.height - 1) *
		                      (double)halfProjection * 65536.0 + 0.5);
		factor = ((double)packet.tilt + (double)packet.halfFieldOfView) / (double)packet.halfTiltRange;
	}

	// A view with its top below its bottom has no rows to read
	if (band.rowStep < 0)
		band.rowStep = 0;

	band.centreOffset = roundToInteger(factor * (double)halfProjection);
	band.centre = ftol32((double)halfProjection * 65536.0 + 0.5);

	// The rows that are averaged are made in buffers of the length of a row
	const uint scratchPixels = (uint)(packet.canvasRowBytes / band.bytes) + (uint)band.width + 8;
	_scratchA.resize(scratchPixels * band.bytes);
	_scratchB.resize(scratchPixels * band.bytes);
	memset(&_scratchA[0], 0, _scratchA.size());
	memset(&_scratchB[0], 0, _scratchB.size());

	// The loops of 0x300 and above read the pixel after the one that the position is in, and need
	// no bias
	const bool blends = band.quality >= 0x300 && band.kernels->blends;
	const uint32 bias = blends ? 0 : 0x8000;
	const ColumnKernels &kernels = *band.kernels;

	int column = 0;
	byte *out = target;
	for (int pair = 0; pair < band.width >> 1; pair++) {
		ColumnSource a;
		ColumnSource b;
		sourceOfColumn(band, column++, &_scratchA[0], a);
		sourceOfColumn(band, column++, &_scratchB[0], b);

		if (band.quality < 0x200)
			kernels.pairShared((uint32)band.height, a.pixels, b.pixels, bias + a.position, a.step, out, targetRowBytes);
		else if (band.quality < 0x300)
			kernels.pair((uint32)band.height, a.pixels, bias + a.position, a.step, b.pixels, bias + b.position, b.step, out, targetRowBytes);
		else
			kernels.pairBlend((uint32)band.height, a.pixels, bias + a.position, a.step, b.pixels, bias + b.position, b.step, out, targetRowBytes);

		out += 2 * band.bytes;
	}

	if (band.width & 1) {
		ColumnSource a;
		sourceOfColumn(band, column, &_scratchA[0], a);
		if (blends)
			kernels.rowBlend((uint32)band.height, a.pixels, bias + a.position, a.step, out, targetRowBytes);
		else
			kernels.row((uint32)band.height, a.pixels, bias + a.position, a.step, out, targetRowBytes);
	}

	return true;
}

void ColumnWarp::sourceOfColumn(const Band &band, int column, byte *scratch, ColumnSource &source) const {
	const PanoWarpPacket &packet = *band.packet;
	const int32 rowBytes = packet.canvasRowBytes;
	const int32 scale = _columnScale[column];
	const int32 position = _columnPosition[column];
	const bool highQuality = band.quality > 0x200;

	// Where the column starts along its row of the canvas, a 16.16 number that wraps around the row
	const int32 start = (int32)((uint32)band.centre - (uint32)scale * (uint32)band.centreOffset - (uint32)band.tileStart);
	int32 fraction = start < 0 ? 0 : start;
	if ((uint32)band.canvasWidthFixed <= (uint32)fraction)
		fraction = (int32)((uint32)fraction - (uint32)band.canvasWidthFixed);

	// A start that is still past the end of the row is put on its last pixel
	if ((uint32)fraction >= (uint32)band.canvasWidthFixed)
		fraction = band.canvasWidthFixed - 0x10000;

	const int32 startPixel = fraction >> 16;
	int64 rowStart = band.firstRow - (int64)((uint32)((uint32)(position >> 16) % (uint32)packet.canvasExtentY) * (uint32)rowBytes);
	while (rowStart < 0)
		rowStart += band.rowSpan;

	const int64 pixelOffset = rowStart + (int64)band.bytes * startPixel;
	int32 step = multiplyDivide16(scale, band.rowStep);
	const uint32 rowPixels = (uint32)rowBytes / (uint32)band.bytes;
	const uint32 bias = band.quality < 0x300 ? 0x8000u : 0u;
	const uint32 end = (uint32)(uint16)fraction + (uint32)multiplyDivide16(step, (int32)((uint32)band.height << 16)) + bias;
	const uint32 endRow = (end >> 16) + (uint32)startPixel + 1u;

	// A column that would read past the end of its row goes slower
	if (endRow > rowPixels) {
		uint32 overrun = (((endRow - rowPixels) << 16) + (uint32)(uint16)end - 0xFFFFu) / (uint32)band.height;
		if (!overrun)
			overrun = 1;

		step = (int32)((uint32)step - overrun);
	}

	source.pixels = packet.canvas + pixelOffset;
	source.position = (uint32)(uint16)fraction;
	source.step = step;

	// Above 0x200, from the half pixel on, the column is the mean of its row of the canvas and the
	// one before it
	if (highQuality && (position & 0x8000) != 0 && band.bytes > 1) {
		int32 spanRows = multiplyDivide16(step, band.height);
		const uint32 checkRows = (uint32)startPixel + (uint32)spanRows + 2u;
		spanRows += 2;

		if (checkRows > rowPixels)
			spanRows = shortenToRow(spanRows, startPixel, rowPixels);

		int64 previous = pixelOffset - rowBytes;
		while (previous < 0)
			previous += band.rowSpan;

		band.kernels->average(spanRows, packet.canvas + pixelOffset, packet.canvas + previous, scratch);
		source.pixels = scratch;
	}
}

// The second pass: every row of the picture is read from a row of the first image, at the scale
// that the tilt gives it.
bool ColumnWarp::drawRows(const Band &band, const byte *image, int32 imageRowBytes, byte *destination, int32 destinationRowBytes) {
	const PanoWarpPacket &packet = *band.packet;
	const float rowScale = rowTable(packet, band.width, band.height, _rowTable);
	const int32 heightFixed = (int32)((uint32)band.height << 16);
	const int32 widthFixed = (int32)((uint32)band.width << 16);
	const bool blends = band.quality >= 0x300 && band.kernels->blends;
	const uint32 blendBias = blends ? 0 : 0x8000;
	const bool rowAfter = (int32)floatBits(packet.tilt) > 0;
	const bool highQuality = band.quality > 0x200;
	const int32 rowScaleFixed = roundToInteger((double)rowScale * 65536.0);
	const uint32 rowPixels = (uint32)imageRowBytes / (uint32)band.bytes;
	const int64 imageBytes = (int64)imageRowBytes * band.height + kImageSlack;

	for (int row = 0; row < band.height; row++) {
		const int32 rowsLeft = band.height - 1 - row;
		const int32 entry = _rowTable[row];
		const int32 distance = rowAfter ? entry : (int32)((uint32)heightFixed - (uint32)entry);
		const int32 position = multiplyDivide16(rowScaleFixed, distance);
		const int32 rowIndex = position >> 16;
		int64 offset = (int64)(int32)((uint32)(entry >> 16) * (uint32)imageRowBytes + (uint32)band.bytes * (uint32)rowIndex);
		uint32 step = ((uint32)widthFixed - 2u * (uint32)position) / (uint32)band.width;
		const uint32 sampleBias = band.quality < 0x300 ? 0x8000u : 0u;
		const uint32 fraction = (uint32)position & 0xFFFFu;
		const uint32 end = sampleBias + (uint32)multiplyDivide16((int32)step, (int32)((uint32)band.width << 16)) + fraction;
		const uint32 endRow = (end >> 16) + (uint32)rowIndex + 1u;

		if (rowPixels < endRow) {
			uint32 overrun = (((endRow - rowPixels) << 16) + (end & 0xFFFFu) - 0xFFFFu) / (uint32)band.width;
			if (!overrun)
				overrun = 1;

			step -= overrun;
		}

		const byte *source = image + offset;
		bool averaged = false;
		if (highQuality) {
			const int32 nextRows = (int32)((uint32)widthFixed - 2u * (uint32)position) >> 16;
			const uint32 checkRows = (uint32)rowIndex + (uint32)nextRows + 2u;
			int32 spanRows = nextRows + 2;

			if (checkRows > rowPixels)
				spanRows = shortenToRow(spanRows, rowIndex, rowPixels);

			if ((entry & 0x8000) != 0 && band.bytes > 1 && rowsLeft > 0) {
				if (offset >= 0 && offset + imageRowBytes + (int64)spanRows * band.bytes <= imageBytes && spanRows > 0) {
					band.kernels->average(spanRows, source, source + imageRowBytes, &_scratchA[0]);
					source = &_scratchA[0];
					averaged = true;
				}
			}
		}

		// A row that would read outside the image and its slack is not drawn
		if (!averaged) {
			const uint32 lastPixel = (fraction + blendBias + (uint32)(band.width - 1) * step) >> 16;
			if (offset < 0 || offset + (int64)(lastPixel + 1 + (blends ? 1 : 0)) * band.bytes > imageBytes) {
				destination += destinationRowBytes;
				continue;
			}
		}

		if (blends)
			band.kernels->rowBlend((uint32)band.width, source, fraction + blendBias, (int32)step, destination, band.bytes);
		else
			band.kernels->row((uint32)band.width, source, fraction + blendBias, (int32)step, destination, band.bytes);

		destination += destinationRowBytes;
	}

	return true;
}

} // End of namespace QuickTimeVr
