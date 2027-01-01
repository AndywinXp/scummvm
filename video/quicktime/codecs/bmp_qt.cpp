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

#include "video/quicktime/codecs/qt_codecs.h"

#include "common/array.h"
#include "common/endian.h"
#include "common/stream.h"
#include "common/util.h"

namespace QuickTime {

namespace {

// The values of the compression field of the 'bmp ' extension; 2 is the run length coding of 4 bits.
const uint32 kCompressionNone = 0;
const uint32 kCompressionRle8 = 1;
const uint32 kCompressionBitFields = 3;

const OSType kCompressionAtom = MKTAG('b', 'm', 'p', ' ');
const OSType kRowOrderAtom = MKTAG('b', 'm', 'p', '1');
const OSType kBitFieldsAtom = MKTAG('b', 'm', 'p', '2');

// The color masks of the only 16 bit layout with bit fields that is accepted.
const uint32 kRedMask565 = 0xF800;
const uint32 kGreenMask565 = 0x07E0;
const uint32 kBlueMask565 = 0x001F;

/**
 * What the extensions of a description say about its bitmap.
 *
 * The compression defaults to run lengths when there is no 'bmp ' atom; the bit fields are
 * looked at in 5.02 only, and only the 5-6-5 layout is understood. The older releases keep the low
 * half of the compression field and always start from the bottom.
 */
struct BmpFormat {
	bool hasCompression;
	uint32 compression;
	bool bottomUp;
	bool hasBitFields;
	bool bitFields565;

	BmpFormat() : hasCompression(false), compression(kCompressionRle8), bottomUp(true), hasBitFields(false), bitFields565(false), _rowOrderSeen(false),
		_hasMasks(false) {
		_masks[0] = _masks[1] = _masks[2] = _masks[3] = 0;
	}

	// The first atom of each kind counts.
	void add(OSType type, const byte *data, uint32 size, Version version) {
		if (type == kCompressionAtom && size >= 4 && !hasCompression) {
			hasCompression = true;
			compression = version >= kVersion5_02 ? READ_BE_UINT32(data) : READ_BE_UINT16(data + 2);
		} else if (type == kRowOrderAtom && size >= 1 && !_rowOrderSeen) {
			_rowOrderSeen = true;
			bottomUp = data[0] != 0 || version < kVersion4_12;
		} else if (type == kBitFieldsAtom && size >= 16 && !_hasMasks) {
			_hasMasks = true;
			for (uint i = 0; i < 4; i++)
				_masks[i] = READ_BE_UINT32(data + i * 4);
		}
	}

	// Called when every atom is in: the bit fields of a 16 bit bitmap are accepted when they are
	// the 5-6-5 ones and turn the compression into none otherwise.
	void finish(uint depth, Version version) {
		if (version >= kVersion5_02 && compression == kCompressionBitFields && _hasMasks) {
			if (depth == 16 && _masks[0] == kRedMask565 && _masks[1] == kGreenMask565 && _masks[2] == kBlueMask565) {
				hasBitFields = true;
				bitFields565 = true;
			} else {
				compression = kCompressionNone;
			}
		}
	}

private:
	bool _rowOrderSeen;
	bool _hasMasks;
	uint32 _masks[4];
};

/**
 * The bytes of a sample, read from the front.
 */
struct Source {
	const byte *data;
	uint32 size;
	uint32 position;

	Source(const byte *bytes, uint32 count) : data(bytes), size(count), position(0) {}

	uint32 left() const { return size - position; }

