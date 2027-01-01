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

#include "video/quicktime/common/mpeg.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTime {

namespace {

// The pixel aspect of every code as a 16.16 number: one over the ratio of the width of a pixel to
// its height that the code stands for
const Fixed kPixelAspects[16] = {
	0x10000, 0x10000, 0x17C1B, 0x16C1A, 0x1502E, 0x13DD1, 0x12F6D, 0x11E84,
	0x11791, 0x104D3, 0x0F9A2, 0x0EF5D, 0x0E9CA, 0x0DD2B, 0x0D511, 0x10000
};

// The ratio of two numbers as a 16.16 number, rounded
Fixed ratio(int32 numerator, int32 denominator) {
	return (Fixed)(((int64)numerator * 0x10000 + denominator / 2) / denominator);
}

// The bit rates of the layers, by the index of the header: MPEG-1 layers I, II and III, then the
// lower rates of MPEG-2 for layer I and for layers II and III
const uint32 kBitRates[5][15] = {
	{0, 32000, 64000, 96000, 128000, 160000, 192000, 224000, 256000, 288000, 320000, 352000, 384000, 416000, 448000},
	{0, 32000, 48000, 56000, 64000, 80000, 96000, 112000, 128000, 160000, 192000, 224000, 256000, 320000, 384000},
	{0, 32000, 40000, 48000, 56000, 64000, 80000, 96000, 112000, 128000, 160000, 192000, 224000, 256000, 320000},
	{0, 32000, 48000, 56000, 64000, 80000, 96000, 112000, 128000, 144000, 160000, 176000, 192000, 224000, 256000},
	{0, 8000, 16000, 24000, 32000, 40000, 48000, 56000, 64000, 80000, 96000, 112000, 128000, 144000, 160000}
};

const uint32 kSampleRates[2][3] = {{22050, 24000, 16000}, {44100, 48000, 32000}};

// The picture rates of the codes 1 to 8 as 16.16 numbers
const Fixed kFrameRates[9] = {
	0, 1571291, 24 << 16, 25 << 16, 1964114, 30 << 16, 50 << 16, 3928228, 60 << 16
};

}  // End of anonymous namespace

int64 readMpegClock(const byte *data) {
	return ((int64)((data[0] >> 1) & 7) << 30) | ((int64)data[1] << 22) | ((int64)(data[2] >> 1) << 15) | ((int64)data[3] << 7) | (data[4] >> 1);
}

uint32 readMpegBytes(Common::SeekableReadStream *stream, uint64 position, byte *buffer, uint32 count) {
	if (position >= (uint64)stream->size() || !stream->seek((int64)position))
		return 0;

	return stream->read(buffer, count);
}

bool parseMpegSequenceHeader(const byte *data, uint32 size, MpegSequenceHeader &header) {
	if (size < 12 || READ_BE_UINT32(data) != 0x1B3)
		return false;

	header.width = (uint16)((data[4] << 4) | (data[5] >> 4));
	header.height = (uint16)(((data[5] & 0x0F) << 8) | data[6]);
	header.aspectCode = data[7] >> 4;
	header.frameRateCode = data[7] & 0x0F;
	header.bitRate = ((uint32)data[8] << 10) | ((uint32)data[9] << 2) | (data[10] >> 6);
	header.vbvBufferSize = (uint16)(((data[10] & 0x1F) << 5) | (data[11] >> 3));
	header.constrained = (data[11] & 0x04) != 0;
	return true;
}

Fixed mpegFrameRate(byte frameRateCode) {
	return kFrameRates[frameRateCode >= 1 && frameRateCode <= 8 ? frameRateCode : 1];
}

uint32 mpegFrameTicks(byte frameRateCode) {
	// the time of a picture is 900 over a hundredth of the rate, in the arithmetic of 16.16 numbers
	const int32 hundredths = mpegFrameRate(frameRateCode) / 100;
	return (uint32)((900 << 16) / hundredths);
}

Fixed mpegPixelAspect(const MpegSequenceHeader &header) {
	const byte code = header.aspectCode;
	Fixed aspect = kPixelAspects[code & 15];

	if (code == 12 || code == 14)
		aspect = ratio(320, 352);

	if (code == 1 && header.height == 240 && header.width == 384)
		aspect = ratio(320, 384);

	if (code == 12 && header.height == 288) {
		if (header.width == 384)
			aspect = ratio(383, 384);
		else if (header.width == 352)
			aspect = ratio(384, 352);
	}

	return aspect;
}

