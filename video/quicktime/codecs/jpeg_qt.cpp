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

#include "video/quicktime/codecs/jpeg_fields.h"

namespace QuickTime {

namespace {

// The position of a coefficient in the block (row by row) for every position of the zigzag scan.
const byte kZigZagToNatural[64] = {
	0x00, 0x01, 0x08, 0x10, 0x09, 0x02, 0x03, 0x0A, 0x11, 0x18, 0x20, 0x19, 0x12, 0x0B, 0x04, 0x05,
	0x0C, 0x13, 0x1A, 0x21, 0x28, 0x30, 0x29, 0x22, 0x1B, 0x14, 0x0D, 0x06, 0x07, 0x0E, 0x15, 0x1C,
	0x23, 0x2A, 0x31, 0x38, 0x39, 0x32, 0x2B, 0x24, 0x1D, 0x16, 0x0F, 0x17, 0x1E, 0x25, 0x2C, 0x33,
	0x3A, 0x3B, 0x34, 0x2D, 0x26, 0x1F, 0x27, 0x2E, 0x35, 0x3C, 0x3D, 0x36, 0x2F, 0x37, 0x3E, 0x3F};

// The inverse transform folds a scale of its rows and columns into the quantisation table: 28
// distinct 16.16 factors, and the one that each position of a block takes.
const uint32 kQuantScale[28] = {
	0x007B20D8, 0x0073FBFC, 0x006D413D, 0x00686214, 0x006253A6, 0x00587DE3, 0x0058C543, 0x00539EBA, 0x004B418C, 0x00400000,
	0x0045BF1F, 0x0041B328, 0x003B20D8, 0x003248D4, 0x0027821D, 0x00300AD3, 0x002D413D, 0x0028BA70, 0x0022A2F5, 0x001B36B9,
	0x0012BEC3, 0x00187DE3, 0x0017121A, 0x0014C35A, 0x0011A856, 0x000DDF9B, 0x00098E63, 0x0004DF28};

const byte kQuantScaleIndex[64] = {
	0x09, 0x06, 0x07, 0x08, 0x09, 0x0D, 0x12, 0x18, 0x06, 0x00, 0x01, 0x03, 0x06, 0x0A, 0x0F, 0x15,
	0x07, 0x01, 0x02, 0x04, 0x07, 0x0B, 0x10, 0x16, 0x08, 0x03, 0x04, 0x05, 0x08, 0x0C, 0x11, 0x17,
	0x09, 0x06, 0x07, 0x08, 0x09, 0x0D, 0x12, 0x18, 0x0D, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x13, 0x19,
	0x12, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x1A, 0x18, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B};

// How many rows of a block the first pass of the inverse transform works on, by the position in the
// block of the last coefficient that the stream gave. The rows after them are taken as zero.
const byte kRowsToTransform[64] = {
	0x01, 0x01, 0x02, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
	0x05, 0x05, 0x05, 0x05, 0x06, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07,
	0x07, 0x07, 0x07, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
	0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08};

// Fixed point (13 bits) factors of the inverse transform.
const int32 kCos4 = 0x2D41;
const int32 kSin6 = 0x539F;
const int32 kSin2 = 0x22A3;
const int32 kCos6 = 0x187E;

// The four colour difference tables: the first value and the step of the 16.16 fixed point sequence
// of each.
const int32 kColorStart[4] = {5766400, 11983872, -29695744, -23342336};
const int32 kColorStep[4] = {-22525, -46812, 115999, 91181};

// The tag of the header that Motion-JPEG puts in front of a field
const uint32 kMjpegTag = MKTAG('m', 'j', 'p', 'g');

// The Huffman tables of Annex K of the standard: how many codes there are of each length from 1 to
// 16 (the first entry is not used) and the symbols in the order of their codes.
const byte kStandardDcLumaCounts[17] = {
	0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

const byte kStandardDcChromaCounts[17] = {
	0x00, 0x00, 0x03, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00};

const byte kStandardAcLumaCounts[17] = {
	0x00, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05, 0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D};

const byte kStandardAcChromaCounts[17] = {
	0x00, 0x00, 0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77};

const byte kStandardDcValues[12] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B};

const byte kStandardAcLumaValues[162] = {
	0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
	0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0,
	0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
	0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
	0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
	0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
	0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7,
	0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5,
	0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
	0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
	0xF9, 0xFA};

const byte kStandardAcChromaValues[162] = {
	0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
	0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0,
	0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
	0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
	0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
	0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
	0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5,
	0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3,
	0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
	0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
	0xF9, 0xFA};

enum ColorTable {
	kCbToGreen,
	kCrToGreen,
	kCbToBlue,
	kCrToRed
};

const int kColorOrigin = 256;
const int kColorEntries = 512;
const int kMaxMcuSide = 16;

/**
 * The bits of the entropy coded data, through a window of 32 bits.
 *
 * A byte that is 0xFF is followed by a stuffed zero byte that is not data, except in the data of
 * Motion-JPEG B, which has none. The window is filled only when a symbol is going to be read, so a
 * symbol of a long code followed by a long value reads bits that are not in the window yet: they
 * are zeros. The data past the end of the sample reads as zeros too, and is counted.
 */
class BitCursor {
public:
	BitCursor() : _data(nullptr), _size(0), _pos(0), _window(0), _consumed(32), _overrun(0), _stuffing(true) {}

	// Whether a zero byte after a byte of 0xFF is stuffing. It stays as it is when the cursor
	// starts again.
	void setStuffing(bool on) { _stuffing = on; }

	void start(const byte *data, uint32 size, uint32 pos) {
		_data = data;
		_size = size;
		_pos = pos;
		_window = 0;
		_consumed = 32;
		_overrun = 0;
	}

	uint32 overrun() const { return _overrun; }
	uint32 position() const { return _pos; }
	int consumedBits() const { return _consumed; }

	// Starts the window again where the data that the window took in but the scan did not use
	// begins. A negative count goes forward.
	void giveBack(int bytes) {
		const int32 end = (int32)(_pos + _overrun) - bytes;
		const uint32 at = end < 0 ? 0 : (uint32)end;
		_pos = MIN(at, _size);
		_overrun = at - _pos;
		_window = 0;
		_consumed = 32;
	}

	byte nextByte() {
		if (_pos < _size)
			return _data[_pos++];

		_overrun++;
		return 0;
	}

	byte peekByte() const { return _pos < _size ? _data[_pos] : 0; }

	void refill(bool stuffed) {
		while (_consumed >= 8) {
			const byte value = nextByte();
			if (stuffed && _stuffing && value == 0xFF && peekByte() == 0 && _pos < _size)
				_pos++;

			_window = (_window << 8) | value;
			_consumed -= 8;
		}
	}

	uint32 peek(int count) const { return (_window << (_consumed & 31)) >> (32 - count); }
	void skip(int count) { _consumed += count; }

	// The next byte boundary of the bit position, then a byte through the window
	void alignToByte() { _consumed += (-_consumed) & 7; }

	byte readByte(bool stuffed) {
		refill(stuffed);
		const byte value = (byte)peek(8);
		_consumed += 8;
		return value;
	}

	// A value of size bits: a leading one is the number itself, a leading zero makes the number
	// minus (2^size - 1)
	int32 readSigned(int size) {
		const uint32 shifted = _window << (_consumed & 31);
		int32 value;
		if ((int32)shifted < 0)
			value = (int32)(shifted >> (32 - size));
		else
			value = -(int32)((~shifted) >> (32 - size));

		_consumed += size;
		return value;
	}

private:
	const byte *_data;
	uint32 _size;
	uint32 _pos;
	uint32 _window;
	int _consumed;
	uint32 _overrun;
	bool _stuffing;
};

/**
 * The Huffman code of one table of the stream, in the two levels that the module reads it in.
 *
 * The first level is indexed by the first bits of the window, as many as the table has, up to 12,
 * and gives the length and the symbol of a code that fits in them. The codes that are longer all
 * begin with the same few one bits: the entry of those prefixes says to go on with the second
 * level, which is indexed by the bits after them. The window is filled again between the two, which
 * is what makes a long code differ from a short one for the reading of the value bits that follow
 * it.
 */
class HuffmanTable {
public:
	HuffmanTable() : _defined(false), _primaryBits(0), _secondaryBits(0), _skipBits(0) {}

	bool defined() const { return _defined; }

	void define(const byte counts[17], const byte *values, int primaryBits) {
		_defined = false;
		int longest = 16;
		if (counts[16] == 0) {
			do
				longest--;
			while (longest > 0 && counts[longest] == 0);
		}

		if (longest == 0)
			return;

		_primaryBits = MIN(primaryBits, longest);
		_primary.clear();
		_secondary.clear();
		_primary.resize((uint)1 << _primaryBits);
		uint16 code = 0;
		const int next = fillLevel(_primary, 1, _primaryBits, counts, values, 0, _primaryBits, &_skipBits, code);
		_secondaryBits = longest - _skipBits;
		if (_primaryBits < longest) {
			if (_secondaryBits < 1 || _secondaryBits > 16)
				return;

			_secondary.resize((uint)1 << _secondaryBits);
			fillLevel(_secondary, _primaryBits + 1, longest, counts, values, next, _secondaryBits, nullptr, code);
		}

		_defined = true;
	}

