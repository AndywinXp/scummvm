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

#include "video/quicktime/codecs/svq1_decoder.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTime {

namespace {

// The codes at the start of a frame: a plain stream, one with a scrambled header, and the variants
// that add a checksum of the logo to the key frames, a key to access the stream, or both.
const uint32 kFrameCodePlain = 0x20;
const uint32 kFrameCodeFirst = 0x30;
const uint32 kFrameCodeLast = 0x70;

// The frame code of the streams with a watermark; the others that are not plain have the logo of
// the free version (0x30), an access key (0x40) or both (0x60, 0x70).
const uint32 kFrameCodeWatermark = 0x50;

// The sizes that the size code of a key frame can name; the code 7 is followed by the size.
const uint16 kStandardSizes[7][2] = {{160, 120}, {128, 96}, {176, 144}, {352, 288}, {704, 576}, {240, 180}, {320, 240}};

// A block of a tree is split in halves from the 16x16 macroblock (level 5) down to 4x2 samples
// (level 0). An odd level splits the block into two of half the height, an even one into two of
// half the width.
const int kBlockWidth[Svq1Tables::kLevels] = {4, 4, 8, 8, 16, 16};
const int kBlockHeight[Svq1Tables::kLevels] = {2, 4, 4, 8, 8, 16};
const int kSplitX[Svq1Tables::kLevels] = {0, 0, 4, 0, 8, 0};
const int kSplitY[Svq1Tables::kLevels] = {0, 2, 0, 4, 0, 8};

int alignTo16(int value) {
	return (value + 15) & ~15;
}

int median(int a, int b, int c) {
	return MAX(MIN(a, b), MIN(MAX(a, b), c));
}

// The motion vectors are numbers of half samples from -32 to 31: the coded difference wraps around.
int wrapVector(int value) {
	return ((value + 32) & 63) - 32;
}

// The words of the header of a frame that is not of the plain kind are scrambled: the first four of
// the eight after the frame code are rotated by 16 bits and combined with the last four.
void unscrambleHeader(byte *words) {
	for (int i = 0; i < 4; i++) {
		const uint32 value = READ_LE_UINT32(words + 4 * i);
		const uint32 mirror = READ_LE_UINT32(words + 4 * (7 - i));
		WRITE_LE_UINT32(words + 4 * i, ((value << 16) | (value >> 16)) ^ mirror);
	}
}

void makeCrcTable(uint16 *table) {
	for (uint i = 0; i < 256; i++) {
		uint32 crc = i << 8;
		for (uint bit = 0; bit < 8; bit++)
			crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;

		table[i] = (uint16)crc;
	}
}

} // End of anonymous namespace

Svq1Decoder::Svq1Decoder(uint16 width, uint16 height) : _width(0), _height(0), _current(0), _output(0), _hasPicture(false), _frameType(0),
		_watermarkUsable(false), _watermarkEveryFrame(false) {
	_width = (uint16)((width + 3) & ~3);
	_height = (uint16)((height + 3) & ~3);

	for (int i = 0; i < 3; i++) {
		const int planeWidth = i == 0 ? _width : _width / 4;
		const int planeHeight = i == 0 ? _height : _height / 4;
		Plane &plane = _planes[i];
		plane.width = alignTo16(planeWidth);
		plane.height = alignTo16(planeHeight);
		plane.columns = plane.width / 16;
		plane.rows = plane.height / 16;
		MotionRecord idle;
		memset(&idle, 0, sizeof(idle));
		plane.motion.resize(plane.columns * plane.rows);
		for (uint j = 0; j < plane.motion.size(); j++)
			plane.motion[j] = idle;

		for (int j = 0; j < 2; j++) {
			_frames[j].samples[i].resize(plane.width * plane.height);
			if (!_frames[j].samples[i].empty())
				memset(_frames[j].samples[i].data(), 0, _frames[j].samples[i].size());
		}
	}
}