bool parseMpegAudioHeader(const byte *data, MpegAudioHeader &header) {
	const uint32 bits = READ_BE_UINT32(data);
	if ((bits & 0xFFF00000) != 0xFFF00000)
		return false;

	const uint32 layerCode = (bits >> 17) & 3;
	if (layerCode == 0)
		return false;

	const uint32 bitRateIndex = (bits >> 12) & 15;
	const uint32 sampleRateIndex = (bits >> 10) & 3;
	if (bitRateIndex == 0 || bitRateIndex == 15 || sampleRateIndex == 3)
		return false;

	header.layer = (byte)(4 - layerCode);
	header.mpeg1 = (bits & 0x00080000) != 0;
	header.protectedByCrc = (bits & 0x00010000) == 0;
	header.bitRateIndex = (byte)bitRateIndex;
	header.sampleRateIndex = (byte)sampleRateIndex;
	header.padding = (bits & 0x00000200) != 0;
	header.mode = (byte)((bits >> 6) & 3);

	// two of the combinations that layer II of MPEG-1 forbids
	if (header.layer == 2 && header.mpeg1) {
		if (((bitRateIndex >= 1 && bitRateIndex <= 3) || bitRateIndex == 5) && header.mode != 3)
			return false;

		if (bitRateIndex >= 11 && header.mode == 3)
			return false;
	}

	header.sampleRate = kSampleRates[header.mpeg1 ? 1 : 0][sampleRateIndex];

	const uint32 table = header.mpeg1 ? header.layer - 1 : (header.layer == 1 ? 3 : 4);
	header.bitRate = kBitRates[table][bitRateIndex];

	// the padding slot is counted at the first sampling rate only, the one where the size of a
	// frame is not a whole number of slots
	const bool padded = header.padding && sampleRateIndex == 0;
	if (header.layer == 1) {
		header.samplesPerFrame = 384;
		header.frameBytes = (48 * header.bitRate / header.sampleRate) & 0xFFFC;
		if (padded)
			header.frameBytes += 4;
	} else {
		header.samplesPerFrame = (header.layer == 3 && !header.mpeg1) ? 576 : 1152;
		header.frameBytes = (header.samplesPerFrame / 8) * header.bitRate / header.sampleRate;
		if (padded)
			header.frameBytes++;
	}

	header.frameTicks = (uint32)((uint64)header.samplesPerFrame * kMpegClockRate / header.sampleRate);
	return header.frameBytes > 4;
}

MpegSegmentStream::MpegSegmentStream(Common::SeekableReadStream *file, const Common::Array<MpegSegment> &segments) : _file(file),
		_segments(segments), _size(0), _position(0) {
	if (!_segments.empty())
		_size = (int64)_segments.back().streamOffset + _segments.back().size;
}

bool MpegSegmentStream::seek(int64 offset, int whence) {
	int64 target = offset;
	if (whence == SEEK_CUR)
		target = _position + offset;
	else if (whence == SEEK_END)
		target = _size + offset;

	if (target < 0)
		return false;

	_position = target;
	return true;
}

uint32 MpegSegmentStream::read(void *buffer, uint32 count) {
	byte *out = static_cast<byte *>(buffer);
	uint32 done = 0;

	// the piece that holds the position
	uint32 low = 0;
	uint32 high = _segments.size();
	while (low < high) {
		const uint32 middle = (low + high) / 2;
		if ((int64)_segments[middle].streamOffset + _segments[middle].size <= _position)
			low = middle + 1;
		else
			high = middle;
	}

	for (uint32 index = low; index < _segments.size() && done < count; index++) {
		const MpegSegment &segment = _segments[index];
		const uint64 into = (uint64)_position - segment.streamOffset;
		const uint32 take = MIN<uint32>(count - done, segment.size - (uint32)into);
		const uint32 got = readMpegBytes(_file, segment.fileOffset + into, out + done, take);

		done += got;
		_position += got;
		if (got != take)
			break;
	}

	return done;
}

}  // End of namespace QuickTime