	// Reads one symbol.
	//
	// @return The symbol, or -1 when no code of the table starts at the cursor.
	int decode(BitCursor &cursor) const {
		cursor.refill(true);
		int16 entry = (int16)_primary[cursor.peek(_primaryBits)];
		if (entry < 0) {
			if (_secondary.empty())
				return -1;

			cursor.skip(_skipBits);
			cursor.refill(true);
			entry = (int16)_secondary[cursor.peek(_secondaryBits)];
			if (entry < 0)
				return -1;
		}

		cursor.skip((entry >> 8) & 0xFF);
		return entry & 0xFF;
	}

private:
	// Fills the entries of the codes of the lengths firstLength to lastLength: each code takes as
	// many entries as the bits of the level that it does not use, the entries that no code takes
	// say so. Answers the index of the next symbol.
	static int fillLevel(Common::Array<uint16> &table, int firstLength, int lastLength, const byte *counts, const byte *values,
			int valueIndex, int levelBits, int *skipBits, uint16 &code) {
		const uint entryCount = (uint)1 << levelBits;
		uint written = 0;
		uint16 running = code;
		uint slot = 0;
		for (int length = firstLength; length <= lastLength; length++) {
			for (int remaining = counts[length]; remaining != 0; remaining--) {
				written++;
				running++;
				const uint16 entry = (uint16)(((length + levelBits - lastLength) << 8) | values[valueIndex++ & 0xFF]);
				if (slot < entryCount)
					table[slot] = entry;

				slot++;
				const uint nextStart = ((1u << levelBits) - 1) & (uint)(running << (lastLength - length));
				if (written < nextStart) {
					for (uint i = written; i < nextStart; i++) {
						if (slot < entryCount)
							table[slot] = entry;

						slot++;
					}

					written = nextStart;
				}
			}

			running = (uint16)(running * 2);
		}

		code = running;
		if (skipBits) {
			int leadingOnes = 0;
			for (uint16 bit = (uint16)(1 << levelBits); (bit & running) != 0; bit >>= 1)
				leadingOnes++;

			*skipBits = leadingOnes;
		}

		for (; slot < entryCount; slot++)
			table[slot] = 0xFFFF;

		return valueIndex;
	}

	bool _defined;
	int _primaryBits;
	int _secondaryBits;
	int _skipBits;
	Common::Array<uint16> _primary;
	Common::Array<uint16> _secondary;
};

/**
 * Baseline JPEG as the Photo-JPEG module of the legacy releases decodes it.
 *
 * It is the module's own decoder, not a reading of the standard that libjpeg is: the inverse
 * transform is a fixed point one with the scale folded into the quantisation tables, the chroma
 * planes are repeated and not interpolated, and the colour conversion goes through tables of 16.16
 * numbers. The size of the image is the one of the sample description, the size in the stream is
 * not looked at. A block that cannot be decoded leaves its pixels as the frame before had them.
 *
 * The tables of Huffman codes and of quantisation stay with the decoder from one frame to the next,
 * so a frame may leave out the ones it shares with the frame before.
 *
 * The fields of Motion-JPEG are decoded the same way, one by one, through the interface of
 * MjpegFieldDecoder: the width of a field is the one of its frame header, and a block that cannot
 * be decoded ends the field.
 */
class JpegQt : public QtCodec, public MjpegFieldDecoder {
public:
	JpegQt(uint16 width, uint16 height, Version version);
	~JpegQt() override;

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat::createFormatRGB24(); }

	// The modern releases convert a 4:2:2 picture one way for a display of 16 bits and another for
	// the rest
	void setOutput(OutputType type, uint8 bitmapType) override { _sixteenBitOutput = bitmapType == kBitmapRgb555 || bitmapType == kBitmapRgb565; }

	void setTables(const byte *quant, uint32 quantSize, const byte *huffman, uint32 huffmanSize) override;
	void setDisplay(bool sixteenBits) override { _sixteenBitOutput = sixteenBits; }
	void setSample(const byte *data, uint32 size) override;
	Result decodeField(uint32 start, Layout layout, const Place &place, MjpegFieldHeader &header) override;
	uint32 endOfScan() const override { return _scanEnd; }
	const Graphics::Surface &picture() const override { return _surface; }

	// The pixels that no field has written yet are white, the colour that the image buffer of
	// QuickTime starts with
	void clearPicture() { memset(_surface.getPixels(), 0xFF, (size_t)_surface.pitch * _surface.h); }

private:
	struct Frame {
		int components;
		byte blocks[3];       // the blocks of each component in a unit of the image
		uint16 sampling[3];   // as the stream has them: horizontal factor on top
		uint16 maxSampling;
		int quantIndex[3];
		const HuffmanTable *dc[3];
		const HuffmanTable *ac[3];
		uint16 restartInterval;
		bool samplingValid;
		uint16 streamWidth;   // the size that the frame header names
		uint16 streamHeight;
		bool progressive;
		int componentIds[3];  // the numbers that the scans of a progressive frame name its components by
	};

	// The scan of a progressive frame that is being decoded
	struct ProgressiveScan {
		int componentCount;
		int component[3];     // the component of the frame that each component of the scan is
		const HuffmanTable *dc[3];
		const HuffmanTable *ac[3];
		int spectralStart;
		int spectralEnd;
		int approxHigh;
		int approxLow;
	};

	// How the blocks of the components of a progressive frame are laid out in their planes
	struct ProgressiveLayout {
		int mcuColumns;
		int mcuRows;
		int oddColumn[3];     // 1 when the last column of blocks of the component is half an MCU
		int oddRow[3];
	};

	struct HeaderState {
		int error;
		int frameComponents;
		int idLuma, idCb, idCr;

		HeaderState() : error(0), frameComponents(0), idLuma(0), idCb(0), idCr(0) {}
	};

	enum ScanResult {
		kScanRefused,
		kScanBroken,
		kScanDone
	};

	// What a scan of a progressive frame brings: the first bits of the DC or the AC coefficients of
	// its blocks, or one more bit of the ones that were given before
	enum ProgressiveKind {
		kDcFirst,
		kDcRefine,
		kAcFirst,
		kAcRefine
	};

	void buildColorTables();
	bool parseHeader(Frame &frame, bool progressiveAllowed);
	void parseStartOfFrame(Frame &frame, HeaderState &header);
	bool parseStartOfScan(Frame &frame, HeaderState &header);
	bool parseOffsetHeader(Frame &frame, uint32 start, MjpegFieldHeader &fieldHeader, uint32 &scanStart);
	bool parseDescriptionTables(bool quant);
	void installStandardHuffmanTables();
	void noteFieldHeader();
	void noteOpenMarker(int32 &skip);
	bool readFieldHeader(uint32 position, MjpegFieldHeader &header) const;
	bool readOpenFieldHeader(MjpegFieldHeader &header) const;
	bool parseHeaderlessFrame(Frame &frame);
	int parseQuantTables();
	int parseHuffmanTables();
	byte headerByte();
	uint32 headerBits(int count);

	ScanResult decodeScan(Frame &frame);
	void storeMcu(const Frame &frame, const int16 samples[12][64], int x, int y, int mcuWidth, int mcuHeight);
	bool restartMarker();
	bool decodeMcu(Frame &frame, int16 coefficients[12][64], byte rows[12]);
	int decodeBlock(Frame &frame, int component, int16 *coefficients);
	static int32 dequantize(int32 value, int16 quant);
	bool coefficientFits(int32 scaled) const;

	ScanResult decodeProgressive(Frame &frame);
	bool parseProgressiveMarkers(Frame &frame, const ProgressiveLayout &layout);
	bool parseProgressiveScanHeader(Frame &frame, const ProgressiveLayout &layout);
	int decodeProgressiveScan(const Frame &frame, const ProgressiveScan &scan, const ProgressiveLayout &layout);
	void progressiveRestart(const Frame &frame);
	int decodeProgressiveBlock(ProgressiveKind kind, const ProgressiveScan &scan, int component, int16 *coefficients);
	int decodeDcFirst(const ProgressiveScan &scan, int component, int16 *coefficients);
	int decodeDcRefine(const ProgressiveScan &scan, int16 *coefficients);
	int decodeAcFirst(const ProgressiveScan &scan, int component, int16 *coefficients);
	int decodeAcRefine(const ProgressiveScan &scan, int component, int16 *coefficients);
	bool fetchProgressiveMcu(const Frame &frame, const ProgressiveLayout &layout, int mcu, int16 coefficients[12][64]);
	void skipSegment();

	static void inverseTransform(const int16 *coefficients, int rows, int16 *samples);
	void convertMcu(const Frame &frame, const int16 samples[12][64], byte *rgb) const;

	// The original chooses the routine that writes the pixels and the record of the sampling once for the frame, before it converts the
	// blocks, so nothing about the sampling is decided for each pixel. Here that choice is made once for the frame and, for the place of
	// each column and row, once for the block.
	// How the colour of a pixel is made, which depends on the frame and not on the pixel
	struct FineMode {
		bool grey;        // a frame of one component
		bool fromTables;  // the contribution of the chroma comes from the tables
		int rounding;
	};

	FineMode fineModeOf(const Frame &frame) const;
	void convertFineColors(const FineMode &mode, int luma, int cb, int cr, byte *pixel) const;
	void buildFineColorTables();
	static void scaleFineQuantTable(int16 *table);
	int colorEntry(int table, int index) const;
	static byte clampSample(int value);

	const bool _rawHeaders;
	const bool _fineColor;
	const bool _extraRounding420;
	const bool _fieldDataOffset;
	const bool _progressiveSupported;
	const bool _sof1AsBaseline;
	const bool _stuffedZeroGivenBack;
	const bool _shortOpenMarkers;
	bool _sixteenBitOutput;
	const uint16 _width;
	const uint16 _height;
	Graphics::Surface _surface;

	Common::Array<byte> _data;
	BitCursor _cursor;
	int32 _dcPredictor[3];
	int _restartCountdown;

	// Where the scan writes: the width of the picture in the scan and its rows, which are the rows
	// of the picture or every other one
	int _decodeWidth;
	int _decodeRows;
	int _firstRow;
	int _rowStep;
	bool _stopAtBadBlock;

