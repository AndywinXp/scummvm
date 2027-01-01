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

#include "video/quicktime/modern/image_import.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// How far into a file the scan of the headers of a JPEG picture goes
const int32 kHeaderLimit = 0x19000;

// 72 dots per inch as a 16.16 number, and the factor of dots per centimetre
const Fixed kDefaultResolution = 4718592;
const Fixed kCentimetreResolution = 166461;

// The size of an image description, and of an extension that holds one 32 bit number
const uint32 kDescriptionSize = 86;
const uint32 kNumberExtensionSize = 12;

const OSType kCodecJpeg = MKTAG('j', 'p', 'e', 'g');
const OSType kVendorApple = MKTAG('a', 'p', 'p', 'l');
const OSType kExtensionProgressive = MKTAG('p', 'r', 'j', 'p');
const OSType kExtensionColorSpace = MKTAG('c', 's', 'p', 'c');
const OSType kColorSpaceCmyk = MKTAG('c', 'm', 'y', 'k');

// The size of an image description without a colour table
const uint32 kRecordFixedSize = 86;

uint16 readTable16(const byte *at, bool fileOrder) {
	return fileOrder ? READ_BE_UINT16(at) : READ_LE_UINT16(at);
}

void put16(Common::Array<byte> &bytes, uint32 value) {
	bytes.push_back((byte)(value >> 8));
	bytes.push_back((byte)value);
}

void put32(Common::Array<byte> &bytes, uint32 value) {
	put16(bytes, value >> 16);
	put16(bytes, value & 0xFFFF);
}

bool tableSelectorIsValid(int16 selector, int &errorCode) {
	const uint16 low = (uint16)selector & 0x0F;
	const uint16 high = (uint16)selector & 0xF0;
	bool valid = true;

	if (low > 3 && low != 0x0F) {
		errorCode = 33;
		valid = false;
	}

	if (high > 0x30 && high != 0xF0) {
		errorCode = 34;
		valid = false;
	}

	return valid;
}

/**
 * The headers of a JPEG file as the importer reads them: the size of the picture, the number of
 * its components, the progressive flag and the resolution of a JFIF header.
 */
class JpegHeaders {
public:
	JpegHeaders(const Common::Array<byte> &file, Version version) : _file(file), _version(version), _offset(0), width(0), height(0), depth(24),
			progressive(false), cmyk(false), horizontalResolution(kDefaultResolution), verticalResolution(kDefaultResolution) {}

	/** Read up to the start of the scan; false when the file is not one that the importer takes. */
	bool scan();

	uint16 width;
	uint16 height;
	uint16 depth;
	bool progressive;
	bool cmyk;
	Fixed horizontalResolution;
	Fixed verticalResolution;

private:
	const Common::Array<byte> &_file;
	Version _version;
	int32 _offset;

	// A byte that is not in the file reads as 0
	int8 readByte() {
		const int32 at = _offset++;
		return at >= 0 && (uint32)at < _file.size() ? (int8)_file[at] : 0;
	}

	int16 readWord() {
		const uint16 high = (byte)readByte();
		const uint16 low = (byte)readByte();
		return (int16)((high << 8) | low);
	}

	void skip(int32 count) { _offset += count; }

	bool findMarker(byte &marker);
	void readFrame(byte marker, int &errorCode, int16 *componentIds);
	bool readScan(int &errorCode, const int16 *componentIds);
	bool readApplicationSegment(byte marker);
	void readResolution(int units, int32 xDensity, int32 yDensity);
};

// Go to the next marker. The limit on how far the headers may go is tested where the release does
// it, which is not the same place in every release.
bool JpegHeaders::findMarker(byte &marker) {
	const int32 size = (int32)_file.size();

	if (_version >= kVersion5_02) {
		if (marker != 0xFF) {
			while (_offset < size) {
				marker = (byte)readByte();
				if (marker == 0xFF)
					break;

				if (_offset > kHeaderLimit)
					return false;
			}
		}

		while (marker == 0xFF && _offset < size) {
			marker = (byte)readByte();
			if (marker != 0xFF)
				break;

			if (_offset > kHeaderLimit)
				return false;
		}

		return true;
	}

	if (marker != 0xFF) {
		while (size > _offset) {
			if (_offset > kHeaderLimit)
				return false;

			marker = (byte)readByte();
			if (marker == 0xFF)
				break;
		}
	}

	while (marker == 0xFF && _offset < size) {
		marker = (byte)readByte();
		if (_offset > kHeaderLimit)
			return false;
	}

	return true;
}

