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

#include "video/quicktime/modern/transfer.h"

#include "common/algorithm.h"
#include "common/array.h"
#include "common/endian.h"
#include "common/ptr.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/double_rows.h"
#include "video/quicktime/modern/indexed.h"
#include "video/quicktime/modern/indexed_tables.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

inline uint32 readPixel(const byte *p, uint bytesPerPixel) {
	switch (bytesPerPixel) {
	case 1:
		return *p;
	case 2:
		return READ_UINT16(p);
	case 3:
		return READ_UINT24(p);
	default:
		return READ_UINT32(p);
	}
}

inline void writePixel(byte *p, uint bytesPerPixel, uint32 value) {
	switch (bytesPerPixel) {
	case 1:
		*p = (byte)value;
		break;
	case 2:
		WRITE_UINT16(p, value);
		break;
	case 3:
		WRITE_UINT24(p, value);
		break;
	default:
		WRITE_UINT32(p, value);
		break;
	}
}

// The ordered dither that a copy to 16 bits adds to the three channels of a 24 or 32 bit source
// before it cuts them to five bits; the row of the pattern is the row of the destination rectangle
// modulo 4, and so is the column.
const byte kOrderedDither[4][4] = {
	{ 5, 1, 4, 0 },
	{ 3, 7, 2, 6 },
	{ 4, 0, 5, 1 },
	{ 2, 6, 3, 7 }
};

// A colour as the kernels handle it: 8 bit channels and the alpha of the source.
struct Color {
	int alpha;
	int red;
	int green;
	int blue;
};

// What a transfer reads: the pixels of the source in a form that the loops can index without asking
// the format at every pixel.
class SourcePlane {
public:
	explicit SourcePlane(const TransferSource &source) : _surface(*source.surface), _format(source.surface->format), _indexed(source.isIndexed()),
			_palette(source.palette), _paletteSize(source.paletteSize), _bytes(source.surface->format.bytesPerPixel), _alpha(false), _direct565(false) {
		_alpha = !_indexed && _bytes == 4 && _format.aBits() != 0;
		_direct565 = !_indexed && _bytes == 2 && _format.gBits() == 6;

		if (_indexed) {
			// The entries that the colour table leaves out of the range of the pixels are greys that rise towards the first
			// of them, handed out from the last entry down
			const uint entries = source.depth <= 8 ? 1u << source.depth : 256;
			memset(_rampGray, 0, sizeof(_rampGray));

			if (_paletteSize < entries) {
				const int unfilled = (int)entries - (int)_paletteSize - 1;
				uint32 gray = 0x8000;
				const uint32 step = unfilled <= 0 ? 8 : 0xFFFF0000u / (uint32)unfilled;
				uint cursor = entries;

				for (int remaining = unfilled; remaining >= 0; remaining--) {
					do {
						cursor--;
					} while (cursor < _paletteSize);

					_rampGray[cursor] = (byte)(gray >> 24);
					gray += step;
				}
			}

			return;
		}

		// The channels of a pixel through tables that the format itself fills in
		for (int i = 0; i < 4; i++)
			_channel[i].init(_format, i);
	}

	int width() const { return _surface.w; }
	int height() const { return _surface.h; }
	bool isIndexed() const { return _indexed; }

	// Whether the source has a channel that can hold an alpha: only the 32 bit direct sources do.
	bool hasAlphaChannel() const { return _alpha; }

	bool isDirect16() const { return !_indexed && _bytes == 2; }

	bool isDirect565() const { return _direct565; }

	// Whether the source is direct with 8 bit channels: the sources that the 16 bit destinations
	// dither.
	bool isWideDirect() const { return !_indexed && _bytes >= 3; }

	// The entry of the colour table that an indexed pixel holds.
	uint index(int x, int y) const {
		return *(const byte *)_surface.getBasePtr(x, y);
	}

	Color colorOf(uint index) const {
		Color c;
		c.alpha = 255;

		if (index >= _paletteSize) {
			c.red = c.green = c.blue = _rampGray[index];
			return c;
		}

		c.red = _palette[index * 3];
		c.green = _palette[index * 3 + 1];
		c.blue = _palette[index * 3 + 2];
		return c;
	}

	Color color(int x, int y) const {
		if (_indexed)
			return colorOf(index(x, y));

		return colorOfWord(readPixel((const byte *)_surface.getBasePtr(x, y), _bytes));
	}

	// The colour of a pixel of a direct source, from its word
	Color colorOfWord(uint32 value) const {
		Color c;
		c.alpha = _alpha ? _channel[0].of(value) : 255;
		c.red = _channel[1].of(value);
		c.green = _channel[2].of(value);
		c.blue = _channel[3].of(value);
		return c;
	}

	const byte *rowBase(int y) const { return (const byte *)_surface.getBasePtr(0, y); }
	uint bytes() const { return _bytes; }

private:
	const Graphics::Surface &_surface;
	Graphics::PixelFormat _format;
	bool _indexed;
	const byte *_palette;
	uint _paletteSize;
	uint _bytes;
	bool _alpha;
	bool _direct565;
	byte _rampGray[256];
	PixelChannel _channel[4];
};

inline int clampByte(int value) {
	return value > 255 ? 255 : value;
}

// The rounded 8 bit multiply of 4.1.2: destination + alpha * (source - destination) / 255, with the
// sum of the product and its high byte.
inline int roundedBlend(int alpha, int source, int destination) {
	int product = alpha * (source - destination);
	return destination + ((product + (product >> 8) + 128) >> 8);
}

// destination * inverseAlpha / 255 as 4.1.2 rounds it
inline uint32 roundedScale(uint32 inverseAlpha, uint32 channel) {
	uint32 product = inverseAlpha * channel;
	return ((product >> 8) + product + 128) >> 8;
}

// A pixel with alpha over a colour of a device of indexed colours, by the mode of the track. 4.1.2 mixes in 8 bit channels (the
// premultiplied modes borrow between the channels of the source word, as for a 16 bit device); 3.0 in channels of 5 bits.
inline void indexedAlphaMix(Version version, uint16 mode, const Color &c, const byte *there, const uint16 *opColor, int mixed[3]) {
	if (mode == kModeStraightAlphaBlend) {
		// the weight of every channel is the alpha scaled by the opcolor
		const int source[3] = {(int)c.red, (int)c.green, (int)c.blue};

		for (int k = 0; k < 3; k++) {
			const int scale = opColor[k] >> 8;
			int weight;
			if (version >= kVersion4_12) {
				const uint32 accumulator = (uint32)(c.alpha * scale);
				weight = (int)(((accumulator >> 8) + accumulator + 128) >> 8);
				mixed[k] = roundedBlend(weight, source[k], there[k]);
			} else {
				weight = (c.alpha * scale) / 255;
				mixed[k] = ((255 - weight) * there[k] + weight * source[k]) / 255;
			}
		}

		return;
	}

	const int alpha = c.alpha;
	const int inverse = 255 - alpha;
	const int source[3] = {(int)c.red, (int)c.green, (int)c.blue};

	if (version >= kVersion4_12) {
		if (mode == kModePreWhiteAlpha || mode == kModePreBlackAlpha) {
			uint32 word = (uint32)c.alpha | ((uint32)c.red << 8) | ((uint32)c.green << 16) | ((uint32)c.blue << 24);
			if (mode == kModePreWhiteAlpha)
				word -= (uint32)inverse * 0x01010100u;

			mixed[0] = (int)((((word >> 8) & 0xFF) + roundedScale((uint32)inverse, there[0])) & 0xFF);
			mixed[1] = (int)((((word >> 16) & 0xFF) + roundedScale((uint32)inverse, there[1])) & 0xFF);
			mixed[2] = (int)(((word >> 24) + roundedScale((uint32)inverse, there[2])) & 0xFF);
			return;
		}

		for (int k = 0; k < 3; k++)
			mixed[k] = roundedBlend(alpha, source[k], there[k]);

		return;
	}

	for (int k = 0; k < 3; k++) {
		int channel;
		if (mode == kModePreWhiteAlpha) {
			const int remaining = MAX(0, 255 * (source[k] - inverse));
			channel = (inverse * there[k] + remaining) / 2047;
		} else if (mode == kModePreBlackAlpha) {
			channel = MIN(inverse * there[k] + 255 * source[k], 63457) / 2047;
		} else {
			channel = (alpha * (source[k] >> 3) + inverse * (there[k] >> 3)) / 255;
		}

		mixed[k] = channel << 3;
	}
}

// The paint of one pixel of a direct destination: the conversion of the colour of the source to the
// format of the target, the dither of a copy to 16 bits and the transfer mode.
class DirectPainter {
public:
	// resampled: the copy is made by the stretch of QuickDraw, which diffuses the error of the
	// quantisation to a target of 16 bits like the transfers do
	// raster: the pixels are written by QuickDraw and not by a converter of the image compression manager
	DirectPainter(const Graphics::PixelFormat &format, const GraphicsMode &mode, const SourcePlane &source, int width, Version version,
			bool resampled = false, bool raster = false) : _format(format),
			_bytes(format.bytesPerPixel), _family(transferFamily(mode)), _mode(mode.mode & ~kModeDitherCopy), _source(source),
			_version(version), _reverse(true), _raster(raster), _displayOrder(false), _plain32(false), _sameFormat32(false), _tabled(false), _constantAlpha(0) {
		_bits[0] = 8 - format.rLoss;
		_bits[1] = 8 - format.gLoss;
		_bits[2] = 8 - format.bLoss;
		_wide565 = format.bytesPerPixel == 2 && format.gBits() == 6;
		_wordCopy = _wide565 && !_raster && _source.isDirect565();

		// QuickDraw works on the 5-5-5 words of a 5-6-5 device and widens them when it writes
		if (_wide565)
			_bits[1] = 5;

		for (int i = 0; i < 3; i++)
			_op[i] = mode.opColor[i];

		bool flag = (mode.mode & kModeDitherCopy) != 0;
		bool alphaMode = _family == kFamilyAlpha;

		// The composition mode is a copy; an alpha mode of a source without alpha is a copy that
		// dithers (the sources of 8 bits or less never do)
		if (_mode == kModeComposition) {
			alphaMode = false;
			_family = kFamilyCopy;
		}

		_alpha = alphaMode && source.hasAlphaChannel();
		_dither = flag || (alphaMode && !source.hasAlphaChannel());

		// The copy goes through the converters, any other mode through the transfer of the raster,
		// which diffuses the error of the 16 bit quantisation
		_diffuse = flag && _bits[0] < 8 && (resampled || (_family != kFamilyCopy && _family != kFamilyAlpha));

		// A 16 bit source is requantised only by 3.0 (by every release when CopyBits stretches it),
		// and not when the mode is the transparent one
		if (_diffuse && source.isDirect16() && ((_version >= kVersion4_12 && !resampled) || _family == kFamilyTransparent))
			_diffuse = false;

		// The straight alpha blend is made in a 32 bit picture whatever the source is: the sources
		// without alpha are expanded to it first, and so are dithered
		bool wide = source.isWideDirect() || _mode == kModeStraightAlphaBlend;
		_dither = _dither && wide && _bits[0] < 8;

		if (alphaMode && !_alpha)
			_family = kFamilyCopy;

		if (_diffuse) {
			_errorRight.resize(3);
			_errorDown.resize(width * 3);
		}

		prepareWeights();
	}

	// Start a row: the rows that diffuse their error go to and fro, the first from left to right;
	// true when this one goes from right to left.
	bool beginRow() {
		if (!_diffuse)
			return false;

		_reverse = !_reverse;
		_errorRight[0] = _errorRight[1] = _errorRight[2] = 0;
		return _reverse;
	}

	// column and row are the position in the pattern of the dither; slot is the column of the pixel
	// in the part of the target that is drawn, where the error that is diffused downwards is kept.
	void paint(byte *pixel, const Color &c, int column, int row, int slot) {
		switch (_family) {
		case kFamilyCopy:
			if (_diffuse)
				combine(pixel, c, readPixel(pixel, _bytes), slot);
			else
				copy(pixel, c, column, row);

			break;
		case kFamilyBoolean:
		case kFamilyArithmetic:
		case kFamilyTransparent:
			combine(pixel, c, readPixel(pixel, _bytes), slot);
			break;
		case kFamilyAlpha:
			blendAlpha(pixel, c, readPixel(pixel, _bytes), column, row);
			break;
		default:
			break;
		}
	}

	// The picture is in the order of the display: the premultiplied alpha modes of 4.1.2 take the
	// inverse alpha off the blue, green and red bytes of the word, not off the ones of a picture
	// that starts with alpha.
	void setDisplayOrder(bool displayOrder) { _displayOrder = displayOrder; }

	// The target is a picture of the plain 32 bit format, whose converters (4.1.2 and later) take the
	// pixel as a word with alpha in the low byte and leave that byte zero.
	void setPlain32(bool plain32) { _plain32 = plain32; }

	// The picture and the 32 bit target are of the same pixel format: the converter of the transparent transfer for that pair compares the colour
	// alone, as it does for two pictures of the plain 32 bit format.
	void setSameFormat32(bool sameFormat32) { _sameFormat32 = sameFormat32; }

	// Whether the error of the quantisation goes on from a pixel to the next ones.
	bool diffuses() const { return _diffuse; }

	// Whether the painter copies a colour as it is: no mode, no dither, no diffused error.
	bool copiesPlain() const { return _family == kFamilyCopy && !_diffuse && !_dither; }

	// The pixel that a plain copy stores for a colour.
	uint32 plainPixel(const Color &c) const { return storeRaster(c.red, c.green, c.blue); }

	// A copy that is going to store many pixels looks the words of the channels up: the word of a
	// colour is the one of its red, of its green, of its blue and of its alpha put together, as
	// the format stores each channel apart from the others
	void useTables() {
		if (_family != kFamilyCopy || _diffuse || _tabled)
			return;

		for (int v = 0; v < 256; v++) {
			_table[0][v] = copyWord(v, 0, 0, 0);
			_table[1][v] = copyWord(0, v, 0, 0);
			_table[2][v] = copyWord(0, 0, v, 0);
			_table[3][v] = copyWord(0, 0, 0, v);
		}

		_constantAlpha = copyWord(0, 0, 0, 255);
		_tabled = true;
	}

	// Whether copyRun() may be used
	bool copiesRuns() const { return _tabled && !_source.isIndexed(); }

	// The pixels of a run of a row of a direct source stored by a tabled copy: the same as paint()
	// for each of them. sourceX holds the column of the source of every pixel and phases the column
	// that the pattern of the dither goes by.
	void copyRun(byte *out, int sourceY, const int *sourceX, const int *phases, int row, int count) const {
		const byte *base = _source.rowBase(sourceY);
		const uint sourceBytes = _source.bytes();
		const bool alpha = _source.hasAlphaChannel();
		const bool dither = _dither && !_wordCopy;

		for (int i = 0; i < count; i++) {
			const Color c = _source.colorOfWord(readPixel(base + sourceX[i] * sourceBytes, sourceBytes));
			int r = c.red, g = c.green, b = c.blue;

			if (dither) {
				const int d = kOrderedDither[row & 3][phases[i] & 3];
				r = clampByte(r + d);
				g = clampByte(g + d);
				b = clampByte(b + d);
			}

			writePixel(out + i * _bytes, _bytes, _table[0][r] | _table[1][g] | _table[2][b] | (alpha ? _table[3][c.alpha] : _constantAlpha));
		}
	}

