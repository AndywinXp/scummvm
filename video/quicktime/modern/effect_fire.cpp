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
#include "common/ptr.h"
#include "common/util.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The colours of the flames from the coldest heat to the hottest: red, green and blue.
const byte kFirePalette[256][3] = {
	{255, 215, 255}, {255, 215, 255}, {255, 215, 255}, {255, 215, 255},
	{255, 215, 255}, {255, 215, 255}, {255, 215, 255}, {255, 215, 255},
	{255, 215, 255}, {255, 215, 255}, {255, 215, 255}, {255, 215, 255},
	{255, 215, 255}, {255, 215, 255}, {255, 215, 255}, {255, 215, 255},
	{255, 215, 255}, {255, 215, 255}, {255, 215, 255}, {255, 215, 255},
	{255, 215, 255}, {255, 215, 255}, {255, 215, 255}, {255, 215, 255},
	{255, 215, 254}, {255, 215, 254}, {255, 215, 250}, {255, 215, 250},
	{255, 215, 246}, {255, 215, 246}, {255, 215, 242}, {255, 215, 242},
	{255, 215, 238}, {255, 215, 238}, {255, 215, 234}, {255, 215, 234},
	{255, 215, 230}, {255, 215, 230}, {255, 215, 226}, {255, 215, 226},
	{255, 215, 222}, {255, 215, 222}, {255, 215, 218}, {255, 215, 218},
	{255, 215, 214}, {255, 215, 214}, {255, 215, 210}, {255, 215, 210},
	{255, 215, 206}, {255, 215, 206}, {255, 215, 202}, {255, 215, 202},
	{255, 215, 198}, {255, 215, 198}, {255, 215, 194}, {255, 215, 194},
	{255, 215, 190}, {255, 215, 190}, {255, 215, 186}, {255, 215, 186},
	{255, 215, 182}, {255, 215, 182}, {255, 215, 178}, {255, 215, 178},
	{255, 215, 174}, {255, 215, 174}, {255, 215, 170}, {255, 215, 170},
	{255, 215, 166}, {255, 215, 166}, {255, 215, 162}, {255, 215, 162},
	{255, 215, 158}, {255, 215, 158}, {255, 215, 154}, {255, 215, 154},
	{255, 215, 150}, {255, 215, 150}, {255, 215, 146}, {255, 215, 146},
	{255, 215, 142}, {255, 215, 142}, {255, 215, 138}, {255, 215, 138},
	{255, 215, 134}, {255, 215, 134}, {255, 215, 130}, {255, 215, 130},
	{255, 215, 126}, {255, 215, 126}, {255, 215, 122}, {255, 215, 122},
	{255, 215, 118}, {255, 215, 118}, {255, 215, 114}, {255, 215, 114},
	{255, 215, 110}, {255, 215, 110}, {255, 215, 106}, {255, 215, 106},
	{255, 215, 102}, {255, 215, 102}, {255, 215, 98}, {255, 215, 98},
	{255, 213, 94}, {255, 213, 94}, {255, 209, 90}, {255, 209, 90},
	{255, 205, 86}, {255, 205, 86}, {255, 201, 82}, {255, 201, 82},
	{255, 197, 78}, {255, 197, 78}, {255, 193, 74}, {255, 193, 74},
	{255, 189, 70}, {255, 189, 70}, {255, 185, 66}, {255, 185, 66},
	{255, 181, 62}, {255, 181, 62}, {255, 177, 58}, {255, 177, 58},
	{255, 173, 54}, {255, 173, 54}, {255, 169, 50}, {255, 169, 50},
	{255, 165, 46}, {255, 165, 46}, {255, 161, 42}, {255, 161, 42},
	{255, 157, 38}, {255, 157, 38}, {255, 153, 34}, {255, 153, 34},
	{255, 149, 30}, {255, 149, 30}, {255, 145, 26}, {255, 145, 26},
	{255, 141, 22}, {255, 141, 22}, {255, 137, 18}, {252, 137, 18},
	{244, 133, 14}, {236, 133, 14}, {233, 130, 16}, {231, 127, 17},
	{229, 124, 19}, {227, 121, 21}, {224, 119, 22}, {222, 116, 24},
	{219, 113, 25}, {217, 111, 27}, {215, 108, 28}, {212, 106, 30},
	{210, 103, 31}, {207, 101, 32}, {205, 99, 34}, {202, 97, 35},
	{199, 95, 36}, {197, 92, 37}, {194, 90, 39}, {192, 88, 40},
	{189, 86, 41}, {186, 85, 42}, {184, 83, 43}, {181, 81, 44},
	{178, 79, 45}, {176, 78, 46}, {173, 76, 46}, {170, 74, 47},
	{168, 73, 48}, {165, 71, 49}, {162, 70, 49}, {159, 68, 50},
	{157, 67, 51}, {154, 66, 51}, {151, 64, 52}, {149, 63, 52},
	{146, 62, 53}, {143, 60, 53}, {141, 59, 53}, {138, 58, 54},
	{135, 57, 54}, {133, 56, 54}, {130, 55, 54}, {128, 54, 54},
	{125, 53, 55}, {122, 52, 55}, {120, 51, 55}, {117, 50, 55},
	{115, 49, 55}, {112, 48, 55}, {110, 47, 54}, {107, 47, 54},
	{105, 46, 54}, {102, 45, 54}, {100, 44, 54}, {97, 43, 53},
	{95, 43, 53}, {93, 42, 52}, {90, 41, 52}, {88, 41, 52},
	{86, 40, 51}, {83, 39, 51}, {81, 38, 50}, {79, 38, 49},
	{77, 37, 49}, {74, 36, 48}, {72, 36, 48}, {70, 35, 47},
	{68, 35, 46}, {66, 34, 45}, {64, 33, 45}, {62, 33, 44},
	{60, 32, 43}, {58, 31, 42}, {56, 31, 41}, {54, 30, 40},
	{52, 29, 39}, {50, 29, 38}, {48, 28, 37}, {46, 27, 36},
	{44, 27, 35}, {43, 26, 34}, {41, 25, 33}, {39, 25, 32},
	{37, 24, 31}, {36, 23, 30}, {34, 23, 29}, {32, 22, 28},
	{31, 21, 27}, {29, 20, 26}, {28, 20, 25}, {26, 19, 23},
	{25, 18, 22}, {23, 17, 21}, {22, 16, 20}, {20, 16, 19},
	{19, 15, 17}, {17, 14, 16}, {16, 13, 15}, {15, 12, 14},
	{13, 11, 13}, {12, 10, 11}, {11, 9, 10}, {9, 8, 9},
	{8, 7, 8}, {7, 6, 7}, {5, 5, 5}, {4, 4, 4},
	{3, 3, 3}, {2, 2, 2}, {1, 1, 1}, {0, 0, 0},
};

