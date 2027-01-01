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

#include "video/quicktime/legacy/picture_source.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/legacy/geometry.h"

namespace QuickTimeLegacy {

namespace {

const OSType kCodecRaw = MKTAG('r', 'a', 'w', ' ');
const OSType kCodecJpeg = MKTAG('j', 'p', 'e', 'g');

// The longest image or color table that a picture may ask for; a larger one is a damaged file.
const uint32 kMaxImageBytes = 256 * 1024 * 1024;

// The room that the image of a bitmap has after its last row: the original writes the rows of a
// damaged picture there.
const uint32 kBitmapSlack2 = 256;
const uint32 kBitmapSlack1 = 32;

// The number of bytes of an ImageDescription of QuickTime, and of the part of it that is fixed: the
// color table starts at its end.
const uint32 kDescriptionFixed = 86;

const int32 kDescriptionBytesNoTable = 102;

// The error of a source that holds no picture or a damaged one is answered with these.
const int32 kErrNoPictureInFile = -2155;
const int32 kErrInvalidPictureFileHandle = -2156;
const int32 kErrInvalidPictureHandle = -2157;
const int32 kErrBadDisplayContext = -2158;

// The bytes of a bitmap row of 8 bit data, a color table entry and the like are read with these
// helpers; the sources are big-endian.
uint16 readU16(const byte *p) {
	return READ_BE_UINT16(p);
}

uint32 readU32(const byte *p) {
	return READ_BE_UINT32(p);
}

} // End of anonymous namespace

int32 pictureErrorCode(Version version, PictureErrorKind kind) {
	const bool quickTime2 = version >= QuickTime::kVersion2_01;
	switch (kind) {
	case kPictureNoPictureInFile:
		return quickTime2 ? kErrNoPictureInFile : -2061;
	case kPictureInvalidFileHandle:
		return quickTime2 ? kErrInvalidPictureFileHandle : -2062;
	case kPictureInvalidPictureHandle:
		return quickTime2 ? kErrInvalidPictureHandle : -2063;
	case kPictureBadDisplayContext:
		return quickTime2 ? kErrBadDisplayContext : -2064;
	default:
		return quickTime2 ? (int32)kInsufficientMemory : (int32)kQT1InsufficientMemory;
	}
}

PictureNode::PictureNode()
	: readOffset(0), sourceSize(0), backgroundColor(0), headerHRes(0), headerVRes(0), headerVersionOpcode(0), headerVersion(0), headerReserved(0),
	sourceKind(0), descriptionSize(0), codec(0), reserved1(0), reserved2(0), descriptionVersion(0), descriptionRevision(0), vendor(0),
	temporalQuality(0), spatialQuality(0), width(0), height(0), hRes(0), vRes(0), dataSize(0), depth(0), clutId(0), hasColorTable(false),
	colorTableLastIndex(0), hasMovieColorTable(false) {
	headerRect[0] = headerRect[1] = headerRect[2] = headerRect[3] = 0;
}

PictureSource::PictureSource(Version version, const FixMath &math, const byte *data, uint32 size)
	: _version(version), _math(math), _data(data), _size(size), _error(0), _lastByte(0) {
}

bool PictureSource::isAtEnd(const PictureNode &c) const {
	return (int32)(c.sourceSize - c.readOffset) <= 0;
}

// What lies past the end of the source reads as zeros.
uint32 PictureSource::readAt(uint32 offset, byte *buffer, uint32 size) const {
	for (uint32 i = 0; i < size; i++)
		buffer[i] = offset + i < _size ? _data[offset + i] : 0;

	return size;
}

// The offset moves on whether or not the byte could be read.
uint8 PictureSource::readByte(PictureNode &c) {
	if (c.readOffset < _size)
		_lastByte = _data[c.readOffset];

	c.readOffset += 1;
	return _lastByte;
}

uint32 PictureSource::readBytes(PictureNode &c, byte *buffer, uint32 size) {
	const uint32 count = readAt(c.readOffset, buffer, size);
	c.readOffset += count;
	return count;
}

uint16 PictureSource::readBE16(PictureNode &c) {
	byte bytes[2];
	readAt(c.readOffset, bytes, 2);
	c.readOffset += 2;
	return readU16(bytes);
}

uint32 PictureSource::readBE32(PictureNode &c) {
	byte bytes[4];
	readAt(c.readOffset, bytes, 4);
	c.readOffset += 4;
	return readU32(bytes);
}

// A rectangle is stored as top, left, bottom and right. 1.1 and 2.01 keep each coordinate as a
// signed 16 bit number, 2.12 keeps it as an unsigned one in 32 bits.
void PictureSource::readRect(PictureNode &c, PictureRect &rect) {
	const uint16 top = readBE16(c);
	const uint16 left = readBE16(c);
	const uint16 bottom = readBE16(c);
	const uint16 right = readBE16(c);

	if (_version >= QuickTime::kVersion2_12) {
		rect.top = top;
		rect.left = left;
		rect.bottom = bottom;
		rect.right = right;
	} else {
		rect.top = (int16)top;
		rect.left = (int16)left;
		rect.bottom = (int16)bottom;
		rect.right = (int16)right;
	}
}

// The version of the picture: a one byte opcode 0x11 with a version 1, or the two byte opcode
// 0x0011 with 0x02FF.
int32 PictureSource::readVersion(PictureNode &c) {
	if (readByte(c) == 0x11) {
		c.bitmap.version = kPictureFormatV1;
		if (c.readOffset & 1)
			advance(c, 1);

		return 0;
	}

	if (readByte(c) == 0x11) {
		if (readBE16(c) == 767) {
			c.bitmap.version = kPictureFormatV2;
			c.headerVersionOpcode = 0;
			return 0;
		}

		return kInvalidDataRef;
	}

	return pictureErrorCode(_version, kPictureInvalidFileHandle);
}

int32 PictureSource::initFile(PictureNode &c) {
	c.readOffset = 0;
	c.sourceSize = _size;
	c.sourceKind = 1;

	if (readBE16(c) == 0xFFD8) {
		c.bitmap.version = kPictureFormatJpeg;
		return 0;
	}

	c.readOffset = 0x200;
	advance(c, 2);
	readRect(c, c.pictureFrame);
	return readVersion(c);
}

int32 PictureSource::initMemory(PictureNode &c) {
	c.readOffset = 0;
	c.sourceSize = _size;
	c.sourceKind = 1;
	advance(c, 2);
	readRect(c, c.pictureFrame);
	return readVersion(c);
}

bool PictureSource::isBitmapOpcode(uint16 opcode) const {
	switch (opcode) {
	case 0x90:
	case 0x91:
	case 0x98:
	case 0x99:
	case 0x9A:
	case 0x9B:
		return true;
	default:
		return false;
	}
}

// A color component of 16 bits becomes 8 bits: the high byte, one more when the component is above
// half and is not full.
uint8 PictureSource::adjustLengthByte(uint16 opcode) const {
	const uint8 low = (uint8)opcode;
	const uint8 high = (uint8)(opcode >> 8);
	if (low != 0xFF && high >= 0x80)
		return (uint8)(low + 1);

	return low;
}

void PictureSource::skipShape(PictureNode &c, uint16 opcode) {
	if (opcode >= 0x60 && opcode <= 0x67)
		advance(c, 12);
	else
		advance(c, 4);
}

void PictureSource::skipSameShape(PictureNode &c, uint16 opcode) {
	if (opcode >= 0x50 && opcode <= 0x57)
		advance(c, 8);
}

void PictureSource::skipPolyOrRegion(PictureNode &c, uint16 opcode) {
	if ((opcode >= 0x70 && opcode <= 0x77) || (opcode >= 0x80 && opcode <= 0x87))
		skipLengthPrefixed(c);
}

// 2.01 and 2.12 do not skip the two rectangle opcodes that they draw (PaintRect and FillRect).
void PictureSource::skipRect(PictureNode &c, uint16 opcode) {
	if (_version >= QuickTime::kVersion2_01 && (opcode == 0x31 || opcode == 0x34))
		return;

	if ((opcode >= 0x30 && opcode <= 0x37) || (opcode >= 0x40 && opcode <= 0x47))
		advance(c, 8);
}

// A length of 0 or 1 moves back in 2.12 (the difference is a signed number) and forward by 0xFFFE
// or 0xFFFF in 1.1 and 2.01 (the difference is a 16 bit number).
void PictureSource::skipLengthPrefixed(PictureNode &c) {
	const uint16 length = readBE16(c);
	if (_version >= QuickTime::kVersion2_12)
		advance(c, (int32)length - 2);
	else
		advance(c, (uint16)(length - 2));
}

// The header opcode 0x0C00 of a picture of version 2 holds the version of the header, the
// resolution and the source rectangle. The others of this range (0x0100 to 0x7FFF) hold as many
// words as their high byte says.
void PictureSource::parseHeaderOpcode(PictureNode &c, uint16 opcode) {
	if (opcode != 0x0C00) {
		advance(c, (int32)(opcode >> 8) * 2);
		return;
	}

	c.headerVersionOpcode = readBE16(c);
	c.headerVersion = readBE16(c);
	c.headerHRes = (int32)readBE32(c);
	c.headerVRes = (int32)readBE32(c);

	PictureRect rect;
	readRect(c, rect);
	c.headerRect[0] = (int16)rect.left;
	c.headerRect[1] = (int16)rect.top;
	c.headerRect[2] = (int16)rect.right;
	c.headerRect[3] = (int16)rect.bottom;
	c.headerReserved = readBE32(c);
}

// The opcodes that carry no image are read over; the 0x28 to 0x2B ones hold text.
void PictureSource::skipPayload(PictureNode &c, uint16 opcode) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;