	// A pixel the clip leaves out: the error that was to be diffused into it is forgotten.
	void skip(int column) {
		if (!_diffuse)
			return;

		_errorRight[0] = _errorRight[1] = _errorRight[2] = 0;
		for (int i = 0; i < 3; i++)
			_errorDown[column * 3 + i] = 0;
	}

private:
	Graphics::PixelFormat _format;
	uint _bytes;
	TransferFamily _family;
	uint16 _mode;
	const SourcePlane &_source;
	Version _version;
	int _bits[3];
	uint16 _op[3];
	bool _alpha;
	bool _dither;
	bool _diffuse;
	bool _reverse;
	bool _raster;
	bool _displayOrder;
	bool _plain32;
	bool _sameFormat32;
	Common::Array<int> _errorRight;
	Common::Array<int> _errorDown;
	uint32 _weight[3];
	uint32 _limit[3];
	bool _halfBlend;
	bool _wide565;
	bool _wordCopy;
	bool _tabled;
	uint32 _constantAlpha;
	uint32 _table[4][256];

	uint32 maxOf(int channel) const { return (1u << _bits[channel]) - 1; }

	void prepareWeights() {
		_halfBlend = true;

		for (int i = 0; i < 3; i++) {
			uint32 w = _op[i] ? _op[i] : 1;
			_weight[i] = w;
			_limit[i] = w >> (16 - _bits[i]);

			if (_op[i] < 0x7F80 || _op[i] > 0x807F)
				_halfBlend = false;
		}
	}

	// A converter of the image compression manager makes the 5-6-5 word of a 5-5-5 one by repeating the lowest bit of green
	uint32 storeColor(int r, int g, int b, int a) const {
		if (_wide565)
			return _raster ? storeRaster(r, g, b) : rgb565From555(rgb555Truncated((byte)r, (byte)g, (byte)b));

		return _format.ARGBToColor((byte)a, (byte)r, (byte)g, (byte)b);
	}

	// QuickDraw widens the same word with a clear low bit in 4.1.2 and by repeating it in 3.0
	uint32 storeRaster(int r, int g, int b) const {
		if (!_wide565)
			return storeColor(r, g, b, 255);

		const uint32 word = rgb555Truncated((byte)r, (byte)g, (byte)b);
		return _version >= kVersion4_12 ? ((word & 0x7FE0) << 1) | (word & 0x1F) : rgb565From555(word);
	}

	// The word of a colour that a copy stores, the dither aside
	uint32 copyWord(int r, int g, int b, int a) const {
		// A word of a 5-6-5 picture that goes to a 5-6-5 picture through a converter is copied as
		// it is
		if (_wordCopy)
			return ((uint32)(r >> 3) << 11) | ((uint32)(g >> 2) << 5) | (uint32)(b >> 3);

		return storeColor(r, g, b, a);
	}

	void copy(byte *pixel, const Color &c, int column, int row) const {
		int r = c.red, g = c.green, b = c.blue;

		if (_tabled) {
			if (_dither && !_wordCopy) {
				const int d = kOrderedDither[row & 3][column & 3];
				r = clampByte(r + d);
				g = clampByte(g + d);
				b = clampByte(b + d);
			}

			writePixel(pixel, _bytes, _table[0][r] | _table[1][g] | _table[2][b] | (_source.hasAlphaChannel() ? _table[3][c.alpha] : _constantAlpha));
			return;
		}

		if (_dither && !_wordCopy) {
			int d = kOrderedDither[row & 3][column & 3];
			r = clampByte(r + d);
			g = clampByte(g + d);
			b = clampByte(b + d);
		}

		writePixel(pixel, _bytes, copyWord(r, g, b, _source.hasAlphaChannel() ? c.alpha : 255));
	}

	void readChannels(uint32 value, uint32 *channel) const {
		byte a, r, g, b;
		_format.colorToARGB(value, a, r, g, b);
		channel[0] = (uint32)r >> (8 - _bits[0]);
		channel[1] = (uint32)g >> (8 - _bits[1]);
		channel[2] = (uint32)b >> (8 - _bits[2]);
	}

	void writeChannels(byte *pixel, const uint32 *channel) const {
		int r = (int)(channel[0] << (8 - _bits[0]));
		int g = (int)(channel[1] << (8 - _bits[1]));
		int b = (int)(channel[2] << (8 - _bits[2]));
		// the format cuts the low bits: give it the 8 bit value that has the channel in its high
		// bits
		writePixel(pixel, _bytes, storeRaster(r | (r >> _bits[0]), g | (g >> _bits[1]), b | (b >> _bits[2])));
	}

	// The channels of the colour of the source in the space of the target: cut to the bits of the
	// format, or, for the transfers that diffuse their error, quantised with the error that the
	// neighbours left.
	void sourceChannels(const Color &c, int column, uint32 *channel) {
		int value[3] = {c.red, c.green, c.blue};

		// QuickDraw reads a source of 5-6-5 words with five bits of green
		if (_wide565 && _source.isDirect565())
			value[1] = (c.green & 0xF8) | (c.green >> 5);

		if (!_diffuse) {
			for (int i = 0; i < 3; i++)
				channel[i] = (uint32)value[i] >> (8 - _bits[i]);

			return;
		}

		for (int i = 0; i < 3; i++) {
			int v = value[i] + _errorRight[i] + _errorDown[column * 3 + i];
			v = v < 0 ? 0 : (v > 255 ? 255 : v);
			int quantised = v & ~((1 << (8 - _bits[i])) - 1);
			channel[i] = (uint32)v >> (8 - _bits[i]);
			int difference = v - quantised;
			_errorRight[i] = difference >> 1;
			_errorDown[column * 3 + i] = difference - _errorRight[i];
		}
	}

	void combine(byte *pixel, const Color &c, uint32 old, int column) {
		uint32 s[3], d[3], r[3];
		sourceChannels(c, column, s);
		readChannels(old, d);

		if (_family == kFamilyTransparent) {
			uint32 key[3] = {(uint32)(_op[0] >> 8) >> (8 - _bits[0]), (uint32)(_op[1] >> 8) >> (8 - _bits[1]), (uint32)(_op[2] >> 8) >> (8 - _bits[2])};
			bool same = s[0] == key[0] && s[1] == key[1] && s[2] == key[2];

			// 4.1.2 compares the word that QuickDraw makes of the source, with the green widened by a clear bit, with the one of the key,
			// which has the lowest bit of its green repeated
			if (_wide565 && _version >= kVersion4_12 && (key[1] & 1))
				same = false;

			// The key is compared with the whole word of the source, whose alpha byte is part of
			// it: a pixel with an alpha is never the key. The converter of two pictures of the plain
			// 32 bit format, or of any other pair of the same 32 bit format, compares the colour alone.
			if (_source.hasAlphaChannel() && c.alpha != 0 && _bits[0] == 8 && !_plain32 && !_sameFormat32)
				same = false;

			// QuickDraw writes back the pixel that it does not draw
			if (same) {
				if (_wide565)
					writeChannels(pixel, d);

				return;
			}

			writeChannels(pixel, s);
			return;
		}

		for (int i = 0; i < 3; i++) {
			uint32 mask = maxOf(i);

			switch (_mode) {
			case kModeSrcOr:
				r[i] = s[i] & d[i];
				break;
			case kModeSrcXor:
				// srcXor sets the bits that are equal: it is the complement of the exclusive or
				r[i] = ~(s[i] ^ d[i]) & mask;
				break;
			case kModeSrcBic:
				r[i] = (~s[i] | d[i]) & mask;
				break;
			case kModeNotSrcCopy:
				r[i] = ~s[i] & mask;
				break;
			case kModeNotSrcOr:
				r[i] = d[i] & ~s[i] & mask;
				break;
			case kModeNotSrcXor:
				r[i] = (s[i] ^ d[i]) & mask;
				break;
			case kModeNotSrcBic:
				r[i] = (s[i] | d[i]) & mask;
				break;
			case kModeBlend:
				r[i] = blendChannel(i, s[i], d[i]);
				break;
			case kModeAddPin:
				r[i] = MIN<uint32>(s[i] + d[i], _limit[i]);
				break;
			case kModeAddOver:
				r[i] = (s[i] + d[i]) & mask;
				break;
			case kModeSubPin: {
				int diff = (int)d[i] - (int)s[i];
				r[i] = (uint32)MAX<int>(diff, (int)_limit[i]);
				break;
			}
			case kModeAddMax:
				r[i] = MAX(s[i], d[i]);
				break;
			case kModeSubOver:
				r[i] = (d[i] - s[i]) & mask;
				break;
			case kModeAdMin:
				r[i] = MIN(s[i], d[i]);
				break;
			default:
				r[i] = s[i];
				break;
			}
		}

		writeChannels(pixel, r);
	}

	uint32 blendChannel(int i, uint32 s, uint32 d) const {
		if (_halfBlend)
			return (s + d) >> 1;

		uint32 w = _weight[i];
		uint32 sum = w * s + (0x10000 - w) * d;

		if (_version >= kVersion4_12)
			sum += 0x8000;

		return sum >> 16;
	}

	// The alpha modes of a source with an alpha channel. 3.0 divides by 255 (by 2047 in the five
	// bit channels of a 16 bit target, whose result is five bits); 4.1.2 works with the rounded
	// multiply in 8 bit channels, and its premultiplied modes add and subtract on whole words, so a
	// carry or a borrow of a channel reaches the next one.
	void blendAlpha(byte *pixel, const Color &c, uint32 old, int column, int row) const {
		if (_mode == kModeStraightAlphaBlend) {
			blendScaled(pixel, c, old, column, row);
			return;
		}

		int alpha = c.alpha;

		if (alpha == 0)
			return;

		if (_plain32 && _version >= kVersion4_12 && _bytes == 4 && _mode != kModeComposition) {
			blendPlain32(pixel, c, old);
			return;
		}

		if (alpha == 255) {
			writePixel(pixel, _bytes, _version >= kVersion4_12 ? _format.ARGBToColor(255, (byte)c.red, (byte)c.green, (byte)c.blue) :
				storeColor(c.red, c.green, c.blue, 255));
			return;
		}

		int inverse = 255 - alpha;
		byte oa, dr, dg, db;
		_format.colorToARGB(old, oa, dr, dg, db);
		uint32 out[3];

		if (_version >= kVersion4_12 && _bytes == 2 && _bits[0] == 5 && _format.gBits() == 5)
			readSignExtended(old, dr, dg, db);

		if (_version >= kVersion4_12) {
			if (_bits[0] == 8)
				roundedWord(c, inverse, old, out);
			else
				roundedChannels(c, inverse, dr, dg, db, out);
		} else if (_bits[0] == 8) {
			truncated(c, inverse, dr, dg, db, 255, 255, out);
		} else {
			// five bit channels: the destination is the channel shifted up three bits and the
			// divisor is 2047
			truncated(c, inverse, dr & 0xF8, dg & 0xF8, db & 0xF8, 2047, 2047, out);
			uint32 word = out[2] | (out[1] << 5) | (out[0] << 10);
			out[0] = (word >> 10) & 0x1F;
			out[1] = (word >> 5) & 0x1F;
			out[2] = word & 0x1F;
			writeChannels(pixel, out);
			return;
		}

		writeColor(pixel, out);
	}

	// The converters of the plain 32 bit format: the word has alpha in the low byte and then red, green and
	// blue, the premultiplied modes take the inverse alpha off the three colour bytes in one modular
	// subtraction and add the weighted destination in one sum, so a carry reaches the next byte, and the
	// low byte of the result is zero.
	void blendPlain32(byte *pixel, const Color &c, uint32 old) const {
		const uint32 source = (uint32)c.alpha | ((uint32)c.red << 8) | ((uint32)c.green << 16) | ((uint32)c.blue << 24);
		byte oa, dr, dg, db;
		_format.colorToARGB(old, oa, dr, dg, db);
		uint32 word;

		if (c.alpha == 255) {
			word = source & 0xFFFFFF00u;
		} else {
			const int inverse = 255 - c.alpha;

			if (_mode == kModeStraightAlpha) {
				word = ((uint32)roundedBlend(c.alpha, c.red, dr) << 8) | ((uint32)roundedBlend(c.alpha, c.green, dg) << 16) |
					((uint32)roundedBlend(c.alpha, c.blue, db) << 24);
			} else {
				const uint32 destination = (uint32)oa | ((uint32)dr << 8) | ((uint32)dg << 16) | ((uint32)db << 24);
				uint32 term = 0;

				for (int shift = 0; shift < 32; shift += 8)
					term |= roundedScale((uint32)inverse, (destination >> shift) & 0xFF) << shift;

				const uint32 base = _mode == kModePreWhiteAlpha ? source - (uint32)inverse * 0x01010100u : source;
				word = (base + term) & 0xFFFFFF00u;
			}
		}

		writePixel(pixel, _bytes, ((word & 0xFF) << 24) | (((word >> 8) & 0xFF) << 16) | (((word >> 16) & 0xFF) << 8) | (word >> 24));
	}

	// 4.1.2 reads the green of a 16 bit destination through a sign extended load of the word that
	// the big endian pixel makes in a little endian register, so a pixel whose green has the bit 2
	// set reads its two high green bits as set.
	static void readSignExtended(uint32 pixel, byte &red, byte &green, byte &blue) {
		uint32 word = (uint32)(((pixel & 0xFF) << 8) | ((pixel >> 8) & 0xFF));
		uint32 duplicated = (uint32)(int32)(int16)word | (word << 16);
		uint32 r = (duplicated >> 2) & 0x1F;
		uint32 g = (duplicated >> 13) & 0x1F;
		uint32 b = (duplicated >> 8) & 0x1F;
		red = (byte)((r << 3) | (r >> 2));
		green = (byte)((g << 3) | (g >> 2));
		blue = (byte)((b << 3) | (b >> 2));
	}

	void truncated(const Color &c, int inverse, int dr, int dg, int db, int divisor, int unused, uint32 *out) const {
		int source[3] = {c.red, c.green, c.blue};
		int dest[3] = {dr, dg, db};

		for (int i = 0; i < 3; i++) {
			switch (_mode) {
			case kModeStraightAlpha:
				out[i] = (uint32)((inverse * dest[i] + c.alpha * source[i]) / divisor);
				break;
			case kModePreWhiteAlpha: {
				int remaining = 255 * (source[i] - inverse);
				out[i] = (uint32)((inverse * dest[i] + (remaining < 0 ? 0 : remaining)) / divisor);
				break;
			}
			default:
				out[i] = (uint32)((inverse * dest[i] + 255 * source[i]) / divisor);
				break;
			}
		}

		// the three channels are put together with an or: a channel that overflowed its byte spills
		// into the next
		if (divisor == 255) {
			uint32 word = (out[0] << 16) | (out[1] << 8) | out[2];
			out[0] = (word >> 16) & 0xFF;
			out[1] = (word >> 8) & 0xFF;
			out[2] = word & 0xFF;
		}
	}

	// 4.1.2 in 8 bit channels of a 16 bit target; the premultiplied modes borrow and carry between
	// the channels of the source word
	void roundedChannels(const Color &c, int inverse, int dr, int dg, int db, uint32 *out) const {
		int dest[3] = {dr, dg, db};
		int source[3] = {c.red, c.green, c.blue};

		switch (_mode) {
		case kModeStraightAlpha:
			for (int i = 0; i < 3; i++)
				out[i] = (uint32)roundedBlend(c.alpha, source[i], dest[i]);

			break;
		case kModePreWhiteAlpha: {
			if (_displayOrder) {
				const uint32 word = ((uint32)c.alpha << 24) | ((uint32)c.red << 16) | ((uint32)c.green << 8) | (uint32)c.blue;
				const uint32 reduced = word - (uint32)inverse * 0x010101u;
				out[0] = (((reduced >> 16) & 0xFF) + roundedScale((uint32)inverse, (uint32)dest[0])) & 0xFF;
				out[1] = (((reduced >> 8) & 0xFF) + roundedScale((uint32)inverse, (uint32)dest[1])) & 0xFF;
				out[2] = ((reduced & 0xFF) + roundedScale((uint32)inverse, (uint32)dest[2])) & 0xFF;
				break;
			}

			uint32 word = (uint32)c.alpha | ((uint32)c.red << 8) | ((uint32)c.green << 16) | ((uint32)c.blue << 24);
			uint32 reduced = word - (uint32)inverse * 0x01010100u;
			out[0] = (((reduced >> 8) & 0xFF) + roundedScale((uint32)inverse, (uint32)dest[0])) & 0xFF;
			out[1] = (((reduced >> 16) & 0xFF) + roundedScale((uint32)inverse, (uint32)dest[1])) & 0xFF;
			out[2] = ((reduced >> 24) + roundedScale((uint32)inverse, (uint32)dest[2])) & 0xFF;
			break;
		}
		default:
			for (int i = 0; i < 3; i++)
				out[i] = ((uint32)source[i] + roundedScale((uint32)inverse, (uint32)dest[i])) & 0xFF;

			break;
		}
	}

