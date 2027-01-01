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
#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The codec of the water ripple ('ripl'). Its frame is the rectangle of the picture (top, left,
// bottom and right as 16 bit numbers) and, after it, an optional mask: a frame of the Animation
// codec at one bit per pixel that says which pixels the ripple moves. The codec does not make a
// picture of its own: it moves the pixels that the destination already holds, as the surface of
// water would, and the picture changes from one frame to the next with the number of the frame.
//
// The pixels of the destination are copied; the destination is then written again, each pixel
// taking the pixel of the copy that a table of displacements names. The table comes from a field
// of heights at half the resolution of the picture: a pixel is taken from where the slope of the
// height at its place points (a height step of 32768 moves it by a pixel).
class RippleCodec : public ImageCodec {
public:
	explicit RippleCodec(Version version) : _version(version) {}

	ComponentResult open(ComponentInstance *instance) override;
	void close(ComponentInstance *instance) override;
	ComponentResult getCodecInfo(ComponentInstance *instance, CodecInfo &info) override;
	ComponentResult preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) override;
	ComponentResult bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override;

private:
	// The state of a sequence
	class Ripple {
	public:
		Ripple(int width, int height, Version version);

		// Make the next frame of the ripple into the pixels of the surface
		void render(Graphics::Surface &surface, const byte *mask, uint32 maskSize);

	private:
		int _width;
		int _height;
		int _halfWidth;
		int _halfHeight;
		Version _version;
		int32 _frame;
		Common::Array<int32> _sine;               // One period of the wave, 256 steps.
		Common::Array<int32> _heights;            // The field of heights, one for each pixel of the half size picture.
		Common::Array<int32> _sourceColumns;      // For each of its pixels, where the field says to take the pixel from.
		Common::Array<int32> _sourceRows;
		Common::Array<int32> _displacement;       // For each pixel, the number of the pixel of the copy to take.
		Common::Array<uint32> _copy;

		void buildSineTable();
		int32 phaseOffset() const;
		void fillHeights();
		void fillHeightsFromRelease3();
		void fillHeightsFromRelease4();
		void buildDisplacement();
		void copyFrom(const Graphics::Surface &surface);
		void drawAll(Graphics::Surface &surface) const;
		void drawMasked(Graphics::Surface &surface, const byte *mask, uint32 maskSize) const;
	};

	Version _version;
};

// The integer of a number as the processor of the original makes it: cut towards 0, the low 32 bits
int32 truncated(double value) {
	if (!(fabs(value) < 9223372036854775808.0))
		return 0;

	return (int32)(uint32)(int64)value;
}

float floatFromBits(uint32 bits) {
	float value;
	memcpy(&value, &bits, sizeof(value));
	return value;
}

RippleCodec::Ripple::Ripple(int width, int height, Version version) : _width(width), _height(height), _halfWidth((width + 1) >> 1),
		_halfHeight((height + 1) >> 1), _version(version), _frame(0) {
	_sine.resize(256);
	_heights.resize(_halfWidth * _halfHeight);
	_sourceColumns.resize(_halfWidth * _halfHeight);
	_sourceRows.resize(_halfWidth * _halfHeight);
	_displacement.resize(4 * _halfWidth * _halfHeight);
	_copy.resize(width * height);
	for (uint i = 0; i < _heights.size(); i++)
		_heights[i] = 0;

	buildSineTable();
	buildDisplacement();
}

void RippleCodec::Ripple::buildSineTable() {
	const double widthValue = (double)_halfWidth;
	const float amplitude = (float)(((widthValue * 209715.2) * 1.8) * 0.004000000000000001);
	const double step = (double)floatFromBits(0x3CC90FDB);
	for (int i = 0; i < 256; i++)
		_sine[i] = truncated(sin((double)i * step) * (double)amplitude);
}

// Where the wave is in its cycle: it moves back 6 of the 256 steps with every frame
int32 RippleCodec::Ripple::phaseOffset() const {
	int32 phase = (int32)(0u - 6u * (uint32)_frame) % 256;
	if (phase < 0)
		phase += 256;

	return 2 * phase;
}

void RippleCodec::Ripple::fillHeights() {
	if (_version >= kVersion4_12)
		fillHeightsFromRelease4();
	else
		fillHeightsFromRelease3();
}