Svq1Picture Svq1Decoder::picture() const {
	Svq1Picture picture;
	if (!_hasPicture)
		return picture;

	const Frame &frame = _frames[_output];
	picture.y = frame.samples[0].data();
	picture.u = frame.samples[1].data();
	picture.v = frame.samples[2].data();
	picture.lumaPitch = _planes[0].width;
	picture.chromaPitch = _planes[1].width;
	picture.width = _width;
	picture.height = _height;
	picture.chromaWidth = (uint16)((_width + 3) / 4);
	picture.chromaHeight = (uint16)((_height + 3) / 4);
	return picture;
}

bool Svq1Decoder::setWatermark(const byte *payload, uint32 size, bool everyFrame) {
	_watermarkEveryFrame = everyFrame;
	_watermarkUsable = _watermark.load(payload, size, _planes[0].width, _planes[0].height);
	return _watermarkUsable;
}

bool Svq1Decoder::readHeader(Svq1BitReader &bits, Header &header) {
	bits.skip(8); // the temporal reference
	header.frameType = (int)bits.getBits(2);
	if (header.frameType == 3)
		return false;

	// A stream with an access key is refused: there is no key to give it
	const uint32 code = header.frameCode;
	if (code == 0x40 || code == 0x60 || code == 0x70)
		return false;

	if (code == kFrameCodeWatermark && header.frameType != 0 && !_watermarkUsable && !_watermarkEveryFrame)
		return false;

	if (header.frameType == 0) {
		if (code == kFrameCodeWatermark) {
			// the checksum shows that the watermark is the one of the description
			const uint32 stored = bits.getBits(16);
			if (!_watermarkUsable || stored != _watermark.checksum()) {
				if (!_watermarkEveryFrame)
					_watermarkUsable = false;

				return false;
			}
		}

		// five bits that every key frame has the same: 0, 1 and 0
		if (bits.getBits(2) != 0 || bits.getBits(2) != 1 || bits.getBit() != 0)
			return false;

		const uint sizeCode = bits.getBits(3);
		if (sizeCode == 7) {
			header.width = bits.getBits(12);
			header.height = bits.getBits(12);
		} else if (sizeCode < 7) {
			header.width = kStandardSizes[sizeCode][0];
			header.height = kStandardSizes[sizeCode][1];
		} else {
			return false;
		}

		// the picture has the size of the description, to the multiple of 4
		if (((header.width + 3) & ~3u) != _width || ((header.height + 3) & ~3u) != _height)
			return false;
	}

	header.planeChecksum = false;
	if (bits.getBit()) {
		bits.skip(1); // the checksum of the data is not checked
		header.planeChecksum = bits.getBit() != 0;
		if (bits.getBits(2) != 0)
			return false;
	}

	// bytes that later releases use for the settings of a filter follow, each announced by a bit
	while (bits.getBit() && !bits.overrun())
		bits.skip(8);

	return !bits.overrun();
}

bool Svq1Decoder::decodeFrame(const byte *data, uint32 size) {
	if (!_width || !_height || size < 8)
		return false;

	// the frame is read from a copy that has four more bytes than it needs for the window of the
	// reader
	_stream.resize(size + 8);
	memcpy(_stream.data(), data, size);
	memset(_stream.data() + size, 0, 8);

	const uint32 code = READ_BE_UINT32(data) >> 10;
	if (code != kFrameCodePlain) {
		if (code < kFrameCodeFirst || code > kFrameCodeLast || (code & 0xF) != 0 || size < 4 + 32)
			return false;

		unscrambleHeader(_stream.data() + 4);
	}

	Svq1BitReader bits;
	bits.reset(_stream.data(), size);
	bits.skip(22);

	Header header;
	header.frameCode = code;
	header.frameType = 0;
	header.planeChecksum = false;
	header.width = _width;
	header.height = _height;
	if (!readHeader(bits, header))
		return false;

	// The frame is decoded into the buffer that is not the reference. A failure leaves the
	// reference as it was.
	for (int i = 0; i < 3; i++) {
		if (!decodePlane(i, header.frameType, bits))
			return false;
	}

	if (!bits.padToByte() || bits.overrun())
		return false;

	if (header.planeChecksum) {
		const uint32 stored = bits.getBits(16);
		uint32 crc = planeChecksum(0, header.width, header.height, 0);
		crc = planeChecksum(1, header.width >> 2, header.height >> 2, crc);
		crc = planeChecksum(2, header.width >> 2, header.height >> 2, crc);
		if (bits.overrun() || crc != stored)
			return false;
	}

	_output = _current;
	_frameType = header.frameType;
	_hasPicture = true;

	// The original blends the 8 bit watermark picture into the luma of the picture it shows, at its
	// position and with its opacity percent: on every frame at 3.0, and on the frames with the
	// watermark code at 4.1.2 and 5.02. The library leaves it out on purpose.

	// a droppable frame is not kept: the next one is predicted from the reference that this one
	// used
	if (header.frameType != 2)
		_current ^= 1;

	return true;
}