	// 4.1.2 into a 32 bit target: one modular sum on the word 0xAARRGGBB
	void roundedWord(const Color &c, int inverse, uint32 old, uint32 *out) const {
		byte oa, dr, dg, db;
		_format.colorToARGB(old, oa, dr, dg, db);
		int dest[3] = {dr, dg, db};
		int source[3] = {c.red, c.green, c.blue};

		if (_mode == kModeStraightAlpha) {
			for (int i = 0; i < 3; i++)
				out[i] = (uint32)roundedBlend(c.alpha, source[i], dest[i]);

			return;
		}

		uint32 reversed = ((uint32)c.alpha << 24) | ((uint32)c.red << 16) | ((uint32)c.green << 8) | (uint32)c.blue;
		uint32 destinationWord = ((uint32)oa << 24) | ((uint32)dr << 16) | ((uint32)dg << 8) | (uint32)db;
		uint32 term = 0;

		for (int shift = 0; shift < 32; shift += 8)
			term |= roundedScale((uint32)inverse, (destinationWord >> shift) & 0xFF) << shift;

		if (_mode == kModePreWhiteAlpha)
			reversed -= (uint32)inverse * (_displayOrder ? 0x010101u : 0x01010100u);

		uint32 sum = (reversed + term) & 0xFFFFFF;
		out[0] = (sum >> 16) & 0xFF;
		out[1] = (sum >> 8) & 0xFF;
		out[2] = sum & 0xFF;
	}

	void blendScaled(byte *pixel, const Color &c, uint32 old, int column, int row) const {
		byte oa, dr, dg, db;
		_format.colorToARGB(old, oa, dr, dg, db);

		// QuickDraw reads the destination of 5-6-5 words with five bits of green
		if (_wide565)
			dg = (byte)((dg & 0xF8) | (dg >> 5));
		uint32 out[3];
		int dest[3] = {dr, dg, db};
		int source[3] = {c.red, c.green, c.blue};
		bool uniform = (_op[0] >> 8) == (_op[1] >> 8) && (_op[0] >> 8) == (_op[2] >> 8);

		for (int i = 0; i < 3; i++) {
			int scale = _op[i] >> 8;
			int alpha;

			if (_version >= kVersion4_12) {
				uint32 accumulator = (uint32)(c.alpha * scale);
				alpha = (int)(((accumulator >> 8) + accumulator + 128) >> 8);
			} else {
				alpha = (c.alpha * scale) / 255;
			}

			if (uniform && alpha == 0) {
				out[i] = (uint32)dest[i];
			} else if (_version >= kVersion4_12) {
				out[i] = (uint32)roundedBlend(alpha, source[i], dest[i]);
			} else {
				out[i] = (uint32)(((255 - alpha) * dest[i] + alpha * source[i]) / 255);
			}
		}

		if (_bits[0] < 8) {
			// a 16 bit destination is blended in a 32 bit picture and copied back with the dither
			int d = kOrderedDither[row & 3][column & 3];
			writePixel(pixel, _bytes, storeColor(clampByte((int)out[0] + d), clampByte((int)out[1] + d), clampByte((int)out[2] + d), 255));
			return;
		}

		writeColor(pixel, out);
	}

	// The alpha converters of 4.1.2 pack the six green bits of a 5-6-5 word themselves
	void writeColor(byte *pixel, const uint32 *channel) const {
		writePixel(pixel, _bytes, _format.ARGBToColor(255, (byte)(channel[0] & 0xFF), (byte)(channel[1] & 0xFF), (byte)(channel[2] & 0xFF)));
	}
};

// The rows that the outline of a polygon covers, as QuickDraw makes a region of it: every side is
// drawn from one corner to the next, and in each row the side leaves the place where it crosses the
// middle of the row, rounded to a whole pixel. What the row covers lies between the first and the
// last of those places that are left standing: two places on the same pixel are a side that ends
// and the next one that starts, and take each other away.
class OutlineRows {
public:
	OutlineRows(const int *x, const int *y, int count) : _top(0) {
		Common::Array<Crossing> crossings;
		int top = y[0], bottom = y[0];

		for (int i = 0; i < count; i++) {
			const int next = (i + 1) % count;
			top = MIN(top, y[i]);
			bottom = MAX(bottom, y[i]);
			addSide(crossings, x[i], y[i], x[next], y[next]);
		}

		_top = top;
		_left.resize(bottom - top + 1);
		_right.resize(bottom - top + 1);
		Common::sort(crossings.begin(), crossings.end(), CrossingLess());

		Common::Array<int> standing;
		uint next = 0;

		for (int row = top; row <= bottom; row++) {
			while (next < crossings.size() && crossings[next].row == row) {
				toggle(standing, crossings[next].x);
				next++;
			}

			_left[row - top] = standing.size() >= 2 ? standing.front() : 0;
			_right[row - top] = standing.size() >= 2 ? standing.back() : 0;
		}
	}

	// The part of a row that is covered: [left, right); false for none.
	bool span(int row, int &left, int &right) const {
		if (row < _top || row >= _top + (int)_left.size() || _right[row - _top] <= _left[row - _top])
			return false;

		left = _left[row - _top];
		right = _right[row - _top];
		return true;
	}

	int top() const { return _top; }
	int bottom() const { return _top + (int)_left.size(); }

private:
	struct Crossing {
		int row;
		int x;
	};

	struct CrossingLess {
		bool operator()(const Crossing &first, const Crossing &second) const { return first.row != second.row ? first.row < second.row : first.x < second.x; }
	};

	int _top;
	Common::Array<int> _left;
	Common::Array<int> _right;

	static void toggle(Common::Array<int> &standing, int x) {
		uint at = 0;

		while (at < standing.size() && standing[at] < x)
			at++;

		if (at < standing.size() && standing[at] == x)
			standing.remove_at(at);
		else
			standing.insert_at(at, x);
	}

	static void add(Common::Array<Crossing> &crossings, int row, int x) {
		Crossing crossing;
		crossing.row = row;
		crossing.x = x;
		crossings.push_back(crossing);
	}

	static void addSide(Common::Array<Crossing> &crossings, int firstX, int firstY, int secondX, int secondY) {
		if (firstX == secondX)
			return;

		if (firstY == secondY) {
			add(crossings, firstY, firstX);
			add(crossings, firstY, secondX);
			return;
		}

		if (secondY < firstY) {
			SWAP(firstX, secondX);
			SWAP(firstY, secondY);
		}

		const int32 vertical = secondY - firstY;
		const int32 horizontal = secondX - firstX;
		const int32 slope = horizontal == vertical ? 65536 : (int32)((uint32)(uint16)(int16)horizontal << 16) / vertical;
		uint32 crossing = ((uint32)firstX << 16) + (uint32)(slope >> 1) + 0x8000u;

		if (slope < -65536)
			crossing += 0x10000u;
		else if (slope >= 0 && slope < 0x10000)
			crossing += (uint32)slope;

		int previous = firstX;
		int row = firstY;

		for (; row < secondY; row++) {
			const int current = (int16)((int32)crossing >> 16);

			if (current != previous) {
				add(crossings, row, previous);
				add(crossings, row, current);
				previous = current;
			}

			crossing += (uint32)slope;
		}

		if (previous != secondX) {
			add(crossings, row, previous);
			add(crossings, row, secondX);
		}
	}
};

// The outline of the four corners that a matrix makes of a rectangle, each rounded to a whole pixel
inline OutlineRows outlineOfQuad(const Fixed *quad) {
	int cornerX[4], cornerY[4];

	for (int i = 0; i < 4; i++) {
		cornerX[i] = (int)(((int64)quad[i * 2] + 0x8000) >> 16);
		cornerY[i] = (int)(((int64)quad[i * 2 + 1] + 0x8000) >> 16);
	}

	return OutlineRows(cornerX, cornerY, 4);
}

// Where a pixel of the target takes its colour from. The stretch of QuickDraw steps through the
// source in 16.16 numbers from the place that the inverse matrix gives for the first pixel; a
// matrix that is not a plain scale (a flip, a rotation, a skew) maps each pixel of the bounding box
// back with the inverse matrix, and the area that the transformed rectangle covers is the outline
// of its corners.
class Sampler {
public:
	virtual ~Sampler() {}

	// The source pixel of a target pixel, clamped to the source rectangle.
	virtual void sample(int x, int y, int &sourceX, int &sourceY) const = 0;

	// The part of a row that is covered: [left, right); false for none.
	virtual bool span(int y, int &left, int &right) const = 0;

	// Whether the pixel of a covered row gets a source pixel: a map that is made for a limited part
	// of the plane leaves the others as they are.
	virtual bool covers(int x, int y) const { return true; }

	// The column that the dither of a pixel is counted by: the pattern of the dither of a row goes
	// by the pixels that were fetched from the source for it where the image codec scales (a pixel
	// that is repeated is not dithered again), and by the column of the target everywhere else.
	virtual int phase(int x, int y, int column) const { return column; }

	// The row of the pattern of the dither for a pixel of a row of the target: the row itself,
	// unless the converter walks the pattern another way.
	virtual int phaseRow(int x, int y, int column, int row) const { return row; }

	// Whether the converter that does the copy counts the rows of its band down, so that the
	// pattern of the dither of a row goes by the number of rows that are left after it.
	virtual bool countsRowsDown() const { return false; }

	// Whether the colours that mix() returns have the dither in them already: the painter then
	// leaves them as they are.
	virtual bool dithersItself() const { return false; }

	// Whether the picture is copied by the stretch of QuickDraw and not by a converter.
	virtual bool resamples() const { return false; }

	// Whether the converter that does the copy is the one for a flip or a turn, which counts the
	// rows and the columns of its dither down from the size of the picture.
	virtual bool dithersDown() const { return false; }

	// Whether the source column of a target pixel depends on its column only and the source row on
	// its row only, with no covers() and the row of the pattern of the dither the row of the
	// target: a transfer then looks the columns up once.
	virtual bool separable() const { return false; }

	// Whether that converter goes through a map of pixels: its columns are then counted down from
	// the width, while the one that walks the source by steps leaves the last pixel of a row for
	// after the loop, as the stretch does.
	virtual bool mapsPixels() const { return true; }

	// The colour of a pixel of the target: the one of its source pixel, or a mean of several for
	// the samplers that smooth.
	virtual Color mix(const SourcePlane &plane, int x, int y) const {
		int sourceX, sourceY;
		sample(x, y, sourceX, sourceY);
		return plane.color(sourceX, sourceY);
	}
};

// A copy at an offset: every target pixel takes the source pixel at the same place.
class OffsetSampler : public Sampler {
public:
	OffsetSampler(const Common::Rect &source, const Common::Rect &destination) : _source(source), _destination(destination) {}

	void sample(int x, int y, int &sourceX, int &sourceY) const override {
		sourceX = _source.left + (x - _destination.left);
		sourceY = _source.top + (y - _destination.top);
	}

	bool span(int y, int &left, int &right) const override {
		left = _destination.left;
		right = _destination.right;
		return y >= _destination.top && y < _destination.bottom;
	}

	bool separable() const override { return true; }

private:
	Common::Rect _source;
	Common::Rect _destination;
};

class StretchSampler : public Sampler {
public:
	StretchSampler(const Matrix &matrix, const Common::Rect &source, const Common::Rect &destination, const Fixed *quad, bool imageCodec = false,
			bool repeatsLastColumn = false, bool resamples = false, bool masked = false) : _source(source), _destination(destination),
			_countsFetches(imageCodec), _repeatsLastColumn(repeatsLastColumn), _masked(masked), _resamples(resamples), _rowsDown(true) {
		Matrix inverse;
		matrixInverse(matrix, inverse);
		Fixed points[6] = {quad[0], quad[1], quad[0] + 0x10000, quad[1], quad[0], quad[1] + 0x10000};
		transformPoints(inverse, points, 3);
		_stepX = points[2] - points[0];
		_stepY = points[5] - points[1];
		_startX = points[0] - ((Fixed)source.left << 16);
		_startY = points[1] - ((Fixed)source.top << 16);

		if (_startX < 0)
			_startX = 0;

		if (_startY < 0)
			_startY = 0;

	}

	void sample(int x, int y, int &sourceX, int &sourceY) const override {
		int column = x - _destination.left;

		// the converter that handles two pixels at a time ends a row of an even width with the
		// pixel before; the one that draws through a mask moves on to the next source pixel before
		// the pixel it draws, and does not at the last one
		if (column == _destination.width() - 1 && column > 0 && (_masked || (_repeatsLastColumn && !(_destination.width() & 1))))
			column--;

		sourceX = _source.left + (int)(((int64)_startX + (int64)column * _stepX) >> 16);
		sourceY = _source.top + (int)(((int64)_startY + (int64)(y - _destination.top) * _stepY) >> 16);
		sourceX = CLIP<int>(sourceX, _source.left, _source.right - 1);
		sourceY = CLIP<int>(sourceY, _source.top, _source.bottom - 1);
	}

	bool span(int y, int &left, int &right) const override {
		left = _destination.left;
		right = _destination.right;
		return y >= _destination.top && y < _destination.bottom;
	}

	int phase(int x, int y, int column) const override {
		// every pixel is a fetch when the steps are a pixel or more; below that a fetch is made
		// each time the position moves on
		if (!_countsFetches || _stepX >= 0x10000)
			return column;

		return (int)((((int64)_startX & 0xFFFF) + (int64)column * _stepX) >> 16);
	}

	bool resamples() const override { return _resamples; }

	bool countsRowsDown() const override { return _rowsDown; }

	// The picture was made larger by the codec that decoded it and is then converted at its new size
	// by the converter that does not scale, which counts the rows and the columns from the first one
	void convertsWhole() { _rowsDown = false; }

	bool separable() const override { return true; }

private:
	Common::Rect _source;
	Common::Rect _destination;
	Fixed _startX, _startY, _stepX, _stepY;
	bool _countsFetches;
	bool _repeatsLastColumn;
	bool _masked;
	bool _resamples;
	bool _rowsDown;
};

