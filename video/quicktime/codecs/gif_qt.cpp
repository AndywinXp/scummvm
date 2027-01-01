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
#include "common/stream.h"
#include "common/util.h"

namespace QuickTime {

namespace {

const byte kImageSeparator = ',';
const byte kExtensionIntroducer = '!';
const byte kGraphicControlLabel = 0xF9;
const uint kStringTableEntries = 4096;
const uint kMaxCodeSize = 12;
const uint kStackSize = 4101;

/**
 * The bytes of a sample, read from the front. A read beyond the end is a damaged sample.
 */
struct Reader {
	const byte *data;
	uint32 size;
	uint32 position;
	bool failed;

	Reader(const byte *bytes, uint32 count) : data(bytes), size(count), position(0), failed(false) {}

	// The next byte; a sample that ends takes the decoder to the end of its data as an error
	byte next() {
		if (position >= size) {
			failed = true;
			return 0;
		}

		return data[position++];
	}

	bool has(uint32 count) const { return size - position >= count; }

	void skip(uint32 count) {
		if (!has(count)) {
			failed = true;
			position = size;
			return;
		}

		position += count;
	}

	uint16 word() {
		const uint16 low = next();
		return (uint16)(low | (next() << 8));
	}
};

/**
 * Pictures in the GIF format ('gif ').
 *
 * A sample is a whole GIF file or one of the frames that follow the first, which start at the
 * image or the extension that precedes it. The colour table of the description gives the colours
 * of the frames that have no table of their own; the table inside the file is not looked at. The
 * first frame is drawn at the corner of the picture, the next ones where their descriptor says.
 * The pixels that the transparent index names are not drawn: they keep what the picture had
 * there, and a picture whose frames are not left in place shows only what the last frame drew.
 * What the extension that follows a frame asks for is kept for the next one: 5.02 puts back what
 * a frame of disposal 3 covered before it draws the next.
 *
 * The decoder writes the pixels of the picture in the size that the destination asks for: indices
 * of the table of the description for 8 bits, red, green, blue and alpha otherwise.
 */
class GifQt : public QtCodec {
public:
	GifQt(uint16 width, uint16 height, Version version);
	~GifQt() override;

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override;
	void setDescriptionPalette(const byte *palette, uint colors) override;
	void setWantedPixelSize(uint16 size) override;

private:
	struct Frame {
		bool imageSeen;        // The sample starts at an image or an extension: the frame is not the first of a file.
		bool hasTransparency;
		byte transparentIndex;
		bool leaveInPlace;     // The disposal of the frame is 1.
		bool restore;          // The disposal is 3: the next frame puts back what this one covered (5.02).
		bool interlaced;
		int width;
		int height;
		int left;
		int top;
		int column;
		int row;
		int group;
		byte lastPixel;
		bool saves;            // A frame with transparency saves the pixels that it draws (5.02).

		Frame() : imageSeen(false), hasTransparency(false), transparentIndex(0), leaveInPlace(false), restore(false), interlaced(false), width(0),
			height(0), left(0), top(0), column(0), row(0), group(0), lastPixel(0), saves(false) {}
	};

	bool readExtensions(Reader &reader, Frame &frame, byte introducer);
	bool readHeader(Reader &reader, Frame &frame, byte &introducer);
	bool readImage(Reader &reader, Frame &frame);
	bool nextCode(const Common::Array<byte> &bits, uint &bitPosition, uint &cursor, int codeSize, int mask, int &code) const;
	bool decodeData(Reader &reader, Frame &frame);
	bool drawPixels(const byte *pixels, uint count, Frame &frame);
	bool advanceRow(Frame &frame);
	void drawPixel(Frame &frame, byte index);
	void restorePrevious();
	void savePixel(int x, int y);
	void combineMask(const Frame &frame);
	void showPixels();
	byte entryOf(byte red, byte green, byte blue) const;