	bool read(byte &value) {
		if (position >= size)
			return false;

		value = data[position++];
		return true;
	}
};

/**
 * Windows bitmaps in the form of the BMP decompressor of QuickTime ('WRLE').
 *
 * The sample is the pixel data of a bitmap without its file header: rows of
 * 1, 4, 8, 16, 24 or 32 bit pixels padded to four bytes, or run length coded
 * rows of 4 or 8 bit pixels. The rows come from the bottom up unless the
 * description says that they do not. The decoder writes the pixels the way the
 * original writes them into the pixel map that it asks for: indices for the
 * depths up to 8, big endian 5-5-5 words for 16 bits, and the bytes alpha, red,
 * green, blue for 24 and 32 bits. The pixel map is kept from one sample to the
 * next, so that a run length sample that skips pixels leaves them as they were.
 *
 * What a release accepts grows: 3.0 takes 1, 4, 8 and 24 bits and always
 * starts from the bottom; 4.1.2 adds the grey depths 36 and 40 and the order of
 * the rows; 5.02 adds 16 and 32 bits and the 5-6-5 bit fields.
 */
class BmpQt : public QtCodec {
public:
	BmpQt(uint16 width, uint16 height, uint16 depth, Version version);
	~BmpQt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override;
	void setDescriptionExtensions(const byte *extensions, uint32 size) override;
	void setDescriptionPalette(const byte *palette, uint colors) override;
	void setDescriptionColorTable(const ColorTable *table) override;

private:
	// the rows of the pixel map, from the first one to be written
	int32 rowOffset(int row) const { return (_format.bottomUp ? _height - 1 - row : row) * _rowBytes; }

	bool put(int32 offset, byte value);
	void eraseToWhite();
	void copyRows(Source &source);
	void convertRows24(Source &source);
	void convertRows32(Source &source);
	void convertRows16(Source &source);
	void decodeRle8(Source &source);
	void decodeRle4(Source &source);
	void unpackNibbles(int32 row, Common::Array<byte> &pixels) const;
	void packNibbles(const Common::Array<byte> &pixels, int32 row);
	bool rowExists(int32 row) const { return row >= 0 && row < _height; }
	void toSurface();