class TransformedSampler : public Sampler {
public:
	TransformedSampler(const Matrix &matrix, const Common::Rect &source, const Common::Rect &destination, const Fixed *quad) : _source(source),
			_destination(destination), _outline(outlineOfQuad(quad)), _perspective(matrixType(matrix) == kMatrixPerspective),
			_limitsExtent(matrixType(matrix) >= kMatrixRotateTranslate) {
		Matrix inverse;
		matrixInverse(matrix, inverse);

		// The map of the picture is made from the corners of the source rectangle, each one
		// transformed alone: a perspective matrix that cannot place a corner leaves that corner
		// where it is and places the others
		Fixed corners[4][2] = {{(Fixed)((uint32)source.left << 16), (Fixed)((uint32)source.top << 16)},
			{(Fixed)((uint32)source.right << 16), (Fixed)((uint32)source.top << 16)},
			{(Fixed)((uint32)source.left << 16), (Fixed)((uint32)source.bottom << 16)},
			{(Fixed)((uint32)source.right << 16), (Fixed)((uint32)source.bottom << 16)}};

		for (int i = 0; i < 4; i++)
			transformPoints(matrix, corners[i], 1);

		Fixed minX = corners[0][0], maxX = corners[0][0], minY = corners[0][1], maxY = corners[0][1];

		for (int i = 1; i < 4; i++) {
			minX = MIN(minX, corners[i][0]);
			maxX = MAX(maxX, corners[i][0]);
			minY = MIN(minY, corners[i][1]);
			maxY = MAX(maxY, corners[i][1]);
		}

		_columnStepX = inverse.m[0][0];
		_columnStepY = inverse.m[0][1];
		_rowStepX = inverse.m[1][0];
		_rowStepY = inverse.m[1][1];
		_startX = inverse.m[2][0] + fixMul(_columnStepX, minX) + fixMul(_rowStepX, minY);
		_startY = inverse.m[2][1] + fixMul(_columnStepY, minX) + fixMul(_rowStepY, minY);

		// The divisor of a perspective map is a 16.16 number made from the 2.30 column of the
		// inverse; it is 1.0 everywhere for the other matrices
		_columnDivisorStep = (Fixed)(((int32)inverse.m[0][2] + 0x2000) >> 14);
		_rowDivisorStep = (Fixed)(((int32)inverse.m[1][2] + 0x2000) >> 14);
		_startDivisor = fixMul(_columnDivisorStep, minX) + fixMul(_rowDivisorStep, minY) + (Fixed)(((int32)inverse.m[2][2] + 0x2000) >> 14);

		// A step of a whole pixel backwards starts one pixel earlier: the pixel that is sampled is
		// the one before the edge.
		if (_rowStepY < 0 || _columnStepY < 0) {
			Fixed smaller = MIN(_rowStepY, _columnStepY);
			if (smaller <= -0x10000)
				_startY += smaller;
		}

		if (_columnStepX < 0 || _rowStepX < 0) {
			Fixed smaller = MIN(_rowStepX, _columnStepX);
			if (smaller <= -0x10000)
				_startX += smaller;
		}

		// The map is made for the rows and columns of the box of the corners and a step beyond it:
		// what the map does not reach is not drawn
		_boxLeft = minX;
		_boxTop = minY;
		_boxRight = (int64)maxX + absolute(_columnStepY) + absolute(_columnStepX) + 0x10000;
		_boxBottom = (int64)maxY + absolute(_rowStepY) + absolute(_rowStepX) + 0x10000;

		// The first row and the first column of the bounding box that the destination holds: the
		// samples are taken a pixel apart from the corner of the box
		_firstColumn = MAX<int>(0, (int)(((int64)destination.left * 65536 - minX + 65535) >> 16));
		_firstRow = MAX<int>(0, (int)(((int64)destination.top * 65536 - minY + 65535) >> 16));
	}

	void sample(int x, int y, int &sourceX, int &sourceY) const override {
		int64 column = _firstColumn + (x - _destination.left);
		int64 row = _firstRow + (y - _destination.top);
		int32 mappedX = (int32)(uint32)((int64)(uint32)_startX + row * _rowStepX + column * _columnStepX);
		int32 mappedY = (int32)(uint32)((int64)(uint32)_startY + row * _rowStepY + column * _columnStepY);

		if (_perspective) {
			const int32 divisor = (int32)(uint32)((int64)(uint32)_startDivisor + row * _rowDivisorStep + column * _columnDivisorStep);

			if (divisor != 0x10000) {
				mappedX = fixDiv(mappedX, divisor);
				mappedY = fixDiv(mappedY, divisor);
			}
		}

		int32 fixedX = mappedX - ((int32)_source.left << 16);
		int32 fixedY = mappedY - ((int32)_source.top << 16);
		sourceX = _source.left + (int16)(fixedX >> 16);
		sourceY = _source.top + (int16)(fixedY >> 16);

		sourceX = CLIP<int>(sourceX, _source.left, _source.right - 1);
		sourceY = CLIP<int>(sourceY, _source.top, _source.bottom - 1);
	}

	bool covers(int x, int y) const override {
		if (!_limitsExtent)
			return true;

		const int64 column = _firstColumn + (x - _destination.left);
		const int64 row = _firstRow + (y - _destination.top);
		return (int64)_boxLeft + column * 0x10000 <= _boxRight && (int64)_boxTop + row * 0x10000 <= _boxBottom;
	}

	bool span(int y, int &left, int &right) const override { return _outline.span(y, left, right); }

	bool dithersDown() const override { return true; }

	// the pattern of the dither goes by the pixels that the row has converted so far, which are the
	// ones of its span
	int phase(int x, int y, int column) const override {
		int left, right;
		return _outline.span(y, left, right) ? x - left : column;
	}

private:
	static int64 absolute(Fixed value) { return value < 0 ? -(int64)value : value; }

	Common::Rect _source;
	Common::Rect _destination;
	Fixed _startX, _startY;
	Fixed _columnStepX, _columnStepY, _rowStepX, _rowStepY;
	Fixed _columnDivisorStep, _rowDivisorStep, _startDivisor;
	int _firstColumn, _firstRow;
	Fixed _boxLeft, _boxTop;
	int64 _boxRight, _boxBottom;
	OutlineRows _outline;
	bool _perspective;
	bool _limitsExtent;
};

// The source pixels that each destination pixel of a CopyBits stretch is made of along one axis.
// QuickDraw walks the axis with a phase that starts half a source pixel in: an enlarged picture
// repeats the source pixel that the centre of a destination pixel falls in (a centre on the edge of
// two goes to the first), a reduced one gives each destination pixel a run of source pixels that is
// averaged. A clip that cuts the start of the destination starts the walk where the cut leaves it.
class StretchAxis {
public:
	// skipped: the destination pixels that the clip cuts at the start; drawn: the destination
	// pixels that are drawn.
	StretchAxis(int sourceSpan, int destinationSpan, int skipped, int drawn) : _first(drawn), _count(drawn) {
		const int sourceStep = 2 * sourceSpan;
		const int destinationStep = 2 * destinationSpan;
		int phase = destinationSpan >= sourceSpan ? -sourceSpan : destinationSpan - sourceStep;
		int position = 0;

		if (skipped) {
			const int initial = sourceStep * (1 - skipped) + phase;
			position = (destinationStep - initial - 1) / destinationStep;
			phase = destinationStep * position + initial - sourceStep;

			if (phase > 0) {
				position--;
				phase -= destinationStep;
			}
		}

		if (destinationSpan >= sourceSpan) {
			int pixel = 0;

			while (pixel < drawn) {
				phase += destinationStep;

				do {
					_first[pixel] = position;
					_count[pixel++] = 1;
					phase -= sourceStep;
				} while (pixel < drawn && phase >= 0);

				position++;
			}

			return;
		}

		for (int pixel = 0; pixel < drawn; pixel++) {
			int run = 0;

			do {
				phase += destinationStep;
				run++;
			} while (phase <= 0);

			_first[pixel] = position;
			_count[pixel] = run;
			position += run;
			phase -= sourceStep;
		}
	}

	// The first source pixel of the destination pixel that is the pixel-th of the drawn ones, from
	// the start of the source, and the number of source pixels.
	int first(int pixel) const { return _first.empty() ? 0 : _first[CLIP<int>(pixel, 0, (int)_first.size() - 1)]; }
	int count(int pixel) const { return _count.empty() ? 1 : _count[CLIP<int>(pixel, 0, (int)_count.size() - 1)]; }

private:
	Common::Array<int> _first;
	Common::Array<int> _count;
};

// The mean of a sum of pixels as QuickDraw rounds it: half the number is added before the division.
inline int meanOf(int sum, int count) {
	return (sum + (count >> 1)) / count;
}

// The stretch of CopyBits. A destination pixel takes the source pixels that StretchAxis names for
// its column and its row: the rows are averaged first, each column of the run on its own, and then
// the columns, each mean rounded to a whole level.
class QuickDrawStretchSampler : public Sampler {
public:
	// drawing: the part of the destination that is drawn, which the clip may have cut;
	// largestIndex: the pixels of a colour table are not averaged, the largest index of a run
	// stands for it.
	QuickDrawStretchSampler(const Common::Rect &source, const Common::Rect &destination, const Common::Rect &drawing, bool largestIndex) : _source(source),
			_destination(destination), _drawing(drawing), _largestIndex(largestIndex),
			_columns(source.width(), destination.width(), drawing.left - destination.left, MAX<int>(drawing.width(), 0)),
			_rows(source.height(), destination.height(), drawing.top - destination.top, MAX<int>(drawing.height(), 0)) {}

	void sample(int x, int y, int &sourceX, int &sourceY) const override {
		sourceX = _source.left + CLIP<int>(firstColumn(x), 0, _source.width() - 1);
		sourceY = _source.top + CLIP<int>(firstRow(y), 0, _source.height() - 1);
	}

	bool span(int y, int &left, int &right) const override {
		left = _destination.left;
		right = _destination.right;
		return y >= _destination.top && y < _destination.bottom;
	}

	bool resamples() const override { return true; }

	Color mix(const SourcePlane &plane, int x, int y) const override {
		const int columns = columnCount(x);
		const int rows = rowCount(y);
		int sourceX, sourceY;
		sample(x, y, sourceX, sourceY);

		if (columns == 1 && rows == 1)
			return plane.color(sourceX, sourceY);

		const int lastX = _source.right - 1, lastY = _source.bottom - 1;

		if (_largestIndex && plane.isIndexed()) {
			uint largest = 0;

			for (int column = 0; column < columns; column++) {
				for (int row = 0; row < rows; row++)
					largest = MAX(largest, plane.index(MIN(sourceX + column, lastX), MIN(sourceY + row, lastY)));
			}

			return plane.colorOf(largest);
		}

		int red = 0, green = 0, blue = 0;

		for (int column = 0; column < columns; column++) {
			int verticalRed = 0, verticalGreen = 0, verticalBlue = 0;

			for (int row = 0; row < rows; row++) {
				const Color c = plane.color(MIN(sourceX + column, lastX), MIN(sourceY + row, lastY));
				verticalRed += c.red;
				verticalGreen += c.green;
				verticalBlue += c.blue;
			}

			red += meanOf(verticalRed, rows);
			green += meanOf(verticalGreen, rows);
			blue += meanOf(verticalBlue, rows);
		}

		Color mixed = plane.color(sourceX, sourceY);
		mixed.red = meanOf(red, columns);
		mixed.green = meanOf(green, columns);
		mixed.blue = meanOf(blue, columns);
		return mixed;
	}

private:
	int firstColumn(int x) const { return _columns.first(x - _drawing.left); }
	int firstRow(int y) const { return _rows.first(y - _drawing.top); }
	int columnCount(int x) const { return _columns.count(x - _drawing.left); }
	int rowCount(int y) const { return _rows.count(y - _drawing.top); }

	Common::Rect _source;
	Common::Rect _destination;
	Common::Rect _drawing;
	bool _largestIndex;
	StretchAxis _columns;
	StretchAxis _rows;
};

// A picture that is flipped, and not turned, as the image codec draws it: the source is walked row
// by row and pixel by pixel as a stretch does, from the top left corner of the transformed
// rectangle, a negative step going backwards from the pixel before the start.
class FlipSampler : public Sampler {
public:
	// flat: the converter of the pictures of 24 bits walks the pattern of the dither pixel by
	// pixel, whatever the row, once it is past the first pixel
	FlipSampler(const Matrix &matrix, const Common::Rect &source, const Common::Rect &destination, const Fixed *quad, bool flat = false,
			bool walksMirror = false) : _source(source), _destination(destination), _flat(flat), _walksMirror(walksMirror) {
		Matrix inverse;
		matrixInverse(matrix, inverse);
		Fixed minX = quad[0], minY = quad[1];

		for (int i = 1; i < 4; i++) {
			minX = MIN(minX, quad[i * 2]);
			minY = MIN(minY, quad[i * 2 + 1]);
		}

		Fixed points[6] = {minX, minY, minX + 0x10000, minY, minX, minY + 0x10000};
		transformPoints(inverse, points, 3);
		Fixed stepX = points[2] - points[0];
		Fixed stepY = points[5] - points[1];
		Fixed startX = points[0] - ((Fixed)source.left << 16);
		Fixed startY = points[1] - ((Fixed)source.top << 16);

		if (startX < 0)
			startX = 0;

		if (startY < 0)
			startY = 0;

		_columnBack = stepX < 0;
		_rowBack = stepY < 0;
		_stepX = _columnBack ? -stepX : stepX;
		_stepY = _rowBack ? -stepY : stepY;
		_fractionX = startX & 0xFFFF;
		_fractionY = startY & 0xFFFF;
		_firstColumn = (startX >> 16) - (_columnBack ? 1 : 0);
		_firstRow = (startY >> 16) - (_rowBack ? 1 : 0);
	}

	void sample(int x, int y, int &sourceX, int &sourceY) const override {
		int column = (int)(((int64)_fractionX + (int64)(x - _destination.left) * _stepX) >> 16);
		int row = (int)(((int64)_fractionY + (int64)(y - _destination.top) * _stepY) >> 16);
		sourceX = _source.left + (_columnBack ? _firstColumn - column : _firstColumn + column);
		sourceY = _source.top + (_rowBack ? _firstRow - row : _firstRow + row);
		sourceX = CLIP<int>(sourceX, _source.left, _source.right - 1);
		sourceY = CLIP<int>(sourceY, _source.top, _source.bottom - 1);
	}

	bool span(int y, int &left, int &right) const override {
		left = _destination.left;
		right = _destination.right;
		return y >= _destination.top && y < _destination.bottom;
	}

	bool dithersDown() const override { return true; }

	// only a picture that is mirrored from left to right goes through a map, unless it is a raw one
	bool mapsPixels() const override { return _columnBack && !_walksMirror; }

	// the pattern of the dither is walked by the pixels that are fetched from the source: every
	// pixel when the steps are a pixel or more
	int phase(int x, int y, int column) const override {
		if (_stepX >= 0x10000)
			return column;

		return (int)(((int64)_fractionX + (int64)column * _stepX) >> 16);
	}

	int phaseRow(int x, int y, int column, int row) const override {
		const int fetched = phase(x, y, column);
		return _flat && fetched > 0 ? fetched >> 2 : row;
	}

private:
	Common::Rect _source;
	Common::Rect _destination;
	bool _flat;
	bool _walksMirror;
	bool _columnBack, _rowBack;
	Fixed _stepX, _stepY;
	int _fractionX, _fractionY;
	int _firstColumn, _firstRow;
};

inline Color averageColors(const Color &first, const Color &second) {
	Color c;
	c.alpha = (first.alpha + second.alpha) >> 1;
	c.red = (first.red + second.red) >> 1;
	c.green = (first.green + second.green) >> 1;
	c.blue = (first.blue + second.blue) >> 1;
	return c;
}

// A picture drawn at exactly twice its size, as the image codec makes it smooth: each pixel of the
// source gives four of the target, the one at its place and the three that the means of the
// neighbours fill in. 3.0 mixes the pixel with the one on its right, the one below and the one on
// the diagonal, and repeats the last row and the last column; 4.1.2 mixes the four pixels around a
// new pixel, the missing ones of the border being the pixel itself. The converters of 8 bit
// pictures are the ones of 3.0 in every release.
class DoubleSampler : public Sampler {
public:
	// narrow: the target has 16 bits for a pixel, which the converters of 3.0 write two at a time,
	// a row that does not start at a whole pair of pixels with one of them alone; packed: the
	// source has 5 bits for a colour or is made of colour table entries, and its pixels are mixed
	// after they are cut to 5 bits; dithers: the pixels are dithered by the pattern that those
	// converters walk.
	DoubleSampler(const Common::Rect &source, const Common::Rect &destination, const Graphics::PixelFormat &format, bool mixesFour, bool narrow = false,
			bool packed = false, bool dithers = false) : _source(source), _destination(destination), _format(format), _mixesFour(mixesFour),
			_narrow(narrow), _misaligned(narrow && (destination.left & 1) != 0), _packed(packed), _dithers(dithers) {
		if (_dithers)
			countDither();
	}