// The parameters that a frame may carry, the ones that the flames have when it carries none
const OSType kTagReset = MKTAG('r', 's', 'e', 't');
const OSType kTagSpread = MKTAG('s', 'p', 'r', 'd');
const OSType kTagDecay = MKTAG('d', 'e', 'c', 'y');
const OSType kTagWater = MKTAG('w', 'a', 't', 'r');
const OSType kTagData = MKTAG('d', 'a', 't', 'a');

// The ways that the codec writes a pixel
enum Layout {
	kLayoutNone,
	kLayoutBE555,
	kLayoutLE555,
	kLayoutLE565,
	kLayoutARGB,
	kLayoutBGRA,
	kLayoutABGR,
	kLayoutRGBA,
	kLayoutBGR24
};

Layout layoutOf(OSType format) {
	switch (format) {
	case kPixel16BE555:
		return kLayoutBE555;
	case kPixel16LE555:
		return kLayoutLE555;
	case kPixel16LE565:
		return kLayoutLE565;
	case kPixel32ARGB:
		return kLayoutARGB;
	case kPixel32BGRA:
		return kLayoutBGRA;
	case kPixel32ABGR:
		return kLayoutABGR;
	case kPixel32RGBA:
		return kLayoutRGBA;
	case kPixel24BGR:
		return kLayoutBGR24;
	default:
		return kLayoutNone;
	}
}

