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
#include "common/ptr.h"
#include "common/stream.h"
#include "common/util.h"

#include "video/quicktime/codecs/jpeg_fields.h"

namespace QuickTime {

namespace {

/**
 * Motion-JPEG A and B, and the Motion-JPEG of AVI files.
 *
 * A sample is a picture of two interlaced fields, each of them a JPEG image of half the rows. The
 * description of the track says in an atom whether there are two fields and which of them comes
 * first in the sample. The first field goes to every other row of the picture, the second to the
 * rows between, and the second starts where the header of the first says. The fields are decoded by
 * the decoder of Photo-JPEG.
 *
 * Without the atom a sample is taken for one field that has all the rows of the picture. A field
 * that cannot be read ends the picture there: a second field is not tried after it, and the rows
 * that were not written keep what they had.
 *
 * The fields of AVI files tell their size in a segment of their own, and that is where the second
 * one starts. The AVR format has no segments at all: the first field starts at the start of the
 * sample, or 128 bytes after it when the sample begins with a block that ends in a restart marker,
 * and the second starts after the first restart or end marker that the first field has at its end.
 */
class MjpegQt : public QtCodec {
public:
	MjpegQt(MjpegFieldDecoder::Layout layout, uint16 width, uint16 height, Version version);

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat::createFormatRGB24(); }
	void setOutput(OutputType type, uint8 bitmapType) override;
	void setDescriptionExtensions(const byte *extensions, uint32 size) override;

private:
	const Graphics::Surface *decodeHeaderless(const byte *sample, uint32 size, const MjpegFieldDecoder::Place &first, const MjpegFieldDecoder::Place &second);
	const MjpegFieldDecoder::Layout _layout;
	Common::ScopedPtr<MjpegFieldDecoder> _fields;
	bool _twoFields;
	bool _bottomFirst;
};

MjpegQt::MjpegQt(MjpegFieldDecoder::Layout layout, uint16 width, uint16 height, Version version) : _layout(layout),
		_fields(createMjpegFieldDecoder(width, height, version)), _twoFields(false), _bottomFirst(false) {
}

void MjpegQt::setOutput(OutputType type, uint8 bitmapType) {
	_fields->setDisplay(bitmapType == kBitmapRgb555 || bitmapType == kBitmapRgb565);
}

// The atoms of the description that matter are the field atom, whose two bytes are the number of
// fields and how they are ordered (the bit of the value 4 says that the bottom field comes first),
// and the tables that the fields leave out. A repeated atom is not looked at.
void MjpegQt::setDescriptionExtensions(const byte *extensions, uint32 size) {
	_twoFields = false;
	_bottomFirst = false;

	bool fieldsSeen = false;
	const byte *quant = nullptr;
	const byte *huffman = nullptr;
	uint32 quantSize = 0;
	uint32 huffmanSize = 0;
	for (uint32 at = 0; at + 8 <= size;) {
		const uint32 length = READ_BE_UINT32(extensions + at);
		if (length < 8 || length > size - at)
			break;

		const uint32 type = READ_BE_UINT32(extensions + at + 4);
		const byte *data = extensions + at + 8;
		const uint32 dataSize = length - 8;
		if (type == MKTAG('f', 'i', 'e', 'l') && !fieldsSeen) {
			fieldsSeen = true;
			_twoFields = dataSize >= 1 && data[0] == 2;
			_bottomFirst = dataSize >= 2 && (data[1] & 4) != 0;
		} else if (type == MKTAG('m', 'j', 'q', 't') && !quant) {
			quant = data;
			quantSize = dataSize;
		} else if (type == MKTAG('m', 'j', 'h', 't') && !huffman) {
			huffman = data;
			huffmanSize = dataSize;
		}

		at += length;
	}

	_fields->setTables(quant, quantSize, huffman, huffmanSize);
}

const Graphics::Surface *MjpegQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	if (size == 0)
		return nullptr;

	Common::Array<byte> sample(size);
	if (stream.read(sample.data(), size) != size)
		return nullptr;

	_fields->setSample(sample.data(), size);