	bool dithersItself() const override { return _dithers; }

	void sample(int x, int y, int &sourceX, int &sourceY) const override {
		sourceX = CLIP<int>(_source.left + ((x - _destination.left) >> 1), _source.left, _source.right - 1);
		sourceY = CLIP<int>(_source.top + ((y - _destination.top) >> 1), _source.top, _source.bottom - 1);
	}

	bool span(int y, int &left, int &right) const override {
		left = _destination.left;
		right = _destination.right;

		// the last row of a picture that starts in the middle of a pair writes one pixel less than
		// its width
		if (_narrow && !_mixesFour && _misaligned && ((y - _destination.top) >> 1) >= _source.height() - 1)
			right--;

		return y >= _destination.top && y < _destination.bottom;
	}

	Color mix(const SourcePlane &plane, int x, int y) const override {
		const int offsetX = x - _destination.left;
		const int offsetY = y - _destination.top;

		if (_narrow && !_mixesFour)
			return mixPairs(plane, offsetX, offsetY);

		const int sourceX = CLIP<int>(_source.left + (offsetX >> 1), _source.left, _source.right - 1);
		const int sourceY = CLIP<int>(_source.top + (offsetY >> 1), _source.top, _source.bottom - 1);
		const bool oddX = (offsetX & 1) != 0;
		const bool oddY = (offsetY & 1) != 0;
		const bool lastColumn = sourceX == _source.right - 1;
		const bool lastRow = sourceY == _source.bottom - 1;
		Color pixel = plane.color(sourceX, sourceY);

		if (!oddX && !oddY)
			return pixel;

		if (!_mixesFour) {
			if (lastColumn || lastRow)
				return pixel;

			if (oddX && !oddY)
				return averageColors(pixel, plane.color(sourceX + 1, sourceY));

			if (!oddX)
				return averageColors(pixel, plane.color(sourceX, sourceY + 1));

			return averageColors(pixel, plane.color(sourceX + 1, sourceY + 1));
		}

		if (oddX && !oddY)
			return lastColumn ? pixel : blend(pixel, plane.color(sourceX + 1, sourceY));

		const Color mixed = lastRow ? pixel : blend(pixel, plane.color(sourceX, sourceY + 1));
		if (!oddX)
			return mixed;

		if (lastColumn)
			return mixed;

		const Color right = plane.color(sourceX + 1, sourceY);
		return blend(mixed, lastRow ? right : blend(right, plane.color(sourceX + 1, sourceY + 1)));
	}

private:
	Common::Rect _source;
	Common::Rect _destination;
	Graphics::PixelFormat _format;
	bool _mixesFour;
	bool _narrow;
	bool _misaligned;
	bool _packed;
	bool _dithers;
	Common::Array<uint16> _rowCounter;

	// The converters of 3.0 for a target of 16 bits: the last row and the last pixel of a row are
	// copied, and the first pixel of a row that starts in the middle of a pair of pixels is written
	// alone, which moves the pairs that follow by one pixel
	Color mixPairs(const SourcePlane &plane, int offsetX, int offsetY) const {
		const int width = _source.width();
		const int height = _source.height();
		const int row = MIN<int>(offsetY >> 1, height - 1);
		const bool lower = (offsetY & 1) != 0;
		const int sourceY = _source.top + row;
		const bool alone = _misaligned && offsetX == 0;
		const int first = _misaligned ? 1 : 0;
		const int pair = _misaligned && !alone ? (offsetX - 1) >> 1 : offsetX >> 1;
		const bool second = _misaligned ? (offsetX > 0 && ((offsetX - 1) & 1) != 0) : (offsetX & 1) != 0;
		const int column = alone ? 0 : MIN<int>(first + pair, width - 1);
		const int sourceX = _source.left + column;
		Color current = plane.color(sourceX, sourceY);

		if (alone || row >= height - 1 || column >= width - 1)
			return current;

		if (_dithers) {
			const uint counter = (uint)_rowCounter[row] + (uint)(column - first);
			const int d = kOrderedDither[(counter >> 2) & 3][counter & 3];
			current.red = clampByte(current.red + d);
			current.green = clampByte(current.green + d);
			current.blue = clampByte(current.blue + d);
		}

		if (!lower)
			return second ? average(current, plane.color(sourceX + 1, sourceY)) : current;

		return average(current, second ? plane.color(sourceX + 1, sourceY + 1) : plane.color(sourceX, sourceY + 1));
	}

	// the mean of two pixels of a source that has 5 bits for a colour is made of the cut colours
	// when the target has 16 bits
	Color blend(const Color &first, const Color &second) const { return _narrow ? average(first, second) : averageWords(first, second); }

	// The converters of 4.1.2 and 5.02 that make 32 bits for a pixel average two pixels as whole
	// words: both are halved together, the bit that the halving of a channel takes from the one
	// above is taken out again where the two differ in it, and only the lowest byte of the word
	// rounds up. Two channels that both have a bit to pass on leave one too many in the channel
	// above.
	Color averageWords(const Color &first, const Color &second) const {
		const uint32 a = _format.RGBToColor((uint8)first.red, (uint8)first.green, (uint8)first.blue);
		const uint32 b = _format.RGBToColor((uint8)second.red, (uint8)second.green, (uint8)second.blue);
		const uint32 mean = (a >> 1) + (b >> 1) + ((uint8)a & (uint8)b & 1u) - (((a ^ b) >> 1) & 0x808080u);
		uint8 red, green, blue;
		_format.colorToRGB(mean, red, green, blue);

		Color c;
		c.alpha = (first.alpha + second.alpha) >> 1;
		c.red = red;
		c.green = green;
		c.blue = blue;
		return c;
	}

	Color average(const Color &first, const Color &second) const {
		if (!_packed)
			return averageColors(first, second);

		Color c;
		c.alpha = (first.alpha + second.alpha) >> 1;
		c.red = (((first.red >> 3) + (second.red >> 3)) >> 1) << 3;
		c.green = (((first.green >> 3) + (second.green >> 3)) >> 1) << 3;
		c.blue = (((first.blue >> 3) + (second.blue >> 3)) >> 1) << 3;
		return c;
	}

	// The pattern of the dither is walked by a counter that goes up by one for each pixel that is
	// smoothed and, at the end of a row, by the value of the pattern that it points to
	void countDither() {
		const int rows = _source.height();
		const int smoothed = MAX<int>(_source.width() - (_misaligned ? 2 : 1), 0);
		_rowCounter.resize(rows > 0 ? rows : 1);
		uint16 counter = 0;

		for (int row = 0; row < rows; row++) {
			_rowCounter[row] = counter;
			counter = (uint16)(counter + smoothed);
			counter = (uint16)(counter + kOrderedDither[(counter >> 2) & 3][counter & 3]);
		}
	}
};

} // End of anonymous namespace

TransferFamily transferFamily(const GraphicsMode &mode) {
	uint16 number = mode.mode & ~kModeDitherCopy;

	if (number >= kModeStraightAlpha && number <= kModeStraightAlphaBlend)
		return kFamilyAlpha;

	if (number == kModeSrcCopy)
		return kFamilyCopy;

	if (number <= kModeNotSrcBic)
		return kFamilyBoolean;

	if (number == kModeTransparent)
		return kFamilyTransparent;

	if (number >= kModeBlend && number <= kModeAdMin)
		return kFamilyArithmetic;

	return kFamilyUnknown;
}

uint32 indexedTransferMode(uint16 mode, Version version) {
	return (uint32)mode & (version >= kVersion4_12 ? 0xFFFFFF97u : 0xFFFFFFB7u);
}

namespace {

// How much of the picture the matte shows at a pixel of the source: 255 all of it, 0 none; a pixel
// outside the matte shows nothing, and with no matte every pixel shows all of it.
int matteAlpha(const Matte *matte, int x, int y) {
	if (!matte || matte->isEmpty())
		return 255;

	int left = matte->bounds.left, top = matte->bounds.top;

	if (x < left || x >= matte->bounds.right || y < top || y >= matte->bounds.bottom)
		return 0;

	int row = y - top;

	if (matte->shortRows) {
		const int height = matte->bounds.height();
		row = ((2 * row + 1) * (height - 1)) / (2 * height);
	}

	return matte->alpha[(uint)(row * matte->bounds.width() + (x - left))];
}

// Error diffusion into a device of 1, 2 or 4 bits, as the system draws a picture with the dither
// flag into such a device. The rows go to and fro, the first from left to right; half of the error
// of a pixel goes on to the next pixel of the row and the other half to the pixel below it.
class LowDepthDitherer {
public:
	// colorDiffusion: the error of every channel goes on to the next pixels whatever the device is,
	// and the entry of a colour is the one that its channels have with 5 bits
	LowDepthDitherer(const IndexedDevice &device, int width, bool colorDiffusion)
			: _device(device), _reverse(true), _errors(width * 3, 0), _mapped(colorDiffusion) {
		if (colorDiffusion)
			_kind = kColor;
		else if (device.depth() == 1 && device.isStandard())
			_kind = kBlackAndWhite;
		else if (device.isGray())
			_kind = kGray;
		else
			_kind = kColor;

		_carry[0] = _carry[1] = _carry[2] = 0;
	}

	// Start a row; true when it goes from right to left.
	bool beginRow() {
		_reverse = !_reverse;
		_carry[0] = _carry[1] = _carry[2] = 0;
		return _reverse;
	}

	// The index of the pixel at a column of the rectangle.
	byte pixel(int column, const Color &c) {
		int *error = _errors.data() + column * 3;

		if (_kind == kColor)
			return colorPixel(error, c);

		int value = clampLevel(_carry[0] + error[0] + ((5 * c.red + 9 * c.green + 2 * c.blue) >> 4));
		byte index;

		if (_kind == kBlackAndWhite) {
			if (value < 128) {
				index = 1;
			} else {
				index = 0;
				value -= 255;
			}
		} else {
			index = _device.grayEntry(value);
			value -= _device.palette()[index * 3 + 2];
		}

		_carry[0] = value >> 1;
		error[0] = value - (value >> 1);
		return index;
	}

	// The original writes a row to the device with one routine that is chosen once for the device and the mode (colour, grey or black and
	// white): it adds the error of the three channels to the pixel, cuts the result to a byte and takes the entry through the inverse
	// table, all in locals. colorRow() takes the same steps in the same order for the colour kind, for a whole row.
	// Whether the pixels go through the colours of the device with the error of the three channels
	bool isColor() const { return _kind == kColor && !_mapped; }

	// The pixels of a row that a source gives by its columns, in the order of the row: the same as pixel() for each of them, and skip()
	// for the ones that are not allowed
	void colorRow(byte *row, int left, int count, bool reverse, int origin, const byte *allowed, const int *sourceX, int sourceY, const SourcePlane &plane) {
		const byte *palette = _device.palette();
		const byte *inverse = _device.inverseTable();
		int *errors = _errors.data();
		int carry0 = _carry[0], carry1 = _carry[1], carry2 = _carry[2];

		for (int i = 0; i < count; i++) {
			const int x = reverse ? left + count - 1 - i : left + i;
			const int column = x - origin;
			int *error = errors + column * 3;

			if (!allowed[column]) {
				carry0 = carry1 = carry2 = 0;
				error[0] = error[1] = error[2] = 0;
				continue;
			}

			const Color c = plane.color(sourceX[column], sourceY);
			const int level0 = clampLevel(carry0 + error[0] + c.red);
			const int level1 = clampLevel(carry1 + error[1] + c.green);
			const int level2 = clampLevel(carry2 + error[2] + c.blue);
			const byte index = inverse[((uint)(level0 >> 4) << 8) | ((uint)(level1 >> 4) << 4) | (uint)(level2 >> 4)];
			const byte *entry = palette + index * 3;
			const int difference0 = level0 - entry[0];
			const int difference1 = level1 - entry[1];
			const int difference2 = level2 - entry[2];
			carry0 = difference0 >> 1;
			carry1 = difference1 >> 1;
			carry2 = difference2 >> 1;
			error[0] = (int8)(difference0 - carry0);
			error[1] = (int8)(difference1 - carry1);
			error[2] = (int8)(difference2 - carry2);
			row[x] = index;
		}

		_carry[0] = carry0;
		_carry[1] = carry1;
		_carry[2] = carry2;
	}

	// A pixel that the clip leaves out: the error that was to go into it is forgotten.
	void skip(int column) {
		_carry[0] = _carry[1] = _carry[2] = 0;

		for (int i = 0; i < 3; i++)
			_errors[column * 3 + i] = 0;
	}

private:
	enum Kind {
		kBlackAndWhite,
		kGray,
		kColor
	};

	static int clampLevel(int value) {
		return value < 0 ? 0 : (value > 255 ? 255 : value);
	}

	byte colorPixel(int *error, const Color &c) {
		int wanted[3] = {c.red, c.green, c.blue};
		int level[3];

		for (int i = 0; i < 3; i++)
			level[i] = clampLevel(_carry[i] + error[i] + wanted[i]);

		byte index = _mapped ? _device.mappedFiveBits((byte)level[0], (byte)level[1], (byte)level[2])
					: _device.nearest((byte)level[0], (byte)level[1], (byte)level[2]);
		const byte *entry = _device.palette() + index * 3;

		for (int i = 0; i < 3; i++) {
			int difference = level[i] - entry[i];
			_carry[i] = difference >> 1;
			// the error that goes down is kept in a byte, as the system keeps it
			error[i] = (int8)(difference - _carry[i]);
		}

		return index;
	}

	const IndexedDevice &_device;
	Kind _kind;
	bool _reverse;
	int _carry[3];
	Common::Array<int> _errors;
	bool _mapped;
};

// The mask that a matte makes of a picture: the alpha of the matte is turned into black and white
// pixels by error diffusion over the rectangle that the picture is drawn into, the rows to and fro,
// the first from left to right, and the picture is drawn where the result is black, so that the
// density of the drawn pixels follows the alpha. A pixel that the sampler does not cover has no
// alpha.
class MatteMask {
public:
	MatteMask(const Matte *matte, const Common::Point &offset, const Common::Rect &destination, const Sampler &sampler) : _area(destination) {
		if (!matte || matte->isEmpty())
			return;

		int width = destination.width();
		int height = destination.height();
		_bits.resize((uint)(width * height));
		Common::Array<int> error(width, 0);

		for (int row = 0; row < height; row++) {
			int y = destination.top + row;
			int left = 0, right = 0;
			bool covered = sampler.span(y, left, right);
			bool reverse = (row & 1) != 0;
			int carry = 0;

			for (int i = 0; i < width; i++) {
				int column = reverse ? width - 1 - i : i;
				int x = destination.left + column;
				int alpha = 0;

				if (covered && x >= left && x < right) {
					int sx, sy;
					sampler.sample(x, y, sx, sy);
					alpha = matteAlpha(matte, sx + offset.x, sy + offset.y);
				}

				int value = 255 - alpha + carry + error[column];
				value = value < 0 ? 0 : (value > 255 ? 255 : value);
				byte bit = 0;

				if (value < 128)
					bit = 1;
				else
					value -= 255;

				carry = value >> 1;
				error[column] = value - carry;
				_bits[(uint)(row * width + column)] = bit;
			}
		}
	}

	// Whether every pixel is let through
	bool isOpen() const { return _bits.empty(); }