	// The tables of the description for the fields that have none, and where the header of the
	// field was found
	Common::Array<byte> _quantSegment;
	Common::Array<byte> _huffmanSegment;
	int32 _fieldHeaderAt;

	// The field of an AVI file that is being read: where the size of the field that its APP0
	// segment gives is, or that the segment is a short one that leaves the size open, and whether
	// the sample has two fields
	bool _openMarkers;
	bool _twoFields;
	int32 _openSizeAt;
	bool _openEnded;
	bool _openRefused;
	uint32 _scanEnd;

	int16 _quant[4][64];
	HuffmanTable _dcTables[4];
	HuffmanTable _acTables[4];

	// The blocks of a progressive frame, 64 coefficients each in zigzag order, MCU after MCU
	Common::Array<int16> _planes[3];
	int32 _progressivePredictor[3];
	int _eobRun;
	int16 _color[4][kColorEntries];
	int16 _fineChroma[4][kColorEntries];   // the contributions of the chroma levels, in eighths of a level, of the modern releases
};

JpegQt::JpegQt(uint16 width, uint16 height, Version version) : _rawHeaders(version >= kVersion2_12), _fineColor(version >= kVersion3_0),
		_extraRounding420(version >= kVersion4_12), _fieldDataOffset(version >= kVersion4_12), _progressiveSupported(version >= kVersion3_0), _sof1AsBaseline(version >= kVersion4_12),
		_stuffedZeroGivenBack(version >= kVersion4_12), _shortOpenMarkers(version >= kVersion5_02), _sixteenBitOutput(false), _width(width),
		_height(height), _restartCountdown(0), _decodeWidth(width), _decodeRows(height), _firstRow(0), _rowStep(1), _stopAtBadBlock(false),
		_fieldHeaderAt(-1), _openMarkers(false), _twoFields(false), _openSizeAt(-1), _openEnded(false), _openRefused(false), _scanEnd(0), _eobRun(0) {
	_surface.create(width, height, getPixelFormat());
	memset(_surface.getPixels(), 0, (size_t)_surface.pitch * height);
	memset(_dcPredictor, 0, sizeof(_dcPredictor));
	memset(_progressivePredictor, 0, sizeof(_progressivePredictor));
	memset(_quant, 0, sizeof(_quant));
	buildColorTables();
	buildFineColorTables();
}

JpegQt::~JpegQt() {
	_surface.free();
}

void JpegQt::buildColorTables() {
	for (int table = 0; table < 4; table++) {
		int32 value = kColorStart[table];
		for (int i = 0; i < kColorEntries; i++) {
			_color[table][i] = (int16)((uint32)(value + 0x8000) >> 16);
			value += kColorStep[table];
		}
	}
}

// The modern releases fold the scale of the transform into a table in two steps, one for the row of
// an entry and one for its column, and round after each of them; the result is kept between 0 and
// 32767.
void JpegQt::scaleFineQuantTable(int16 *table) {
	static const int32 kScale[8] = {741455, 1028428, 968758, 871859, 741455, 582558, 401273, 204567};
	for (int column = 0; column < 8; column++) {
		const uint32 columnScale = (uint32)(kScale[column] >> 1);
		for (int row = 0; row < 8; row++) {
			int32 value = (int32)((uint32)(int32)table[8 * row + column] * (uint32)kScale[row]);
			value = (int32)((uint32)value + 0x8000u) >> 16;
			value = (int32)((uint32)value * columnScale);
			value = (int32)((uint32)value + 0x8000u) >> 16;
			table[8 * row + column] = (int16)CLIP<int32>(value, 0, 0x7FFF);
		}
	}
}

// The tables of the modern releases have an entry for each chroma level, 256 either side of zero:
// the green gets its contribution from two of them, the blue and the red from one each. A
// contribution is a number of eighths of a level, rounded when it is made.
void JpegQt::buildFineColorTables() {
	// the steps of a level of the blue chroma and of the red chroma towards green, of the blue, and
	// of the red chroma towards red
	static const int32 kSteps[4] = {5631, 11703, 29000, 22970};
	for (int i = 0; i < kColorEntries; i++) {
		const int32 level = i - kColorOrigin;
		_fineChroma[0][i] = (int16)((-kSteps[0] * level + 2048) >> 11);
		_fineChroma[1][i] = (int16)((-kSteps[1] * level + 2048) >> 11);
		_fineChroma[2][i] = (int16)((kSteps[2] * level + 2048) >> 11);
		_fineChroma[3][i] = (int16)((kSteps[3] * level + 2048) >> 11);
	}
}

// The colour of a pixel from its samples, which are eight times a level. The level of the luma has
// its shift and its rounding added first. A picture of 4:2:0, and one of 4:2:2 for a display of 16
// bits, takes the contribution of the chroma from the tables, the others work it out. From 4.1.2 on
// the 4:2:0 pictures of a display of 32 bits get their levels from a table that rounds once more.
JpegQt::FineMode JpegQt::fineModeOf(const Frame &frame) const {
	FineMode mode;
	mode.grey = frame.components == 1;
	mode.fromTables = false;
	mode.rounding = 0;
	if (mode.grey)
		return mode;

	const bool is420 = frame.sampling[0] == 0x22 && frame.sampling[1] == 0x11 && frame.sampling[2] == 0x11;
	const bool is422 = frame.sampling[0] == 0x21 && frame.sampling[1] == 0x11 && frame.sampling[2] == 0x11;
	if (is420 || (is422 && _sixteenBitOutput)) {
		mode.fromTables = true;
		if (is420 && !_sixteenBitOutput && _extraRounding420)
			mode.rounding = 4;
	}

	return mode;
}

void JpegQt::convertFineColors(const FineMode &mode, int luma, int cb, int cr, byte *pixel) const {
	if (mode.grey) {
		pixel[0] = pixel[1] = pixel[2] = clampSample(((luma + 4) >> 3));
		return;
	}

	int redOffset, greenOffset, blueOffset;
	if (mode.fromTables) {
		const int cbIndex = CLIP<int>(((cb + 4) >> 3) + kColorOrigin, 0, kColorEntries - 1);
		const int crIndex = CLIP<int>(((cr + 4) >> 3) + kColorOrigin, 0, kColorEntries - 1);
		redOffset = _fineChroma[3][crIndex];
		greenOffset = _fineChroma[0][cbIndex] + _fineChroma[1][crIndex];
		blueOffset = _fineChroma[2][cbIndex];
	} else {
		redOffset = (22970 * cr + 0x2000) >> 14;
		greenOffset = (0x8000 - 22525 * cb - 46812 * cr) >> 16;
		blueOffset = (28999 * cb + 0x2000) >> 14;
	}

	const int base = luma + 1028;
	pixel[0] = (byte)CLIP<int>((base + redOffset + mode.rounding) >> 3, 0, 255);
	pixel[1] = (byte)CLIP<int>((base + greenOffset + mode.rounding) >> 3, 0, 255);
	pixel[2] = (byte)CLIP<int>((base + blueOffset + mode.rounding) >> 3, 0, 255);
}

int JpegQt::colorEntry(int table, int index) const {
	index += kColorOrigin;
	return _color[table][CLIP<int>(index, 0, kColorEntries - 1)];
}

// The samples are centred on zero: the result is the sample plus 128, within a byte
byte JpegQt::clampSample(int value) {
	return (byte)CLIP<int>(value + 128, 0, 255);
}

// The bytes of the header. The older releases read them with the rule of the data, which takes a
// zero byte after a 0xFF byte for stuffing even there; the newest reads them as they are.
byte JpegQt::headerByte() {
	byte value = _cursor.nextByte();
	if (!_rawHeaders && value == 0xFF && _cursor.peekByte() == 0)
		_cursor.nextByte();

	return value;
}

// Four bits are a nibble of a byte: the bits of the header are read in the order of the stream
uint32 JpegQt::headerBits(int count) {
	uint32 value = 0;
	for (int i = 0; i < count / 8; i++)
		value = (value << 8) | headerByte();

	return value;
}

// Answers 0 when the segment is understood, or the number of what is wrong
int JpegQt::parseQuantTables() {
	int32 remaining = (int16)headerBits(16) - 2;
	if (remaining <= 0)
		return 0;

	for (;;) {
		const byte precisionAndNumber = headerByte();
		const int precision = precisionAndNumber >> 4;
		const int number = precisionAndNumber & 15;
		if (precision != 0 && precision != 1)
			return 200;

		remaining -= 1;
		if (number > 3)
			return 201;

		int16 *table = _quant[number];
		if (precision != 0) {
			remaining -= 128;
			for (int i = 0; i < 64; i++)
				table[kZigZagToNatural[i]] = (int16)headerBits(16);
		} else {
			remaining -= 64;
			for (int i = 0; i < 64; i++)
				table[kZigZagToNatural[i]] = (int16)headerBits(8);
		}

		// the scale of the transform is part of the table, to the nearest
		if (_fineColor) {
			scaleFineQuantTable(table);
		} else {
			for (int i = 0; i < 64; i++) {
				const uint32 scaled = (uint32)(int32)table[i] * kQuantScale[kQuantScaleIndex[i]];
				table[i] = (int16)((scaled + 0x8000u) >> 16);
			}
		}

		if (remaining <= 0)
			return 0;
	}
}

int JpegQt::parseHuffmanTables() {
	int32 remaining = (int16)headerBits(16) - 2;
	if (remaining <= 0)
		return 0;

	for (;;) {
		const byte tableClass = headerByte();
		remaining -= 1;
		if (tableClass >= 4 && (tableClass < 16 || tableClass > 19))
			return 300;

		byte counts[17];
		byte values[256];
		uint total = 0;
		counts[0] = 0;
		memset(values, 0, sizeof(values));
		remaining -= 16;
		for (int length = 1; length <= 16; length++) {
			counts[length] = headerByte();
			total += counts[length];
		}

		total &= 0xFF;
		remaining -= (int32)total;
		for (uint i = 0; i < total; i++)
			values[i] = headerByte();

		// the codes of the DC coefficients are short: five bits for the first level, twelve for the
		// AC ones
		HuffmanTable &table = tableClass < 4 ? _dcTables[tableClass] : _acTables[tableClass - 16];
		table.define(counts, values, tableClass < 4 ? 5 : 12);
		if (remaining <= 0)
			return 0;
	}
}

// Reads the markers up to the start of the scan and sets up the tables that the scan uses. Answers
// false when the stream is not a baseline image that the decoder takes.
bool JpegQt::parseHeader(Frame &frame, bool progressiveAllowed) {
	HeaderState header;
	bool quantSeen = false;
	bool huffmanSeen = false;
	frame.restartInterval = 0;
	frame.samplingValid = true;
	frame.components = 0;
	frame.progressive = false;
	for (int i = 0; i < 3; i++) {
		frame.quantIndex[i] = i == 0 ? 0 : 1;
		frame.dc[i] = nullptr;
		frame.ac[i] = nullptr;
	}

	byte marker = headerByte();
	if (marker == 0xDA)
		return false;

	for (;;) {
		if (marker != 0xFF) {
			// whatever is between the segments is skipped up to the next marker
			while (headerByte() != 0xFF) {
				if (_cursor.overrun() > 8)
					return false;
			}
		}

		do {
			marker = headerByte();
			if (_cursor.overrun() > 8)
				return false;
		} while (marker == 0xFF);

		if (marker == 0)
			return false;

		// the extended sequential frame is read as a baseline one from 4.1.2 on
		if (marker == 0xC0 || (marker == 0xC1 && _sof1AsBaseline))
			parseStartOfFrame(frame, header);

		// a progressive frame has its scans after the frame header, the tables and the scans
		// are read as they come
		if (marker == 0xC2 && progressiveAllowed && _progressiveSupported) {
			parseStartOfFrame(frame, header);
			if (header.error != 0)
				return false;

			frame.progressive = true;
			frame.componentIds[0] = header.idLuma;
			frame.componentIds[1] = header.idCb;
			frame.componentIds[2] = header.idCr;
			return true;
		}

		if (marker == 0xDA)
			break;

		if (marker == 0xDB) {
			header.error = parseQuantTables();
			if (header.error != 0)
				return false;

			quantSeen = true;
		} else if (marker == 0xC4) {
			header.error = parseHuffmanTables();
			if (header.error != 0)
				return false;

			huffmanSeen = true;
		} else if (marker < 0xD0 || marker > 0xD7) {
			if (marker == 0xDD) {
				headerBits(16);
				frame.restartInterval = (uint16)headerBits(16);
				_restartCountdown = frame.restartInterval + 1;
			} else if (marker == 0xDC) {
				headerBits(16);
				headerBits(16);
			} else if (marker == 0xFE || (marker >= 0xE0 && marker <= 0xEF)) {
				int32 skip = (int16)headerBits(16) - 2;
				if (marker == 0xE1 && skip >= 40)
					noteFieldHeader();
				else if (marker == 0xE0 && _openMarkers)
					noteOpenMarker(skip);

				if (_openRefused)
					return false;

				for (int32 i = 0; i < skip && _cursor.overrun() <= 8; i++)
					headerByte();
			} else {
				// the other frame types of the standard are not decoded
				if ((marker >= 0xC1 && marker <= 0xCF && !(marker == 0xC1 && _sof1AsBaseline)) || marker == 0xDE || marker == 0xDF)
					return false;

				if (marker < 0xF0 || marker > 0xFD) {
					if (marker != 0xD8 && marker != 0xD9 && marker >= 2 && marker <= 0xBF)
						return false;
				} else {
					const int32 skip = (int16)headerBits(16) - 2;
					for (int32 i = 0; i < skip && _cursor.overrun() <= 8; i++)
						headerByte();
				}
			}
		}

		if (_cursor.overrun() > 8)
			return false;
	}

	// a field that brings no tables of its own takes the ones of the description, the quantisation
	// tables first
	if ((!quantSeen && !parseDescriptionTables(true)) || (!huffmanSeen && !parseDescriptionTables(false)))
		return false;

	return parseStartOfScan(frame, header);
}

// The body of a frame header, after its marker
void JpegQt::parseStartOfFrame(Frame &frame, HeaderState &header) {
	headerBits(16);
	if (headerByte() != 8)
		header.error = 2;

	// the size in the stream is used by the fields of Motion-JPEG only
	frame.streamHeight = (uint16)headerBits(16);
	frame.streamWidth = (uint16)headerBits(16);
	header.frameComponents = headerByte();
	if (header.frameComponents == 1) {
		header.idLuma = headerByte();
		headerByte();
		const int quant = headerByte();
		if (quant > 3)
			header.error = 10;
		else
			frame.quantIndex[0] = quant;

		frame.components = 1;
		frame.blocks[0] = 1;
		frame.blocks[1] = frame.blocks[2] = 0;
		frame.maxSampling = 0x11;
		frame.sampling[0] = 0x11;
	} else if (header.frameComponents == 3) {
		frame.components = 3;
		int quants[3];
		uint16 samplings[3];
		int ids[3];
		for (int c = 0; c < 3; c++) {
			ids[c] = headerByte();
			samplings[c] = headerByte();
			quants[c] = headerByte();
		}

		header.idLuma = ids[0];
		header.idCb = ids[1];
		header.idCr = ids[2];
		for (int c = 0; c < 3; c++) {
			if (quants[c] > 3)
				header.error = 10 + c;
			else
				frame.quantIndex[c] = quants[c];
		}

		int maxH = 0, maxV = 0;
		for (int c = 0; c < 3; c++) {
			frame.sampling[c] = samplings[c];
			const int h = samplings[c] >> 4;
			const int v = samplings[c] & 15;
			const bool known = samplings[c] == 0x11 || samplings[c] == 0x12 || samplings[c] == 0x21 || samplings[c] == 0x22;
			if (!known) {
				header.error = 15 + c;
				frame.samplingValid = false;
				continue;
			}

			frame.blocks[c] = (byte)(h * v);
			maxH = MAX(maxH, h);
			maxV = MAX(maxV, v);
		}

		frame.maxSampling = (uint16)((maxH << 4) | maxV);
	} else {
		header.error = 3;
	}
}

// The body of a scan header, after its marker. Answers false when the stream is not a baseline
// image that the decoder takes.
bool JpegQt::parseStartOfScan(Frame &frame, HeaderState &header) {
	// which table codes each component, as the numbers of the components of the frame say
	headerBits(16);
	const int scanComponents = headerByte();
	if (scanComponents != header.frameComponents)
		return false;

	byte selectors[3] = {0xFF, 0xFF, 0xFF};
	for (int scanned = 0; scanned < scanComponents; scanned++) {
		const int id = headerByte();
		const byte selector = headerByte();
		if (id == header.idLuma) {
			selectors[0] = selector;
		} else if (id == header.idCb) {
			selectors[1] = selector;
		} else if (id == header.idCr) {
			selectors[2] = selector;
		} else {
			header.error = 29;
			break;
		}
	}

	// the low nibble picks the table of the AC coefficients and the high nibble the one of the DC
	// coefficient, 15 leaves what is there
	for (int c = 0; c < 3; c++) {
		const int ac = selectors[c] & 0x0F;
		if (ac == 0)
			frame.ac[c] = &_acTables[0];
		else if (ac == 1)
			frame.ac[c] = &_acTables[1];
		else if (ac != 15)
			header.error = 33;

		const int dc = selectors[c] & 0xF0;
		if (dc == 0)
			frame.dc[c] = &_dcTables[0];
		else if (dc == 16)
			frame.dc[c] = &_dcTables[1];
		else if (dc != 240)
			header.error = 34;
	}

	if (headerByte() != 0)
		header.error = 18;

	if (headerByte() != 63)
		header.error = 19;

	if (headerByte() != 0)
		header.error = 20;

	if (!frame.dc[0])
		header.error = 40;

	if (!frame.ac[0])
		header.error = 41;

	if (scanComponents > 1 && (!frame.dc[1] || !frame.dc[2] || !frame.ac[1] || !frame.ac[2]))
		header.error = 42;

	// a table that no segment of the stream or of a frame before it defined cannot code anything
	for (int c = 0; c < frame.components; c++) {
		if ((frame.dc[c] && !frame.dc[c]->defined()) || (frame.ac[c] && !frame.ac[c]->defined()))
			header.error = 44;
	}

	if (_cursor.overrun() > 8)
		return false;

	return header.error == 0;
}

// The tables that the description of the track holds are a segment of tables as a stream has them,
// from its length on. Answers false when the segment is damaged; true also when the description has
// none.
bool JpegQt::parseDescriptionTables(bool quant) {
	const Common::Array<byte> &segment = quant ? _quantSegment : _huffmanSegment;
	if (segment.empty())
		return true;

	const BitCursor saved = _cursor;
	_cursor.start(segment.data(), segment.size(), 0);
	const int error = quant ? parseQuantTables() : parseHuffmanTables();
	_cursor = saved;
	return error == 0;
}

// The tables of Annex K of the standard, which the fields of Motion-JPEG B use when neither they
// nor the description have any
void JpegQt::installStandardHuffmanTables() {
	_dcTables[0].define(kStandardDcLumaCounts, kStandardDcValues, 5);
	_dcTables[1].define(kStandardDcChromaCounts, kStandardDcValues, 5);
	_acTables[0].define(kStandardAcLumaCounts, kStandardAcLumaValues, 12);
	_acTables[1].define(kStandardAcChromaCounts, kStandardAcChromaValues, 12);
}

// An APP1 segment of at least 40 bytes whose second word is the tag of Motion-JPEG holds the header
// of the field. The cursor is at the first byte after the length of the segment.
void JpegQt::noteFieldHeader() {
	const uint32 at = _cursor.position();
	if (at + 8 <= _data.size() && READ_BE_UINT32(_data.data() + at + 4) == kMjpegTag) {
		_fieldHeaderAt = (int32)at;
		_openSizeAt = -1;
		_openEnded = false;
	}
}

// An APP0 segment of an AVI file that is at least 14 bytes long and starts with the tag of the
// format says in its bytes 6 to 9 how large the field is. 5.02 takes a segment of 8 to 13 bytes for
// a field that has no size, and refuses it when the sample has two fields. The header that was
// found last is the one of the field. The tag is read from the segment, so the segment that is left
// to skip is four bytes shorter; the cursor is at the first byte after the length of the segment.
void JpegQt::noteOpenMarker(int32 &skip) {
	const bool longSegment = (uint32)skip >= 14;
	if (!longSegment && !(_shortOpenMarkers && skip >= 8))
		return;

	const uint32 at = _cursor.position();
	const uint32 tag = headerBits(32);
	skip -= 4;
	const bool named = tag == MKTAG('A', 'V', 'I', '1') || tag == MKTAG('A', 'V', 'I', '2');
	if (longSegment) {
		if (named && at + 10 <= _data.size()) {
			_openSizeAt = (int32)(at + 6);
			_openEnded = false;
			_fieldHeaderAt = -1;
		}

		return;
	}

	if (_twoFields) {
		_openRefused = true;
		return;
	}

	if (named) {
		_openSizeAt = -1;
		_openEnded = true;
		_fieldHeaderAt = -1;
	}
}

// The header that an AVI field gives: its size three times, which is where the next field starts,
// or sizes that have no end. Answers false for a field that gave none.
bool JpegQt::readOpenFieldHeader(MjpegFieldHeader &header) const {
	if (_openSizeAt >= 0) {
		const uint32 size = READ_BE_UINT32(_data.data() + _openSizeAt);
		header.fieldSize = size;
		header.paddedFieldSize = size;
		header.nextFieldOffset = size;
		return true;
	}

	if (_openEnded) {
		header.fieldSize = 0x7FFFFFFF;
		header.paddedFieldSize = 0x7FFFFFFF;
		header.nextFieldOffset = 0;
		return true;
	}

	return _fieldHeaderAt >= 0 && readFieldHeader((uint32)_fieldHeaderAt, header);
}

bool JpegQt::readFieldHeader(uint32 position, MjpegFieldHeader &header) const {
	if (position + 40 > _data.size())
		return false;

	const byte *bytes = _data.data() + position;
	header.fieldSize = READ_BE_UINT32(bytes + 8);
	header.paddedFieldSize = READ_BE_UINT32(bytes + 12);
	header.nextFieldOffset = READ_BE_UINT32(bytes + 16);
	header.quantTableOffset = READ_BE_UINT32(bytes + 20);
	header.huffmanTableOffset = READ_BE_UINT32(bytes + 24);
	header.imageOffset = READ_BE_UINT32(bytes + 28);
	header.scanOffset = READ_BE_UINT32(bytes + 32);
	header.dataOffset = READ_BE_UINT32(bytes + 36);
	return true;
}

// Motion-JPEG B: the header is the first thing of the field, and the segments follow at the offsets
// that it names, without markers. The tables come from the field, else from the description, else
// (the Huffman ones) from the standard. Answers where the data starts.
bool JpegQt::parseOffsetHeader(Frame &frame, uint32 start, MjpegFieldHeader &fieldHeader, uint32 &scanStart) {
	HeaderState header;
	frame.restartInterval = 0;
	frame.samplingValid = true;
	frame.components = 0;
	for (int i = 0; i < 3; i++) {
		frame.quantIndex[i] = i == 0 ? 0 : 1;
		frame.dc[i] = nullptr;
		frame.ac[i] = nullptr;
	}

	if (!readFieldHeader(start, fieldHeader) || READ_BE_UINT32(_data.data() + start + 4) != kMjpegTag)
		return false;

	if (fieldHeader.huffmanTableOffset) {
		_cursor.start(_data.data(), _data.size(), start + fieldHeader.huffmanTableOffset);
		if (parseHuffmanTables() != 0)
			return false;
	} else if (!_huffmanSegment.empty()) {
		if (!parseDescriptionTables(false))
			return false;
	} else {
		installStandardHuffmanTables();
	}

	if (fieldHeader.quantTableOffset) {
		_cursor.start(_data.data(), _data.size(), start + fieldHeader.quantTableOffset);
		if (parseQuantTables() != 0)
			return false;
	} else if (!_quantSegment.empty()) {
		if (!parseDescriptionTables(true))
			return false;
	} else {
		return false;
	}

	if (!fieldHeader.imageOffset || !fieldHeader.scanOffset || !fieldHeader.dataOffset)
		return false;

	_cursor.start(_data.data(), _data.size(), start + fieldHeader.imageOffset);
	parseStartOfFrame(frame, header);
	_cursor.start(_data.data(), _data.size(), start + fieldHeader.scanOffset);
	if (!parseStartOfScan(frame, header))
		return false;

	scanStart = start + fieldHeader.dataOffset;
	return true;
}

// A coefficient times its entry of the table, a quarter of it, to the nearest
int32 JpegQt::dequantize(int32 value, int16 quant) {
	return (int32)((uint32)value * (uint32)(int32)quant + 2u) >> 2;
}

// The modern releases give up a block that has a coefficient that does not fit in a word
bool JpegQt::coefficientFits(int32 scaled) const {
	return !_fineColor || (scaled >= -32768 && scaled <= 0x7FFF);
}

// One block of coefficients. Answers the position in the block of the last coefficient, or a
// negative number when the block is damaged. The bits that were read by a block that is not
// complete are given back, the prediction of the DC coefficient is not.
int JpegQt::decodeBlock(Frame &frame, int component, int16 *coefficients) {
	BitCursor cursor = _cursor;
	int symbol = frame.dc[component]->decode(cursor);
	if (symbol < 0)
		return -3;

	const int dcSize = symbol & 0x0F;
	if (dcSize != 0)
		_dcPredictor[component] += cursor.readSigned(dcSize);

	// the prediction of the modern releases is a word
	if (_fineColor)
		_dcPredictor[component] = (int16)_dcPredictor[component];

	const int16 *quant = _quant[frame.quantIndex[component]];
	const int32 dc = dequantize(_dcPredictor[component], quant[0]);
	if (!coefficientFits(dc))
		return -2;

	coefficients[0] = (int16)dc;

	uint position = 1;
	int last = 0;
	int highest = 0;
	for (;;) {
		symbol = frame.ac[component]->decode(cursor);
		if (symbol < 0)
			return -3;

		if ((symbol & 0xF0) != 0) {
			position += (uint)symbol >> 4;
			if (position >= 64)
				return -1;
		}

		if ((symbol & 0x0F) != 0) {
			const int32 value = cursor.readSigned(symbol & 0x0F);
			last = kZigZagToNatural[position];
			highest = MAX(highest, last);
			const int32 scaled = dequantize(value, quant[last]);
			if (!coefficientFits(scaled))
				return -4;

			coefficients[last] = (int16)scaled;
		} else if (symbol == 0) {
			break;
		}

		if (++position >= 64)
			break;
	}

	_cursor = cursor;

	// the modern releases go by the highest position that the block has, not by the one that came
	// last
	return _fineColor ? highest : last;
}

bool JpegQt::decodeMcu(Frame &frame, int16 coefficients[12][64], byte rows[12]) {
	memset(coefficients, 0, 12 * 64 * sizeof(int16));
	int block = 0;
	for (int component = 0; component < 3; component++) {
		for (int i = 0; i < frame.blocks[component]; i++) {
			const int last = decodeBlock(frame, component, coefficients[block]);
			if (last < 0)
				return false;

			rows[block] = _fineColor ? (byte)((last >> 3) + 1) : kRowsToTransform[last];
			block++;
		}
	}

	return true;
}

// The two passes of the inverse transform of a row or of a column of eight values; the second adds
// the rounding of its shift of four bits to the first value and gives samples that are eight times
// the level.
static void transformLine(const int32 in[8], int32 out[8]) {
	const int32 diff53 = in[5] - in[3];
	const int32 sum53 = in[3] + in[5];
	const int32 diff17 = in[1] - in[7];
	const int32 sum17 = in[1] + in[7];
	const int32 rotate = (kCos6 * (diff53 - diff17)) >> 13;
	const int32 odd0 = sum17 + sum53;
	const int32 odd1 = ((kSin2 * diff17) >> 13) - rotate - odd0;
	const int32 odd2 = ((kCos4 * (sum17 - sum53)) >> 13) - odd1;
	const int32 odd3 = ((kSin6 * diff53) >> 13) - odd2 - rotate;
	const int32 even0 = in[2] + in[6];
	const int32 even1 = ((kCos4 * (in[2] - in[6])) >> 13) - even0;
	const int32 even2 = in[0] - in[4];
	const int32 even3 = in[0] + in[4];
	const int32 sumA = even3 + even0;
	const int32 diffA = even3 - even0;
	const int32 sumB = even2 + even1;
	const int32 diffB = even2 - even1;
	out[0] = sumA + odd0;
	out[1] = sumB + odd1;
	out[2] = diffB + odd2;
	out[3] = diffA + odd3;
	out[4] = diffA - odd3;
	out[5] = diffB - odd2;
	out[6] = sumB - odd1;
	out[7] = sumA - odd0;
}

void JpegQt::inverseTransform(const int16 *coefficients, int rows, int16 *samples) {
	int16 columns[8][8];
	for (int row = 0; row < 8; row++) {
		if (row >= rows) {
			for (int k = 0; k < 8; k++)
				columns[k][row] = 0;

			continue;
		}

		int32 in[8], out[8];
		for (int k = 0; k < 8; k++)
			in[k] = coefficients[row * 8 + k];

		transformLine(in, out);
		for (int k = 0; k < 8; k++)
			columns[k][row] = (int16)out[k];
	}

	for (int k = 0; k < 8; k++) {
		int32 in[8], out[8];
		for (int row = 0; row < 8; row++)
			in[row] = columns[k][row];

		in[0] += 8;
		transformLine(in, out);
		for (int row = 0; row < 8; row++)
			samples[row * 8 + k] = (int16)(out[row] >> 4);
	}
}

// The pixels of an MCU: the samples of every component taken at the place of the pixel, so a
// component that has fewer samples than the image repeats them. A grey image has one component.
void JpegQt::convertMcu(const Frame &frame, const int16 samples[12][64], byte *rgb) const {
	const int maxH = frame.maxSampling >> 4;
	const int maxV = frame.maxSampling & 15;
	const int width = maxH * 8;
	const int height = maxV * 8;
	int firstBlock[3] = {0, frame.blocks[0], frame.blocks[0] + frame.blocks[1]};

	// The original decodes the blocks of an MCU and hands them to one output routine that was chosen for the frame. Here the place that
	// every component takes the sample of a pixel from is worked out once for each column and each row: they do not depend on each other
	int columnBlock[3][kMaxMcuSide], columnPlace[3][kMaxMcuSide];
	int rowBlock[3][kMaxMcuSide], rowPlace[3][kMaxMcuSide];
	for (int c = 0; c < frame.components; c++) {
		const int h = frame.sampling[c] >> 4;
		const int v = frame.sampling[c] & 15;

		for (int x = 0; x < width; x++) {
			const int sx = x * h / maxH;
			columnBlock[c][x] = firstBlock[c] + (sx >> 3);
			columnPlace[c][x] = sx & 7;
		}

		for (int y = 0; y < height; y++) {
			const int sy = y * v / maxV;
			rowBlock[c][y] = (sy >> 3) * h;
			rowPlace[c][y] = (sy & 7) * 8;
		}
	}

	const FineMode mode = fineModeOf(frame);

	for (int y = 0; y < height; y++) {
		byte *pixel = rgb + y * kMaxMcuSide * 3;
		for (int x = 0; x < width; x++, pixel += 3) {
			int value[3] = {0, 0, 0};
			for (int c = 0; c < frame.components; c++)
				value[c] = samples[columnBlock[c][x] + rowBlock[c][y]][rowPlace[c][y] + columnPlace[c][x]];

			if (_fineColor) {
				convertFineColors(mode, value[0], value[1], value[2], pixel);
				continue;
			}

			const int luma = value[0] >> 3;
			if (frame.components == 1) {
				pixel[0] = pixel[1] = pixel[2] = clampSample(luma);
				continue;
			}

			const int cb = value[1] >> 3;
			const int cr = value[2] >> 3;
			pixel[0] = clampSample(luma + colorEntry(kCrToRed, cr));
			pixel[1] = clampSample(luma + colorEntry(kCbToGreen, cb) + colorEntry(kCrToGreen, cr));
			pixel[2] = clampSample(luma + colorEntry(kCbToBlue, cb));
		}
	}
}

// Before the first MCU after a restart interval the data goes on at a byte boundary with a restart
// marker. Answers false when there is something else, which is where the MCU is not decoded. The
// bytes after the marker that the window takes in are data: the modern releases take the stuffing
// out of them, whatever they do with the bytes of a header.
bool JpegQt::restartMarker() {
	_cursor.alignToByte();
	byte marker = _cursor.readByte(true);
	while (marker == 0xFF)
		marker = _cursor.readByte(_fineColor || !_rawHeaders);

	return (marker & 0xF8) == 0xD0;
}

JpegQt::ScanResult JpegQt::decodeScan(Frame &frame) {
	const int maxH = frame.maxSampling >> 4;
	const int maxV = frame.maxSampling & 15;
	if (!frame.samplingValid || maxH < 1 || maxH > 2 || maxV < 1 || maxV > 2)
		return kScanRefused;

	if (frame.components == 3) {
		for (int c = 0; c < 3; c++) {
			if (frame.blocks[c] == 0)
				return kScanRefused;
		}
	}

	const int mcuWidth = maxH * 8;
	const int mcuHeight = maxV * 8;
	const int alignedWidth = (_decodeWidth + mcuWidth - 1) / mcuWidth * mcuWidth;
	memset(_dcPredictor, 0, sizeof(_dcPredictor));

	int16 coefficients[12][64];
	int16 samples[12][64] = {};
	byte rows[12];
	for (int y = 0; y < _decodeRows; y += mcuHeight) {
		for (int x = 0; x < alignedWidth; x += mcuWidth) {
			if (_cursor.overrun() > 4)
				return kScanDone;

			if (frame.restartInterval != 0) {
				_restartCountdown--;
				if (_restartCountdown <= 0) {
					if (!restartMarker())
						continue;

					memset(_dcPredictor, 0, sizeof(_dcPredictor));
					_restartCountdown = frame.restartInterval;
				}
			}

			if (!decodeMcu(frame, coefficients, rows)) {
				if (_stopAtBadBlock)
					return kScanBroken;

				continue;
			}

			int block = 0;
			for (int c = 0; c < 3; c++) {
				for (int i = 0; i < frame.blocks[c]; i++, block++)
					inverseTransform(coefficients[block], rows[block], samples[block]);
			}

			storeMcu(frame, samples, x, y, mcuWidth, mcuHeight);
		}
	}

	return kScanDone;
}

// The pixels of an MCU go to the picture, the part of them that is inside the rows and the width
// that are decoded
void JpegQt::storeMcu(const Frame &frame, const int16 samples[12][64], int x, int y, int mcuWidth, int mcuHeight) {
	byte rgb[kMaxMcuSide * kMaxMcuSide * 3];
	convertMcu(frame, samples, rgb);
	const int columns = MIN<int>(MIN<int>(mcuWidth, _decodeWidth - x), _surface.w - x);
	const int lines = MIN<int>(mcuHeight, _decodeRows - y);
	for (int line = 0; line < lines && columns > 0; line++) {
		const int row = _firstRow + (y + line) * _rowStep;
		if (row < _surface.h)
			memcpy(_surface.getBasePtr(x, row), rgb + line * kMaxMcuSide * 3, (size_t)columns * 3);
	}
}

// A progressive frame has all its scans decoded into planes of coefficients first, and only then
// are its MCUs converted, one after the other the way those of a baseline scan are. The width of the
// rows is the one of the frame header.
JpegQt::ScanResult JpegQt::decodeProgressive(Frame &frame) {
	const int maxH = frame.maxSampling >> 4;
	const int maxV = frame.maxSampling & 15;
	if (!frame.samplingValid || maxH < 1 || maxH > 2 || maxV < 1 || maxV > 2)
		return kScanRefused;

	_decodeWidth = frame.streamWidth;
	const int mcuWidth = maxH * 8;
	const int mcuHeight = maxV * 8;
	ProgressiveLayout layout;
	layout.mcuColumns = (_decodeWidth + mcuWidth - 1) / mcuWidth;
	layout.mcuRows = (_decodeRows + mcuHeight - 1) / mcuHeight;
	for (int c = 0; c < 3; c++) {
		layout.oddColumn[c] = 0;
		layout.oddRow[c] = 0;
		_planes[c].clear();
		if (c >= frame.components)
			continue;

		const int h = frame.sampling[c] >> 4;
		const int v = frame.sampling[c] & 15;
		if ((h != 1 && h != 2) || (v != 1 && v != 2))
			return kScanRefused;

		// a component that is twice as wide as the smallest has a last column of one block when
		// the width has an odd number of blocks
		if (h == 2)
			layout.oddColumn[c] = (_decodeWidth + 7) / 8 % 2;

		if (v == 2)
			layout.oddRow[c] = (_decodeRows + 7) / 8 % 2;

		_planes[c].resize((uint)frame.blocks[c] * layout.mcuRows * layout.mcuColumns * 64);
	}

	if (!parseProgressiveMarkers(frame, layout))
		return kScanRefused;

	int16 coefficients[12][64];
	int16 samples[12][64] = {};
	int mcu = 0;
	for (int y = 0; y < _decodeRows; y += mcuHeight) {
		for (int x = 0; x < layout.mcuColumns * mcuWidth; x += mcuWidth, mcu++) {
			if (!fetchProgressiveMcu(frame, layout, mcu, coefficients))
				return kScanBroken;

			int block = 0;
			for (int c = 0; c < 3; c++) {
				for (int i = 0; i < frame.blocks[c]; i++, block++)
					inverseTransform(coefficients[block], 8, samples[block]);
			}

			storeMcu(frame, samples, x, y, mcuWidth, mcuHeight);
		}
	}

	return kScanDone;
}

// The blocks of an MCU with their coefficients in the order of the block, scaled by the quantisation
// table as they are now. Answers false when one does not fit a word.
bool JpegQt::fetchProgressiveMcu(const Frame &frame, const ProgressiveLayout &layout, int mcu, int16 coefficients[12][64]) {
	int block = 0;
	for (int c = 0; c < frame.components; c++) {
		const int16 *quant = _quant[frame.quantIndex[c]];
		for (int i = 0; i < frame.blocks[c]; i++, block++) {
			const int16 *source = &_planes[c][((uint)mcu * frame.blocks[c] + i) * 64];
			for (int k = 0; k < 64; k++) {
				const int natural = kZigZagToNatural[k];
				const int32 scaled = dequantize(source[k], quant[natural]);
				if (!coefficientFits(scaled))
					return false;

				coefficients[block][natural] = (int16)scaled;
			}
		}
	}

	return true;
}

void JpegQt::skipSegment() {
	const int32 skip = (int16)headerBits(16) - 2;
	for (int32 i = 0; i < skip && _cursor.overrun() <= 8; i++)
		headerByte();
}

// The markers after the frame header of a progressive frame: the scans, and the tables and the
// restart interval that come between them. Answers true when the end of the image was found.
bool JpegQt::parseProgressiveMarkers(Frame &frame, const ProgressiveLayout &layout) {
	frame.restartInterval = 0;
	byte marker = headerByte();
	while (marker != 0xD9) {
		if (marker != 0xFF) {
			// whatever is between the segments is skipped up to the next marker
			while (headerByte() != 0xFF) {
				if (_cursor.overrun() > 8)
					return false;
			}
		}

		do {
			marker = headerByte();
			if (_cursor.overrun() > 8)
				return false;
		} while (marker == 0xFF);

		if (marker == 0 || marker == 0xC0 || marker == 0xC2)
			return false;

		if (marker == 0xDA) {
			if (!parseProgressiveScanHeader(frame, layout))
				return false;

			marker = headerByte();
		} else if (marker == 0xDB) {
			if (parseQuantTables() != 0)
				return false;
		} else if (marker == 0xC4) {
			if (parseHuffmanTables() != 0)
				return false;
		} else if (marker < 0xD0 || marker > 0xD7) {
			if (marker == 0xDD) {
				headerBits(16);
				frame.restartInterval = (uint16)headerBits(16);
				_restartCountdown = frame.restartInterval + 1;
			} else if (marker == 0xDC) {
				headerBits(16);
				headerBits(16);
			} else if (marker == 0xFE || (marker >= 0xE0 && marker <= 0xEF)) {
				skipSegment();
			} else if ((marker >= 0xC1 && marker <= 0xCF) || marker == 0xDE || marker == 0xDF) {
				return false;
			} else if (marker < 0xF0) {
				if (marker == 0xD8)
					return false;

				if (marker == 0xD9)
					return true;

				if (marker >= 2)
					return false;
			} else {
				skipSegment();
			}
		}
	}

	return false;
}

// The header of a scan, then the scan: its data are read through the window of bits and the bytes
// that the window did not use are given back for the markers after it.
bool JpegQt::parseProgressiveScanHeader(Frame &frame, const ProgressiveLayout &layout) {
	ProgressiveScan scan;
	memset(&scan, 0, sizeof(scan));
	headerBits(16);
	scan.componentCount = headerByte();
	if (frame.components < scan.componentCount)
		return false;

	for (int i = 0; i < scan.componentCount; i++) {
		const int id = headerByte();
		const int selector = headerByte();
		int component = 0;
		while (component < frame.components && frame.componentIds[component] != id)
			component++;

		if (component >= frame.components)
			return false;

		scan.component[i] = component;
		if ((selector & 0x0F) > 3)
			return false;

		scan.ac[component] = &_acTables[selector & 0x0F];
		if ((selector & 0xF0) > 0x30)
			return false;

		scan.dc[component] = &_dcTables[selector >> 4];
	}

	scan.spectralStart = headerByte();
	scan.spectralEnd = headerByte();
	const int approximation = headerByte();
	scan.approxHigh = approximation >> 4;
	scan.approxLow = approximation & 15;
	if (_cursor.overrun() > 8)
		return false;

	memset(_progressivePredictor, 0, sizeof(_progressivePredictor));
	_cursor.start(_data.data(), _data.size(), _cursor.position());
	return decodeProgressiveScan(frame, scan, layout) == 0;
}

// Before the next block a restart marker may be due: the data goes on at a byte boundary after it,
// with the predictions of the DC coefficients back at zero.
void JpegQt::progressiveRestart(const Frame &frame) {
	if (frame.restartInterval == 0)
		return;

	_restartCountdown--;
	if (_restartCountdown > 0)
		return;

	_cursor.alignToByte();
	while (_cursor.readByte(true) == 0xFF) {
	}

	memset(_progressivePredictor, 0, sizeof(_progressivePredictor));
	_restartCountdown = frame.restartInterval;
}

// One scan of a progressive frame: its blocks in the order of the stream, into the planes of the
// components. Answers 0, or a number for what is wrong.
int JpegQt::decodeProgressiveScan(const Frame &frame, const ProgressiveScan &scan, const ProgressiveLayout &layout) {
	ProgressiveKind kind;
	if (scan.spectralStart != 0) {
		kind = scan.approxHigh != 0 ? kAcRefine : kAcFirst;
	} else {
		if (scan.spectralEnd != 0)
			return 101;

		kind = scan.approxHigh != 0 ? kDcRefine : kDcFirst;
	}

	// a refinement gives one more bit
	if (scan.approxHigh != 0 && scan.approxHigh - scan.approxLow != 1)
		return 102;

	if (scan.spectralEnd > 63)
		return 103;

	_eobRun = 0;
	if (scan.componentCount == 1) {
		// the blocks of one component, row by row, and in the plane they are kept per MCU
		const int component = scan.component[0];
		const int sampling = frame.sampling[component];
		const int horizontal = sampling >> 4;
		const int vertical = sampling & 15;
		const int rowCount = vertical * layout.mcuRows - layout.oddRow[component];
		const int columnCount = horizontal * layout.mcuColumns - layout.oddColumn[component];
		int16 *plane = _planes[component].data();
		int16 *block = plane;
		for (int row = 0; row < rowCount; row++) {
			for (int column = 0; column < columnCount; column++) {
				progressiveRestart(frame);
				if (sampling != 0x11) {
					const int mcu = (column / horizontal) + layout.mcuColumns * (row / vertical);
					block = plane + (((column % horizontal) + horizontal * ((row % vertical) + vertical * mcu)) << 6);
				}

				const int result = decodeProgressiveBlock(kind, scan, component, block);
				if (result != 0)
					return result;

				if (sampling == 0x11)
					block += 64;
			}
		}
	} else {
		int16 *next[3];
		for (int c = 0; c < 3; c++)
			next[c] = _planes[c].data();

		for (int row = 0; row < layout.mcuRows; row++) {
			for (int column = 0; column < layout.mcuColumns; column++) {
				progressiveRestart(frame);
				for (int slot = 0; slot < scan.componentCount; slot++) {
					const int component = scan.component[slot];
					for (int i = 0; i < frame.blocks[component]; i++) {
						// a component that the scan names twice would go past its plane
						if (next[component] + 64 > _planes[component].data() + _planes[component].size())
							return -1;

						const int result = decodeProgressiveBlock(kind, scan, component, next[component]);
						if (result != 0)
							return result;

						next[component] += 64;
					}
				}
			}
		}
	}

	// the bytes that the window took in and the scan did not use are given back, with the zero that
	// stuffs a byte of 0xFF when that is the last the scan read
	int unused = (32 - _cursor.consumedBits()) >> 3;
	if (_stuffedZeroGivenBack && _cursor.overrun() == 0) {
		const uint32 position = _cursor.position();
		if (position >= 2 && _data[position - 1] == 0 && _data[position - 2] == 0xFF)
			unused++;
	}

	_cursor.giveBack(unused);
	return 0;
}

int JpegQt::decodeProgressiveBlock(ProgressiveKind kind, const ProgressiveScan &scan, int component, int16 *coefficients) {
	switch (kind) {
	case kDcFirst:
		return decodeDcFirst(scan, component, coefficients);
	case kDcRefine:
		return decodeDcRefine(scan, coefficients);
	case kAcFirst:
		return decodeAcFirst(scan, component, coefficients);
	default:
		return decodeAcRefine(scan, component, coefficients);
	}
}

// The DC coefficient of a block, as the difference to the one of the block before of its component,
// shifted to its place
int JpegQt::decodeDcFirst(const ProgressiveScan &scan, int component, int16 *coefficients) {
	const HuffmanTable *table = scan.dc[component];
	if (!table->defined())
		return -1;

	const int symbol = table->decode(_cursor);
	if (symbol < 0)
		return -1;

	const int size = symbol & 0x0F;
	if (size != 0) {
		_cursor.refill(true);
		_progressivePredictor[component] = (int32)((uint32)_progressivePredictor[component] + (uint32)_cursor.readSigned(size));
	}

	coefficients[0] = (int16)((uint32)_progressivePredictor[component] << scan.approxLow);
	return 0;
}

// The next bit of the DC coefficient is one bit, which is set in it when it is one
int JpegQt::decodeDcRefine(const ProgressiveScan &scan, int16 *coefficients) {
	_cursor.refill(true);
	const uint32 bit = _cursor.peek(1);
	_cursor.skip(1);
	if (bit != 0)
		coefficients[0] |= (int16)(1 << scan.approxLow);

	return 0;
}

// The AC coefficients of a block in the band of the scan. A block that has none left says it with a
// count of blocks that are all empty in the band, which the following blocks take off.
int JpegQt::decodeAcFirst(const ProgressiveScan &scan, int component, int16 *coefficients) {
	if (_eobRun > 0) {
		_eobRun--;
		return 0;
	}

	const HuffmanTable *table = scan.ac[component];
	if (!table->defined())
		return -1;

	int index = 0;
	for (int k = scan.spectralStart; k <= scan.spectralEnd; k = index + 1) {
		const int symbol = table->decode(_cursor);
		if (symbol < 0)
			return -3;

		const int size = symbol & 0x0F;
		const int run = symbol >> 4;
		if (size == 0) {
			if (run == 15) {
				index = k + 15;
				continue;
			}

			int blocks = 1 << run;
			if (run != 0) {
				_cursor.refill(true);
				blocks += (int)_cursor.peek(run);
				_cursor.skip(run);
			}

			_eobRun = blocks - 1;
			break;
		}

		index = run + k;
		if (index > 63)
			return -5;

		_cursor.refill(true);
		coefficients[index] = (int16)((uint32)_cursor.readSigned(size) << scan.approxLow);
	}

	return 0;
}

// One more bit of the AC coefficients of a block: the ones that are not zero yet take a bit each,
// the new ones of the symbols that come between them are one and minus one.
int JpegQt::decodeAcRefine(const ProgressiveScan &scan, int component, int16 *coefficients) {
	const HuffmanTable *table = scan.ac[component];
	if (!table->defined())
		return -1;

	const int16 one = (int16)(1 << scan.approxLow);
	const int16 minusOne = (int16)((uint32)-1 << scan.approxLow);
	const int end = scan.spectralEnd;
	int eobRun = _eobRun;
	int k = scan.spectralStart;
	if (eobRun == 0 && end >= k) {
		for (;;) {
			const int symbol = table->decode(_cursor);
			if (symbol < 0)
				return -4;

			int run = symbol >> 4;
			const int size = symbol & 0x0F;
			int16 newValue = 0;
			bool hasValue = false;
			if (size == 0) {
				if (run != 15) {
					eobRun = 1 << run;
					if (run != 0) {
						_cursor.refill(true);
						eobRun += (int)_cursor.peek(run);
						_cursor.skip(run);
					}

					break;
				}
			} else {
				if (size != 1)
					return -1;

				_cursor.refill(true);
				newValue = _cursor.peek(1) != 0 ? one : minusOne;
				_cursor.skip(1);
				hasValue = true;
			}

			do {
				const int16 current = coefficients[k];
				if (current != 0) {
					_cursor.refill(true);
					if (_cursor.peek(1) != 0)
						coefficients[k] = (int16)(current + (current < 0 ? minusOne : one));

					_cursor.skip(1);
				} else if (--run < 0) {
					break;
				}

				k++;
			} while (k <= end);

			if (hasValue) {
				if (k > end)
					return -1;

				coefficients[k] = newValue;
			}

			if (++k > end)
				break;
		}
	}

	if (eobRun > 0) {
		for (; k <= end; k++) {
			const int16 current = coefficients[k];
			if (current != 0) {
				_cursor.refill(true);
				if (_cursor.peek(1) != 0)
					coefficients[k] = (int16)(current + (current < 0 ? minusOne : one));

				_cursor.skip(1);
			}
		}

		eobRun--;
	}

	_eobRun = eobRun;
	return 0;
}

const Graphics::Surface *JpegQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	if (size == 0)
		return nullptr;