void JpegHeaders::readFrame(byte marker, int &errorCode, int16 *componentIds) {
	progressive = marker == 0xC2;

	readWord();
	if (readByte() != 8)
		errorCode = 2;

	height = (uint16)readWord();
	width = (uint16)readWord();

	const int32 components = readByte();
	if (components != 1 && components != 3 && components != 4) {
		errorCode = 3;
		return;
	}

	depth = components == 1 ? 40 : 24;
	if (components == 4)
		cmyk = true;

	// Each component: its number, the sampling factors and the table of its quantization
	for (int32 i = 0; i < components; i++) {
		componentIds[i] = (int16)readByte();
		readByte();
		readByte();
	}
}

bool JpegHeaders::readScan(int &errorCode, const int16 *componentIds) {
	int16 tableSelector[4] = {0xFF, 0xFF, 0xFF, 0xFF};

	readWord();
	const int16 components = (int16)readByte();
	if (components > 4)
		return false;

	for (int16 i = 0; i < components; i++) {
		const int16 id = (int16)readByte();
		const int16 tables = (int16)readByte();

		if (id == componentIds[0]) {
			tableSelector[0] = tables;
		} else if (id == componentIds[1]) {
			tableSelector[1] = tables;
		} else if (id == componentIds[2]) {
			tableSelector[2] = tables;
		} else if (id == componentIds[3]) {
			tableSelector[3] = tables;
		} else {
			errorCode = 29;
			break;
		}
	}

	// The first component is looked at always, the others when the scan has them
	for (int16 i = 0; i < 4 && (i == 0 || i < components); i++)
		tableSelectorIsValid(tableSelector[i], errorCode);

	if (progressive) {
		if (readByte() > 63)
			errorCode = 18;

		if (readByte() > 63)
			errorCode = 19;

		readByte();
	} else {
		if (readByte())
			errorCode = 18;

		const int8 last = readByte();
		if (last != 63 && last)
			errorCode = 19;

		if (readByte())
			return false;
	}

	return errorCode == 0;
}

void JpegHeaders::readResolution(int units, int32 xDensity, int32 yDensity) {
	if (units == 0) {
		const int32 smaller = MIN(xDensity, yDensity);
		if (smaller) {
			horizontalResolution = fixMul(kDefaultResolution, fixRatio((int16)xDensity, 1)) / smaller;
			verticalResolution = fixMul(kDefaultResolution, fixRatio((int16)yDensity, 1)) / smaller;
		} else {
			horizontalResolution = kDefaultResolution;
			verticalResolution = kDefaultResolution;
		}
	} else if (units == 1) {
		horizontalResolution = fixRatio((int16)xDensity, 1);
		verticalResolution = fixRatio((int16)yDensity, 1);
	} else if (units == 2) {
		// The original takes the horizontal density for both directions here
		horizontalResolution = fixMul(kCentimetreResolution, fixRatio((int16)xDensity, 1));
		verticalResolution = fixMul(kCentimetreResolution, fixRatio((int16)xDensity, 1));
	}

	if (horizontalResolution <= 0 || verticalResolution <= 0) {
		horizontalResolution = kDefaultResolution;
		verticalResolution = kDefaultResolution;
	}
}