	Version _version;
	int _width;
	int _height;
	uint16 _wanted;
	Common::Array<byte> _description;  // The colours of the table of the description.
	Common::Array<byte> _local;        // The colours of the table of the frame, when it has one.
	bool _usesLocal;
	int _maxIndex;                     // 3.0: the largest index that a pixel can have; it stays from a sample to the next.
	bool _maxIndexKnown;
	bool _restorePrevious;             // The frame before this one asked for its pixels to be put back (5.02).
	bool _restoreRequested;
	Common::Array<byte> _drawn;        // The pixels that the frame drew.
	Common::Array<byte> _visible;      // The pixels of the picture that show.
	Common::Array<byte> _work;         // What the frames left in place have shown.
	bool _hasWork;
	Common::Array<uint32> _savedPixels;
	Common::Array<byte> _savedFlags;
	Graphics::Surface _argb;
	Graphics::Surface _indexed;
	Common::Array<uint16> _prefix;
	Common::Array<byte> _suffix;
	Common::Array<byte> _stack;
};

GifQt::GifQt(uint16 width, uint16 height, Version version) : _version(version), _width(width), _height(height), _wanted(32), _usesLocal(false),
		_maxIndex(0), _maxIndexKnown(false), _restorePrevious(false), _restoreRequested(false), _hasWork(false) {
	_argb.create(width, height, Graphics::PixelFormat::createFormatARGB32());
	_indexed.create(width, height, Graphics::PixelFormat::createFormatCLUT8());
	memset(_argb.getPixels(), 0, (size_t)_argb.pitch * height);
	memset(_indexed.getPixels(), 0, (size_t)_indexed.pitch * height);
	_drawn.resize((uint)(width * height));
	_visible.resize((uint)(width * height));
	memset(_drawn.data(), 0, _drawn.size());
	memset(_visible.data(), 0, _visible.size());
	_prefix.resize(kStringTableEntries + 1);
	_suffix.resize(kStringTableEntries + 1);
	_stack.resize(kStackSize);
}

GifQt::~GifQt() {
	_argb.free();
	_indexed.free();
}

Graphics::PixelFormat GifQt::getPixelFormat() const {
	return _wanted == 8 ? Graphics::PixelFormat::createFormatCLUT8() : Graphics::PixelFormat::createFormatARGB32();
}

void GifQt::setDescriptionPalette(const byte *palette, uint colors) {
	_description.clear();
	if (!palette)
		return;

	_description.resize(colors * 3);
	memcpy(_description.data(), palette, colors * 3);
}

void GifQt::setWantedPixelSize(uint16 size) {
	_wanted = size;
}

// The entry of the table of the description that stands for a colour: the one with the same colour
// or else the nearest
byte GifQt::entryOf(byte red, byte green, byte blue) const {
	uint best = 0;
	uint32 bestDistance = 0xFFFFFFFFu;
	for (uint i = 0; i < _description.size() / 3; i++) {
		const int32 dr = (int32)_description[i * 3] - red;
		const int32 dg = (int32)_description[i * 3 + 1] - green;
		const int32 db = (int32)_description[i * 3 + 2] - blue;
		const uint32 distance = (uint32)(dr * dr + dg * dg + db * db);
		if (distance < bestDistance) {
			bestDistance = distance;
			best = i;
			if (distance == 0)
				break;
		}
	}

	return (byte)best;
}

// The extensions between the header of the file and the image: the graphic control block keeps the
// transparent index and the disposal, the others are skipped. The block before the image has to be
// the image separator.
bool GifQt::readExtensions(Reader &reader, Frame &frame, byte introducer) {
	while (introducer == kExtensionIntroducer) {
		const byte label = reader.next();
		if (label == kGraphicControlLabel) {
			const byte length = reader.next();
			if (length == 4) {
				// the flags, the delay, the transparent index and the end of the block
				const byte packed = reader.next();
				reader.skip(2);
				const byte transparent = reader.next();
				reader.next();
				if (packed & 1) {
					frame.hasTransparency = true;
					frame.transparentIndex = transparent;
				}

				const byte disposal = packed & 0x1C;
				if (disposal == 4)
					frame.leaveInPlace = true;
				else if (disposal == 12 && _version >= kVersion5_02)
					frame.restore = true;
			} else {
				// the block is skipped by the number of the label, not by its length
				reader.skip(length);
				reader.skip(label);
			}
		} else {
			for (;;) {
				const byte length = reader.next();
				if (length == 0 || reader.failed)
					break;

				reader.skip(length);
			}
		}

		if (reader.failed)
			return false;

		introducer = reader.next();
	}

	return !reader.failed && introducer == kImageSeparator;
}

// The signature and the screen of a file, or nothing for a frame that starts at its image or at the
// extension before it
bool GifQt::readHeader(Reader &reader, Frame &frame, byte &introducer) {
	const byte first = reader.next();
	if (reader.failed)
		return false;

	if (first == kImageSeparator || first == kExtensionIntroducer) {
		frame.imageSeen = true;
		introducer = first;
		return true;
	}

	byte signature[6];
	signature[0] = first;
	for (int i = 1; i < 6; i++)
		signature[i] = reader.next();

	if (reader.failed || (memcmp(signature, "GIF87a", 6) != 0 && memcmp(signature, "GIF89a", 6) != 0))
		return false;

	// the screen: the size, the flags, the background and the aspect
	byte screen[7];
	for (int i = 0; i < 7; i++)
		screen[i] = reader.next();

	const int colors = 1 << ((screen[4] & 7) + 1);
	if (_version < kVersion4_12) {
		_maxIndex = colors - 1;
		_maxIndexKnown = true;
	}

	if (screen[4] & 0x80)
		reader.skip((uint32)colors * 3);

	introducer = reader.next();
	return !reader.failed;
}

// The descriptor of the image: where it goes, its size, the table of its own if it has one
bool GifQt::readImage(Reader &reader, Frame &frame) {
	if (!reader.has(9))
		return false;

	if (frame.imageSeen) {
		const uint16 left = reader.word();
		const uint16 top = reader.word();
		// 5.02 takes the position as unsigned numbers, the others as signed ones
		frame.left = _version >= kVersion5_02 ? (int)left : (int)(int16)left;
		frame.top = _version >= kVersion5_02 ? (int)top : (int)(int16)top;
	} else {
		reader.skip(4);
	}

	frame.width = reader.word();
	frame.height = reader.word();
	const byte packed = reader.next();
	frame.interlaced = ((packed >> 6) & 1) != 0;
	_usesLocal = false;

	if (packed & 0x80) {
		const int colors = 1 << ((packed & 7) + 1);
		if (!reader.has((uint32)colors * 3))
			return false;

		_local.resize((uint)colors * 3);
		for (int i = 0; i < colors * 3; i++)
			_local[(uint)i] = reader.next();

		_usesLocal = true;
		if (_version < kVersion4_12) {
			_maxIndex = colors - 1;
			_maxIndexKnown = true;
		}
	}

	return true;
}

// The interlaced rows come in four groups: every 8th row from the first, every 8th from the 5th, every 4th from
// the 3rd and every 2nd from the 2nd; a group that starts below the image is left out
static void startFourthGroup(int &group, int &row) {
	group++;
	row = 1;
}

static void startThirdGroup(int &group, int &row, int height) {
	row = 2;
	group++;
	if (height <= 2)
		startFourthGroup(group, row);
}

// The next row of the image, or false when there is none left
bool GifQt::advanceRow(Frame &frame) {
	if (frame.interlaced) {
		switch (frame.group) {
		case 0:
			frame.row += 8;
			if (frame.height > frame.row)
				break;

			frame.group = 1;
			frame.row = 4;
			if (frame.height <= 4)
				startThirdGroup(frame.group, frame.row, frame.height);

			break;
		case 1:
			frame.row += 8;
			if (frame.height <= frame.row)
				startThirdGroup(frame.group, frame.row, frame.height);

			break;
		case 2:
			frame.row += 4;
			if (frame.height <= frame.row)
				startFourthGroup(frame.group, frame.row);

			break;
		default:
			frame.row += 2;
			break;
		}
	} else {
		frame.row++;
	}

	return frame.height > frame.row;
}

void GifQt::savePixel(int x, int y) {
	const uint offset = (uint)(y * _width + x);
	_savedPixels[offset] = *(const uint32 *)_argb.getBasePtr(x, y);
	_savedFlags[offset] = 1;
}

// One pixel of the image, at the column and the row that the frame is at
void GifQt::drawPixel(Frame &frame, byte index) {
	const int x = frame.left + frame.column;
	const int y = frame.top + frame.row;
	const bool transparent = frame.hasTransparency && index == frame.transparentIndex;
	if (transparent || x < 0 || y < 0 || x >= _width || y >= _height)
		return;

	byte red, green, blue;
	const Common::Array<byte> &table = _usesLocal ? _local : _description;
	if ((uint)index * 3 + 2 < table.size()) {
		red = table[(uint)index * 3];
		green = table[(uint)index * 3 + 1];
		blue = table[(uint)index * 3 + 2];
	} else {
		red = green = blue = 0;
	}

	if (frame.saves)
		savePixel(x, y);

	*(uint32 *)_argb.getBasePtr(x, y) = _argb.format.ARGBToColor(0xFF, red, green, blue);
	*(byte *)_indexed.getBasePtr(x, y) = _usesLocal ? entryOf(red, green, blue) : index;
	_drawn[(uint)(y * _width + x)] = 1;
}

// The pixels of a run that the string table made, which come last first
bool GifQt::drawPixels(const byte *pixels, uint count, Frame &frame) {
	for (uint i = count; i > 0; i--) {
		drawPixel(frame, pixels[i - 1]);
		frame.column++;
		if (frame.column == frame.width) {
			frame.column = 0;
			if (!advanceRow(frame))
				return false;
		}
	}

	return true;
}

// 5.02: the frame before asked for what it covered to be put back
void GifQt::restorePrevious() {
	for (uint i = 0; i < _savedFlags.size(); i++) {
		if (!_savedFlags[i])
			continue;

		const int x = (int)i % _width;
		const int y = (int)i / _width;
		*(uint32 *)_argb.getBasePtr(x, y) = _savedPixels[i];
		_savedFlags[i] = 0;
	}
}

// The next code of the run of bits: the bytes at the position hold it from the bit that the position
// says, as many as the size of the code takes
bool GifQt::nextCode(const Common::Array<byte> &bits, uint &bitPosition, uint &cursor, int codeSize, int mask, int &code) const {
	cursor += bitPosition >> 3;
	const uint shift = bitPosition & 7;
	if (cursor + 2 >= bits.size())
		return false;

	int value = (int)bits[cursor] + ((int)bits[cursor + 1] << 8);
	if (codeSize >= 8)
		value += (int)bits[cursor + 2] << 16;

	code = mask & (value >> shift);
	bitPosition = shift + (uint)codeSize;
	return true;
}

// The codes of the compressed data
bool GifQt::decodeData(Reader &reader, Frame &frame) {
	const byte minimumSize = reader.next();
	if (reader.failed)
		return false;

	// the data of the sub-blocks, each one with its length in front, until the block of length 0; what the
	// sample does not hold reads as zeros
	Common::Array<byte> bits;
	for (;;) {
		const byte length = reader.next();
		if (length == 0 || reader.failed)
			break;

		for (byte i = 0; i < length && !reader.failed; i++)
			bits.push_back(reader.next());
	}

	for (int i = 0; i < 4; i++)
		bits.push_back(0);

	const int clearCode = (int)(int16)(1u << (minimumSize & 31));
	const int endCode = clearCode + 1;
	const int firstFree = endCode + 1;
	const int initialSize = minimumSize + 1;
	int codeSize = initialSize;
	int nextFree = firstFree;
	int codeLimit = (int)(int16)(1u << (codeSize & 31));
	int mask = codeLimit - 1;
	int previous = 0;
	uint stackCount = 0;
	uint bitPosition = 0;
	uint cursor = 0;

	// 3.0 keeps a pixel to the indices of the table; until a pixel is made the last one is the size of the pixels
	const bool masked = _version < kVersion4_12;
	frame.lastPixel = masked ? 0 : (byte)_wanted;
	frame.row = 0;
	frame.column = 0;
	frame.group = 0;

	int code;
	if (!nextCode(bits, bitPosition, cursor, codeSize, mask, code))
		return false;

	while (code != endCode) {
		if (code == clearCode) {
			codeSize = initialSize;
			codeLimit = (int)(int16)(1u << (codeSize & 31));
			mask = codeLimit - 1;
			nextFree = firstFree;
			if (!nextCode(bits, bitPosition, cursor, codeSize, mask, previous))
				return false;

			frame.lastPixel = masked ? (byte)(previous & _maxIndex) : (byte)previous;
			if (!drawPixels(&frame.lastPixel, 1, frame))
				return true;
		} else {
			const int current = code;
			if (code >= nextFree) {
				if (code > nextFree)
					return false;

				code = previous;
				_stack[0] = frame.lastPixel;
				stackCount = 1;
			}

			const int literalLimit = masked ? _maxIndex : clearCode - 1;
			while (code > literalLimit) {
				if (stackCount >= kStackSize - 1 || code >= (int)kStringTableEntries)
					return false;

				_stack[stackCount++] = _suffix[(uint)code];
				code = _prefix[(uint)code];
			}

			frame.lastPixel = masked ? (byte)(code & _maxIndex) : (byte)code;
			_stack[stackCount++] = frame.lastPixel;
			if (!drawPixels(_stack.data(), stackCount, frame))
				return true;

			if (nextFree < (int)kStringTableEntries) {
				_prefix[(uint)nextFree] = (uint16)previous;
				_suffix[(uint)nextFree] = frame.lastPixel;
			}

			stackCount = 0;
			previous = current;
			nextFree++;

			if (nextFree >= codeLimit) {
				if ((uint)codeSize >= kMaxCodeSize) {
					// the table is full: only a clear code or the end code may follow
					if (!nextCode(bits, bitPosition, cursor, codeSize, mask, code))
						return false;

					if (code == clearCode)
						continue;

					return code == endCode;
				}

				codeSize++;
				mask = (1 << codeSize) - 1;
				codeLimit += codeLimit;
			}
		}

		if (!nextCode(bits, bitPosition, cursor, codeSize, mask, code))
			return false;
	}

	return true;
}

// What the frame shows: its own pixels, and the ones that the frames left in place showed before
void GifQt::combineMask(const Frame &frame) {
	if (!_hasWork) {
		if (!frame.leaveInPlace)
			return;

		_work.resize(_visible.size());
		memset(_work.data(), 0, _work.size());
		_hasWork = true;
	}

	if (frame.imageSeen) {
		for (uint i = 0; i < _visible.size(); i++)
			_visible[i] |= _work[i];
	}

	if (frame.leaveInPlace) {
		for (uint i = 0; i < _visible.size(); i++)
			_work[i] |= _visible[i];
	}

	if (!frame.imageSeen && !frame.leaveInPlace)
		memset(_work.data(), 0, _work.size());
}

// The alpha of every pixel of the picture says whether it shows
void GifQt::showPixels() {
	const uint32 alphaMask = 0xFFu << _argb.format.aShift;
	for (int y = 0; y < _height; y++) {
		uint32 *row = (uint32 *)_argb.getBasePtr(0, y);
		for (int x = 0; x < _width; x++) {
			const bool shows = _visible[(uint)(y * _width + x)] != 0;
			row[x] = (row[x] & ~alphaMask) | (shows ? alphaMask : 0);
		}
	}
}

const Graphics::Surface *GifQt::decodeFrame(Common::SeekableReadStream &stream) {
	Common::Array<byte> bytes;
	bytes.resize((uint)(stream.size() - stream.pos()));
	if (!bytes.empty())
		stream.read(bytes.data(), bytes.size());

	Reader reader(bytes.data(), bytes.size());
	Frame frame;

	// the colour table of the description gives the largest index that 3.0 allows, the first time
	if (_version < kVersion4_12 && !_maxIndexKnown) {
		_maxIndex = (int)_description.size() / 3 - 1;
		_maxIndexKnown = true;
	}

	if (_description.empty())
		return nullptr;

	// 5.02 remembers what the frame before asked for
	_restorePrevious = _restoreRequested;
	_restoreRequested = false;

	byte introducer = 0;
	if (!readHeader(reader, frame, introducer) || !readExtensions(reader, frame, introducer))
		return nullptr;

	if (!readImage(reader, frame))
		return nullptr;

	if (_version >= kVersion5_02) {
		if (_restorePrevious && !_savedFlags.empty())
			restorePrevious();

		if (frame.restore) {
			_restoreRequested = true;
			if (_savedFlags.empty()) {
				_savedPixels.resize(_drawn.size());
				_savedFlags.resize(_drawn.size());
				memset(_savedFlags.data(), 0, _savedFlags.size());
			}

			// a frame without transparency saves the rectangle that it covers at once, the others save
			// the pixels that they draw
			if (frame.hasTransparency) {
				frame.saves = true;
			} else {
				for (int y = 0; y < frame.height; y++) {
					for (int x = 0; x < frame.width; x++) {
						const int px = frame.left + x;
						const int py = frame.top + y;
						if (px >= 0 && py >= 0 && px < _width && py < _height)
							savePixel(px, py);
					}
				}
			}
		}
	}

	memset(_drawn.data(), 0, _drawn.size());
	if (!decodeData(reader, frame))
		return nullptr;

	// the pixels that a frame without transparency drew show; a frame with transparency shows the ones
	// that were not the transparent index
	memcpy(_visible.data(), _drawn.data(), _visible.size());
	combineMask(frame);
	showPixels();

	return _wanted == 8 ? &_indexed : &_argb;
}

} // End of anonymous namespace

Image::Codec *createGifCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new GifQt(width, height, version);
}

} // End of namespace QuickTime