	_data.resize(size);
	if (stream.read(_data.data(), size) != size)
		return nullptr;

	_cursor.start(_data.data(), size, 0);
	Frame frame;
	memset(&frame, 0, sizeof(frame));
	if (!parseHeader(frame, true))
		return nullptr;

	_decodeRows = _height;
	_firstRow = 0;
	_rowStep = 1;
	_stopAtBadBlock = false;
	if (frame.progressive)
		return decodeProgressive(frame) == kScanRefused ? nullptr : &_surface;

	// the data of the scan goes on where the header ends; the bytes that a window of the header
	// held are read again
	const uint32 scanStart = _cursor.position();
	_cursor.start(_data.data(), size, scanStart);
	_decodeWidth = _width;
	if (decodeScan(frame) == kScanRefused)
		return nullptr;

	return &_surface;
}

void JpegQt::setTables(const byte *quant, uint32 quantSize, const byte *huffman, uint32 huffmanSize) {
	_quantSegment.clear();
	_huffmanSegment.clear();
	if (quant && quantSize) {
		_quantSegment.resize(quantSize);
		memcpy(_quantSegment.data(), quant, quantSize);
	}

	if (huffman && huffmanSize) {
		_huffmanSegment.resize(huffmanSize);
		memcpy(_huffmanSegment.data(), huffman, huffmanSize);
	}
}