	bool visible(int x, int y) const {
		if (_bits.empty())
			return true;

		return _bits[(uint)((y - _area.top) * _area.width() + (x - _area.left))] != 0;
	}

private:
	Common::Rect _area;
	Common::Array<byte> _bits;
};

// The index that a Boolean transfer leaves in a device: the operation works on the bits of the
// indices of the source and of the pixel that is there.
byte booleanIndex(uint16 number, byte source, byte old, uint mask) {
	switch (number) {
	case kModeSrcOr:
		return (byte)((source | old) & mask);
	case kModeSrcBic:
		return (byte)(~(source | old) & mask);
	case kModeNotSrcOr:
		return (byte)((old | ~source) & mask);
	case kModeNotSrcXor:
		return (byte)(~(source ^ old) & mask);
	case kModeNotSrcBic:
		return (byte)(source & ~old & mask);
	case kModeSrcXor:
		return (byte)((source ^ old) & mask);
	default:
		return old;
	}
}

// The entry that stands for a colour of a picture when a transfer mode combines it with what is
// there. A colour table is looked up the way a grey device looks colours up, everything else
// through the inverse table.
byte lookUp(const IndexedDevice &device, const SourcePlane &plane, int red, int green, int blue) {
	if (plane.isIndexed())
		return device.quantizeEntry((byte)red, (byte)green, (byte)blue);

	// the black and white device takes a picture of 16 bits by the weighted sum of its five bit
	// channels
	if (plane.isDirect16())
		return device.mappedFiveBits((byte)red, (byte)green, (byte)blue);

	return device.mapped((byte)red, (byte)green, (byte)blue);
}

// The index that an arithmetic transfer leaves in a device: the colour of the source and the colour
// of the entry that is there are combined as in a direct colour device, and the result is looked up
// again. The colours of a colour table have been looked up in the device before: the arithmetic is
// done on the colour of the entry that stands for them, and the result is looked up the way they
// were.
class IndexedArithmetic {
public:
	IndexedArithmetic(const IndexedDevice &device, const TransferOptions &options, const SourcePlane &plane, int width, Version version) :
			_device(device),
			_paletteSource(plane.isIndexed()), _painter(wideFormat(), options.mode, plane, width, version) {
	}

	byte pixel(const Color &c, byte old, int column, int row) {
		const byte *entry = _device.palette() + old * 3;
		byte word[4];
		WRITE_UINT32(word, 0xFF000000u | ((uint32)entry[0] << 16) | ((uint32)entry[1] << 8) | entry[2]);
		Color source = c;

		if (_paletteSource) {
			const byte *stands = _device.palette() + _device.quantizeEntry((byte)c.red, (byte)c.green, (byte)c.blue) * 3;
			source.red = stands[0];
			source.green = stands[1];
			source.blue = stands[2];
		}

		_painter.paint(word, source, column, row, column);
		uint32 result = READ_UINT32(word);
		byte red = (byte)(result >> 16), green = (byte)(result >> 8), blue = (byte)result;
		return _paletteSource ? _device.quantize(red, green, blue) : _device.mapped(red, green, blue);
	}

private:
	static Graphics::PixelFormat wideFormat() {
		return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
	}

	const IndexedDevice &_device;
	bool _paletteSource;
	DirectPainter _painter;
};

// The entry that the dither of a device writes for a pixel: the lookup of the colour holds the
// entries of a cell of 2 by 2 pixels (or four samples for the pictures that have 8 bits per
// channel), and the position of the pixel in its row and column says which of them.
byte ditheredEntry(const IndexedDevice &device, const SourcePlane &plane, bool countsRowsDown, bool dithersDown, bool mapsPixels, const Color &c, int column, int row, int width, int height,
		int wholeGroups, bool alphaMixed, bool maskedConverter, bool throughBuffer) {
	const byte r = (byte)c.red, g = (byte)c.green, b = (byte)c.blue;

	// a picture whose alpha channel was mixed with the colours of the device is dithered as one that has none; the blend that goes through a buffer of
	// 32 bits comes back to the device by the converter of the colours of 32 bits
	if ((plane.hasAlphaChannel() && !alphaMixed) || plane.isDirect16() || throughBuffer) {
		// a 32 bit source and a 16 bit one take two of the four entries of a cell: the row says
		// which pair, the column which of the two
		uint32 entry = device.ditherLookup()[IndexedDevice::cell(r, g, b)];

		// the converters of a flip and of a turn count the rows and the columns down
		if (dithersDown && plane.hasAlphaChannel())
			return (byte)(entry >> (((height - row) & 1 ? 0 : 16) + ((width - (mapsPixels ? 0 : 1) - column) & 1 ? 8 : 0)));

		// the converter that draws through a mask counts the columns down from the width, and the rows up from the first one
		if (maskedConverter)
			return (byte)(entry >> (((row & 1) ? 16 : 0) + (((width - column) & 1) ? 8 : 0)));

		if (countsRowsDown) {
			// the converters that stretch: the pixels of 32 bits go by the number of pixels that
			// follow in the row and by the parity of the rows that follow, those of 16 bits by the
			// column (the last one always has the first) and the row
			if (plane.isDirect16())
				return (byte)(entry >> (((row & 1) ? 16 : 0) + (column < width - 1 && (column & 1) ? 8 : 0)));

			return (byte)(entry >> (((height - row) & 1 ? 0 : 16) + ((width - 1 - column) & 1 ? 8 : 0)));
		}

		int parity = column < wholeGroups ? column & 1 : (width - 1 - column) & 1;
		return (byte)(entry >> (((row & 1) ? 16 : 0) + (parity ? 0 : 8)));
	}

	return device.dithered(r, g, b, width - 1 - column, countsRowsDown || alphaMixed ? height - 1 - row : row + 1);
}

// The devices of the last colour tables. A picture is drawn again and again with the same table
// and the tables of a device take long to build, so the devices stay as they were made.
class DeviceCache {
public:
	DeviceCache() : _clock(0) {}

	const IndexedDevice &get(Version version, uint depth, const byte *rgb, uint colors) {
		const uint used = MIN<uint>(colors, 256);
		Entry *oldest = &_entries[0];

		_clock++;

		for (uint i = 0; i < kEntries; i++) {
			Entry &entry = _entries[i];

			if (entry.device && entry.version == version && entry.depth == depth && entry.colors == used && memcmp(entry.rgb, rgb, used * 3) == 0) {
				entry.stamp = _clock;
				return *entry.device;
			}

			if (!entry.device || entry.stamp < oldest->stamp)
				oldest = &entry;
		}

		if (!oldest->device)
			oldest->device.reset(new IndexedDevice(version));

		oldest->version = version;
		oldest->depth = depth;
		oldest->colors = used;
		memcpy(oldest->rgb, rgb, used * 3);
		oldest->stamp = _clock;
		oldest->device->setPalette(depth, rgb, colors);
		return *oldest->device;
	}

private:
	static const uint kEntries = 6;

	struct Entry {
		Common::ScopedPtr<IndexedDevice> device;
		Version version;
		uint depth;
		uint colors;
		byte rgb[256 * 3];
		uint32 stamp;

		Entry() : version(kVersion3_0), depth(0), colors(0), stamp(0) {}
	};

	Entry _entries[kEntries];
	uint32 _clock;
};

const IndexedDevice &cachedDevice(Version version, uint depth, const byte *rgb, uint colors) {
	static DeviceCache cache;
	return cache.get(version, depth, rgb, colors);
}

// Draw into a device of 1, 2, 4 or 8 bits.
void drawIndexed(const SourcePlane &plane, const TransferTarget &target, const Common::Rect &area, const Common::Rect &converterArea, const Sampler &sampler,
		const TransferOptions &options, Version version, const MatteMask &mask) {
	Graphics::Surface &out = *target.surface;
	const IndexedDevice &device = cachedDevice(version, target.depth, target.palette, target.paletteSize);

	// A device of one bit has no arithmetic transfers: the blend copies and the adds and subtracts
	// combine the bits as the Boolean transfers do. The transparent transfer of the devices of one
	// and two bits dithers what it draws, and a pixel of the colour that it does not draw takes
	// part in the dither with the colour of the pixel that is there
	GraphicsMode mode = options.mode;
	const uint16 requested = mode.mode & ~kModeDitherCopy;
	const bool ditherTransparent = target.depth <= 2 && requested == kModeTransparent;
	if (target.depth == 1 && requested >= kModeBlend && requested <= kModeAdMin) {
		static const uint16 kOneBitModes[8] = {kModeSrcCopy, kModeSrcBic, kModeSrcXor, kModeSrcOr, kModeTransparent, kModeSrcBic, kModeSrcXor, kModeSrcOr};
		mode.mode = (mode.mode & kModeDitherCopy) | kOneBitModes[requested - kModeBlend];
	}

	// The composition mode has no procedure for the colours of a device: the picture is copied as it is, its alpha left out
	if (requested == kModeComposition)
		mode.mode = kModeSrcCopy;

	TransferFamily family = transferFamily(mode);
	uint16 number = mode.mode & ~kModeDitherCopy;
	bool lowDepth = target.depth < 8;
	const bool blackAndWhite = target.depth == 1 && device.isStandard();
	bool copy = family == kFamilyCopy;
	// a Boolean transfer with the dither flag takes the entries of the dither lookup of the device,
	// whatever its depth, and combines them with what is there
	const bool ditherBoolean = family == kFamilyBoolean && (mode.mode & kModeDitherCopy) != 0 && !plane.isIndexed();
	// QuickDraw blends a picture of indexed colours with the straight alpha blend in a buffer of 32 bits, and the 3.0 and 4.1.2 release send what it
	// makes to a device of 256 colours through the converter that dithers a copy
	const bool blendedThroughBuffer = number == kModeStraightAlphaBlend && plane.isIndexed() && !plane.hasAlphaChannel() && !lowDepth && version < kVersion5_02;
	// CopyBits takes the entry of a colour of a copy without the dither flag from the inverse table of the device, the converters from the first entry of its cell
	const bool byQuickDraw = options.path == kPathCopyBits && copy;
	// An alpha mode that draws a picture of 16 bits, which has no alpha channel, is made a copy with the dither
	const bool alphaModeOfWords = family == kFamilyAlpha && !plane.hasAlphaChannel() && plane.isDirect16();
	// 5.0.2 draws that picture on a display of fewer than 8 bits in a picture of 8 bits with the colours of a device of 256, and that picture is
	// then copied to the display with the dither of CopyBits
	const bool throughPicture8 = alphaModeOfWords && lowDepth && version >= kVersion5_02;
	bool dither = ditherTransparent || (copy && (mode.mode & kModeDitherCopy) != 0 && (lowDepth || plane.isWideDirect() || plane.isDirect16())) ||
		(family == kFamilyAlpha && plane.hasAlphaChannel()) || blendedThroughBuffer || alphaModeOfWords;
	uint pixelMask = (1u << target.depth) - 1;
	int width = area.width();
	int wholeGroups = width & ~3;
	// A copy that CopyBits dithers into a device of 256 colours diffuses the error as it does for the devices of fewer colours
	const bool diffused8 = options.diffuseIndexed && !lowDepth && copy && dither;
	LowDepthDitherer ditherer(device, width, ditherBoolean || diffused8);
	const IndexedDevice &device8 = cachedDevice(version, 8, defaultIndexedPalette(8), 256);
	IndexedArithmetic arithmetic(device, options, plane, width, version);

	// the pixel that a transparent transfer leaves alone is the one of the colour that the opcolor
	// stands for
	const bool paletteSource = plane.isIndexed();
	byte key = lookUp(device, plane, (byte)(options.mode.opColor[0] >> 8), (byte)(options.mode.opColor[1] >> 8), (byte)(options.mode.opColor[2] >> 8));

	// The colours that are there are copied to the picture of 8 bits first, with the dither that a copy to a device of 8 colours has
	Common::Array<byte> readback;
	if (family == kFamilyAlpha && plane.hasAlphaChannel() && lowDepth && number != kModeStraightAlphaBlend) {
		readback.resize((uint)(width * area.height()));
		LowDepthDitherer copier(device8, width, false);

		for (int y = area.top; y < area.bottom; y++) {
			const bool reversed = copier.beginRow();

			for (int i = 0; i < width; i++) {
				const int x = reversed ? area.right - 1 - i : area.left + i;
				const int column = x - area.left;
				const byte *colour = device.palette() + *(const byte *)out.getBasePtr(x, y) * 3;
				Color shown;
				shown.alpha = 255;
				shown.red = colour[0];
				shown.green = colour[1];
				shown.blue = colour[2];
				readback[(y - area.top) * width + column] = copier.pixel(column, shown);
			}
		}
	}

	// A sampler that takes its columns and rows apart has them looked up once, and the clip is
	// turned into a flag for each pixel of the row
	const bool separable = sampler.separable() && mask.isOpen();
	Common::Array<int> sourceX;
	Common::Array<byte> allowed;

	if (separable) {
		int unused;
		sourceX.resize((uint)area.width());
		allowed.resize((uint)area.width());

		for (int i = 0; i < area.width(); i++)
			sampler.sample(area.left + i, area.top, sourceX[(uint)i], unused);
	}

	const bool countsRows = sampler.countsRowsDown();
	const bool dithersDown = sampler.dithersDown() && plane.hasAlphaChannel();
	const bool mapsPixels = sampler.mapsPixels();

	// A copy to a device of 8 bits takes the entry of a colour, dithered or not, with nothing that
	// depends on the pixels before it
	if (separable && family == kFamilyCopy && !lowDepth && !diffused8) {
		for (int y = area.top; y < area.bottom; y++) {
			int left, right;

			if (!sampler.span(y, left, right))
				continue;

			left = MAX<int>(left, area.left);
			right = MIN<int>(right, area.right);

			if (right <= left)
				continue;

			int unused, sourceY;
			sampler.sample(left, y, unused, sourceY);

			uint count = 2;
			const int *spans = nullptr;
			int whole[2] = {left, right};

			if (options.clip) {
				spans = options.clip->spansAt(y, count);

				if (!spans)
					continue;
			} else {
				spans = whole;
			}

			const byte *sourceRow = plane.isIndexed() ? nullptr : plane.rowBase(sourceY);

			for (uint k = 0; k < count; k += 2) {
				const int to = MIN<int>(right, spans[k + 1]);

				for (int x = MAX<int>(left, spans[k]); x < to; x++) {
					const int column = x - area.left;
					const Color c = sourceRow ? plane.colorOfWord(readPixel(sourceRow + sourceX[(uint)column] * plane.bytes(), plane.bytes())) :
						plane.color(sourceX[(uint)column], sourceY);
					const byte r = (byte)c.red, g = (byte)c.green, b = (byte)c.blue;
					byte index;

					if (dither)
						index = ditheredEntry(device, plane, countsRows, dithersDown, mapsPixels, c, x - converterArea.left, y - converterArea.top, converterArea.width(), converterArea.height(), wholeGroups, false,
							options.maskedDither, false);
					else
						index = paletteSource ? device.quantizeEntry(r, g, b) : (byQuickDraw ? device.quantize(r, g, b) : device.plain(r, g, b));

					*(byte *)out.getBasePtr(x, y) = index;
				}
			}
		}

		return;
	}

	for (int y = area.top; y < area.bottom; y++) {
		bool reverse = (lowDepth && dither) || ditherBoolean || diffused8 ? ditherer.beginRow() : false;
		int left, right;

		if (!sampler.span(y, left, right))
			continue;

		left = MAX<int>(left, area.left);
		right = MIN<int>(right, area.right);

		int sourceY = 0;

		if (separable && right > left) {
			int unused;
			sampler.sample(left, y, unused, sourceY);

			if (options.clip) {
				uint count;
				const int *spans = options.clip->spansAt(y, count);
				memset(&allowed[0], 0, allowed.size());

				for (uint k = 0; k < count; k += 2) {
					for (int x = MAX<int>(left, spans[k]); x < MIN<int>(right, spans[k + 1]); x++)
						allowed[(uint)(x - area.left)] = 1;
				}
			} else {
				memset(&allowed[0], 1, allowed.size());
			}
		}

		// A copy of colours to a device of 1, 2 or 4 bits with the dither takes the pixels of the row in the order that the error goes
		if (separable && family == kFamilyCopy && lowDepth && dither && !throughPicture8 && ditherer.isColor()) {
			if (right > left)
				ditherer.colorRow((byte *)out.getBasePtr(0, y), left, right - left, reverse, area.left, allowed.data(), sourceX.data(), sourceY, plane);

			continue;
		}

		for (int i = 0; i < right - left; i++) {
			int x = reverse ? right - 1 - i : left + i;
			int column = x - area.left;
			int row = y - area.top;

			if (separable ? !allowed[(uint)column] : ((options.clip && !options.clip->contains(x, y)) || !sampler.covers(x, y) || !mask.visible(x, y))) {
				if ((lowDepth && dither) || ditherBoolean || diffused8)
					ditherer.skip(column);

				continue;
			}

			Color c = separable ? plane.color(sourceX[(uint)column], sourceY) : sampler.mix(plane, x, y);
			byte *pixel = (byte *)out.getBasePtr(x, y);

			// A picture with an alpha channel is mixed with the colour that is there before it goes to the colours of the device
			if (family == kFamilyAlpha && plane.hasAlphaChannel() && lowDepth) {
				// A device of less than 8 bits is drawn in two steps: the picture goes over the colours that are there in a picture of
				// 8 bits, as it does on a device of 8 bits, and that picture is then copied to the device with the dither
				const byte *there = number == kModeStraightAlphaBlend ? device.palette() + *pixel * 3 :
					device8.palette() + readback[row * width + column] * 3;

				if (c.alpha == 0 && number != kModeStraightAlphaBlend) {
					c.red = there[0];
					c.green = there[1];
					c.blue = there[2];
				} else {
					if (c.alpha != 255 || number == kModeStraightAlphaBlend) {
						int mixed[3];
						indexedAlphaMix(version, number, c, there, options.mode.opColor, mixed);
						c.red = mixed[0];
						c.green = mixed[1];
						c.blue = mixed[2];
					}

					// the blend with the opcolor goes to the dither as it is mixed
					if (number != kModeStraightAlphaBlend) {
						const byte entry = device8.dithered((byte)c.red, (byte)c.green, (byte)c.blue, width - 1 - column, area.height() - 1 - row);
						c.red = device8.palette()[entry * 3];
						c.green = device8.palette()[entry * 3 + 1];
						c.blue = device8.palette()[entry * 3 + 2];
					}
				}

				c.alpha = 255;
			} else if (family == kFamilyAlpha && plane.hasAlphaChannel()) {
				if (c.alpha == 0 && number != kModeStraightAlphaBlend) {
					if (ditherBoolean)
						ditherer.skip(column);

					continue;
				}

				if (c.alpha != 255 || number == kModeStraightAlphaBlend) {
					const byte *there = device.palette() + *pixel * 3;
					int mixed[3];
					indexedAlphaMix(version, number, c, there, options.mode.opColor, mixed);
					c.red = mixed[0];
					c.green = mixed[1];
					c.blue = mixed[2];
					c.alpha = 255;
				}
			}

			byte r = (byte)c.red, g = (byte)c.green, b = (byte)c.blue;
			byte index;

			if (family == kFamilyBoolean) {
				if (ditherBoolean) {
					Color shown = c;

					if (number == kModeNotSrcCopy) {
						shown.red = 255 - shown.red;
						shown.green = 255 - shown.green;
						shown.blue = 255 - shown.blue;
					}

					const byte dithered = ditherer.pixel(column, shown);
					index = number == kModeNotSrcCopy ? dithered : booleanIndex(number, dithered, *pixel, pixelMask);
				} else if (number == kModeNotSrcCopy && blackAndWhite && !paletteSource)
					// the black and white device inverts the bit that the colour gives
					index = lookUp(device, plane, r, g, b) ^ 1;
				else if (number == kModeNotSrcCopy)
					index = lookUp(device, plane, 255 - r, 255 - g, 255 - b);
				else
					index = booleanIndex(number, lookUp(device, plane, r, g, b), *pixel, pixelMask);
			} else if (family == kFamilyArithmetic) {
				index = arithmetic.pixel(c, *pixel, column, row);
			} else if (family == kFamilyTransparent) {
				index = lookUp(device, plane, r, g, b);

				if (ditherTransparent) {
					// a pixel of 32 bits is the colour when all of it is, so that the alpha has to
					// be nothing
					if (r == (byte)(options.mode.opColor[0] >> 8) && g == (byte)(options.mode.opColor[1] >> 8) && b == (byte)(options.mode.opColor[2] >> 8) &&
						(!plane.hasAlphaChannel() || c.alpha == 0)) {
						// the pixel that is there goes through the dither in the place of the one
						// of the picture, which is not drawn
						const byte *there = device.palette() + *pixel * 3;
						Color kept;
						kept.alpha = 255;
						kept.red = there[0];
						kept.green = there[1];
						kept.blue = there[2];
						ditherer.pixel(column, kept);
						index = *pixel;
					} else {
						index = ditherer.pixel(column, c);
					}
				} else if (index == key) {
					index = *pixel;
				}
			} else if (diffused8) {
				index = ditherer.pixel(column, c);
			} else if (lowDepth) {
				if (throughPicture8) {
					const byte entry = ditheredEntry(device8, plane, countsRows, dithersDown, mapsPixels, c, x - converterArea.left, y - converterArea.top, converterArea.width(),
						converterArea.height(), wholeGroups, false, options.maskedDither, false);
					Color shown;
					shown.alpha = 255;
					shown.red = device8.palette()[entry * 3];
					shown.green = device8.palette()[entry * 3 + 1];
					shown.blue = device8.palette()[entry * 3 + 2];
					index = ditherer.pixel(column, shown);
				} else if (dither)
					index = ditherer.pixel(column, c);
				else if (paletteSource)
					index = device.quantizeEntry(r, g, b);
				else if (blackAndWhite && plane.isDirect16())
					index = lookUp(device, plane, r, g, b);
				else if (plane.isDirect16())
					index = device.quantizeDirect16(r, g, b);
				else
					index = device.quantize(r, g, b);
			} else if (!dither) {
				index = paletteSource ? device.quantizeEntry(r, g, b) : (byQuickDraw ? device.quantize(r, g, b) : device.plain(r, g, b));
			} else {
				index = ditheredEntry(device, plane, countsRows, dithersDown, mapsPixels, c, x - converterArea.left, y - converterArea.top, converterArea.width(),
					converterArea.height(), wholeGroups,
					family == kFamilyAlpha && number != kModeStraightAlphaBlend, options.maskedDither, blendedThroughBuffer);
			}

			*pixel = index;
		}
	}
}

// The row writer that QuickDraw uses for a picture that it stretches into a device of 16 bits
// without the dither flag. It puts the row together two pixels to a word, the even pixel in the
// high half, and writes a word that holds only the first or the last pixel of the row through a
// mask. After such a first word it does not move on to the next one, so a row that starts at an odd
// pixel lands two pixels to the left: the first pixel is overwritten by the third, and the last two
// pixels of the row are not written.
class WordRowWriter {
public:
	WordRowWriter(Graphics::Surface &surface, int y) : _surface(surface), _y(y) {}