// The heights are a sine wave along each row. Its phase at the start of the row and its step along
// it depend on the row (the water seems to slope away from the viewer): the rows near the bottom
// have the longer waves with the larger heights. The original makes two passes with different
// factors over the same pixels and only the second one stays.
void RippleCodec::Ripple::fillHeightsFromRelease4() {
	const int32 offset = phaseOffset();
	const double widthValue = (double)_halfWidth;
	const int32 centerColumn = truncated(widthValue * 0.5);
	const float widthFloat = (float)widthValue;
	const int32 baseDisplacement = truncated((widthValue * (double)floatFromBits(0x41A00000)) * 0.5);
	const double factorB = (double)floatFromBits(0x3F333333);
	const float factorA = floatFromBits(0xBF666666);

	int32 *height = _heights.data();
	for (int row = 0; row < _halfHeight; row++) {
		const double ratio = 80.0 / ((double)(2 * row) + 80.0);
		const int32 scaled = truncated((double)baseDisplacement * ratio);
		const double amplitudeScale = (2.0 / ratio) * 0.25;
		const double upper = (double)scaled * (double)factorA;
		const double lower = (double)scaled * factorB;
		const double difference = upper - lower;
		int32 phase = (int32)(((uint32)truncated(difference) + (uint32)centerColumn + (uint32)offset) << 12);
		const int32 step = truncated((((lower + upper) - difference) * (double)floatFromBits(0x45800000)) / (double)widthFloat);
		for (int column = 0; column < _halfWidth; column++) {
			*height++ = truncated((double)_sine[(byte)(phase >> 12)] * amplitudeScale);
			phase = (int32)((uint32)phase + (uint32)step);
		}
	}
}

// The older release keeps more of the numbers as 32 bit floats
void RippleCodec::Ripple::fillHeightsFromRelease3() {
	const int32 offset = phaseOffset();
	const double widthValue = (double)_halfWidth;
	const int32 centerColumn = truncated(0.5 * widthValue);
	const float widthFloat = (float)widthValue;
	const int32 baseDisplacement = truncated((widthValue * (double)floatFromBits(0x41A00000)) * 0.5);
	const float factorB = floatFromBits(0x3F333333);
	const float factorA = floatFromBits(0xBF666666);
	const float baseFloat = (float)(double)baseDisplacement;

	int32 *height = _heights.data();
	for (int row = 0; row < _halfHeight; row++) {
		const double ratio = 80.0 / ((double)(2 * row) + 80.0);
		const int32 scaled = truncated((double)baseFloat * ratio);
		const float amplitude = (float)((2.0 / ratio) * 0.25);
		const double scaledValue = (double)scaled;
		const double upper = (double)factorA * scaledValue;
		const double lower = scaledValue * (double)factorB;
		const double difference = upper - lower;
		uint32 phase = ((uint32)offset + (uint32)truncated(difference) + (uint32)centerColumn) << 12;
		const int32 step = truncated((((lower + upper) - difference) / (double)widthFloat) * (double)floatFromBits(0x45800000));
		for (int column = 0; column < _halfWidth; column++) {
			*height++ = truncated((double)_sine[(phase & 0xFF000) >> 12] * (double)amplitude);
			phase += (uint32)step;
		}
	}
}

// For every pixel of the half size field, where its four pixels of the picture are taken from: the
// place that the slope of the height points to, kept inside the picture. The pixel between two of
// them takes the middle of the places of the two.
void RippleCodec::Ripple::buildDisplacement() {
	const int rowInts = 2 * _halfWidth;
	for (int row = 0; row < _halfHeight; row++) {
		for (int column = 0; column < _halfWidth; column++) {
			const int index = row * _halfWidth + column;
			const int32 center = _heights[index];
			const int32 deltaY = row < _halfHeight - 1 ? _heights[index + _halfWidth] - center : center - _heights[row > 0 ? index - _halfWidth : index];
			const int32 deltaX = column < _halfWidth - 1 ? _heights[index + 1] - center : center - _heights[column > 0 ? index - 1 : index];
			int32 sourceX = 2 * column - (deltaX >> 15);
			int32 sourceY = 2 * row - (deltaY >> 15);
			if (sourceX < 0)
				sourceX = 0;

			if (sourceY < 0)
				sourceY = 0;

			if (!(_width > sourceX))
				sourceX = _width - 1;

			if (!(_height > sourceY))
				sourceY = _height - 1;

			_sourceColumns[index] = sourceX;
			_sourceRows[index] = sourceY;
		}
	}

	for (int row = 0; row < _halfHeight; row++) {
		int32 *upper = &_displacement[row * 2 * rowInts];
		int32 *lower = upper + rowInts;
		int32 previousX = _sourceColumns[row * _halfWidth];
		for (int column = 0; column < _halfWidth; column++) {
			const int index = row * _halfWidth + column;
			const int32 currentX = _sourceColumns[index];
			const int32 middleX = (currentX + previousX) >> 1;
			const int32 previousRowY = row > 0 ? _sourceRows[index - _halfWidth] : _sourceRows[index];
			const int32 currentY = _sourceRows[index];
			const int32 upperStart = (((currentY + previousRowY) & -2) >> 1) * _width;
			const int32 lowerStart = currentY * _width;
			upper[2 * column] = middleX + upperStart;
			upper[2 * column + 1] = upperStart + currentX;
			lower[2 * column] = middleX + lowerStart;
			lower[2 * column + 1] = lowerStart + currentX;
			previousX = currentX;
		}
	}
}