int bytesOfLayout(Layout layout) {
	switch (layout) {
	case kLayoutBE555:
	case kLayoutLE555:
	case kLayoutLE565:
		return 2;
	case kLayoutBGR24:
		return 3;
	case kLayoutNone:
		return 0;
	default:
		return 4;
	}
}

// A remainder that the processor of the original makes: it stops the program on a divisor of 0,
// here it leaves 0
uint32 remainderOf(uint32 value, uint32 divisor) {
	return divisor ? value % divisor : 0;
}

// The next number of the sequence that moves the flames: a turn by one bit that flips a few bits
// when the bit that came round is set
uint32 nextRandom(uint32 seed) {
	const uint32 turned = (seed << 31) | (seed >> 1);
	return turned ^ (((uint32)((int32)turned >> 31)) & 0x23000000);
}

// The colour of a 32 bit pixel as a number 0xAARRGGBB
uint32 loadColor(Layout layout, const byte *pixel) {
	switch (layout) {
	case kLayoutARGB:
		return READ_BE_UINT32(pixel);
	case kLayoutBGRA:
		return READ_LE_UINT32(pixel);
	case kLayoutABGR:
		return ((uint32)pixel[0] << 24) | ((uint32)pixel[3] << 16) | ((uint32)pixel[2] << 8) | pixel[1];
	default:
		return ((uint32)pixel[3] << 24) | ((uint32)pixel[0] << 16) | ((uint32)pixel[1] << 8) | pixel[2];
	}
}

void storeColor(Layout layout, byte *pixel, uint32 color) {
	const byte alpha = (byte)(color >> 24);
	const byte red = (byte)(color >> 16);
	const byte green = (byte)(color >> 8);
	const byte blue = (byte)color;
	switch (layout) {
	case kLayoutARGB:
		pixel[0] = alpha;
		pixel[1] = red;
		pixel[2] = green;
		pixel[3] = blue;
		break;
	case kLayoutBGRA:
		pixel[0] = blue;
		pixel[1] = green;
		pixel[2] = red;
		pixel[3] = alpha;
		break;
	case kLayoutABGR:
		pixel[0] = alpha;
		pixel[1] = blue;
		pixel[2] = green;
		pixel[3] = red;
		break;
	default:
		pixel[0] = red;
		pixel[1] = green;
		pixel[2] = blue;
		pixel[3] = alpha;
		break;
	}
}

// A 15 bit colour as the 16 bit pixel of a layout, and back
uint16 loadColor555(Layout layout, const byte *pixel) {
	switch (layout) {
	case kLayoutBE555:
		return READ_BE_UINT16(pixel);
	case kLayoutLE555:
		return READ_LE_UINT16(pixel);
	default: {
		const uint16 raw = READ_LE_UINT16(pixel);
		return (uint16)(((raw >> 1) & 0x7FE0) | (raw & 0x1F));
	}
	}
}

void storeColor555(Layout layout, byte *pixel, uint16 color) {
	switch (layout) {
	case kLayoutBE555:
		WRITE_BE_UINT16(pixel, color);
		break;
	case kLayoutLE555:
		WRITE_LE_UINT16(pixel, color);
		break;
	default:
		// The 5 bits of green gain a sixth one from the lowest bit of the pixel before
		WRITE_LE_UINT16(pixel, (uint16)(((color << 1) & ~0x3F) | (color & 0x3F)));
		break;
	}
}

// The flames of a sequence: a map of heats that a random walk moves up, and the colours that the
// heats have
class Flames {
public:
	Flames(int width, int height, OSType format, bool blend, Version version);

	int width() const { return _width; }
	int height() const { return _height; }
	OSType format() const { return _format; }
	bool blend() const { return _blend; }

	void setRates(uint32 reset, uint32 spread, uint32 decay, uint32 water);

	// Move the flames one step and paint them into the surface.
	void advance(Graphics::Surface &surface);