uint32 Svq1Decoder::planeChecksum(int index, int width, int height, uint32 crc) const {
	uint16 table[256];
	makeCrcTable(table);

	const Plane &plane = _planes[index];
	const byte *samples = _frames[_current].samples[index].data();
	width = MIN(width, plane.width);
	height = MIN(height, plane.height);
	for (int y = 0; y < height; y++) {
		const byte *row = samples + y * plane.width;
		for (int x = 0; x < width; x++)
			crc = ((crc & 0xFF) << 8) ^ table[(row[x] ^ (crc >> 8)) & 0xFF];
	}

	return crc & 0xFFFF;
}

bool Svq1Decoder::decodePlane(int index, int frameType, Svq1BitReader &bits) {
	Plane &plane = _planes[index];
	byte *current = _frames[_current].samples[index].data();

	if (frameType == 0) {
		// A key frame starts from nothing. A block that cannot be decoded ends that macroblock
		// only.
		memset(current, 0, plane.width * plane.height);
		for (int row = 0; row < plane.rows; row++) {
			for (int column = 0; column < plane.columns; column++)
				decodeVectors(current + row * 16 * plane.width + column * 16, plane.width, true, bits);
		}

		return !bits.overrun();
	}

	for (int row = 0; row < plane.rows; row++) {
		for (int column = 0; column < plane.columns; column++) {
			if (!decodeMacroblock(index, column, row, bits) || bits.overrun())
				return false;
		}
	}

	return true;
}

Svq1Decoder::Vector Svq1Decoder::predictVector(const Plane &plane, int column, int row) const {
	// the neighbours that are not there count as still; in the first row the one on the left stands
	// for all
	const Vector still = {0, 0};
	const int index = row * plane.columns + column;
	const Vector left = column > 0 ? plane.motion[index - 1].quarter[1] : still;
	Vector above = left;
	Vector aboveRight = left;
	if (row > 0) {
		above = plane.motion[index - plane.columns].quarter[2];
		aboveRight = column != plane.columns - 1 ? plane.motion[index - plane.columns + 1].quarter[2] : still;
	}

	Vector predicted;
	predicted.x = median(left.x, above.x, aboveRight.x);
	predicted.y = median(left.y, above.y, aboveRight.y);
	return predicted;
}

bool Svq1Decoder::readMotionVector(Svq1BitReader &bits, const Vector &predicted, Vector &vector) const {
	// the horizontal difference is coded first
	const int dx = _tables.motion().decode(bits);
	const int dy = _tables.motion().decode(bits);
	if (dx < 0 || dy < 0)
		return false;

	vector.x = wrapVector(predicted.x + dx + Svq1Tables::kMotionBase);
	vector.y = wrapVector(predicted.y + dy + Svq1Tables::kMotionBase);
	return true;
}