	if (opcode >= 0xA2 && opcode <= 0xAF) {
		advance(c, readBE16(c));
		return;
	}

	if (opcode >= 0xB0 && opcode <= 0xCF)
		return;

	if (opcode >= 0x8000 && opcode <= 0x80FF)
		return;

	if ((opcode >= 0xD0 && opcode <= 0xFE) || opcode >= 0x8100) {
		advance(c, (int32)readBE32(c));
		return;
	}

	switch (opcode) {
	case 0x01:
		skipLengthPrefixed(c);
		return;
	case 0x02:
	case 0x09:
	case 0x0A:
	case 0x10:
	case 0x20:
		advance(c, 8);
		return;
	case 0x03:
	case 0x0D:
	case 0x15:
	case 0x16:
	case 0x23:
	case 0xA0:
		advance(c, 2);
		return;
	case 0x04:
		advance(c, 1);
		return;
	case 0x06:
	case 0x07:
	case 0x0B:
	case 0x0E:
	case 0x0F:
	case 0x21:
		advance(c, 4);
		return;
	case 0x0C:
		if (quickTime2) {
			c.bitmap.originDeltaH = (int16)readBE16(c);
			c.bitmap.originDeltaV = (int16)readBE16(c);
		} else {
			advance(c, 4);
		}

		return;
	case 0x12:
	case 0x13:
	case 0x14: {
		const uint16 patternType = readBE16(c);
		advance(c, 8);
		if (patternType == 2)
			advance(c, 6);

		return;
	}
	case 0x1A:
	case 0x1D:
	case 0x1F:
	case 0x22:
		advance(c, 6);
		return;
	case 0x1B:
		if (quickTime2) {
			c.backgroundColor = adjustLengthByte(readBE16(c));
			c.backgroundColor += (uint32)adjustLengthByte(readBE16(c)) << 8;
			c.backgroundColor += (uint32)adjustLengthByte(readBE16(c)) << 16;
		} else {
			advance(c, 6);
		}

		return;
	case 0x24:
	case 0x25:
	case 0x26:
	case 0x27:
	case 0x2C:
	case 0x2D:
	case 0x2E:
	case 0x2F:
	case 0x9C:
	case 0x9D:
	case 0x9E:
	case 0x9F:
		advance(c, readBE16(c));
		return;
	case 0x28:
		advance(c, 2);
		advance(c, 1);
		advance(c, 1);
		advance(c, readByte(c));
		return;
	case 0x2B:
		advance(c, 1);
		advance(c, 1);
		advance(c, readByte(c));
		return;
	case 0x29:
	case 0x2A:
		advance(c, 1);
		advance(c, readByte(c));
		return;
	case 0xA1:
		advance(c, 2);
		advance(c, readBE16(c));
		return;
	default:
		return;
	}
}