void JpegQt::setSample(const byte *data, uint32 size) {
	_data.resize(size);
	if (size)
		memcpy(_data.data(), data, size);
}

// A field of Motion-JPEG A is a JPEG stream with the header in an APP1 segment, one of Motion-JPEG
// B starts with the header. A field of an AVI file is a JPEG stream whose APP0 segment gives its
// size, and the data of the AVR format has no header at all. The width of the rows of the field is
// the one that its frame header names, the number of rows is the one that the picture needs of it.
MjpegFieldDecoder::Result JpegQt::decodeField(uint32 start, Layout layout, const Place &place, MjpegFieldHeader &header) {
	header = MjpegFieldHeader();
	const uint32 size = _data.size();
	if (start >= size)
		return kRefused;

	_cursor.setStuffing(layout != kOffsets);
	_cursor.start(_data.data(), size, start);
	_fieldHeaderAt = -1;
	_openMarkers = layout == kOpenMarkers;
	_twoFields = place.twoFields;
	_openSizeAt = -1;
	_openEnded = false;
	_openRefused = false;

	Frame frame;
	memset(&frame, 0, sizeof(frame));
	uint32 scanStart = 0;
	if (layout == kOffsets) {
		if (!parseOffsetHeader(frame, start, header, scanStart))
			return kRefused;
	} else if (layout == kHeaderless) {
		if (!parseHeaderlessFrame(frame))
			return kRefused;

		scanStart = start;
	} else if (layout == kOpenMarkers) {
		// the data goes on where the scan header ends, whatever the header says
		const bool parsed = parseHeader(frame, false);
		_openMarkers = false;
		if (!parsed || !readOpenFieldHeader(header))
			return kRefused;

		scanStart = _cursor.position();
	} else {
		// the release may go to the data that the header names, else it goes on where the scan
		// header ends
		if (!parseHeader(frame, false) || _fieldHeaderAt < 0 || !readFieldHeader((uint32)_fieldHeaderAt, header))
			return kRefused;

		scanStart = _cursor.position();
		if (_fieldDataOffset) {
			if (!header.dataOffset)
				return kRefused;

			scanStart = start + header.dataOffset;
		}
	}

	_cursor.start(_data.data(), size, scanStart);
	_decodeWidth = frame.streamWidth;
	_decodeRows = place.rows;
	_firstRow = place.firstRow;
	_rowStep = place.rowStep;
	_stopAtBadBlock = true;
	const ScanResult result = decodeScan(frame);
	_stopAtBadBlock = false;
	_scanEnd = _cursor.position();
	return result == kScanRefused ? kRefused : (result == kScanBroken ? kBroken : kDecoded);
}