// A segment of the application: the JFIF header gives the resolution, the others are skipped
bool JpegHeaders::readApplicationSegment(byte marker) {
	int32 remaining = (int32)(uint16)readWord() - 2;

	if (marker == 0xE0 && remaining > 5) {
		const int8 signature0 = readByte();
		const int8 signature1 = readByte();
		const int8 signature2 = readByte();
		const int8 signature3 = readByte();
		readByte();
		remaining -= 5;

		if (signature0 == 0x4A && signature1 == 0x46 && signature2 == 0x49 && signature3 == 0x46) {
			readWord();
			const int units = readByte();
			const int32 xDensity = readWord();
			const int32 yDensity = readWord();
			const int32 afterHeader = remaining - 7;
			readResolution(units, xDensity, yDensity);

			const int32 thumbnailWidth = readByte();
			const int32 thumbnailBytes = 3 * thumbnailWidth * readByte();
			skip(thumbnailBytes);
			remaining = -2 - thumbnailBytes + afterHeader;
		}
	}

	if (remaining < 0)
		return false;

	skip(remaining);
	return true;
}

bool JpegHeaders::scan() {
	const int32 size = (int32)_file.size();
	int16 componentIds[4] = {0, 0, 0, 0};
	int errorCode = 0;

	if ((byte)readByte() != 0xFF || (byte)readByte() != 0xD8)
		return false;

	byte marker = (byte)readByte();
	if (marker != 0xFF)
		return false;

	for (;;) {
		if (_offset > size)
			return false;

		if (!findMarker(marker) || _offset >= size)
			return false;

		if (marker == 0)
			continue;

		if (marker == 0xC0 || marker == 0xC1 || marker == 0xC2) {
			readFrame(marker, errorCode, componentIds);
			continue;
		}

		if (marker == 0xDA)
			return readScan(errorCode, componentIds);

		if (marker == 0xDB || marker == 0xC4) {
			const int16 length = readWord();
			if (length < 2)
				return false;

			skip(length - 2);
			continue;
		}

		// The markers that have no segment
		if ((marker >= 0xD0 && marker <= 0xD9))
			continue;

		if (marker >= 0xE0 && marker <= 0xEF) {
			if (!readApplicationSegment(marker))
				return false;

			continue;
		}

		if (marker == 0xFE) {
			const uint16 length = (uint16)readWord();
			if (length < 2)
				return false;

			skip(length - 2);
			continue;
		}

		// The frame types that are not taken end in an error at the scan; every segment that has
		// a length is skipped
		if (marker == 0xC3 || (marker >= 0xC5 && marker <= 0xCF) || marker == 0xDE || marker == 0xDF)
			errorCode = 12;
		else if (!(marker == 0xDD || marker == 0xDC || (marker >= 0xF0 && marker <= 0xFD) || (marker >= 2 && marker <= 0xBF)))
			continue;

		const int32 length = (int32)(uint16)readWord();
		if (length < 2)
			return false;

		skip(length - 2);
	}
}

bool isJpegFile(const Common::Array<byte> &file) {
	return file.size() >= 3 && file[0] == 0xFF && file[1] == 0xD8 && file[2] == 0xFF;
}

// The extensions that the importer of JPEG pictures lists
bool hasJpegExtension(const Common::String &fileName) {
	const size_t dot = fileName.findLastOf('.');
	if (dot == Common::String::npos)
		return false;

	const Common::String extension(fileName.c_str() + dot + 1);
	return extension.equalsIgnoreCase("jpeg") || extension.equalsIgnoreCase("jpe") || extension.equalsIgnoreCase("jpg");
}

bool describeJpeg(const Common::Array<byte> &file, Version version, ImportedImage &image) {
	JpegHeaders headers(file, version);
	if (!headers.scan())
		return false;

	uint32 extensions = 0;
	if (headers.progressive)
		extensions += kNumberExtensionSize;

	if (headers.cmyk)
		extensions += kNumberExtensionSize;

	Common::Array<byte> &bytes = image.description;
	bytes.clear();
	put32(bytes, kDescriptionSize + extensions);
	put32(bytes, kCodecJpeg);
	put32(bytes, 0);
	put16(bytes, 0);
	put16(bytes, 0);                   // the data reference
	put16(bytes, 0);                   // version
	put16(bytes, 0);                   // revision
	put32(bytes, kVendorApple);
	put32(bytes, 0);                   // temporal quality
	put32(bytes, 512);                 // spatial quality
	put16(bytes, headers.width);
	put16(bytes, headers.height);
	put32(bytes, (uint32)headers.horizontalResolution);
	put32(bytes, (uint32)headers.verticalResolution);
	put32(bytes, file.size());
	put16(bytes, 1);                   // the frame count
	for (uint i = 0; i < 32; i++)
		bytes.push_back(0);            // the name of the compressor

	put16(bytes, headers.depth);
	put16(bytes, 0xFFFF);              // no colour table

	if (headers.progressive) {
		put32(bytes, kNumberExtensionSize);
		put32(bytes, kExtensionProgressive);
		put32(bytes, 2);
	}

	if (headers.cmyk) {
		put32(bytes, kNumberExtensionSize);
		put32(bytes, kExtensionColorSpace);
		put32(bytes, kColorSpaceCmyk);
	}

	image.dataOffset = 0;
	image.dataSize = file.size();
	return true;
}

} // End of anonymous namespace