// Return the next opcode that holds an image, or 0 at the end of the picture. A picture of version
// 2 has its opcodes on even offsets.
uint16 PictureSource::readNextOpcode(PictureNode &c) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;
	uint16 opcode = 0;

	if (_error)
		return 0;

	while (!isAtEnd(c) && opcode != 0xFF) {
		if (c.bitmap.version == kPictureFormatV2) {
			if (c.readOffset & 1)
				advance(c, 1);

			opcode = readBE16(c);
		} else {
			opcode = readByte(c);
		}

		if (quickTime2 && (opcode == 0x34 || opcode == 0x31))
			return opcode;

		if (opcode >= 0x30 && opcode <= 0x4F)
			skipRect(c, opcode);
		else if (opcode >= 0x50 && opcode <= 0x5F)
			skipSameShape(c, opcode);
		else if (opcode >= 0x60 && opcode <= 0x6F)
			skipShape(c, opcode);
		else if (opcode >= 0x70 && opcode <= 0x8F)
			skipPolyOrRegion(c, opcode);
		else if (opcode >= 0x100 && opcode <= 0x7FFF)
			parseHeaderOpcode(c, opcode);
		else if (isBitmapOpcode(opcode) || opcode == 0x8200 || opcode == 0x8201)
			return opcode;
		else
			skipPayload(c, opcode);

		if (_error)
			return 0;
	}

	return 0;
}

// Skip the segments of a JPEG file up to the one with the JFIF header (0xFFE0) or the frame
// (0xFFC0).
int16 PictureSource::findJpegMarker(PictureNode &c) {
	if (_error)
		return 0;

	while (!isAtEnd(c)) {
		const uint16 marker = readBE16(c);
		if (marker == 0xFFE0 || marker == 0xFFC0)
			return (int16)marker;

		const uint16 length = readBE16(c);
		advance(c, (uint16)(length - 2));
		if (_error)
			return 0;
	}

	return 0;
}

// The rest of a segment is computed in 16 bits: the JFIF segment less 12 or 8, the frame segment
// less 4 (2.12 takes that last difference as a signed number).
int32 PictureSource::parseJpegHeader(PictureNode &c) {
	bool foundFrame = false;
	const uint32 startOffset = c.readOffset;

	while (!_error) {
		if (isAtEnd(c) || foundFrame)
			break;

		const int16 marker = findJpegMarker(c);
		if (marker == (int16)0xFFE0) {
			uint16 rest = (uint16)(readBE16(c) - 2);
			advance(c, 7);
			if (readByte(c) == 1) {
				rest = (uint16)(rest - 12);
				c.hRes = (int32)((uint32)readBE16(c) << 16);
				c.vRes = (int32)((uint32)readBE16(c) << 16);
			} else {
				c.hRes = -1;
				c.vRes = -1;
				rest = (uint16)(rest - 8);
			}

			advance(c, rest);
			c.headerVersionOpcode = 0x200;
		}

		if (marker == (int16)0xFFC0) {
			const uint16 rest = (uint16)(readBE16(c) - 2);
			advance(c, 1);
			const uint16 height = readBE16(c);
			const uint16 width = readBE16(c);
			c.pictureFrame = PictureRect(0, 0, width, height);
			c.sourceRect = c.pictureFrame;
			c.bitmap.bounds = c.sourceRect;
			c.width = width;
			c.height = height;
			readByte(c);
			c.depth = 24;

			if (_version >= QuickTime::kVersion2_12)
				advance(c, (int32)rest - 4);
			else
				advance(c, (uint16)(rest - 4));

			foundFrame = true;
		}

		if (_error)
			break;
	}

	c.readOffset = startOffset;
	c.descriptionSize = kDescriptionBytesNoTable;
	c.codec = kCodecJpeg;
	c.descriptionVersion = 0xFFD8;
	c.dataSize = c.sourceSize - 2;
	c.compressorName.clear();

	if (foundFrame)
		return _error;

	return pictureErrorCode(_version, kPictureNoPictureInFile);
}