	// The number of the frame whose parameters the flames have, 0 before the first
	int32 frameNumber;

private:
	int _width;
	int _height;
	OSType _format;
	bool _blend;
	Layout _layout;
	uint32 _seed;
	uint32 _resetRate;
	uint32 _spreadRate;
	uint32 _decayRate;
	uint32 _waterRate;
	Common::Array<byte> _map;      // The heat of each pixel, 255 being cold; the last row feeds the fire.
	uint16 _palette16[256];        // The colours as 15 bit numbers.
	uint32 _palette32[256];        // The colours with their opacity as 0xAARRGGBB.

	void spreadHeat(uint32 &random);
	void feedFuel(uint32 &random);
	void paint(Graphics::Surface &surface) const;
	void paintPlain(byte *pixel, uint index) const;
	void paintBlended(byte *pixel, uint32 color) const;
	void blend32(byte *pixel, uint32 color) const;
	void blend16(byte *pixel, uint32 color) const;
	void blend24(byte *pixel, uint32 color) const;
};

Flames::Flames(int width, int height, OSType format, bool blend, Version version) : frameNumber(0), _width(width), _height(height),
		_format(format), _blend(blend), _layout(layoutOf(format)), _resetRate(0), _spreadRate(10), _decayRate(8), _waterRate(1) {
	// QuickTime 3 and 5.0.2 start the sequence from the number that the system keeps as the seed of
	// its random numbers, which holds all ones; 4.1.2 starts it from 0
	_seed = version == kVersion4_12 ? 0 : 0xFFFFFFFF;

	_map.resize((uint)(width * height));
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++)
			_map[(uint)(y * width + x)] = y == height - 1 ? 127 : 0xFF;
	}

	for (uint i = 0; i < 256; i++) {
		const uint red = kFirePalette[i][0];
		const uint green = kFirePalette[i][1];
		const uint blue = kFirePalette[i][2];
		_palette16[i] = (uint16)(((red & 0xF8) << 7) | ((green & 0xF8) << 2) | ((blue & 0xF8) >> 3));

		// The flames are opaque up to a quarter of the heats and fade out above; the last colour is clear
		uint32 alpha = 0;
		if (i != 255)
			alpha = i > 64 ? (uint32)(63 - (int)i) << 24 : 0xFF000000;

		_palette32[i] = (red << 16) | alpha | (green << 8) | blue;
	}
}

void Flames::setRates(uint32 reset, uint32 spread, uint32 decay, uint32 water) {
	_resetRate = reset;
	_spreadRate = spread;
	_decayRate = decay;
	_waterRate = water;
}

// A heat that is not cold yet moves up a row, one pixel to the side or not at all, and takes a
// random share of the decay; a cold one makes the pixel above it cold
void Flames::spreadHeat(uint32 &random) {
	const int16 decay = (int16)_decayRate;
	byte *map = _map.data();

	// The first column is cold
	for (int y = 0; y < _height - 1; y++)
		map[y * _width] = 0xFF;

	for (int x = 1; x < _width; x++) {
		for (int y = 1; y < _height; y++) {
			uint16 heat = map[_width * y + x];
			if ((int16)heat < 255 - decay) {
				random = nextRandom(random);
				const int drift = (int)(random & 1);
				const int target = x + ((random & 2) ? -drift : drift);
				if (target >= 0 && target < _width) {
					random = nextRandom(random);
					heat = (uint16)(heat + remainderOf(random, (uint32)(int32)decay));
					map[_width * (y - 1) + target] = (byte)heat;
				}
			} else {
				map[_width * (y - 1) + x] = 0xFF;
			}
		}
	}
}