bool Svq1Decoder::readQuarterVectors(Plane &plane, int column, int row, Svq1BitReader &bits) {
	const Vector still = {0, 0};
	const int index = row * plane.columns + column;
	MotionRecord &record = plane.motion[index];

	const Vector left1 = column > 0 ? plane.motion[index - 1].quarter[1] : still;
	const Vector left3 = column > 0 ? plane.motion[index - 1].quarter[3] : still;
	Vector above2 = still, above3 = still, aboveRight2 = still;
	if (row > 0) {
		above2 = plane.motion[index - plane.columns].quarter[2];
		above3 = plane.motion[index - plane.columns].quarter[3];
		if (column != plane.columns - 1)
			aboveRight2 = plane.motion[index - plane.columns + 1].quarter[2];
	}

	Vector predicted = left1;
	if (row > 0) {
		predicted.x = median(left1.x, above2.x, aboveRight2.x);
		predicted.y = median(left1.y, above2.y, aboveRight2.y);
	}

	if (!readMotionVector(bits, predicted, record.quarter[0]))
		return false;

	predicted = record.quarter[0];
	if (row > 0) {
		predicted.x = median(record.quarter[0].x, above3.x, aboveRight2.x);
		predicted.y = median(record.quarter[0].y, above3.y, aboveRight2.y);
	}

	if (!readMotionVector(bits, predicted, record.quarter[1]))
		return false;

	predicted.x = median(left3.x, record.quarter[0].x, record.quarter[1].x);
	predicted.y = median(left3.y, record.quarter[0].y, record.quarter[1].y);
	if (!readMotionVector(bits, predicted, record.quarter[2]))
		return false;

	predicted.x = median(record.quarter[2].x, record.quarter[0].x, record.quarter[1].x);
	predicted.y = median(record.quarter[2].y, record.quarter[0].y, record.quarter[1].y);
	return readMotionVector(bits, predicted, record.quarter[3]);
}

void Svq1Decoder::predictBlock(int index, int x, int y, int width, int height, const Vector &vector, byte *destination, int pitch) const {
	const Plane &plane = _planes[index];
	const byte *reference = _frames[_current ^ 1].samples[index].data();

	// The vector is in half samples. The reference gets one more column and one more row for the
	// positions between samples; what falls outside of the picture repeats its edge.
	const int left = x + (vector.x >> 1);
	const int top = y + (vector.y >> 1);
	const int mode = ((vector.y & 1) << 1) | (vector.x & 1);

	byte window[17 * 17];
	for (int j = 0; j <= height; j++) {
		const byte *row = reference + CLIP(top + j, 0, plane.height - 1) * plane.width;
		for (int i = 0; i <= width; i++)
			window[j * 17 + i] = row[CLIP(left + i, 0, plane.width - 1)];
	}

	for (int j = 0; j < height; j++) {
		const byte *source = window + j * 17;
		byte *out = destination + j * pitch;
		for (int i = 0; i < width; i++) {
			switch (mode) {
			case 0:
				out[i] = source[i];
				break;
			case 1:
				out[i] = (byte)((source[i] + source[i + 1] + 1) >> 1);
				break;
			case 2:
				out[i] = (byte)((source[i] + source[i + 17] + 1) >> 1);
				break;
			default:
				out[i] = (byte)((source[i] + source[i + 1] + source[i + 17] + source[i + 18] + 2) >> 2);
				break;
			}
		}
	}
}

void Svq1Decoder::copyBlock(int index, int x, int y, byte *destination, int pitch) const {
	const Plane &plane = _planes[index];
	const byte *reference = _frames[_current ^ 1].samples[index].data() + y * plane.width + x;
	for (int j = 0; j < 16; j++)
		memcpy(destination + j * pitch, reference + j * plane.width, 16);
}