int32 PictureSource::buildJpegNode(const PictureNode &context, PictureNode &node) {
	node = context;
	const int32 parseError = parseJpegHeader(node);
	if (parseError != 0) {
		_error = parseError;
		return parseError;
	}

	if (node.dataSize > kMaxImageBytes) {
		_error = pictureErrorCode(_version, kPictureOutOfMemory);
		return _error;
	}

	node.data.resize(node.dataSize + 3);
	readAt(2, node.data.data(), node.dataSize);
	node.readOffset += node.dataSize;
	node.sourceKind = 1;
	_error = 0;
	return 0;
}

// A color table follows the pixel map of an indexed bitmap. 2.01 and 2.12 keep the entries only of
// a table that has a seed: a seed of 0 marks the color table of a device, whose entries are
// skipped.
void PictureSource::readColorTable(PictureNode &c) {
	const uint32 seed = readBE32(c);
	const uint16 flags = readBE16(c);
	const uint16 lastIndex = readBE16(c);
	const uint32 count = (uint32)lastIndex + 1;
	bool keepEntries = true;
	uint32 entriesBytes = count * 8;

	c.clutId = 0;
	c.colorTable.seed = seed;
	c.colorTable.flags = flags;
	c.colorTableLastIndex = lastIndex;
	c.colorTable.entries.clear();
	c.hasColorTable = false;

	if (_version >= QuickTime::kVersion2_01) {
		entriesBytes = _version >= QuickTime::kVersion2_12 ? 8u * lastIndex + 8u : (uint32)(uint16)(8 * (lastIndex + 1));
		if (seed == 0) {
			advance(c, (int32)entriesBytes);
			keepEntries = false;
		}
	}

	if (!keepEntries)
		return;

	const uint32 wanted = MIN<uint32>(entriesBytes, count * 8);
	Common::Array<byte> bytes;
	bytes.resize(count * 8);
	readBytes(c, bytes.data(), wanted);
	c.colorTable.entries.resize(count);
	for (uint32 i = 0; i < count; i++) {
		const byte *entry = bytes.data() + 8 * i;
		c.colorTable.entries[i].value = readU16(entry);
		c.colorTable.entries[i].red = readU16(entry + 2);
		c.colorTable.entries[i].green = readU16(entry + 4);
		c.colorTable.entries[i].blue = readU16(entry + 6);
	}

	c.hasColorTable = true;
}

void PictureSource::normalizeBitmap(PictureBitmap &bitmap) const {
	bitmap.rowBytes &= 0x3FFF;
	if (bitmap.rowBytes < 8)
		bitmap.packType = 1;
	else if (bitmap.pixelSize < 16)
		bitmap.packType = 0;
}

// 2.01 and 2.12 move the bounds by the origin of the picture as they read them.
void PictureSource::readBitmap(PictureNode &c) {
	PictureBitmap &bitmap = c.bitmap;
	readRect(c, bitmap.bounds);
	if (_version >= QuickTime::kVersion2_01) {
		bitmap.bounds.left -= bitmap.originDeltaH;
		bitmap.bounds.right -= bitmap.originDeltaH;
		bitmap.bounds.top -= bitmap.originDeltaV;
		bitmap.bounds.bottom -= bitmap.originDeltaV;
	}

	advance(c, 2);
	bitmap.packType = readBE16(c);
	bitmap.packSize = readBE32(c);
	bitmap.hRes = (int32)readBE32(c);
	bitmap.vRes = (int32)readBE32(c);
	bitmap.pixelType = readBE16(c);
	bitmap.pixelSize = readBE16(c);
	bitmap.componentCount = readBE16(c);
	bitmap.componentSize = readBE16(c);
	bitmap.planeBytes = readBE32(c);
	advance(c, 4);
	bitmap.reserved = readBE32(c);
}

// The pixels of a row take a multiple of 4 bytes, but those of 24 bits.
uint16 PictureSource::paddedRowBytes(const PictureNode &c) const {
	uint16 rowBytes = c.bitmap.rowBytes;
	if (c.bitmap.pixelSize != 24)
		rowBytes = (uint16)(rowBytes + (rowBytes & 3));

	return rowBytes;
}