bool importPictureFile(const Common::String &fileName, const Common::Array<byte> &file, Version version, ImportedImage &image) {
	if (hasJpegExtension(fileName) && isJpegFile(file))
		return describeJpeg(file, version, image);

	return false;
}

// Read the image description that an image atom holds, at the start of the data, and say where the
// picture starts. The numbers of the colour table are read the way the file has them, or the way
// that a machine of the time held them when the release does not turn them round.
bool readImageDescription(const byte *data, uint32 available, bool tableInFileOrder, SampleDescription &description, uint32 &size) {
	if (available < kRecordFixedSize)
		return false;

	size = READ_BE_UINT32(data);
	if (size < kRecordFixedSize || size > available)
		return false;

	description.kind = kMediaVideo;
	description.format = READ_BE_UINT32(data + 4);
	description.dataRefIndex = READ_BE_UINT16(data + 14);
	description.video.version = READ_BE_UINT16(data + 16);
	description.video.revision = READ_BE_UINT16(data + 18);
	description.video.vendor = READ_BE_UINT32(data + 20);
	description.video.temporalQuality = READ_BE_UINT32(data + 24);
	description.video.spatialQuality = READ_BE_UINT32(data + 28);
	description.video.width = READ_BE_UINT16(data + 32);
	description.video.height = READ_BE_UINT16(data + 34);
	description.video.hRes = (Fixed)READ_BE_UINT32(data + 36);
	description.video.vRes = (Fixed)READ_BE_UINT32(data + 40);
	description.video.dataSize = READ_BE_UINT32(data + 44);
	description.video.frameCount = READ_BE_UINT16(data + 48);
	description.video.depth = READ_BE_UINT16(data + 82);
	description.video.clutId = (int16)READ_BE_UINT16(data + 84);

	description.data.resize(size - 16);
	memcpy(description.data.data(), data + 16, size - 16);

	// a table of its own follows the fixed part: the seed, the flags, the number of entries less
	// one and the entries
	if (description.video.clutId == 0 && size >= kRecordFixedSize + 8) {
		const byte *table = data + kRecordFixedSize;
		ColorTable &colors = description.video.colorTable;
		colors.seed = tableInFileOrder ? READ_BE_UINT32(table) : READ_LE_UINT32(table);
		colors.flags = readTable16(table + 4, tableInFileOrder);
		const uint32 count = (uint32)readTable16(table + 6, tableInFileOrder) + 1;
		if (kRecordFixedSize + 8 + count * 8 > size) {
			// Microsoft Video 1 does not look at the table: the data is drawn with the table of the depth
			if (description.format != MKTAG('m', 's', 'v', 'c'))
				return false;

			description.video.clutId = -1;
			colors.entries.clear();
			return true;
		}

		for (uint32 i = 0; i < count; i++) {
			ColorTableEntry entry;
			entry.value = readTable16(table + 8 + i * 8, tableInFileOrder);
			entry.red = readTable16(table + 8 + i * 8 + 2, tableInFileOrder);
			entry.green = readTable16(table + 8 + i * 8 + 4, tableInFileOrder);
			entry.blue = readTable16(table + 8 + i * 8 + 6, tableInFileOrder);
			colors.entries.push_back(entry);
		}

		description.video.hasColorTable = true;
	}

	return true;
}

} // End of namespace QuickTimeModern