// A pixel of the picture: 8, 16 or 32 bits
uint32 readPixel(const byte *pixel, int pixelBytes) {
	if (pixelBytes == 1)
		return *pixel;

	return pixelBytes == 2 ? READ_UINT16(pixel) : READ_UINT32(pixel);
}

void writePixel(byte *pixel, int pixelBytes, uint32 value) {
	if (pixelBytes == 1)
		*pixel = (byte)value;
	else if (pixelBytes == 2)
		WRITE_UINT16(pixel, (uint16)value);
	else
		WRITE_UINT32(pixel, value);
}

void RippleCodec::Ripple::copyFrom(const Graphics::Surface &surface) {
	const int width = MIN(_width, (int)surface.w);
	const int height = MIN(_height, (int)surface.h);
	const int pixelBytes = surface.format.bytesPerPixel;
	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(surface.getBasePtr(0, y));
		for (int x = 0; x < width; x++)
			_copy[y * _width + x] = readPixel(from + pixelBytes * x, pixelBytes);
	}
}

void RippleCodec::Ripple::drawAll(Graphics::Surface &surface) const {
	const int pixelBytes = surface.format.bytesPerPixel;
	const int rowInts = 2 * _halfWidth;
	const int width = MIN(_width, (int)surface.w);
	const int height = MIN(_height, (int)surface.h);
	for (int y = 0; y < height; y++) {
		byte *to = static_cast<byte *>(surface.getBasePtr(0, y));
		const int32 *table = &_displacement[y * rowInts];
		for (int x = 0; x < width; x++)
			writePixel(to + pixelBytes * x, pixelBytes, _copy[table[x]]);
	}
}

// The mask: a line of it starts with a token whose top bit is clear (or set when it is the end of
// the line before). The next bits give how many groups of 16 pixels to skip, the last byte a
// signed count: a positive one is that many words of 16 pixels, a negative one repeats the word
// after it. A pixel is moved when its bit is set. A token of 0 ends the mask.
void RippleCodec::Ripple::drawMasked(Graphics::Surface &surface, const byte *mask, uint32 maskSize) const {
	const int rowInts = 2 * _halfWidth;
	const int width = MIN(_width, (int)surface.w);
	const int height = MIN(_height, (int)surface.h);
	const int pixelBytes = surface.format.bytesPerPixel;
	if (maskSize < 8)
		return;

	// The mask is a frame of the Animation codec: its size, a header and the lines
	const int32 headerLength = (int16)READ_BE_UINT16(mask + 4);
	uint32 position = 6;
	int32 skipRows = 0;
	if (headerLength != 0)
		skipRows = READ_BE_UINT16(mask + position);

	position += headerLength;
	int tail = width & 0xF;
	if (tail == 0)
		tail = 16;

	struct Reader {
		const byte *data;
		uint32 size;
		uint32 position;

		uint16 word() {
			if (position + 2 > size) {
				position = size;
				return 0;
			}

			const uint16 value = READ_BE_UINT16(data + position);
			position += 2;
			return value;
		}
	} reader = {mask, maskSize, position};

	uint16 token = reader.word();
	for (int y = 0; y < height; y++) {
		if (skipRows != 0) {
			skipRows--;
			continue;
		}

		token &= 0x7FFF;
		if (token == 0)
			return;

		byte *to = static_cast<byte *>(surface.getBasePtr(0, y));
		const int32 *table = &_displacement[y * rowInts];
		int column = 0;

		// The pixels of a word of the mask, the top bit first
		struct Run {
			byte *to;
			const int32 *table;
			const uint32 *copy;
			int &column;
			int width;
			int pixelBytes;

			void put(uint16 word, int count) {
				for (int i = 0; i < count; i++, column++) {
					if ((int16)word < 0 && column < width)
						writePixel(to + pixelBytes * column, pixelBytes, copy[table[column]]);

					word = (uint16)(word << 1);
				}
			}
		} run = {to, table, _copy.data(), column, width, pixelBytes};

		for (;;) {
			column += ((token >> 4) & 0xFFF0);
			const int16 count = (int8)(token & 0xFF);
			uint16 word;
			if (count >= 0) {
				for (int pending = count - 2; pending >= 0; pending--)
					run.put(reader.word(), 16);

				word = reader.word();
			} else {
				uint16 repeats = (uint16)~(uint16)count;
				if (repeats == 0) {
					token = reader.word();
					if ((int16)token >= 0)
						continue;

					break;
				}

				repeats--;
				word = reader.word();
				do {
					run.put(word, 16);
					repeats--;
				} while ((int16)repeats >= 0);
			}

			token = reader.word();
			if ((int16)token < 0) {
				run.put(word, tail);
				break;
			}

			run.put(word, 16);
		}
	}
}