// The last row of the map is the fuel: it dies down, is lit again in places and smoothed
void Flames::feedFuel(uint32 &random) {
	byte *fuel = _map.data() + _width * (_height - 1);
	const int16 reset = (int16)_resetRate;
	int16 spread = (int16)_spreadRate;

	random = nextRandom(random);
	if (remainderOf(random, (uint32)(256 - (int32)spread)) == 0) {
		random = nextRandom(random);
		const uint32 start = remainderOf(random, (uint32)(_width - 5));

		// A gap of 6 pixels goes out; a row of 5 or fewer would not hold it
		if (_width > 5) {
			for (uint32 x = start; x <= start + 5; x++)
				fuel[x] = 0;
		}
	}

	if (reset && remainderOf(random, (uint32)(25 * (33 - (int32)reset))) == 0) {
		for (int x = 0; x < _width; x++)
			fuel[x] = 0xFF;
	}

	random = nextRandom(random);
	if (remainderOf(random, 257u - _waterRate) == 0) {
		for (int i = 0; i < 10; i++) {
			random = nextRandom(random);
			fuel[random % (uint32)_width] = 0xFF;
		}
	}

	if (!spread)
		spread = 1;

	// The warm fuel cools by a few steps
	for (int x = 0; x < _width; x++) {
		int16 heat = fuel[x];
		if (heat <= 0xCD) {
			random = nextRandom(random);
			heat = (int16)(heat - ((int32)random % 20 + 1));
		} else if (heat < 0xF5) {
			random = nextRandom(random);
			heat = (int16)(heat - remainderOf(random, (uint32)(int32)spread));
		}

		if (heat < 0)
			heat = 0;

		fuel[x] = (byte)heat;
	}

	// One light for each 32 pixels, and its mirror image
	const int16 lights = (int16)(_width / 32);
	for (int i = 0; i < lights; i++) {
		random = nextRandom(random);
		const int position = (int16)remainderOf(random, (uint32)(int32)lights);
		fuel[position] = 0xFF;
		fuel[_width - position - 1] = 0xFF;
	}

	// Every fuel pixel is the average of its two neighbours and itself, left to right
	for (int x = 1; x <= _width - 2; x++) {
		const int16 sum = (int16)((0xFF - fuel[x - 1]) + (0xFF - fuel[x]) + (0xFF - fuel[x + 1]));
		fuel[x] = (byte)(0xFF - (int32)sum / 3);
	}
}

void Flames::advance(Graphics::Surface &surface) {
	uint32 random = _seed;
	spreadHeat(random);
	paint(surface);
	feedFuel(random);
	_seed = random;
}

void Flames::paint(Graphics::Surface &surface) const {
	const int bytes = bytesOfLayout(_layout);
	if (!bytes || surface.format.bytesPerPixel != bytes)
		return;

	const int rows = MIN(_height, (int)surface.h);
	const int columns = MIN(_width, (int)surface.w);
	for (int y = 0; y < rows; y++) {
		byte *pixel = static_cast<byte *>(surface.getBasePtr(0, y));
		const byte *heat = &_map[(uint)(y * _width)];
		for (int x = 0; x < columns; x++, pixel += bytes) {
			if (_blend)
				paintBlended(pixel, _palette32[heat[x]]);
			else
				paintPlain(pixel, heat[x]);
		}
	}
}

// Without the blend the colour is written as it is, with the opacity of the palette
void Flames::paintPlain(byte *pixel, uint index) const {
	switch (_layout) {
	case kLayoutBE555:
	case kLayoutLE555:
	case kLayoutLE565:
		storeColor555(_layout, pixel, _palette16[index]);
		break;
	case kLayoutBGR24:
		pixel[0] = (byte)_palette32[index];
		pixel[1] = (byte)(_palette32[index] >> 8);
		pixel[2] = (byte)(_palette32[index] >> 16);
		break;
	default:
		storeColor(_layout, pixel, _palette32[index]);
		break;
	}
}

void Flames::paintBlended(byte *pixel, uint32 color) const {
	switch (_layout) {
	case kLayoutBE555:
	case kLayoutLE555:
	case kLayoutLE565:
		blend16(pixel, color);
		break;
	case kLayoutBGR24:
		blend24(pixel, color);
		break;
	default:
		blend32(pixel, color);
		break;
	}
}