// The AVR format has no markers: the frame is three components, the first twice as wide as the
// others, the tables are the ones of the description and the size of the picture is its size.
// Answers false when the description has no Huffman or no quantisation tables, or tables that are
// damaged.
bool JpegQt::parseHeaderlessFrame(Frame &frame) {
	if (_huffmanSegment.empty() || !parseDescriptionTables(false))
		return false;

	if (_quantSegment.empty() || !parseDescriptionTables(true))
		return false;

	// the codes of the tables that the three components use must exist
	if (!_dcTables[0].defined() || !_dcTables[1].defined() || !_acTables[0].defined() || !_acTables[1].defined())
		return false;

	frame.restartInterval = 0;
	frame.samplingValid = true;
	frame.components = 3;
	frame.progressive = false;
	frame.maxSampling = 0x21;
	frame.streamWidth = _width;
	frame.streamHeight = _height;
	for (int c = 0; c < 3; c++) {
		frame.blocks[c] = c == 0 ? 2 : 1;
		frame.sampling[c] = c == 0 ? 0x21 : 0x11;
		frame.quantIndex[c] = c == 0 ? 0 : 1;
		frame.dc[c] = &_dcTables[c == 0 ? 0 : 1];
		frame.ac[c] = &_acTables[c == 0 ? 0 : 1];
	}

	return true;
}

