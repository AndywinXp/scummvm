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

#include "video/quicktime/codecs/h263_decoder.h"

#include "common/util.h"

namespace QuickTime {

namespace {

inline byte clip8(int value) {
	return value < 0 ? 0 : (value > 255 ? 255 : (byte)value);
}

/**
 * A part of a plane that is read: where its first sample is and how far apart
 * its rows are. What lies out of the plane is read as the nearest sample.
 */
struct SourceArea {
	const byte *data;
	int stride;
};

SourceArea fetch(const H263Plane &plane, int x, int y, int width, int height, byte *scratch) {
	SourceArea area;
	if (plane.holds(x, y, width, height)) {
		area.data = plane.at(x, y);
		area.stride = plane.stride();
		return area;
	}

	for (int row = 0; row < height; row++) {
		for (int column = 0; column < width; column++)
			scratch[row * width + column] = plane.sample((int64)plane.index(x, y) + (int64)row * plane.stride() + column);
	}

	area.data = scratch;
	area.stride = width;
	return area;
}

// The sample of a block that a vector with or without a fraction in each direction gives: a whole
// sample, the average of two or of four
inline int interpolate(const byte *source, int stride, bool fractionX, bool fractionY) {
	if (!fractionX && !fractionY)
		return source[0];

	if (!fractionY)
		return (source[0] + source[1] + 1) >> 1;

	if (!fractionX)
		return (source[0] + source[stride] + 1) >> 1;

	return (source[0] + source[1] + source[stride] + source[stride + 1] + 2) >> 2;
}

} // End of anonymous namespace

void H263Decoder::storeSamples(int plane, int x, int y, const int32 *samples) {
	H263Plane &destination = _frames[_work].plane[plane];
	for (int row = 0; row < 8; row++) {
		byte *out = destination.at(x, y + row);
		for (int column = 0; column < 8; column++)
			out[column] = clip8(samples[8 * row + column]);
	}
}

void H263Decoder::predictBlock(int plane, int x, int y, int vectorX, int vectorY, int unitBits, const int32 *samples) {
	const int mask = (1 << unitBits) - 1;
	const int offsetX = vectorX >> unitBits;
	const int offsetY = vectorY >> unitBits;
	const bool fractionX = (vectorX & mask) != 0;
	const bool fractionY = (vectorY & mask) != 0;

	const H263Plane &reference = _frames[_work ^ 1].plane[plane];
	H263Plane &destination = _frames[_work].plane[plane];
	byte scratch[9 * 9];
	const SourceArea area = fetch(reference, x + offsetX, y + offsetY, 8 + (fractionX ? 1 : 0), 8 + (fractionY ? 1 : 0), scratch);

	for (int row = 0; row < 8; row++) {
		const byte *source = area.data + row * area.stride;
		byte *out = destination.at(x, y + row);
		for (int column = 0; column < 8; column++) {
			const int predicted = interpolate(source + column, area.stride, fractionX, fractionY);
			out[column] = samples ? clip8(predicted + samples[8 * row + column]) : (byte)predicted;
		}
	}
}

void H263Decoder::predictSixteenth(int plane, int x, int y, int sumX, int sumY, const int32 *samples) {
	// the sum of four vectors is in sixteenths of a chroma sample; a vector within two sixteenths
	// of a whole sample is one
	const int offsetX = sumX >> 4;
	const int offsetY = sumY >> 4;
	const bool fractionX = ((sumX + 2) & 15) > 4;
	const bool fractionY = ((sumY + 2) & 15) > 4;

	const H263Plane &reference = _frames[_work ^ 1].plane[plane];
	H263Plane &destination = _frames[_work].plane[plane];
	byte scratch[9 * 9];
	const SourceArea area = fetch(reference, x + offsetX, y + offsetY, 8 + (fractionX ? 1 : 0), 8 + (fractionY ? 1 : 0), scratch);

	for (int row = 0; row < 8; row++) {
		const byte *source = area.data + row * area.stride;
		byte *out = destination.at(x, y + row);
		for (int column = 0; column < 8; column++) {
			const int predicted = interpolate(source + column, area.stride, fractionX, fractionY);
			out[column] = samples ? clip8(predicted + samples[8 * row + column]) : (byte)predicted;
		}
	}
}

void H263Decoder::reconstructIntra(Macroblock &mb, int row, int column) {
	for (int block = 0; block < 4; block++)
		storeSamples(0, 16 * column + 8 * (block & 1), 16 * row + 8 * (block >> 1), mb.samples[block]);

	storeSamples(1, 8 * column, 8 * row, mb.samples[4]);
	storeSamples(2, 8 * column, 8 * row, mb.samples[5]);
}

void H263Decoder::reconstructPlain(Macroblock &mb, int row, int column) {
	const int x = 16 * column;
	const int y = 16 * row;

	if (mb.type != kH263Inter4V) {
		// the macroblocks at the edge of the picture keep their vector where the border of the
		// reference is
		const int vectorX = limitVector(mb.vectorX[0], column, _columns);
		const int vectorY = limitVector(mb.vectorY[0], row, _rows);

		for (int block = 0; block < 4; block++)
			predictBlock(0, x + 8 * (block & 1), y + 8 * (block >> 1), vectorX, vectorY, 1, mb.coded[block] ? mb.samples[block] : nullptr);

		// a vector of half samples of luma is of quarter samples of chroma, which are rounded to
		// half samples
		for (int plane = 1; plane < 3; plane++)
			predictBlock(plane, 8 * column, 8 * row, vectorX, vectorY, 2, mb.coded[3 + plane] ? mb.samples[3 + plane] : nullptr);

		return;
	}

	int sumX = 0;
	int sumY = 0;
	for (int block = 0; block < 4; block++) {
		const int vectorX = limitVector(mb.vectorX[block + 1], column, _columns);
		const int vectorY = limitVector(mb.vectorY[block + 1], row, _rows);
		predictBlock(0, x + 8 * (block & 1), y + 8 * (block >> 1), vectorX, vectorY, 1, mb.coded[block] ? mb.samples[block] : nullptr);
		sumX += vectorX;
		sumY += vectorY;
	}

	for (int plane = 1; plane < 3; plane++)
		predictSixteenth(plane, 8 * column, 8 * row, sumX, sumY, mb.coded[3 + plane] ? mb.samples[3 + plane] : nullptr);
}

void H263Decoder::reconstructAdvanced(Macroblock &mb, int row, int column) {
	const H263Plane &luma = _frames[_work].plane[0];

	// the luma of the macroblock is predicted when the whole row is read: its residual waits where
	// the prediction will find it
	for (int block = 0; block < 4; block++) {
		if (!mb.coded[block])
			continue;

		const int x = 16 * column + 8 * (block & 1);
		const int y = 16 * row + 8 * (block >> 1);
		for (int line = 0; line < 8; line++) {
			int32 *out = &_residual[luma.index(x, y + line)];
			for (int i = 0; i < 8; i++)
				out[i] = mb.samples[block][8 * line + i];
		}
	}

	// the vector of the chroma comes from the sum of the vectors of the four blocks, rounded in the
	// way of the standard
	int sumX, sumY;
	if (mb.type != kH263Inter4V) {
		sumX = 4 * mb.vectorX[0];
		sumY = 4 * mb.vectorY[0];
	} else {
		sumX = sumY = 0;
		for (int block = 1; block <= 4; block++) {
			sumX += mb.vectorX[block];
			sumY += mb.vectorY[block];
		}
	}

	const int signX = sumX < 0 ? -1 : 1;
	const int signY = sumY < 0 ? -1 : 1;
	const int chromaX = signX * kH263ChromaRounding[(sumX * signX) % 16] + 2 * (sumX / 16);
	const int chromaY = signY * kH263ChromaRounding[(sumY * signY) % 16] + 2 * (sumY / 16);

	for (int plane = 1; plane < 3; plane++) {
		const int32 *samples = mb.coded[3 + plane] ? mb.samples[3 + plane] : nullptr;
		if (!_behaviour.quarterSampleChroma)
			predictBlock(plane, 8 * column, 8 * row, chromaX, chromaY, 1, samples);
		else if (mb.type != kH263Inter4V || !samples)
			predictBlock(plane, 8 * column, 8 * row, chromaX, chromaY, 2, samples);
		else
			predictSixteenth(plane, 8 * column, 8 * row, chromaX, chromaY, samples);
	}
}

void H263Decoder::predictWeighted(int x, int y, int vectorX, int vectorY, const int *weights, int rows, int columns, bool accumulate) {
	const H263Plane &reference = _frames[_work ^ 1].plane[0];
	const int offsetX = vectorX >> 1;
	const int offsetY = vectorY >> 1;
	const bool fractionX = (vectorX & 1) != 0;
	const bool fractionY = (vectorY & 1) != 0;

	byte scratch[9 * 9];
	const SourceArea area = fetch(reference, x + offsetX, y + offsetY, columns + (fractionX ? 1 : 0), rows + (fractionY ? 1 : 0), scratch);
	int32 *out = &_prediction[reference.index(x, y)];

	for (int row = 0; row < rows; row++) {
		const byte *source = area.data + row * area.stride;
		for (int column = 0; column < columns; column++) {
			const int product = weights[8 * row + column] * interpolate(source + column, area.stride, fractionX, fractionY);
			if (accumulate)
				out[column] += product;
			else
				out[column] = product;
		}

		out += reference.stride();
	}
}

H263Decoder::Vector H263Decoder::neighbourVector(bool edge, int gridRow, int gridColumn, int whichOfFour, const Vector &own) const {
	// outside the picture, and in a macroblock that is not predicted, a block takes its own vector
	if (edge)
		return own;

	const int type = _types[gridRow][gridColumn];
	if (type >= kH263Intra && !_header.pairedPictures)
		return own;

	return _motion[type == kH263Inter4V ? whichOfFour : 0][gridRow][gridColumn];
}

void H263Decoder::overlapRow(int row) {
	const int gridRow = row + 1;
	H263Plane &luma = _frames[_work].plane[0];

	for (int column = 0; column < _columns; column++) {
		const int gridColumn = column + 1;
		const int type = _types[gridRow][gridColumn];
		if (type < kH263Inter || type > kH263Inter4V)
			continue;

		Vector own[4];
		for (int block = 0; block < 4; block++)
			own[block] = _motion[type == kH263Inter4V ? block + 1 : 0][gridRow][gridColumn];

		for (int block = 0; block < 4; block++) {
			const int x = 16 * column + 8 * (block & 1);
			const int y = 16 * row + 8 * (block >> 1);

			predictWeighted(x, y, own[block].x, own[block].y, kH263ObmcOwn, 8, 8, false);

			// the rows above the middle of the block are predicted with the vector of the block
			// above it, the ones below with that of the block below it
			const Vector above = block < 2 ? neighbourVector(row == 0, row, gridColumn, 3 + block, own[block]) : own[block - 2];
			const Vector below = block < 2 ? own[block + 2] : own[block];
			predictWeighted(x, y, above.x, above.y, kH263ObmcAbove, 4, 8, true);
			predictWeighted(x, y + 4, below.x, below.y, kH263ObmcBelow, 4, 8, true);

			// the columns of the left half with the vector of the block at the left, the ones of
			// the right half with that of the block at the right
			const Vector left = (block & 1) == 0 ? neighbourVector(column == 0, gridRow, gridColumn - 1, 2 + block, own[block]) : own[block - 1];
			const Vector right = (block & 1) == 0 ? own[block + 1] :
				neighbourVector(column == _columns - 1, gridRow, gridColumn + 1, block, own[block]);
			predictWeighted(x, y, left.x, left.y, kH263ObmcSide, 8, 4, true);
			predictWeighted(x + 4, y, right.x, right.y, kH263ObmcSide + 4, 8, 4, true);
		}

		// the three predictions of a sample are weighted by eight, and the residual is added
		for (int line = 0; line < 16; line++) {
			const int index = luma.index(16 * column, 16 * row + line);
			byte *out = luma.at(16 * column, 16 * row + line);
			for (int i = 0; i < 16; i++)
				out[i] = clip8((_prediction[index + i] + 4) / 8 + _residual[index + i]);
		}
	}
}

} // End of namespace QuickTime