	Version _version;
	int _width;
	int _height;
	uint _depth;
	uint _pixelBits;       // The depth of the pixel map that the decoder writes.
	int32 _sourceRowBytes;
	int32 _rowBytes;
	BmpFormat _format;
	bool _erased;          // The pixel map has been set to white once.
	Common::Array<byte> _palette;
	Common::Array<uint16> _components; // red, green and blue of the entries of the table of the description, as they stand
	Common::Array<byte> _bitmap;
	Graphics::Surface _surface;
};

BmpQt::BmpQt(uint16 width, uint16 height, uint16 depth, Version version) : _version(version), _width(width), _height(height),
		_depth(depth > 32 ? depth - 32 : depth), _erased(false) {
	_sourceRowBytes = (((int32)width * (int32)_depth + 31) >> 3) & ~3;

	// a 24 bit bitmap is drawn at 32 bits
	_pixelBits = _depth == 24 ? 32 : _depth;
	_rowBytes = (((int32)width * (int32)_pixelBits + 31) >> 3) & ~3;
	_bitmap.resize((uint)(_rowBytes * (int32)height));
	memset(_bitmap.data(), 0, _bitmap.size());
	_surface.create(width, height, getPixelFormat());
}

Graphics::PixelFormat BmpQt::getPixelFormat() const {
	switch (_pixelBits) {
	case 16:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case 32:
		return Graphics::PixelFormat::createFormatARGB32();
	default:
		return Graphics::PixelFormat::createFormatCLUT8();
	}
}

void BmpQt::setDescriptionExtensions(const byte *extensions, uint32 size) {
	_format = BmpFormat();
	for (uint32 position = 0; position + 8 <= size;) {
		const uint32 atomSize = READ_BE_UINT32(extensions + position);
		if (atomSize < 8 || atomSize > size - position)
			break;

		_format.add(READ_BE_UINT32(extensions + position + 4), extensions + position + 8, atomSize - 8, _version);
		position += atomSize;
	}

	_format.finish(_depth, _version);
}

void BmpQt::setDescriptionPalette(const byte *palette, uint colors) {
	_palette.clear();
	if (!palette)
		return;

	_palette.resize(colors * 3);
	memcpy(_palette.data(), palette, colors * 3);
}

void BmpQt::setDescriptionColorTable(const ColorTable *table) {
	_components.clear();
	if (!table)
		return;

	for (uint i = 0; i < table->entries.size(); i++) {
		_components.push_back(table->entries[i].red);
		_components.push_back(table->entries[i].green);
		_components.push_back(table->entries[i].blue);
	}
}

bool BmpQt::put(int32 offset, byte value) {
	if (offset < 0 || offset >= (int32)_bitmap.size())
		return false;

	_bitmap[offset] = value;
	return true;
}

// The pixel map that the pictures are drawn into is white to start with, so what a run length
// sample does not reach shows the entry of the color table that is nearest to white.
void BmpQt::eraseToWhite() {
	if (_pixelBits > 8)
		return;

	// the entries of a table of the description are compared with white at the 16 bits of their components,
	// by the sum of the differences
	const bool exact = !_components.empty();
	const uint colors = exact ? _components.size() / 3 : _palette.size() / 3;
	const uint32 white = exact ? 0xFFFF : 255;
	uint best = 0;
	uint64 bestDistance = ~(uint64)0;
	for (uint i = 0; i < colors; i++) {
		const uint32 red = white - (exact ? _components[i * 3] : _palette[i * 3]);
		const uint32 green = white - (exact ? _components[i * 3 + 1] : _palette[i * 3 + 1]);
		const uint32 blue = white - (exact ? _components[i * 3 + 2] : _palette[i * 3 + 2]);
		const uint64 distance = exact ? (uint64)red + green + blue : (uint64)red * red + (uint64)green * green + (uint64)blue * blue;
		if (distance < bestDistance) {
			bestDistance = distance;
			best = i;
		}
	}

	// every pixel of a byte holds the index
	byte pattern = (byte)best;
	if (_pixelBits == 4)
		pattern = (byte)((best << 4) | (best & 0x0F));
	else if (_pixelBits == 1)
		pattern = (best & 1) ? 0xFF : 0x00;

	memset(_bitmap.data(), pattern, _bitmap.size());
}

// The rows of a bitmap of 1, 4 or 8 bits are already the rows of the pixel map.
void BmpQt::copyRows(Source &source) {
	for (int row = 0; row < _height; row++) {
		const uint32 count = MIN<uint32>((uint32)_sourceRowBytes, source.left());
		const int32 offset = rowOffset(row);
		if (count == 0)
			return;

		memcpy(_bitmap.data() + offset, source.data + source.position, MIN<uint32>(count, (uint32)_rowBytes));
		source.position += _sourceRowBytes;
		source.position = MIN(source.position, source.size);
	}
}

void BmpQt::convertRows24(Source &source) {
	for (int row = 0; row < _height; row++) {
		if (source.left() < (uint32)_width * 3)
			return;

		byte *output = _bitmap.data() + rowOffset(row);
		const byte *pixels = source.data + source.position;
		for (int x = 0; x < _width; x++, output += 4, pixels += 3) {
			output[0] = 0;
			output[1] = pixels[2];
			output[2] = pixels[1];
			output[3] = pixels[0];
		}

		source.position += MIN<uint32>((uint32)_sourceRowBytes, source.left());
	}
}

// The alpha byte of every pixel of a row is the one of its first pixel.
void BmpQt::convertRows32(Source &source) {
	for (int row = 0; row < _height; row++) {
		if (source.left() < (uint32)_width * 4)
			return;

		byte *output = _bitmap.data() + rowOffset(row);
		const byte *pixels = source.data + source.position;
		const byte alpha = _width > 0 ? pixels[3] : 0;
		for (int x = 0; x < _width; x++, output += 4, pixels += 4) {
			output[0] = alpha;
			output[1] = pixels[2];
			output[2] = pixels[1];
			output[3] = pixels[0];
		}

		source.position += MIN<uint32>((uint32)_sourceRowBytes, source.left());
	}
}

// A word of the bit field layout 5-6-5 becomes a 1-5-5-5 one (the green loses its low bit); any
// other word has its two bytes exchanged.
void BmpQt::convertRows16(Source &source) {
	for (int row = 0; row < _height; row++) {
		if (source.left() < (uint32)_width * 2)
			return;

		byte *output = _bitmap.data() + rowOffset(row);
		const byte *pixels = source.data + source.position;
		for (int x = 0; x < _width; x++, output += 2, pixels += 2) {
			if (_format.hasBitFields && _format.bitFields565) {
				const uint16 pixel = (uint16)(pixels[0] | (pixels[1] << 8));
				const uint16 regrouped = (uint16)((pixel & 0xFFC0) | ((pixel & 0x1F) << 1));
				const uint16 converted = (uint16)((pixel >> 9) | (regrouped << 7));
				output[0] = (byte)(converted & 0xFF);
				output[1] = (byte)(converted >> 8);
			} else {
				output[0] = pixels[1];
				output[1] = pixels[0];
			}
		}

		source.position += MIN<uint32>((uint32)_sourceRowBytes, source.left());
	}
}

// A run is a count and a byte; a count of zero is an escape: end of line, end of bitmap, a move
// right and down, or a run of literal bytes (padded to an even number).
void BmpQt::decodeRle8(Source &source) {
	const int32 stride = _rowBytes;
	const int32 step = _format.bottomUp ? -stride : stride;
	int32 line = rowOffset(0);
	int32 output = line;

	for (;;) {
		byte count, value;
		if (!source.read(count) || !source.read(value))
			return;

		if (count) {
			for (; count; --count)
				put(output++, value);
		} else if (value == 0) {
			line += step;
			output = line;
		} else if (value == 1) {
			return;
		} else if (value == 2) {
			byte columns, rows;
			if (!source.read(columns) || !source.read(rows))
				return;

			output += columns;
			if (rows) {
				line += (int32)rows * step;
				output += (int32)rows * step;
			}
		} else {
			const bool odd = (value & 1) != 0;
			for (; value; --value) {
				byte literal;
				if (!source.read(literal))
					return;

				put(output++, literal);
			}

			byte padding;
			if (odd)
				source.read(padding);
		}
	}
}

// The pixels of a row of 4 bits: one to a byte, the first pixel of a pair as the low nibble moved
// up.
void BmpQt::unpackNibbles(int32 row, Common::Array<byte> &pixels) const {
	const byte *packed = _bitmap.data() + row * _rowBytes;
	uint index = 0;
	int remaining = _width;
	while (remaining) {
		pixels[index++] = (byte)(*packed << 4);
		--remaining;
		if (remaining) {
			--remaining;
			pixels[index++] = *packed & 0x0F;
			++packed;
		}
	}
}

void BmpQt::packNibbles(const Common::Array<byte> &pixels, int32 row) {
	int32 offset = row * _rowBytes;
	uint index = 0;
	int remaining = _width;
	while (remaining) {
		const byte high = (byte)(pixels[index++] << 4);
		--remaining;
		put(offset, high);
		if (remaining) {
			--remaining;
			put(offset, (byte)(pixels[index++] | high));
			++offset;
		}
	}
}

// The same codes as the 8 bit coding, but the pixels are nibbles. A row is held one pixel to a
// byte while it is made, and packed back when it is done.
void BmpQt::decodeRle4(Source &source) {
	const int32 step = _format.bottomUp ? -1 : 1;
	Common::Array<byte> pixels((uint)(2 * _rowBytes + 2));
	memset(pixels.data(), 0, pixels.size());

	int32 row = _format.bottomUp ? _height - 1 : 0;
	uint output = 0;
	if (rowExists(row))
		unpackNibbles(row, pixels);

	for (;;) {
		byte count, value;
		if (!source.read(count) || !source.read(value))
			return;

		if (count) {
			for (; count;) {
				if (output < pixels.size())
					pixels[output] = (byte)(value >> 4);

				output++;
				--count;
				if (count) {
					if (output < pixels.size())
						pixels[output] = value & 0x0F;

					output++;
					--count;
				}
			}
		} else if (value == 0) {
			if (rowExists(row))
				packNibbles(pixels, row);

			output = 0;
			row += step;
			if (rowExists(row))
				unpackNibbles(row, pixels);
		} else if (value == 1) {
			if (rowExists(row))
				packNibbles(pixels, row);

			return;
		} else if (value == 2) {
			byte columns, rows;
			if (!source.read(columns) || !source.read(rows))
				return;

			output += columns;
			if (rows) {
				if (rowExists(row))
					packNibbles(pixels, row);

				row += (int32)rows * step;
				if (rowExists(row))
					unpackNibbles(row, pixels);
			}
		} else {
			const bool odd = (value & 3) == 1 || (value & 3) == 2;
			for (; value;) {
				byte literal;
				if (!source.read(literal))
					return;

				if (output < pixels.size())
					pixels[output] = (byte)(literal >> 4);

				output++;
				--value;
				if (value) {
					if (output < pixels.size())
						pixels[output] = literal & 0x0F;

					output++;
					--value;
				}
			}

			byte padding;
			if (odd)
				source.read(padding);
		}
	}
}

void BmpQt::toSurface() {
	for (int y = 0; y < _height; y++) {
		const byte *packed = _bitmap.data() + y * _rowBytes;
		byte *output = (byte *)_surface.getBasePtr(0, y);
		switch (_pixelBits) {
		case 1:
			for (int x = 0; x < _width; x++)
				output[x] = (packed[x >> 3] >> (7 - (x & 7))) & 1;
			break;
		case 4:
			for (int x = 0; x < _width; x++)
				output[x] = (x & 1) ? (packed[x >> 1] & 0x0F) : (packed[x >> 1] >> 4);
			break;
		case 16:
			for (int x = 0; x < _width; x++)
				((uint16 *)output)[x] = (uint16)((packed[x * 2] << 8) | packed[x * 2 + 1]);
			break;
		case 32:
			// the surface has the bytes in the order of the pixel map: alpha, red, green, blue
			memcpy(output, packed, (size_t)_width * 4);
			break;
		default:
			memcpy(output, packed, _width);
			break;
		}
	}
}

const Graphics::Surface *BmpQt::decodeFrame(Common::SeekableReadStream &stream) {
	Common::Array<byte> sample;
	sample.resize(stream.size() - stream.pos());
	if (sample.empty() || stream.read(sample.data(), sample.size()) != sample.size())
		return nullptr;

	// A sample that is shorter than its rows is read on into the memory that follows it, which a
	// fresh block holds as zeros: the pixels that the sample does not reach come out as zero
	if (!((_depth == 4 || _depth == 8) && _format.compression)) {
		const uint32 whole = (uint32)(_sourceRowBytes * _height);
		if (sample.size() < whole)
			sample.resize(whole, 0);
	}

	Source source(sample.data(), sample.size());
	if (!_erased) {
		eraseToWhite();
		_erased = true;
	}

	switch (_depth) {
	case 1:
		copyRows(source);
		break;
	case 4:
		if (_format.compression)
			decodeRle4(source);
		else
			copyRows(source);
		break;
	case 8:
		if (_format.compression)
			decodeRle8(source);
		else
			copyRows(source);
		break;
	case 16:
		convertRows16(source);
		break;
	case 24:
		convertRows24(source);
		break;
	case 32:
		convertRows32(source);
		break;
	default:
		return nullptr;
	}

	toSurface();
	return &_surface;
}

} // End of anonymous namespace

uint16 bmpWantedPixelSize(uint16 depth, int clutId, Version version) {
	uint16 wanted = depth;
	switch (depth) {
	case 1:
		wanted = clutId == 33 ? 33 : depth;
		break;
	case 4:
		wanted = clutId == 36 ? 36 : depth;
		break;
	case 8:
		wanted = clutId == 40 ? 40 : depth;
		break;
	case 24:
		wanted = 32;
		break;
	case 32:
		wanted = version >= kVersion5_02 ? 32 : depth;
		break;
	default:
		break;
	}

	return wanted;
}

bool bmpAcceptsDepth(uint16 depth, Version version) {
	switch (depth) {
	case 1:
	case 4:
	case 8:
	case 24:
		return true;
	case 36:
	case 40:
		return version >= kVersion4_12;
	case 16:
	case 32:
		return version >= kVersion5_02;
	default:
		return false;
	}
}

namespace {

const OSType kGammaAtom = MKTAG('g', 'a', 'm', 'a');

// The gamma of a description: the value of its 'gama' atom, 0 for a description without one.
uint32 gammaOf(const SampleDescription &description) {
	for (uint i = 0; i < description.extensions.size(); i++) {
		if (description.extensions[i].type == kGammaAtom && description.extensions[i].data.size() >= 4)
			return READ_BE_UINT32(description.extensions[i].data.data());
	}

	return 0;
}

bool sameColorTable(const ColorTable &first, const ColorTable &second) {
	if (first.entries.size() != second.entries.size())
		return false;

	for (uint i = 0; i < first.entries.size(); i++) {
		if (first.entries[i].red != second.entries[i].red || first.entries[i].green != second.entries[i].green ||
				first.entries[i].blue != second.entries[i].blue)
			return false;
	}

	return true;
}

} // End of anonymous namespace

bool bmpDescriptionsEquivalent(const SampleDescription &first, const SampleDescription &second, Version version) {
	const VideoFields &a = first.video;
	const VideoFields &b = second.video;

	// what the manager asks of any two descriptions before it takes them for the same
	if (first.format != second.format || a.width != b.width || a.height != b.height || a.hRes != b.hRes || a.vRes != b.vRes)
		return false;

	if (version >= kVersion4_12 && gammaOf(first) != gammaOf(second))
		return false;

	// the table of a description has to be the same table
	const bool sameTable = a.clutId != 0 || (a.hasColorTable && b.hasColorTable && sameColorTable(a.colorTable, b.colorTable));

	if (version < kVersion5_02) {
		// the decompressor has no answer of its own: the manager compares the descriptions
		return a.revision == b.revision && a.temporalQuality == b.temporalQuality && a.spatialQuality == b.spatialQuality &&
			a.frameCount == b.frameCount && a.depth == b.depth && a.version == b.version && a.clutId == b.clutId && sameTable;
	}

	// release 5.02 asks for the same depth, colour table and way of coding
	if (a.depth != b.depth || a.clutId != b.clutId || !sameTable)
		return false;

	BmpFormat formatA, formatB;
	for (uint i = 0; i < first.extensions.size(); i++)
		formatA.add(first.extensions[i].type, first.extensions[i].data.data(), first.extensions[i].data.size(), version);

	for (uint i = 0; i < second.extensions.size(); i++)
		formatB.add(second.extensions[i].type, second.extensions[i].data.data(), second.extensions[i].data.size(), version);

	formatA.finish(a.depth, version);
	formatB.finish(b.depth, version);
	return formatA.compression == formatB.compression && formatA.hasBitFields == formatB.hasBitFields &&
		formatA.bottomUp == formatB.bottomUp;
}

Image::Codec *createBmpCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	if (!bmpAcceptsDepth(depth, version))
		return nullptr;

	return new BmpQt(width, height, depth, version);
}

} // End of namespace QuickTime