/**
 * The Photo-JPEG module has one band per 16 rows and a smallest band of 32, whatever the height of
 * the image.
 *
 * It starts a frame on the call that is flagged as the first band. QuickTime decodes an image that
 * is not taller than the smallest band with a single call that carries no such flag, so the module
 * never starts a frame there and the call fails.
 */
class JpegAdapter : public CodecAdapter {
public:
	JpegAdapter(const CodecProfile &profile, CodecFactory factory, Version version) : CodecAdapter(profile, factory, version) {}

	ComponentResult preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) override {
		const ComponentResult result = CodecAdapter::preDecompress(request, capabilities);
		capabilities.bandMinimum = 32;
		capabilities.bandIncrement = 16;
		return result;
	}

	ComponentResult decompressBand(const DecompressRequest &request) override {
		if (!request.firstBand && request.startRow == 0)
			return kCodecInvalidMedia;

		return CodecAdapter::decompressBand(request);
	}
};

} // End of anonymous namespace

Image::Codec *createJpegCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new JpegQt(width, height, version);
}

MjpegFieldDecoder *createMjpegFieldDecoder(uint16 width, uint16 height, Version version) {
	JpegQt *decoder = new JpegQt(width, height, version);
	decoder->clearPicture();
	return decoder;
}

Component *createJpegComponent(const CodecProfile &profile, Version version) {
	return new JpegAdapter(profile, createJpegCodec, version);
}

} // End of namespace QuickTime