	// The pixels [left, right) of the row, one value for each.
	void write(int left, int right, const uint32 *pixels) {
		const bool leading = (left & 1) != 0;
		const bool trailing = (right & 1) != 0;
		int word = left >> 1;
		int remaining = (right >> 1) - word;
		uint32 firstMask = leading ? 0x0000FFFFu : 0xFFFFFFFFu;
		uint32 lastMask = trailing ? 0xFFFF0000u : 0xFFFFFFFFu;
		const int trailingPixels = trailing ? 1 : 0;
		int slots = leading ? 1 : 2;
		int shift = leading ? 0 : 16;
		uint32 assembled = 0;

		if (!trailing)
			remaining--;

		if (remaining == 0) {
			slots -= trailingPixels;
			firstMask &= lastMask;
			lastMask = 0;
		}

		while (remaining >= 0) {
			assembled = (*pixels++ | assembled) << shift;
			shift -= 16;

			if (--slots > 0)
				continue;

			remaining--;

			if (firstMask == 0xFFFFFFFFu) {
				put(word++, assembled);
			} else if (firstMask) {
				put(word, (~firstMask & get(word)) | (firstMask & assembled));
			}

			slots = 2;
			assembled = 0;
			shift = 16;
			firstMask = 0xFFFFFFFFu;

			if (remaining == 0) {
				slots -= trailingPixels;
				firstMask = lastMask;
			}
		}
	}

private:
	uint32 get(int word) const { return ((uint32)pixel(2 * word) << 16) | pixel(2 * word + 1); }

	void put(int word, uint32 value) {
		set(2 * word, value >> 16);
		set(2 * word + 1, value & 0xFFFF);
	}

	uint32 pixel(int x) const { return x >= 0 && x < _surface.w ? READ_UINT16(_surface.getBasePtr(x, _y)) : 0; }

	void set(int x, uint32 value) {
		if (x >= 0 && x < _surface.w)
			WRITE_UINT16(_surface.getBasePtr(x, _y), value);
	}

	Graphics::Surface &_surface;
	int _y;
};

// The part of a destination rectangle that a transfer draws: what the picture and the clip leave of
// it.
Common::Rect drawnArea(const TransferTarget &target, const Common::Rect &destination, const TransferOptions &options) {
	Common::Rect area = destination;
	area.clip(Common::Rect(target.surface->w, target.surface->h));

	if (options.clip)
		area.clip(options.clip->bounds());

	return area;
}

// The pixels of a target that takes its colours from the columns and rows of a source one by
// one: the same as the loop of drawSampled, with what depends on the column worked out once, and
// the clip taken by the spans of a row.
void drawSeparable(const SourcePlane &plane, Graphics::Surface &out, const Common::Rect &area, const Common::Rect &destination, const Sampler &sampler,
		const TransferOptions &options, DirectPainter &painter) {
	const int width = area.width();
	Common::Array<int> sourceX((uint)width);
	Common::Array<int> phases((uint)width);
	int unused;

	for (int i = 0; i < width; i++) {
		const int x = area.left + i;
		sampler.sample(x, area.top, sourceX[(uint)i], unused);
		phases[(uint)i] = sampler.phase(x, area.top, x - destination.left);
	}

	for (int y = area.top; y < area.bottom; y++) {
		const bool reverse = painter.beginRow();
		int left, right;

		if (!sampler.span(y, left, right))
			continue;

		left = MAX<int>(left, area.left);
		right = MIN<int>(right, area.right);

		if (right <= left)
			continue;

		int sourceY;
		sampler.sample(left, y, unused, sourceY);
		const int row = y - destination.top;

		// The error that goes on to the next pixel takes the pixels in the order of the row
		if (painter.diffuses()) {
			uint total = 2;
			const int *clipSpans = nullptr;
			int all[2] = {left, right};

			if (options.clip) {
				clipSpans = options.clip->spansAt(y, total);
			} else {
				clipSpans = all;
			}

			for (int i = 0; i < right - left; i++) {
				const int x = reverse ? right - 1 - i : left + i;
				bool inside = false;

				for (uint k = 0; k < total && clipSpans; k += 2) {
					if (x >= clipSpans[k] && x < clipSpans[k + 1]) {
						inside = true;
						break;
					}
				}

				if (!inside) {
					painter.skip(x - area.left);
					continue;
				}

				const int index = x - area.left;
				painter.paint((byte *)out.getBasePtr(x, y), plane.color(sourceX[(uint)index], sourceY), phases[(uint)index], row, index);
			}

			continue;
		}

		uint count = 2;
		const int *spans = nullptr;
		int whole[2] = {left, right};

		if (options.clip) {
			spans = options.clip->spansAt(y, count);

			if (!spans)
				continue;
		} else {
			spans = whole;
		}

		for (uint s = 0; s < count; s += 2) {
			const int from = MAX<int>(left, spans[s]);
			const int to = MIN<int>(right, spans[s + 1]);

			if (to > from && painter.copiesRuns()) {
				const int i = from - area.left;
				painter.copyRun((byte *)out.getBasePtr(from, y), sourceY, &sourceX[(uint)i], &phases[(uint)i], row, to - from);
				continue;
			}

			for (int x = from; x < to; x++) {
				const int i = x - area.left;
				painter.paint((byte *)out.getBasePtr(x, y), plane.color(sourceX[(uint)i], sourceY), phases[(uint)i], row, i);
			}
		}
	}
}

// Draw the part of a destination rectangle that the sampler covers.
void drawSampled(const TransferSource &source, const TransferTarget &target, const Common::Rect &destination, const Sampler &sampler,
		const TransferOptions &options, Version version) {
	Graphics::Surface &out = *target.surface;
	const Common::Rect area = drawnArea(target, destination, options);

	if (area.isEmpty())
		return;

	SourcePlane plane(source);

	if (target.isIndexed()) {
		MatteMask indexedMask(options.matte, options.matteOffset, destination, sampler);

		// The converter of a flip or a turn is given the whole rectangle of the picture, and what a
		// region leaves out is skipped by its map of pixels: its dither counts from that rectangle
		Common::Rect converterArea = area;
		if (sampler.dithersDown() && options.clip && !options.clip->isRect()) {
			converterArea = destination;
			converterArea.clip(Common::Rect(out.w, out.h));
		}

		// The converter that draws through a mask is given the whole rectangle of the picture, and the dither counts from its first row and column
		// whatever the destination or the clip leave out
		if (options.maskedConverter && options.maskedDither)
			converterArea = destination;

		drawIndexed(plane, target, area, converterArea, sampler, options, version, indexedMask);
		return;
	}

	GraphicsMode painted = options.mode;
	if (sampler.dithersItself())
		painted.mode &= ~kModeDitherCopy;

	// 4.1.2 has no converter for the pictures of 1, 2 and 4 bits
	const bool raster = sampler.resamples() || options.diffuse || options.raster || (version >= kVersion4_12 && source.isIndexed() && source.depth < 8);
	DirectPainter painter(out.format, painted, plane, area.width(), version, sampler.resamples() || options.diffuse, raster);
	painter.setDisplayOrder(options.displayOrder);
	painter.setPlain32(options.plain32Target);
	painter.setSameFormat32(options.sameFormat32);
	MatteMask mask(options.matte, options.matteOffset, destination, sampler);

	// A stretch that QuickDraw makes to a device of 16 bits is written by words
	if (sampler.resamples() && out.format.bytesPerPixel == 2 && !plane.isIndexed() && painter.copiesPlain() && options.matte == nullptr &&
		(!options.clip || options.clip->isRect())) {
		Common::Array<uint32> row((uint)area.width());

		for (int y = area.top; y < area.bottom; y++) {
			int left, right;

			if (!sampler.span(y, left, right))
				continue;

			left = MAX<int>(left, area.left);
			right = MIN<int>(right, area.right);

			if (right <= left)
				continue;

			for (int x = left; x < right; x++)
				row[(uint)(x - left)] = painter.plainPixel(sampler.mix(plane, x, y));

			WordRowWriter(out, y).write(left, right, row.data());
		}

		return;
	}

	if (mask.isOpen() && sampler.separable()) {
		if (area.width() * area.height() >= 2048)
			painter.useTables();

		drawSeparable(plane, out, area, destination, sampler, options, painter);
		return;
	}

	for (int y = area.top; y < area.bottom; y++) {
		bool reverse = painter.beginRow();
		int left, right;

		if (!sampler.span(y, left, right))
			continue;

		left = MAX<int>(left, area.left);
		right = MIN<int>(right, area.right);

		for (int i = 0; i < right - left; i++) {
			int x = reverse ? right - 1 - i : left + i;

			if (options.clip && !options.clip->contains(x, y)) {
				painter.skip(x - area.left);
				continue;
			}

			if (!sampler.covers(x, y) || !mask.visible(x, y)) {
				painter.skip(x - area.left);
				continue;
			}

			const int column = x - destination.left;
			const int row = sampler.phaseRow(x, y, column, y - destination.top);
			painter.paint((byte *)out.getBasePtr(x, y), sampler.mix(plane, x, y), sampler.phase(x, y, column), row, x - area.left);
		}
	}
}

} // End of anonymous namespace

