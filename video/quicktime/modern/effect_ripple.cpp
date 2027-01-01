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
	ComponentResult hitTestData(ComponentInstance *instance, int x, int y, uint32 hitFlags, bool &hit) override;

private:
	// The state of a sequence
	class Ripple {
	public:
		Ripple(int width, int height, Version version);

		// Make the next frame of the ripple into the pixels of the surface
		void render(Graphics::Surface &surface, const byte *mask, uint32 maskSize);

		// A drop falls at a point of the picture, which starts a wave that runs out
		void addDrop(int x, int y);

	private:
		static const int kDropCapacity = 30;
		static const int kProfileCount = 60;
		static const int kWindowWidth = 180;
		static const int kWindowHeight = 60;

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

		// The drops: the frame at which each fell and where, as the fractions of the size of the picture
		float _dropX[kDropCapacity];
		float _dropY[kDropCapacity];
		int32 _dropFrame[kDropCapacity];
		int _dropNext;

		// The wave of a drop at each age, found when the first frame is made
		bool _wavesBuilt;
		float _waveTimeStep;
		float _radiusScale;
		int32 _profileLength;
		Common::Array<int32> _radius;              // For each pixel of the window of a wave, its distance from the centre.
		Common::Array<float> _radiusFraction;
		Common::Array<float> _profiles;            // One profile for each age, one after the other.
		int32 _profileRadiusX[kProfileCount];      // How far each profile reaches in the window, across and down.
		int32 _profileRadiusY[kProfileCount];

		void buildSineTable();
		int32 phaseOffset() const;
		void fillHeights();
		void fillHeightsFromRelease3();
		void fillHeightsFromRelease4();
		void buildDisplacement();
		void buildWaves();
		void buildWaveProfile(int timeStep, float *profile, int32 &radiusX, int32 &radiusY) const;
		void addDropsToHeights();
		void applyDrop(float dropX, float dropY, const float *profile, int32 radiusX, int32 radiusY);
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
		_halfHeight((height + 1) >> 1), _version(version), _frame(0), _dropNext(0), _wavesBuilt(false), _waveTimeStep(floatFromBits(0x40000000)),
		_radiusScale(floatFromBits(0x40400000)), _profileLength(0) {
	for (int i = 0; i < kDropCapacity; i++) {
		_dropX[i] = 0.0f;
		_dropY[i] = 0.0f;
		_dropFrame[i] = -1000000;
	}

	for (int i = 0; i < kProfileCount; i++)
		_profileRadiusX[i] = _profileRadiusY[i] = 0;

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
// The original fills the source tables from the slope of the heights, with the edge rows and columns held to the nearest ones, and then
// takes the middle of two source places for the rows of the displacement. The numbers are the same; the tests of the row are made once
// for each row and not for each pixel.
void RippleCodec::Ripple::buildDisplacement() {
	const int rowInts = 2 * _halfWidth;
	const int32 *heights = _heights.data();
	int32 *sourceColumns = _sourceColumns.data();
	int32 *sourceRows = _sourceRows.data();

	for (int row = 0; row < _halfHeight; row++) {
		const int32 *line = heights + row * _halfWidth;
		int32 *columnsOut = sourceColumns + row * _halfWidth;
		int32 *rowsOut = sourceRows + row * _halfWidth;

		// The rows above the last look down, the last one looks at the row above it
		const bool below = row < _halfHeight - 1;
		const int32 *other = below ? line + _halfWidth : (row > 0 ? line - _halfWidth : line);

		for (int column = 0; column < _halfWidth; column++) {
			const int32 center = line[column];
			const int32 deltaY = below ? other[column] - center : center - other[column];
			int32 deltaX;
			if (column < _halfWidth - 1)
				deltaX = line[column + 1] - center;
			else
				deltaX = center - line[column > 0 ? column - 1 : column];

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

			columnsOut[column] = sourceX;
			rowsOut[column] = sourceY;
		}
	}

	for (int row = 0; row < _halfHeight; row++) {
		int32 *upper = &_displacement[row * 2 * rowInts];
		int32 *lower = upper + rowInts;
		const int32 *columnsIn = sourceColumns + row * _halfWidth;
		const int32 *rowsIn = sourceRows + row * _halfWidth;
		const int32 *rowsAbove = row > 0 ? rowsIn - _halfWidth : rowsIn;
		int32 previousX = columnsIn[0];
		for (int column = 0; column < _halfWidth; column++) {
			const int32 currentX = columnsIn[column];
			const int32 middleX = (currentX + previousX) >> 1;
			const int32 previousRowY = rowsAbove[column];
			const int32 currentY = rowsIn[column];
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

// The bits of a number of 32 bits
int32 bitsOf(float value) {
	int32 bits;
	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

// The waves of the drops are found once: the distance of each pixel of the window of a wave from its centre, and the profile of the wave at each
// age, the height of the water by the distance from the centre
void RippleCodec::Ripple::buildWaves() {
	_wavesBuilt = true;
	_profileLength = truncated(sqrt(64800.0)) / 2 + 8;
	_radius.resize(kWindowWidth * kWindowHeight);
	_radiusFraction.resize(kWindowWidth * kWindowHeight);

	int index = 0;
	for (int y = 0; y < kWindowHeight; y++) {
		const int32 scaledY = truncated((double)(y - kWindowHeight / 2) * (double)_radiusScale);
		const int32 scaledYSquared = (int32)((uint32)scaledY * (uint32)scaledY);
		for (int x = 0; x < kWindowWidth; x++) {
			const int32 dx = x - kWindowWidth / 2;
			const int32 squaredDistance = (int32)((uint32)(dx * dx) + (uint32)scaledYSquared);
			const double distance = sqrt((double)squaredDistance);
			_radius[index] = truncated(floor(distance));
			_radiusFraction[index] = (float)(distance - floor(distance));
			index++;
		}
	}

	_profiles.resize(kProfileCount * _profileLength);
	for (int step = 0; step < kProfileCount; step++)
		buildWaveProfile(step, &_profiles[step * _profileLength], _profileRadiusX[step], _profileRadiusY[step]);
}

// The wave that a drop makes when it is timeStep steps old: a ring that runs out from its centre, lower and wider as it goes. The first
// release keeps more of the numbers as floats.
void RippleCodec::Ripple::buildWaveProfile(int timeStep, float *profile, int32 &radiusX, int32 &radiusY) const {
	const double elapsed = (double)timeStep * (double)_waveTimeStep;
	const float elapsedFloat = (float)elapsed;
	const float position = (float)(elapsed + 1.0);
	int32 lastNonZero = 0;

	if (_version >= kVersion4_12) {
		const double widthValue = (double)kWindowWidth;
		double fadeValue = 1.0 - ((double)position / (widthValue * 0.5));
		if (!(fadeValue >= 0.0))
			fadeValue = 0.0;

		const float spread = (float)(sqrt(widthValue / (double)position) * fadeValue);
		const double falloffRoot = sqrt((double)position / widthValue) * 15.0 + 1.0;
		const float falloff = (float)(1.0 / (falloffRoot + falloffRoot));
		const float frequency = (float)((100.5309648 / widthValue) * 0.5);
		const float amplitude = (float)((widthValue * 419430.4) * 0.1);

		for (int32 index = 0; index < _profileLength; index++) {
			double distance = ((double)index - (double)position) * (double)falloff;
			if (distance < 0.0 || distance != distance)
				distance = -distance;

			if (distance > 1.0)
				distance = 1.0;

			const double distanceTerm = 1.0 - distance;
			double height = distanceTerm * ((((double)amplitude * (double)falloff) * (double)spread) * distanceTerm);
			if (height < 0.0 || height != height)
				height = 0.0;

			if (!(height > 0.0)) {
				profile[index] = 0.0f;
			} else {
				lastNonZero = index;
				profile[index] = (float)(sin(((double)index - (double)elapsedFloat * 1.2) * (double)frequency) * height);
			}
		}
	} else {
		const float widthFloat = (float)kWindowWidth;
		const double widthValue = (double)widthFloat;
		const double fadeValue = 1.0 - ((double)position / (widthValue * 0.5));
		float fade = (float)fadeValue;
		if (!(fadeValue >= 0.0))
			fade = 0.0f;

		const float spread = (float)(sqrt(widthValue / (double)position) * (double)fade);
		const float falloff = (float)(1.0 / ((sqrt((double)position / widthValue) * 15.0 + 1.0) * 2.0));
		const float frequency = (float)((100.5309648 / widthValue) * 0.5);
		const float amplitude = (float)((widthValue * 419430.4) * 0.1);

		for (int32 index = 0; index < _profileLength; index++) {
			const double rawDistance = ((double)index - (double)position) * (double)falloff;
			float distance = (float)rawDistance;
			if (rawDistance < 0.0)
				distance = -distance;

			if (bitsOf(distance) > 0x3F800000)
				distance = 1.0f;

			const double distanceTerm = 1.0 - (double)distance;
			double envelope = distanceTerm * distanceTerm;
			envelope = envelope * (double)spread;
			envelope = envelope * (double)amplitude;
			envelope = envelope * (double)falloff;
			float height = (float)envelope;
			if (envelope < 0.0)
				height = 0.0f;

			if (!((double)height > 0.0)) {
				profile[index] = 0.0f;
			} else {
				lastNonZero = index;
				profile[index] = (float)(sin((((double)elapsedFloat * -1.2) + (double)index) * (double)frequency) * (double)height);
			}
		}
	}

	radiusX = lastNonZero;
	radiusY = truncated(((double)lastNonZero / (double)_radiusScale) + 1.0);
	if (radiusX > kWindowWidth / 2)
		radiusX = kWindowWidth / 2;

	if (radiusY > kWindowHeight / 2)
		radiusY = kWindowHeight / 2;
}

// The waves of the drops that are still running are added to the heights that the frame has
void RippleCodec::Ripple::addDropsToHeights() {
	if (!_wavesBuilt)
		buildWaves();

	for (int drop = 0; drop < kDropCapacity; drop++) {
		const int32 age = _frame - _dropFrame[drop];
		if (age >= 0 && age < kProfileCount)
			applyDrop(_dropX[drop], _dropY[drop], &_profiles[age * _profileLength], _profileRadiusX[age], _profileRadiusY[age]);
	}
}

// Add the wave of a drop to the heights of the half size field, round the place where it fell
void RippleCodec::Ripple::applyDrop(float dropX, float dropY, const float *profile, int32 radiusX, int32 radiusY) {
	const int32 centerX = truncated((double)_halfWidth * (double)dropX);
	const int32 centerY = truncated((double)_halfHeight * (double)dropY);
	const int32 windowLeft = centerX - kWindowWidth / 2;
	const int32 windowTop = centerY - kWindowHeight / 2;
	int32 left = centerX - radiusX;
	int32 right = centerX + radiusX;
	int32 top = centerY - radiusY;
	int32 bottom = radiusY + centerY;

	if (left < 0)
		left = 0;

	if (right >= _halfWidth)
		right = _halfWidth - 1;

	if (top < 0)
		top = 0;

	if (bottom >= _halfHeight)
		bottom = _halfHeight - 1;

	if (bottom <= top || right <= left)
		return;

	for (int32 y = top; y < bottom; y++) {
		int32 windowIndex = (y - windowTop) * kWindowWidth - windowLeft + left;
		int32 *height = &_heights[y * _halfWidth + left];
		for (int32 x = left; x < right; x++) {
			const float *ring = profile + _radius[windowIndex];
			const float inner = ring[0];
			const float outer = ring[1];
			if (!(outer < inner) && !(outer > inner)) {
				double value = (double)*height;
				value = value + (double)inner;
				*height = truncated(value);
			} else {
				double value = ((double)outer - (double)inner) * (double)_radiusFraction[windowIndex];
				value = value + (double)*height;
				value = value + (double)inner;
				*height = truncated(value);
			}

			windowIndex++;
			height++;
		}
	}
}

void RippleCodec::Ripple::addDrop(int x, int y) {
	_dropFrame[_dropNext] = _frame;
	_dropX[_dropNext] = (float)((double)x / (double)_width);
	_dropY[_dropNext] = (float)((double)y / (double)_height);
	_dropNext = (_dropNext + 1) % kDropCapacity;
}

// A pixel of the picture: 8, 16 or 32 bits
void writePixel(byte *pixel, int pixelBytes, uint32 value) {
	if (pixelBytes == 1)
		*pixel = (byte)value;
	else if (pixelBytes == 2)
		WRITE_UINT16(pixel, (uint16)value);
	else
		WRITE_UINT32(pixel, value);
}

// The original takes the pixel size of the destination once (8, 16 or 32 bits) and runs a loop of its own for each, with no test of the
// size for each pixel. The two loops that follow have the same shape.
void RippleCodec::Ripple::copyFrom(const Graphics::Surface &surface) {
	const int width = MIN(_width, (int)surface.w);
	const int height = MIN(_height, (int)surface.h);
	const int pixelBytes = surface.format.bytesPerPixel;
	for (int y = 0; y < height; y++) {
		const byte *from = (const byte *)surface.getBasePtr(0, y);
		uint32 *to = &_copy[y * _width];
		if (pixelBytes == 1) {
			for (int x = 0; x < width; x++)
				to[x] = from[x];
		} else if (pixelBytes == 2) {
			for (int x = 0; x < width; x++)
				to[x] = READ_UINT16(from + 2 * x);
		} else {
			for (int x = 0; x < width; x++)
				to[x] = READ_UINT32(from + pixelBytes * x);
		}
	}
}

void RippleCodec::Ripple::drawAll(Graphics::Surface &surface) const {
	const int pixelBytes = surface.format.bytesPerPixel;
	const int rowInts = 2 * _halfWidth;
	const int width = MIN(_width, (int)surface.w);
	const int height = MIN(_height, (int)surface.h);
	const uint32 *copy = _copy.data();
	for (int y = 0; y < height; y++) {
		byte *to = (byte *)surface.getBasePtr(0, y);
		const int32 *table = &_displacement[y * rowInts];
		if (pixelBytes == 1) {
			for (int x = 0; x < width; x++)
				to[x] = (byte)copy[table[x]];
		} else if (pixelBytes == 2) {
			for (int x = 0; x < width; x++)
				WRITE_UINT16(to + 2 * x, (uint16)copy[table[x]]);
		} else {
			for (int x = 0; x < width; x++)
				WRITE_UINT32(to + pixelBytes * x, copy[table[x]]);
		}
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

		byte *to = (byte *)surface.getBasePtr(0, y);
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
	addDropsToHeights();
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
	delete (Ripple *)storage(instance);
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

	Ripple *ripple = (Ripple *)storage(instance);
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

// Every point of the picture is a hit; a click also lets a drop fall there
ComponentResult RippleCodec::hitTestData(ComponentInstance *instance, int x, int y, uint32 hitFlags, bool &hit) {
	Ripple *ripple = (Ripple *)storage(instance);
	if (ripple && (hitFlags & 8))
		ripple->addDrop(x, y);

	hit = true;
	return kNoErr;
}

} // End of anonymous namespace

ImageCodec *createRippleCodec(Version version) {
	return new RippleCodec(version);
}

} // End of namespace QuickTimeModern