// 2.01 and 2.12 give a pixel map of 2 to 8 bits without a color table seed (the color table of the
// device) the depth plus 32, which names the grey levels; 1.1 stores the pixel size.
void PictureSource::buildDescription(PictureNode &c) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;
	uint32 size = 8u * c.colorTableLastIndex + 102u;
	if (_version < QuickTime::kVersion2_12)
		size = (uint16)size;

	c.descriptionSize = size;
	c.codec = kCodecRaw;
	c.descriptionVersion = c.bitmap.version;
	c.width = (uint16)(c.bitmap.bounds.right - c.bitmap.bounds.left);
	c.height = (uint16)(c.bitmap.bounds.bottom - c.bitmap.bounds.top);
	c.hRes = c.bitmap.hRes;
	c.vRes = c.bitmap.vRes;

	uint16 depth = c.bitmap.pixelSize;
	if (quickTime2 && c.colorTable.seed == 0 && depth <= 8 && depth > 1)
		depth = (uint16)(depth + 32);

	c.depth = depth;
	c.dataSize = (uint32)paddedRowBytes(c) * c.height;
	c.compressorName.clear();
}

void PictureSource::buildSolidRect(PictureNode &c) {
	readRect(c, c.sourceRect);
	c.bitmap.bounds = c.sourceRect;
	c.backgroundRect = c.sourceRect;
	c.bitmap.hRes = 0x480000;
	c.bitmap.vRes = 0x480000;
	c.bitmap.rowBytes = 0;
	c.bitmap.version = 0;
	c.sourceSize = 0;
	c.bitmap.pixelSize = 24;
	buildDescription(c);
}

// The opcodes of a bitmap: BitsRect and BitsRgn (0x90 and 0x91), PackBitsRect and PackBitsRgn (0x98
// and 0x99) and DirectBitsRect and DirectBitsRgn (0x9A and 0x9B). 1.1 takes the source rectangle of
// a pixel map as the bounds of the image; 2.01 and 2.12 skip it and move the left and top of the
// rectangles by the origin of the picture.
void PictureSource::parseBitmapOpcode(PictureNode &c, uint16 opcode) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;
	PictureBitmap &bitmap = c.bitmap;

	if (opcode == 0x9A || opcode == 0x9B)
		advance(c, 4);

	bitmap.rowBytes = readBE16(c);
	if (bitmap.rowBytes & 0x8000) {
		readBitmap(c);
		if (opcode != 0x9A && opcode != 0x9B)
			readColorTable(c);

		normalizeBitmap(bitmap);
		if (quickTime2) {
			advance(c, 8);
			readRect(c, c.sourceRect);
			c.sourceRect.left -= bitmap.originDeltaH;
			c.sourceRect.top -= bitmap.originDeltaV;
			advance(c, 2);
		} else {
			readRect(c, bitmap.bounds);
			readRect(c, c.sourceRect);
			advance(c, 2);
		}
	} else {
		bitmap.version = kPictureFormatV1;
		readRect(c, bitmap.bounds);
		if (quickTime2) {
			bitmap.bounds.left -= bitmap.originDeltaH;
			bitmap.bounds.top -= bitmap.originDeltaV;
		}

		advance(c, 8);
		readRect(c, c.sourceRect);
		if (quickTime2) {
			c.sourceRect.left -= bitmap.originDeltaH;
			c.sourceRect.top -= bitmap.originDeltaV;
		}

		advance(c, 2);
		bitmap.hRes = 0x480000;
		bitmap.vRes = 0x480000;
		bitmap.componentSize = 1;
		bitmap.componentCount = 1;
		bitmap.pixelSize = 1;

		if (opcode == 0x99 || opcode == 0x98)
			bitmap.packType = 0;
	}

	if (opcode == 0x91 || opcode == 0x99 || opcode == 0x9B)
		skipLengthPrefixed(c);

	buildDescription(c);
}