namespace {

// The converters have a procedure for a picture at twice its size for every source but the ones of
// 24 bits, which are copied
bool noConverterForDouble(const Matrix &matrix, const TransferSource &source, const TransferOptions &options) {
	return options.smoothDouble && matrix.m[0][0] == 0x20000 && matrix.m[1][1] == 0x20000 && !source.isIndexed() && source.surface->format.bytesPerPixel == 3;
}

// A picture of 32 bits at exactly twice its size and a device of 16 bits: 4.1.2 and 5.02 have
// converters that write the rows themselves, when the whole of the rectangle is inside the picture
// and the clip does not cut it.
bool doublesByRows(Version version, const Matrix &matrix, const TransferSource &source, const TransferTarget &target, const Common::Rect &sourceRect,
		const Common::Rect &destination, const TransferOptions &options) {
	if (version < kVersion4_12 || !options.smoothDouble || matrix.m[0][0] != 0x20000 || matrix.m[1][1] != 0x20000)
		return false;

	if (source.isIndexed() || source.surface->format.bytesPerPixel != 4 || target.isIndexed() || target.surface->format.bytesPerPixel != 2)
		return false;

	const Graphics::PixelFormat &format = target.surface->format;
	if (format.rBits() != 5 || format.bBits() != 5 || (format.gBits() != 5 && format.gBits() != 6))
		return false;

	if (options.matte || !options.mode.isCopy() || !Common::Rect(target.surface->w, target.surface->h).contains(destination))
		return false;

	if (options.clip && !(options.clip->isRect() && options.clip->bounds().contains(destination)))
		return false;

	return destination.width() == 2 * sourceRect.width() && destination.height() == 2 * sourceRect.height();
}

// Whether the image codec makes the picture smooth that is drawn at exactly twice its size: it has
// a converter for the sources of 8, 16 and 32 bits (not for the ones of 24 bits) that draw to a
// 32 bit display with a plain copy and no mask.
bool canDouble(const Matrix &matrix, const TransferSource &source, const TransferTarget &target, const TransferOptions &options, bool mixesFour) {
	if (!options.smoothDouble || options.maskedConverter || matrix.m[0][0] != 0x20000 || matrix.m[1][1] != 0x20000)
		return false;

	if (target.isIndexed())
		return false;

	// a target of 16 bits is smoothed as 3.0 does it; the later releases mix four pixels only of a
	// source that has 16 bits, whose converters are the simple ones
	// a picture of 32 bits that goes to a display of 24 bits is made smooth by the converter to 32 bits, which the conversion to the 24 bits follows
	const uint targetBytes = target.surface->format.bytesPerPixel;
	const bool sixteenBitSource = !source.isIndexed() && source.surface->format.bytesPerPixel == 2;
	const bool wordSource = !source.isIndexed() && source.surface->format.bytesPerPixel == 4;
	if (targetBytes != 4 && !(targetBytes == 3 && wordSource) && (targetBytes != 2 || (mixesFour && !sixteenBitSource)))
		return false;

	if (options.matte || (options.clip && !options.clip->isRect()) || !options.mode.isCopy())
		return false;

	if (source.isIndexed())
		return source.depth == 8;

	const uint bytes = source.surface->format.bytesPerPixel;
	return bytes == 2 || bytes == 4;
}

// The pixels of the destination that the matte of a turned or skewed picture lets through. The
// pixels that the matte shows are a region of the source; every pixel of the box that the turned
// region covers looks up the source pixel that the inverse matrix gives for it, one sample at the
// corner of the pixel plus the fraction by which the box starts inside it, and is shown when that
// pixel is in the region. A sample that falls outside the box of the region shows nothing, and the
// last column and the last row of the box, which the whole numbers of the box leave out, show
// nothing either.
void turnedMatteRegion(const Matrix &matrix, const Common::Rect &sourceRect, const Matte &matte, const Common::Point &offset, Region &shown) {
	shown.clear();

	Common::Rect box;
	bool any = false;

	for (int y = sourceRect.top; y < sourceRect.bottom; y++) {
		for (int x = sourceRect.left; x < sourceRect.right; x++) {
			if (matteAlpha(&matte, x + offset.x, y + offset.y) == 0)
				continue;

			if (!any) {
				box = Common::Rect(x, y, x + 1, y + 1);
				any = true;
			} else {
				box.extend(Common::Rect(x, y, x + 1, y + 1));
			}
		}
	}

	if (!any)
		return;

	Fixed corners[4][2] = {{(Fixed)((uint32)box.left << 16), (Fixed)((uint32)box.top << 16)},
		{(Fixed)((uint32)box.right << 16), (Fixed)((uint32)box.top << 16)},
		{(Fixed)((uint32)box.left << 16), (Fixed)((uint32)box.bottom << 16)},
		{(Fixed)((uint32)box.right << 16), (Fixed)((uint32)box.bottom << 16)}};

	for (int i = 0; i < 4; i++)
		transformPoints(matrix, corners[i], 1);

	Fixed minX = corners[0][0], maxX = corners[0][0], minY = corners[0][1], maxY = corners[0][1];

	for (int i = 1; i < 4; i++) {
		minX = MIN(minX, corners[i][0]);
		maxX = MAX(maxX, corners[i][0]);
		minY = MIN(minY, corners[i][1]);
		maxY = MAX(maxY, corners[i][1]);
	}

	const Common::Rect bounds((int16)(minX >> 16), (int16)(minY >> 16), (int16)(maxX >> 16), (int16)(maxY >> 16));

	if (bounds.width() <= 0 || bounds.height() <= 0)
		return;

	const Fixed fractionX = (Fixed)((uint32)minX - ((uint32)bounds.left << 16));
	const Fixed fractionY = (Fixed)((uint32)minY - ((uint32)bounds.top << 16));

	// The map from the corner of the box in the destination to the corner of the box in the source
	Matrix local = matrix;
	matrixTranslate(local, (Fixed)(0u - ((uint32)bounds.left << 16)), (Fixed)(0u - ((uint32)bounds.top << 16)));

	Matrix inverse;
	matrixInverse(local, inverse);
	matrixTranslate(inverse, (Fixed)(0u - ((uint32)box.left << 16)), (Fixed)(0u - ((uint32)box.top << 16)));

	const Fixed columnX = inverse.m[0][0];
	const Fixed columnY = inverse.m[0][1];
	const Fixed rowX = inverse.m[1][0];
	const Fixed rowY = inverse.m[1][1];
	const Fixed columnW = (Fixed)(((int32)inverse.m[0][2] + 0x2000) >> 14);
	const Fixed rowW = (Fixed)(((int32)inverse.m[1][2] + 0x2000) >> 14);
	Fixed startX = fixMul(rowX, fractionY) + fixMul(columnX, fractionX) + inverse.m[2][0];
	Fixed startY = fixMul(rowY, fractionY) + fixMul(columnY, fractionX) + inverse.m[2][1];
	Fixed startW = fixMul(rowW, fractionY) + fixMul(columnW, fractionX) + (Fixed)(((int32)inverse.m[2][2] + 0x2000) >> 14);

	// A step of a whole pixel backwards starts one pixel earlier
	if (rowY < 0 || columnY < 0)
		startY += MIN(rowY, columnY);

	if (columnX < 0 || rowX < 0)
		startX += MIN(columnX, rowX);

	const Common::Rect local0(0, 0, box.width(), box.height());

	for (int y = bounds.top; y < bounds.bottom; y++) {
		Fixed accumulatedX = startX, accumulatedY = startY, divisor = startW;
		int runStart = -1;

		for (int x = bounds.left; x < bounds.right; x++) {
			Fixed mappedX = accumulatedX, mappedY = accumulatedY;

			if (divisor != 0x10000) {
				mappedX = fixDiv(mappedX, divisor);
				mappedY = fixDiv(mappedY, divisor);
			}

			const int sourceX = (int16)(mappedX >> 16);
			const int sourceY = (int16)(mappedY >> 16);
			const bool inside = local0.contains(sourceX, sourceY) &&
				matteAlpha(&matte, box.left + sourceX + offset.x, box.top + sourceY + offset.y) != 0;

			if (inside && runStart < 0)
				runStart = x;

			if (!inside && runStart >= 0) {
				shown.unionRect(Common::Rect(runStart, y, x, y + 1));
				runStart = -1;
			}

			accumulatedX += columnX;
			accumulatedY += columnY;
			divisor += columnW;
		}

		if (runStart >= 0)
			shown.unionRect(Common::Rect(runStart, y, bounds.right, y + 1));

		startX += rowX;
		startY += rowY;
		startW += rowW;
	}
}

} // End of anonymous namespace

void transferRect(const TransferSource &source, const Common::Rect &sourceRect, const TransferTarget &target, const Common::Rect &targetRect,
		const TransferOptions &options, Version version) {
	if (!source.surface || !target.surface || sourceRect.isEmpty() || targetRect.isEmpty())
		return;

	if (sourceRect.width() == targetRect.width() && sourceRect.height() == targetRect.height()) {
		drawSampled(source, target, targetRect, OffsetSampler(sourceRect, targetRect), options, version);
		return;
	}

	Matrix matrix;
	matrixFromRects(matrix, sourceRect, targetRect);
	transferWarp(source, sourceRect, matrix, target, options, version);
}

void transferWarp(const TransferSource &source, const Common::Rect &sourceRect, const Matrix &matrix, const TransferTarget &target,
		const TransferOptions &options, Version version) {
	if (!source.surface || !target.surface || sourceRect.isEmpty())
		return;

	MatrixType type = matrixType(matrix);

	// The matte of a turned picture is turned into a mask of the destination first
	if (options.matte && !options.matte->shortRows && options.matte->colors.empty() && type >= kMatrixRotate) {
		Region shown;
		turnedMatteRegion(matrix, sourceRect, *options.matte, options.matteOffset, shown);

		if (options.clip)
			shown.intersectWith(*options.clip);

		TransferOptions through = options;
		through.matte = nullptr;
		through.clip = &shown;
		transferWarp(source, sourceRect, matrix, target, through, version);
		return;
	}

	Fixed quad[8];
	Common::Rect destination = sourceRect;
	transformRect(matrix, destination, quad);

	if (destination.isEmpty())
		return;

	// A plain scale or move is a stretch; a flip, a rotation or a skew maps every pixel back
	bool flipped = matrix.m[0][0] < 0 || matrix.m[1][1] < 0;
	const bool stretched = type <= kMatrixScaleTranslate && !flipped;

	// a picture of fewer than 8 bits has no converter of the image compression manager that scales, and neither has any picture
	// for a device of fewer than 8 bits: CopyBits stretches it
	const bool stretchedByCopyBits = stretched && type != kMatrixIdentity && type != kMatrixTranslate && source.isIndexed() &&
		(source.depth < 8 || (target.isIndexed() && target.depth < 8));
	if (options.path == kPathImageCodec && !stretchedByCopyBits) {
		// the converters of 8 bit pictures are the ones of 3.0 in every release
		const bool mixesFour = version >= kVersion4_12 && !source.isIndexed();

		if (stretched && doublesByRows(version, matrix, source, target, sourceRect, destination, options)) {
			drawDoubledTo16(*source.surface, sourceRect, *target.surface, destination, (options.mode.mode & kModeDitherCopy) != 0);
		} else if (stretched && canDouble(matrix, source, target, options, mixesFour)) {
			const bool narrow = target.surface->format.bytesPerPixel == 2;
			const bool packed = source.isIndexed() || source.surface->format.bytesPerPixel == 2;
			const bool dithers = narrow && (options.mode.mode & kModeDitherCopy) != 0 && !packed;
			drawSampled(source, target, destination, DoubleSampler(sourceRect, destination, target.surface->format, mixesFour, narrow, packed, dithers),
				options, version);
		} else if (stretched && noConverterForDouble(matrix, source, options)) {
			// a picture of 24 bits at twice its size has no converter, and is copied as the copy of
			// a picture does it
			drawSampled(source, target, destination, StretchSampler(matrix, sourceRect, destination, quad, false, false, true), options, version);
		} else if (stretched && !options.smoothDouble && matrix.m[0][0] == 0x20000 && matrix.m[1][1] == 0x20000 && target.isIndexed() && !source.isIndexed() &&
				source.surface->format.bytesPerPixel == 4) {
			// a codec that makes a picture twice as large by repeating its pixels hands the converter the picture of the new size
			StretchSampler sampler(matrix, sourceRect, destination, quad, false, false, false, options.maskedConverter);
			sampler.convertsWhole();
			drawSampled(source, target, destination, sampler, options, version);
		} else if (stretched) {
			// a picture of 16 bits that is scaled to 16 bits is converted two pixels at a time
			const bool pairs = type >= kMatrixScale && !source.isIndexed() && source.surface->format.bytesPerPixel == 2 && !target.isIndexed() &&
				target.surface->format.bytesPerPixel == 2;
			StretchSampler sampler(matrix, sourceRect, destination, quad, true, pairs, false, options.maskedConverter);

			// a picture that only moves has the converter that copies it, which counts the rows and the columns from the first one
			if (type <= kMatrixTranslate)
				sampler.convertsWhole();

			drawSampled(source, target, destination, sampler, options, version);
		} else if (type <= kMatrixScaleTranslate) {
			const bool flat = !source.isIndexed() && source.surface->format.bytesPerPixel == 3;
			drawSampled(source, target, destination, FlipSampler(matrix, sourceRect, destination, quad, flat, options.mirrorsByWalking), options, version);
		} else {
			drawSampled(source, target, destination, TransformedSampler(matrix, sourceRect, destination, quad), options, version);
		}

		return;
	}

	if (stretched && type != kMatrixIdentity && type != kMatrixTranslate) {
		// The codec that hands the picture to CopyBits drops the dither of an indexed picture that goes
		// to a device that is not shallower; a stretch that CopyBits is asked for keeps it
		const uint targetDepth = target.isIndexed() ? target.depth : target.surface->format.bytesPerPixel * 8;
		const bool dithers = (options.mode.mode & kModeDitherCopy) &&
			(options.averagesIndexed || !(source.isIndexed() && targetDepth >= source.depth));
		drawSampled(source, target, destination, QuickDrawStretchSampler(sourceRect, destination, drawnArea(target, destination, options),
			source.isIndexed() && !dithers), options, version);
	} else if (stretched) {
		drawSampled(source, target, destination, StretchSampler(matrix, sourceRect, destination, quad), options, version);
	} else {
		drawSampled(source, target, destination, TransformedSampler(matrix, sourceRect, destination, quad), options, version);
	}
}

void outlineRegion(const Matrix &matrix, const Common::Rect &rect, Region &region) {
	region.clear();

	Common::Rect bounds = rect;
	Fixed quad[8];
	transformRect(matrix, bounds, quad);

	const OutlineRows outline = outlineOfQuad(quad);

	for (int row = outline.top(); row < outline.bottom(); row++) {
		int left, right;

		if (outline.span(row, left, right))
			region.unionRect(Common::Rect(left, row, right, row + 1));
	}
}

void fillRect(const TransferTarget &target, const Common::Rect &rect, uint32 color) {
	if (!target.surface)
		return;

	Common::Rect area = rect;
	area.clip(Common::Rect(target.surface->w, target.surface->h));

	for (int y = area.top; y < area.bottom; y++) {
		for (int x = area.left; x < area.right; x++)
			writePixel((byte *)target.surface->getBasePtr(x, y), target.surface->format.bytesPerPixel, color);
	}
}

void grayPalette(uint depth, byte *rgb) {
	uint count = 1u << depth;

	for (uint i = 0; i < count; i++) {
		byte level = (byte)(255 - i * 255 / (count - 1));
		rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = level;
	}
}

} // End of namespace QuickTimeModern