	// the first field has the rows of the upper field, one more than the lower one for a picture of
	// an odd height
	const int height = _fields->picture().h;
	const int upperRows = (height + 1) / 2;
	const int lowerRows = height - upperRows;
	MjpegFieldDecoder::Place first;
	MjpegFieldDecoder::Place second;
	first.twoFields = second.twoFields = _twoFields;
	if (_twoFields && lowerRows > 0) {
		first.rowStep = second.rowStep = 2;
		first.firstRow = _bottomFirst ? 1 : 0;
		first.rows = _bottomFirst ? lowerRows : upperRows;
		second.firstRow = _bottomFirst ? 0 : 1;
		second.rows = _bottomFirst ? upperRows : lowerRows;
	} else {
		first.rows = _twoFields ? upperRows : height;
	}

	if (_layout == MjpegFieldDecoder::kHeaderless)
		return decodeHeaderless(sample.data(), size, first, second);

	MjpegFieldDecoder::Result result;
	MjpegFieldHeader header;
	result = _fields->decodeField(0, _layout, first, header);
	if (result == MjpegFieldDecoder::kRefused)
		return nullptr;

	// the second field is where the header of the first says, which is the first again when it says
	// nothing
	if (result == MjpegFieldDecoder::kDecoded && second.rows > 0 && header.nextFieldOffset < size) {
		MjpegFieldHeader secondHeader;
		_fields->decodeField(header.nextFieldOffset, _layout, second, secondHeader);
	}

	return &_fields->picture();
}

// A block of 128 bytes that ends in the marker of the last restart interval may stand in front of the
// data of a field
bool hasLeadingBlock(const byte *sample, uint32 size, uint32 at) {
	return at + 128 <= size && sample[at + 126] == 0xFF && sample[at + 127] == 0xD7;
}

// The second field of the AVR format starts after the first restart or end marker that is found from
// 16 bytes before the place where the first field stopped reading, looking at three markers at most;
// when none of them is one, it starts at the place that the search began from. Answers false when the
// sample ends before the search does.
bool findSecondField(const byte *sample, uint32 size, uint32 end, uint32 &start) {
	const uint32 from = end >= 16 ? end - 16 : 0;
	uint32 at = from;
	for (int markers = 1;; markers++) {
		while (at < size && sample[at] != 0xFF)
			at++;

		do
			at++;
		while (at < size && sample[at] == 0xFF);

		if (at >= size)
			return false;

		const byte marker = sample[at++];
		if ((marker >= 0xD0 && marker <= 0xD7) || marker == 0xD9) {
			start = at;
			return true;
		}

		if (markers >= 3) {
			start = from;
			return true;
		}
	}
}

const Graphics::Surface *MjpegQt::decodeHeaderless(const byte *sample, uint32 size, const MjpegFieldDecoder::Place &first, const MjpegFieldDecoder::Place &second) {
	MjpegFieldHeader header;
	const MjpegFieldDecoder::Result result = _fields->decodeField(hasLeadingBlock(sample, size, 0) ? 128 : 0, _layout, first, header);
	if (result == MjpegFieldDecoder::kRefused)
		return nullptr;

	uint32 start = 0;
	if (result == MjpegFieldDecoder::kDecoded && second.rows > 0 && findSecondField(sample, size, _fields->endOfScan(), start)) {
		if (hasLeadingBlock(sample, size, start))
			start += 128;

		_fields->decodeField(start, _layout, second, header);
	}

	return &_fields->picture();
}

} // End of anonymous namespace

Image::Codec *createMjpaCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new MjpegQt(MjpegFieldDecoder::kMarkers, width, height, version);
}

Image::Codec *createMjpbCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new MjpegQt(MjpegFieldDecoder::kOffsets, width, height, version);
}

Image::Codec *createDmb1Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new MjpegQt(MjpegFieldDecoder::kOpenMarkers, width, height, version);
}

Image::Codec *createAvrCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new MjpegQt(MjpegFieldDecoder::kHeaderless, width, height, version);
}

} // End of namespace QuickTime