namespace {

// Unpack a row of PackBits: a run of bytes is a count of 0 to 127 followed by that many bytes plus
// one; a repeated byte is a count of -1 to -127, which repeats the next byte that many times plus
// one. 0x80 does nothing. The row is cut at the end of the destination.
void unpackBits8(const byte *source, uint32 sourceBytes, byte *destination, uint32 destinationBytes, uint16 count) {
	uint32 in = 0;
	uint32 out = 0;
	uint16 consumed = 0;

	if (count == 0)
		return;

	do {
		const uint8 control = in < sourceBytes ? source[in] : 0;
		in++;
		consumed++;
		if ((control & 0x80) == 0) {
			const uint16 run = (uint16)(control + 1);
			consumed = (uint16)(consumed + run);
			for (uint16 i = 0; i < run; i++, in++, out++) {
				if (out < destinationBytes)
					destination[out] = in < sourceBytes ? source[in] : 0;
			}
		} else if (control != 0x80) {
			const uint8 value = in < sourceBytes ? source[in] : 0;
			in++;
			consumed++;
			const uint8 run = (uint8)(1 - control);
			for (uint8 i = 0; i < run; i++, out++) {
				if (out < destinationBytes)
					destination[out] = value;
			}
		}
	} while (count > consumed);
}

// The same with words (the 16 bit pixels of pack type 3).
void unpackBits16(const byte *source, uint32 sourceBytes, byte *destination, uint32 destinationBytes, uint16 count) {
	uint32 in = 0;
	uint32 out = 0;
	uint16 consumed = 0;

	if (count == 0)
		return;

	do {
		const uint8 control = in < sourceBytes ? source[in] : 0;
		in++;
		consumed++;
		if ((control & 0x80) == 0) {
			const uint16 words = (uint16)(control + 1);
			consumed = (uint16)(consumed + 2 * words);
			for (uint32 i = 0; i < 2u * words; i++, in++, out++) {
				if (out < destinationBytes)
					destination[out] = in < sourceBytes ? source[in] : 0;
			}
		} else if (control != 0x80) {
			const uint8 first = in < sourceBytes ? source[in] : 0;
			const uint8 second = in + 1 < sourceBytes ? source[in + 1] : 0;
			in += 2;
			consumed = (uint16)(consumed + 2);
			const uint8 words = (uint8)(1 - control);
			for (uint8 i = 0; i < words; i++) {
				if (out < destinationBytes)
					destination[out] = first;

				if (out + 1 < destinationBytes)
					destination[out + 1] = second;

				out += 2;
			}
		}
	} while (count > consumed);
}

// Pack type 4 stores the components of a row as planes: red, green and blue (the first plane is
// alpha for four components). The row is made of the pixels alpha, red, green and blue.
void interleavePlanes(const byte *source, uint32 sourceBytes, byte *destination, uint32 destinationBytes, uint16 rowBytes, int16 alphaMode) {
	if (rowBytes == 0)
		return;

	uint32 plane = 0;
	uint16 pixels;
	if (alphaMode == 1) {
		pixels = (uint16)(rowBytes >> 2);
		const uint32 padding = (uint32)rowBytes - pixels;
		for (uint16 i = 0; i < pixels; i++) {
			if (4u * i < destinationBytes)
				destination[4u * i] = padding + i < sourceBytes ? source[padding + i] : 0;
		}
	} else if (alphaMode == -1) {
		pixels = (uint16)(rowBytes >> 2);
		plane = pixels;
		for (uint16 i = 0; i < pixels; i++) {
			if (4u * i < destinationBytes)
				destination[4u * i] = i < sourceBytes ? source[i] : 0;
		}
	} else {
		pixels = (uint16)(rowBytes / 3);
	}

	for (uint16 component = 1; component <= 3; component++) {
		for (uint16 i = 0; i < pixels; i++, plane++) {
			if (component + 4u * i < destinationBytes)
				destination[component + 4u * i] = plane < sourceBytes ? source[plane] : 0;
		}
	}
}

} // End of anonymous namespace

// Read the rows of a bitmap. 1.1 decides the form of the count of a packed row by the padded row
// size, 2.01 and 2.12 by the row bytes of the pixel map (a count of 16 bits above 250).
bool PictureSource::decodeRows(PictureNode &c, uint16 rowCount) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;
	PictureBitmap &bitmap = c.bitmap;
	byte *imageData = c.data.data();
	const uint32 imageBytes = c.data.size();
	const uint16 rowSize = paddedRowBytes(c);
	const int16 alphaMode = bitmap.componentCount == 4 ? -1 : 1;

	if (quickTime2) {
		if (bitmap.packType == 0 || bitmap.packType == 2) {
			if (bitmap.packType == 2)
				c.depth = 24;

			if (rowSize < 8)
				bitmap.packType = 1;
		}
	} else if (bitmap.packType == 1 || bitmap.packType == 2) {
		if (bitmap.packType == 2)
			c.depth = 24;

		const uint32 wanted = MIN<uint32>((uint32)bitmap.rowBytes * rowCount, imageBytes);
		const uint32 skipped = (uint32)bitmap.rowBytes * rowCount;
		readBytes(c, imageData, wanted);
		advance(c, (int32)(skipped - wanted));
		return true;
	}

	uint16 margin = (uint16)(rowSize >> 4);
	if (margin <= 2)
		margin = 2;

	const uint32 bufferSize = (uint32)rowSize + margin;
	Common::Array<byte> rowBuffer;
	Common::Array<byte> planeBuffer;
	rowBuffer.resize(bufferSize);
	if (bitmap.packType == 4)
		planeBuffer.resize(bufferSize);

	for (uint16 row = 0; row < rowCount; row++) {
		const uint32 rowOffset = (uint32)row * rowSize;
		const uint16 packType = bitmap.packType;
		if (quickTime2) {
			if (packType == 1) {
				const uint32 want = MIN<uint32>(bitmap.rowBytes, bufferSize);
				readBytes(c, rowBuffer.data(), want);
				advance(c, (int32)(bitmap.rowBytes - want));
				for (uint32 i = 0; i < want; i++) {
					if (rowOffset + i < imageBytes)
						imageData[rowOffset + i] = rowBuffer[i];
				}

				continue;
			}

			if (packType != 0 && packType != 3 && packType != 4)
				continue;
		}

		uint16 count;
		const bool wideCount = quickTime2 ? bitmap.rowBytes > 0xFA : rowSize > 0xFA;
		if (wideCount)
			count = readBE16(c);
		else
			count = readByte(c);

		if (bufferSize < count)
			break;

		readBytes(c, rowBuffer.data(), count);
		if (rowOffset > imageBytes)
			continue;

		byte *destination = imageData + rowOffset;
		const uint32 destinationBytes = imageBytes - rowOffset;
		if (packType == 0) {
			unpackBits8(rowBuffer.data(), bufferSize, destination, destinationBytes, count);
		} else if (packType == 3) {
			unpackBits16(rowBuffer.data(), bufferSize, destination, destinationBytes, count);
		} else if (packType == 4) {
			for (uint32 i = 0; i < bufferSize; i++)
				planeBuffer[i] = 0;

			unpackBits8(rowBuffer.data(), bufferSize, planeBuffer.data(), bufferSize, count);
			interleavePlanes(planeBuffer.data(), bufferSize, destination, destinationBytes, bitmap.rowBytes, alphaMode);
		}
	}

	if (bitmap.version == kPictureFormatV2 && (c.readOffset & 1))
		advance(c, 1);

	return true;
}

