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

#include "video/quicktime/codecs/h263_output.h"

#include "common/util.h"

namespace QuickTime {

namespace {

inline byte clip8(int value) {
	return value < 0 ? 0 : (value > 255 ? 255 : (byte)value);
}

// The smoothing of the four samples a, b, c and d that run across the edge of two blocks, the edge
// being between b and c. How much of the step between the blocks is taken out grows with the
// quantizer.
void smoothEdge(byte *a, byte *b, byte *c, byte *d, int quantizer) {
	const int valueA = *a;
	const int valueB = *b;
	const int valueC = *c;
	const int valueD = *d;

	int inner = (valueA + 4 * valueC - 4 * valueB - valueD) >> 3;
	int outer = (valueA - valueD) >> 2;

	// the outer correction is kept within what half of the inner one allows
	int strength = inner >> 1;
	if (strength < 0)
		strength = -strength;

	outer = CLIP(outer, -strength, strength);

	if (quantizer <= 6) {
		const int scale = quantizer - 2;
		inner = (inner * scale + 2) >> 2;
		outer = (outer * scale + 2) >> 2;
	}

	*d = (byte)(valueD + outer);
	*c = clip8(valueC - inner);
	*b = clip8(valueB + inner);
	*a = (byte)(valueA - outer);
}

// The edges between the blocks of eight samples of a plane, the horizontal ones first and then the
// vertical ones. The quantizer that decides is the one of the macroblock below or at the right of
// the edge; where it is 2 or less nothing is done. The size of a macroblock is 1 << macroblockShift
// samples.
void smoothPlane(byte *plane, int width, int height, int stride, const H263Decoder &decoder, int macroblockShift) {
	for (int y = 8; y < height; y += 8) {
		byte *row = plane + y * stride;
		for (int x = 0; x < width; x++) {
			const int quantizer = decoder.quantizerAt(y >> macroblockShift, x >> macroblockShift);
			if (quantizer > 2)
				smoothEdge(row - 2 * stride + x, row - stride + x, row + x, row + stride + x, quantizer);
		}
	}

	for (int y = 0; y < height; y++) {
		byte *row = plane + y * stride;
		for (int x = 8; x < width; x += 8) {
			const int quantizer = decoder.quantizerAt(y >> macroblockShift, x >> macroblockShift);
			if (quantizer > 2)
				smoothEdge(row + x - 2, row + x - 1, row + x, row + x + 1, quantizer);
		}
	}
}

// The sample in the middle of three, unless the ones around it are as far from it as half of their
// own size
bool keepsSample(int before, int center, int after) {
	const int distanceBefore = ABS(before - center);
	const int distanceAfter = ABS(after - center);
	return 2 * distanceBefore >= before && 2 * distanceAfter >= after;
}

byte middleOf(int before, int center, int after) {
	if (before <= center)
		return (byte)(after > center ? center : MAX(after, before));

	if (after > before)
		return (byte)before;

	return (byte)(after <= center ? center : after);
}

// The macroblocks of the luma plane that were predicted with a quantizer above eight: every row and
// then every column of the block has its samples but the first and the last replaced by the middle
// of three, in place
void filterLuma(byte *plane, int width, int height, int stride, const H263Decoder &decoder) {
	for (int row = 0; row * 16 < height; row++) {
		for (int column = 0; column * 16 < width; column++) {
			if (decoder.intraAt(row, column) || decoder.quantizerAt(row, column) <= 8)
				continue;

			byte *block = plane + 16 * row * stride + 16 * column;
			for (int y = 0; y < 16; y++) {
				byte *line = block + y * stride;
				for (int x = 1; x < 15; x++) {
					if (!keepsSample(line[x - 1], line[x], line[x + 1]))
						line[x] = middleOf(line[x - 1], line[x], line[x + 1]);
				}
			}

			for (int y = 1; y < 15; y++) {
				byte *line = block + y * stride;
				for (int x = 0; x < 16; x++) {
					if (!keepsSample(line[x - stride], line[x], line[x + stride]))
						line[x] = middleOf(line[x - stride], line[x], line[x + stride]);
				}
			}
		}
	}
}

} // End of anonymous namespace

Graphics::PixelFormat H263Output::pixelFormat() {
	return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0);
}