bool Svq1Decoder::decodeMacroblock(int index, int column, int row, Svq1BitReader &bits) {
	Plane &plane = _planes[index];
	const int pitch = plane.width;
	byte *block = _frames[_current].samples[index].data() + row * 16 * pitch + column * 16;
	MotionRecord &record = plane.motion[row * plane.columns + column];

	switch (_tables.blockTypes().decode(bits)) {
	case Svq1Tables::kBlockInter: {
		Vector vector;
		if (!readMotionVector(bits, predictVector(plane, column, row), vector))
			return false;

		for (int i = 0; i < 4; i++)
			record.quarter[i] = vector;

		predictBlock(index, column * 16, row * 16, 16, 16, vector, block, pitch);
		return decodeVectors(block, pitch, false, bits);
	}

	case Svq1Tables::kBlockInter4V:
		if (!readQuarterVectors(plane, column, row, bits))
			return false;

		for (int i = 0; i < 4; i++)
			predictBlock(index, column * 16 + (i & 1) * 8, row * 16 + (i >> 1) * 8, 8, 8, record.quarter[i], block + (i >> 1) * 8 * pitch + (i & 1) * 8, pitch);

		return decodeVectors(block, pitch, false, bits);

	case Svq1Tables::kBlockIntra:
		for (int j = 0; j < 16; j++)
			memset(block + j * pitch, 0, 16);

		memset(&record, 0, sizeof(record));
		return decodeVectors(block, pitch, true, bits);

	case Svq1Tables::kBlockSkip:
		copyBlock(index, column * 16, row * 16, block, pitch);
		memset(&record, 0, sizeof(record));
		return true;

	default:
		return false;
	}
}

bool Svq1Decoder::decodeVectors(byte *block, int pitch, bool intra, Svq1BitReader &bits) {
	// The blocks are taken level by level: a block that is split is followed by its two halves.
	struct Node {
		int x;
		int y;
		int level;
	};

	Node queue[63];
	int head = 0;
	int tail = 0;
	queue[tail].x = 0;
	queue[tail].y = 0;
	queue[tail].level = 5;
	tail++;

	while (head < tail) {
		const Node node = queue[head++];
		if (node.level > 0 && bits.getBit()) {
			const int child = node.level - 1;
			queue[tail].x = node.x;
			queue[tail].y = node.y;
			queue[tail].level = child;
			tail++;
			queue[tail].x = node.x + kSplitX[node.level];
			queue[tail].y = node.y + kSplitY[node.level];
			queue[tail].level = child;
			tail++;
			continue;
		}

		// a leaf: the number of stages of the vector, 0 for a block that keeps what it has
		const int stageSymbol = _tables.stages(intra, node.level).decode(bits);
		if (stageSymbol < 0)
			return false;

		if (stageSymbol == 0)
			continue;

		int mean = _tables.mean(intra).decode(bits);
		if (mean < 0)
			return false;

		if (!intra)
			mean += Svq1Tables::kInterMeanBase;

		const int width = kBlockWidth[node.level];
		const int height = kBlockHeight[node.level];
		byte *samples = block + node.y * pitch + node.x;
		const int stages = stageSymbol - 1;

		if (stages == 0) {
			// the mean alone
			for (int y = 0; y < height; y++) {
				for (int x = 0; x < width; x++)
					samples[y * pitch + x] = (byte)CLIP<int>(samples[y * pitch + x] + mean, 0, 255);
			}

			continue;
		}

		// each stage names one of 16 vectors of its own part of the codebook with 4 bits
		int indices[Svq1Tables::kStages];
		for (int i = 0; i < stages; i++)
			indices[i] = (int)bits.getBits(4);

		if (node.level >= Svq1Tables::kCodebookLevels || bits.overrun())
			return false;

		const int8 *codebook = Svq1Tables::codebook(intra, node.level);
		const int vectorSize = width * height;
		const int8 *vectors[Svq1Tables::kStages];
		for (int i = 0; i < stages; i++)
			vectors[i] = codebook + (i * Svq1Tables::kVectorsPerStage + indices[i]) * vectorSize;

		for (int y = 0; y < height; y++) {
			for (int x = 0; x < width; x++) {
				int sum = mean;
				for (int i = 0; i < stages; i++)
					sum += vectors[i][y * width + x];

				samples[y * pitch + x] = (byte)CLIP<int>(samples[y * pitch + x] + sum, 0, 255);
			}
		}
	}

	return !bits.overrun();
}

} // End of namespace QuickTime