// The opacity of the colour weighs it against the pixel; a clear colour leaves the pixel as it is.
// The pixels that the blend writes have an alpha of 0.
void Flames::blend32(byte *pixel, uint32 color) const {
	const int alpha = (int)(color >> 24);
	if (alpha == 0xFF) {
		storeColor(_layout, pixel, color & 0xFFFFFF);
		return;
	}

	if (!alpha)
		return;

	const uint32 below = loadColor(_layout, pixel);
	const int inverse = 0xFF - alpha;
	uint32 mixed = 0;
	for (int shift = 0; shift < 24; shift += 8) {
		const int top = (int)((color >> shift) & 0xFF) * alpha + (int)((below >> shift) & 0xFF) * inverse;
		mixed |= (uint32)(top / 255) << shift;
	}

	storeColor(_layout, pixel, mixed);
}

// The colours are mixed in the 8 bit scale of the 5 bit pixels and divided by 2047, a little less
// than the 2040 that would keep white white
void Flames::blend16(byte *pixel, uint32 color) const {
	const int alpha = (int)(color >> 24);
	if (alpha == 0xFF) {
		const uint16 packed = (uint16)(((color & 0xF80000) >> 9) | ((color & 0xF800) >> 6) | ((color & 0xF8) >> 3));
		storeColor555(_layout, pixel, packed);
		return;
	}

	if (!alpha)
		return;

	const uint16 below = loadColor555(_layout, pixel);
	const int inverse = 0xFF - alpha;
	const int red = (int)((below & 0x7C00) >> 7) * inverse + (int)((color >> 16) & 0xFF) * alpha;
	const int green = (int)((below & 0x3E0) >> 2) * inverse + (int)((color >> 8) & 0xFF) * alpha;
	const int blue = (int)(color & 0xFF) * alpha + (int)(below & 0x1F) * inverse * 8;
	storeColor555(_layout, pixel, (uint16)(((red / 2047) << 10) | ((green / 2047) << 5) | (blue / 2047)));
}

// The pixels of 24 bits are mixed in bytes without the division: the products wrap around
void Flames::blend24(byte *pixel, uint32 color) const {
	const int alpha = (int)(color >> 24);
	if (alpha == 0xFF) {
		pixel[0] = (byte)color;
		pixel[1] = (byte)(color >> 8);
		pixel[2] = (byte)(color >> 16);
		return;
	}

	if (!alpha)
		return;

	const int inverse = 0xFF - alpha;
	for (int i = 0; i < 3; i++)
		pixel[i] = (byte)((int)((color >> (8 * i)) & 0xFF) * alpha + pixel[i] * inverse);
}

// A number of the parameters of a frame: the count of the tweens that give it, or the value
bool readParameter(const AtomContainer &parameters, OSType type, uint32 &value) {
	const AtomContainer::Atom atom = parameters.findChildById(0, type, 1);
	const uint count = parameters.countChildren(atom, kTagData);
	if (count) {
		value = count;
		return true;
	}

	byte bytes[4];
	if (parameters.copyData(atom, bytes, 4) < 0)
		return false;

	value = READ_BE_UINT32(bytes);
	return true;
}

// The state of an instance of the codec
struct FireInstance {
	Common::ScopedPtr<Flames> flames;
};

// The codec of the flames ('fire'). It makes a picture of its own at every call that moves the
// flames by one step: the data of a frame are only the optional rates of the fire.
class FireCodec : public ImageCodec {
public:
	explicit FireCodec(Version version) : _version(version) {}

	ComponentResult open(ComponentInstance *instance) override;
	void close(ComponentInstance *instance) override;
	ComponentResult getCodecInfo(ComponentInstance *instance, CodecInfo &info) override;
	ComponentResult preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) override;
	ComponentResult bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override;

private:
	Version _version;

	void readRates(Flames &flames, const IcmFrame &frame) const;
};

ComponentResult FireCodec::open(ComponentInstance *instance) {
	setStorage(instance, new FireInstance());
	return kNoErr;
}

void FireCodec::close(ComponentInstance *instance) {
	delete static_cast<FireInstance *>(storage(instance));
	setStorage(instance, nullptr);
}