H263Output::H263Output(H263OutputStyle style, int width, int height) : _style(style), _grey(false), _width(width), _height(height), _componentVideo(1.0) {
	// the contributions of a chroma sample to the components of a pixel, rounded away from zero
	for (int i = 0; i < 256; i++) {
		const double chroma = (double)i - 128.0;
		const double red = chroma * 1.402;
		const double greenOfBlue = chroma * 0.344;
		const double greenOfRed = chroma * 0.714;
		const double blue = chroma * 1.772;
		_redFromCr[i] = (int16)(red + (red < 0.0 ? -0.5 : 0.5));
		_greenFromCb[i] = (int16)(greenOfBlue + (greenOfBlue < 0.0 ? -0.5 : 0.5));
		_greenFromCr[i] = (int16)(greenOfRed + (greenOfRed < 0.0 ? -0.5 : 0.5));
		_blueFromCb[i] = (int16)(blue + (blue < 0.0 ? -0.5 : 0.5));
	}

	_surface.create(width, height, pixelFormat());
	memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
}

H263Output::~H263Output() {
	_surface.free();
}

void H263Output::convertComponentVideo(const H263Decoder &decoder) {
	const H263Frame &picture = decoder.picture();
	for (int y = 0; y < _height; y++) {
		const byte *luma = picture.plane[0].at(0, y);
		const byte *blue = picture.plane[1].at(0, y >> 1);
		const byte *red = picture.plane[2].at(0, y >> 1);
		uint32 *out = (uint32 *)_surface.getBasePtr(0, y);
		for (int x = 0; x < _width; x++) {
			if (_grey) {
				out[x] = (uint32)luma[x] * 0x010101u;
				continue;
			}

			byte r, g, b;
			_componentVideo.convert(luma[x], (int)blue[x >> 1] - 128, (int)red[x >> 1] - 128, r, g, b);
			out[x] = ((uint32)r << 16) | ((uint32)g << 8) | b;
		}
	}
}

void H263Output::convertBlocks(const H263Decoder &decoder, bool all) {
	const int width = decoder.pictureWidth();
	const int chromaWidth = width / 2;

	for (int blockRow = 0; blockRow < _height / 8; blockRow++) {
		for (int blockColumn = 0; blockColumn < _width / 8; blockColumn++) {
			if (!all && decoder.unchangedBlock(blockRow, blockColumn))
				continue;

			// each pair of chroma samples colours a square of two by two pixels
			for (int line = 0; line < 4; line++) {
				const int chromaY = 4 * blockRow + line;
				for (int column = 0; column < 4; column++) {
					const int chromaX = 4 * blockColumn + column;
					const int blue = _planes[1][chromaY * chromaWidth + chromaX];
					const int red = _planes[2][chromaY * chromaWidth + chromaX];
					const int redOffset = _redFromCr[red];
					const int greenOffset = -(_greenFromCb[blue] + _greenFromCr[red]);
					const int blueOffset = _blueFromCb[blue];

					for (int j = 0; j < 2; j++) {
						const int y = 2 * chromaY + j;
						uint32 *out = (uint32 *)_surface.getBasePtr(2 * chromaX, y);
						for (int i = 0; i < 2; i++) {
							const int luma = _planes[0][y * width + 2 * chromaX + i];
							out[i] = ((uint32)clip8(luma + redOffset) << 16) | ((uint32)clip8(luma + greenOffset) << 8) | clip8(luma + blueOffset);
						}
					}
				}
			}
		}
	}
}

void H263Output::update(const H263Decoder &decoder, bool all) {
	if (_style == kH263ComponentVideo) {
		convertComponentVideo(decoder);
		return;
	}

	// the filters work on a copy: the picture is what the next one is predicted from
	const H263Frame &picture = decoder.picture();
	const int width = decoder.pictureWidth();
	const int height = decoder.pictureHeight();
	for (int i = 0; i < 3; i++) {
		const int planeWidth = i ? width / 2 : width;
		const int planeHeight = i ? height / 2 : height;
		_planes[i].resize((uint)(planeWidth * planeHeight));
		for (int y = 0; y < planeHeight; y++)
			memcpy(&_planes[i][y * planeWidth], picture.plane[i].at(0, y), planeWidth);
	}

	if (_style != kH263Direct) {
		if (_style == kH263Filtered)
			filterLuma(_planes[0].data(), _width, _height, width, decoder);

		smoothPlane(_planes[0].data(), width, height, width, decoder, 4);
		for (int i = 1; i < 3; i++)
			smoothPlane(_planes[i].data(), width / 2, height / 2, width / 2, decoder, 3);
	}

	convertBlocks(decoder, all);
}

} // End of namespace QuickTime