void RippleCodec::Ripple::render(Graphics::Surface &surface, const byte *mask, uint32 maskSize) {
	fillHeights();
	_frame++;
	buildDisplacement();
	copyFrom(surface);
	if (mask)
		drawMasked(surface, mask, maskSize);
	else
		drawAll(surface);
}

ComponentResult RippleCodec::open(ComponentInstance *instance) {
	setStorage(instance, nullptr);
	return kNoErr;
}

void RippleCodec::close(ComponentInstance *instance) {
	delete static_cast<Ripple *>(storage(instance));
	setStorage(instance, nullptr);
}

ComponentResult RippleCodec::getCodecInfo(ComponentInstance *instance, CodecInfo &info) {
	info = CodecInfo();
	info.typeName = "Ripple";
	info.vendor = MKTAG('a', 'p', 'p', 'l');
	return kNoErr;
}

ComponentResult RippleCodec::preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) {
	wants = CodecWants();
	wants.extendWidth = 0;
	wants.extendHeight = 0;
	wants.bandMin = (uint16)frame.description->video.height;
	wants.bandInc = wants.bandMin;
	wants.flags = kIcmWantsDestinationPixels | kIcmCanRemapColor;

	// The ripple works on the pixels of the destination in their own format when they have 8, 16
	// or 32 bits, and on 32 bit ones for the others
	const OSType destination = frame.destinationFormat;
	const bool direct = destination == kPixel8Indexed || destination == kPixel16LE555 || destination == kPixel16LE565 || destination == kPixel32BGRA || destination == kPixel32ARGB ||
		destination == kPixel32ABGR || destination == kPixel32RGBA;
	wants.pixelFormats.push_back(direct ? destination : (OSType)kPixel32BGRA);
	return kNoErr;
}

ComponentResult RippleCodec::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	if (!frame.destination || !frame.description)
		return kParamErr;

	Graphics::Surface &surface = *frame.destination;

	// The rectangle of the frame; the destination when there is none. A frame that is a container
	// of atoms (its mask is a picture) is not drawn with its mask.
	int width = surface.w;
	int height = surface.h;
	const byte *mask = nullptr;
	uint32 maskSize = 0;
	const bool container = frame.data && frame.size >= 0x20 && memcmp(frame.data + 16, "sean", 4) == 0;
	if (frame.data && frame.size >= 8 && !container) {
		width = (int16)READ_BE_UINT16(frame.data + 6) - (int16)READ_BE_UINT16(frame.data + 2);
		height = (int16)READ_BE_UINT16(frame.data + 4) - (int16)READ_BE_UINT16(frame.data);
		if (frame.size > 8) {
			mask = frame.data + 8;
			maskSize = frame.size - 8;
		}
	}

	if (width <= 0 || height <= 0)
		return kNoErr;

	Ripple *ripple = static_cast<Ripple *>(storage(instance));
	if (!ripple) {
		ripple = new Ripple(width, height, _version);
		setStorage(instance, ripple);
	}

	ripple->render(surface, mask, maskSize);

	// The water moves on: the picture is drawn again with the next frame of the ripple
	completion = 3 | kCompletionUpdateOnTimeChange;
	if (_version >= kVersion4_12)
		completion |= kCompletionUpdateOnNextIdle;

	return kNoErr;
}

} // End of anonymous namespace

ImageCodec *createRippleCodec(Version version) {
	return new RippleCodec(version);
}

} // End of namespace QuickTimeModern