bool PictureSource::buildBitmapNode(PictureNode &c, uint16 opcode) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;
	parseBitmapOpcode(c, opcode);

	const uint16 rowSize = paddedRowBytes(c);
	const int32 rows = c.bitmap.bounds.bottom - c.bitmap.bounds.top;
	const int64 rowsBytes = (int64)rows * rowSize;
	if (rowsBytes < 0 || rowsBytes > kMaxImageBytes) {
		_error = pictureErrorCode(_version, kPictureOutOfMemory);
		return false;
	}

	c.data.clear();
	c.data.resize((uint32)rowsBytes + (quickTime2 ? kBitmapSlack2 : kBitmapSlack1));
	decodeRows(c, c.height);
	c.sourceKind = 1;
	return true;
}

// The corners of the rectangle are the first two rows of a matrix and go through the matrix; 2.12
// cuts the result to 16 bits without a sign, 1.1 and 2.01 to a signed one.
void transformPictureRect(Version version, const FixMath &math, PictureRect &rect, const QuickTime::Matrix &transform) {
	QuickTime::Matrix corners;
	QuickTime::Matrix result;

	corners.m[0][0] = (int32)((uint32)(uint16)rect.left << 16);
	corners.m[0][1] = (int32)((uint32)(uint16)rect.top << 16);
	corners.m[0][2] = 0x40000000;
	corners.m[1][0] = (int32)((uint32)(uint16)rect.right << 16);
	corners.m[1][1] = (int32)((uint32)(uint16)rect.bottom << 16);
	corners.m[1][2] = 0x40000000;
	corners.m[2][0] = 0;
	corners.m[2][1] = 0;
	corners.m[2][2] = 0x40000000;

	concatMatrix(result, corners, transform, math);

	const uint32 left = ((uint32)result.m[0][0] + 0x8000) >> 16;
	const uint32 top = ((uint32)result.m[0][1] + 0x8000) >> 16;
	const uint32 right = ((uint32)result.m[1][0] + 0x8000) >> 16;
	const uint32 bottom = ((uint32)result.m[1][1] + 0x8000) >> 16;
	if (version >= QuickTime::kVersion2_12) {
		rect.left = (uint16)left;
		rect.top = (uint16)top;
		rect.right = (uint16)right;
		rect.bottom = (uint16)bottom;
	} else {
		rect.left = (int16)left;
		rect.top = (int16)top;
		rect.right = (int16)right;
		rect.bottom = (int16)bottom;
	}
}