ComponentResult FireCodec::getCodecInfo(ComponentInstance *instance, CodecInfo &info) {
	info = CodecInfo();
	info.typeName = "Fire";
	info.version = 1;
	info.revisionLevel = 1;
	info.vendor = MKTAG('a', 'p', 'p', 'l');
	info.decompressFlags = 0x00040038;
	info.decompressionSpeed = 200;
	info.formatFlags = 0x38;
	info.minimumWidth = 1;
	info.minimumHeight = 1;
	return kNoErr;
}

ComponentResult FireCodec::preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) {
	wants = CodecWants();
	wants.extendWidth = 0;
	wants.extendHeight = 0;
	wants.bandMin = (uint16)frame.description->video.height;
	wants.bandInc = wants.bandMin;

	// With the mode that takes the opacity of the source the codec blends the flames into the
	// destination itself; 4.1.2 and 5.02 leave that to the ICM when the matrix turns the picture
	const OSType destination = frame.destinationFormat;
	bool pixelsOf32 = false;
	if ((frame.mode.mode & 0xFFBF) == kModeStraightAlpha) {
		if (_version >= kVersion4_12 && matrixType(frame.matrix) > kMatrixScaleTranslate)
			pixelsOf32 = true;
		else
			wants.flags = kIcmCanTransferMode;
	}

	// The formats that the codec writes: the one of the destination when it knows it
	if (layoutOf(destination) != kLayoutNone) {
		wants.pixelFormats.push_back(pixelsOf32 ? (OSType)kPixel32ARGB : destination);
	} else {
		buildRgbFormatList(32, 0, wants.pixelFormats);
		buildRgbFormatList(16, 0, wants.pixelFormats);
		wants.pixelFormats.push_back(kPixel24BGR);
	}

	return kNoErr;
}

// The rates of the fire that a frame gives; the others stay at their usual values
void FireCodec::readRates(Flames &flames, const IcmFrame &frame) const {
	AtomContainer parameters;
	if (frame.data && frame.size > 8)
		parameters.load(frame.data, frame.size);

	uint32 reset = 0, spread = 10, decay = 8, water = 1;
	if (!parameters.isEmpty()) {
		readParameter(parameters, kTagReset, reset);
		readParameter(parameters, kTagSpread, spread);
		readParameter(parameters, kTagDecay, decay);
		readParameter(parameters, kTagWater, water);
	}

	flames.setRates(reset, spread, decay, water);
}

ComponentResult FireCodec::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	if (!frame.destination || !frame.description)
		return kParamErr;

	const int width = frame.destinationRect.width();
	const int height = frame.destinationRect.height();
	if (width <= 0 || height <= 0)
		return kNoErr;

	const OSType format = frame.destinationFormat;
	const bool blend = (frame.mode.mode & 0xFFBF) == kModeStraightAlpha;
	FireInstance *state = static_cast<FireInstance *>(storage(instance));

	// The flames start again when the picture they are painted into changes
	if (state->flames && (state->flames->width() != width || state->flames->height() != height || state->flames->format() != format ||
			state->flames->blend() != blend))
		state->flames.reset();

	if (!state->flames) {
		state->flames.reset(new Flames(width, height, format, blend, _version));
		if (_version < kVersion4_12)
			readRates(*state->flames, frame);
	}

	// 4.1.2 and 5.02 read the rates again when the number of the frame changes
	if (_version >= kVersion4_12 && (!state->flames->frameNumber || frame.frameNumber != state->flames->frameNumber)) {
		readRates(*state->flames, frame);
		state->flames->frameNumber = frame.frameNumber;
	}

	state->flames->advance(*frame.destination);

	// The flames burn on: the picture is drawn again, with the next step, whenever the time or the idle comes
	completion = 3 | kCompletionUpdateOnTimeChange;
	if (_version >= kVersion4_12)
		completion |= kCompletionUpdateOnNextIdle;


	return kNoErr;
}

} // End of anonymous namespace

ImageCodec *createFireCodec(Version version) {
	return new FireCodec(version);
}

} // End of namespace QuickTimeModern