// The opcode of a compressed image of QuickTime: a matrix, a matte and a mask, and the
// ImageDescription that the data follows. 0x8201 holds uncompressed data and is not made into a
// node.
void PictureSource::parseQuickTimeHeader(PictureNode &c, uint16 opcode) {
	advance(c, 6);
	int32 matrix[9];
	for (int i = 0; i < 9; i++)
		matrix[i] = (int32)readBE32(c);

	const int32 matteSize = (int32)readBE32(c);
	advance(c, 8);
	int32 maskSize = 0;

	if (opcode == 0x8200) {
		advance(c, 2);
		readRect(c, c.sourceRect);
		QuickTime::Matrix transform;
		for (int i = 0; i < 9; i++)
			transform.m[i / 3][i % 3] = matrix[i];

		transformPictureRect(_version, _math, c.sourceRect, transform);
		advance(c, 4);
		maskSize = (int32)readBE32(c);
	}

	if (matteSize > 0) {
		const uint32 matteDescriptionSize = readBE32(c);
		advance(c, (int32)(matteDescriptionSize + (uint32)matteSize - 4));
	}

	if (opcode != 0x8200)
		return;

	if (maskSize > 0)
		advance(c, maskSize);

	const uint32 descriptionSize = readBE32(c);
	Common::Array<byte> bytes;
	const uint32 rest = descriptionSize >= 4 ? descriptionSize - 4 : 0;
	if (rest > kMaxImageBytes) {
		_error = pictureErrorCode(_version, kPictureOutOfMemory);
		return;
	}

	bytes.resize(MAX<uint32>(rest, kDescriptionFixed - 4));
	readBytes(c, bytes.data(), rest);

	// The description without its first field, which the size above stands for.
	const byte *d = bytes.data();
	c.descriptionSize = descriptionSize;
	c.codec = readU32(d);
	c.reserved1 = readU32(d + 4);
	c.reserved2 = readU16(d + 8);
	c.descriptionVersion = readU16(d + 12);
	c.descriptionRevision = readU16(d + 14);
	c.vendor = readU32(d + 16);
	c.temporalQuality = readU32(d + 20);
	c.spatialQuality = readU32(d + 24);
	c.width = readU16(d + 28);
	c.height = readU16(d + 30);
	c.hRes = (int32)readU32(d + 32);
	c.vRes = (int32)readU32(d + 36);
	c.dataSize = readU32(d + 40);

	const uint32 nameLength = MIN<uint32>(d[46], 31);
	c.compressorName.clear();
	for (uint32 i = 0; i < nameLength; i++)
		c.compressorName += (char)d[47 + i];

	c.depth = readU16(d + 78);
	c.clutId = (int16)readU16(d + 80);

	// The color table that follows the fixed part.
	c.hasColorTable = false;
	c.colorTable.entries.clear();
	if (rest >= kDescriptionFixed - 4 + 8) {
		const byte *table = d + (kDescriptionFixed - 4);
		c.colorTable.seed = readU32(table);
		c.colorTable.flags = readU16(table + 4);
		c.colorTableLastIndex = readU16(table + 6);

		const uint32 available = (rest - (kDescriptionFixed - 4) - 8) / 8;
		const uint32 count = MIN<uint32>((uint32)c.colorTableLastIndex + 1, available);
		if (count != 0) {
			c.colorTable.entries.resize(count);
			for (uint32 i = 0; i < count; i++) {
				const byte *entry = table + 8 + 8 * i;
				c.colorTable.entries[i].value = readU16(entry);
				c.colorTable.entries[i].red = readU16(entry + 2);
				c.colorTable.entries[i].green = readU16(entry + 4);
				c.colorTable.entries[i].blue = readU16(entry + 6);
			}

			c.hasColorTable = true;
		}
	}
}

// Read the data of a node of QuickTime: dataSize bytes after the description.
bool PictureSource::buildQuickTimeNode(PictureNode &c) {
	parseQuickTimeHeader(c, 0x8200);
	if (_error != 0)
		return false;

	if (c.dataSize > kMaxImageBytes) {
		_error = pictureErrorCode(_version, kPictureOutOfMemory);
		return false;
	}

	c.data.clear();
	c.data.resize(c.dataSize);
	const uint32 count = readAt(c.readOffset, c.data.data(), c.dataSize);
	advance(c, (int32)count);
	c.sourceKind = 1;
	return true;
}

// Find the first image of the picture and read what its opcode says about it, without the rows. The
// state of the reading stays in the context, which is what the nodes that follow are started from.
bool PictureSource::parseFirst(PictureNode &c) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;

	if (c.bitmap.version == kPictureFormatJpeg) {
		parseJpegHeader(c);
		return true;
	}

	bool found = false;
	if (_error)
		return false;

	for (;;) {
		if (found || isAtEnd(c))
			return found;

		const uint16 opcode = readNextOpcode(c);
		if (isBitmapOpcode(opcode)) {
			parseBitmapOpcode(c, opcode);
			found = true;
		} else if (quickTime2 && (opcode == 0x34 || opcode == 0x31)) {
			buildSolidRect(c);
			found = true;
		} else if (opcode == 0x8200) {
			parseQuickTimeHeader(c, 0x8200);
			found = true;
		}

		if (_error)
			return found;
	}
}

// Every node is started from the state of the first one with the offset where the picture goes on.
// A bitmap after a QuickTime image or a solid rectangle ends the list.
int32 PictureSource::buildNodes(const PictureNode &context, Common::Array<PictureNode> &nodes) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;
	const int32 outOfMemory = pictureErrorCode(_version, kPictureOutOfMemory);
	PictureNode working = context;
	PictureNode head;
	bool first = true;
	bool sawQuickTimeNode = false;
	bool stopped = false;

	nodes.clear();
	while (!_error) {
		if (isAtEnd(working) || stopped)
			break;

		const uint16 opcode = readNextOpcode(working);
		if (opcode == 0)
			continue;

		bool built = false;
		if (isBitmapOpcode(opcode)) {
			if (sawQuickTimeNode) {
				stopped = true;
				continue;
			}

			built = buildBitmapNode(working, opcode);
		} else if (quickTime2 && (opcode == 0x34 || opcode == 0x31)) {
			buildSolidRect(working);
			sawQuickTimeNode = true;
			built = true;
		} else if (opcode == 0x8200) {
			built = buildQuickTimeNode(working);
			sawQuickTimeNode = true;
		} else {
			// The opcode 0x8201 holds uncompressed QuickTime data: it is read over.
			continue;
		}

		if (!built) {
			if (!_error)
				_error = outOfMemory;

			break;
		}

		if (first) {
			head = working;
			head.data.clear();
			first = false;
		}

		nodes.push_back(working);
		const uint32 offset = working.readOffset;
		working = head;
		working.readOffset = offset;
	}

	if (_error) {
		nodes.clear();
		return _error;
	}

	if (first) {
		_error = pictureErrorCode(_version, kPictureNoPictureInFile);
		return _error;
	}

	return 0;
}

} // End of namespace QuickTimeLegacy
