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

const uint32 kPieceSize = 9408;     // the pieces in which the file is searched for its first byte that is not zero
const uint32 kScanLimit = 2352000;  // how far into the file that search goes
const uint32 kWindowSize = 68000;

// The bytes of the file that the detection looks through.
//
// A request for more bytes than are left in the window reads the window again from its first place,
// not from the place that was being looked at, and the bytes that the new read does not cover stay
// as they were.
class DetectionWindow {
public:
	explicit DetectionWindow(Common::SeekableReadStream *stream) : _stream(stream), _fileSize((uint64)stream->size()), _position(0), _cursor(0),
			_fill(0) {
		_buffer.resize(kWindowSize + 8);
	}

	void setPosition(uint64 position) {
		_position = position;
		_cursor = 0;
		_fill = 0;
	}

	uint64 position() const { return _position; }
	uint32 cursor() const { return _cursor; }
	void advance() { _cursor++; }
	const byte *at() const { return _buffer.data() + _cursor; }

	// The bytes that the file has after the first place of the window.
	uint32 bytesAfterPosition() const { return (uint32)MIN<uint64>(_fileSize > _position ? _fileSize - _position : 0, 0x7FFFFFFF); }

	// Make sure that at least minBytes follow the cursor, reading up to maxBytes when they do not.
	//
	// @return false when the file does not have as many bytes
	bool require(uint32 maxBytes, uint32 minBytes) {
		if (minBytes < _fill - _cursor)
			return true;

		_cursor = 0;

		const uint32 available = bytesAfterPosition();
		const uint32 readSize = MIN<uint32>(available >= maxBytes ? maxBytes : available, kWindowSize);
		if (readSize < minBytes)
			return false;

		readMpegBytes(_stream, _position, _buffer.data(), readSize);
		_fill = readSize;
		return true;
	}

private:
	Common::SeekableReadStream *_stream;
	uint64 _fileSize;
	uint64 _position;
	uint32 _cursor;
	uint32 _fill;
	Common::Array<byte> _buffer;
};

uint32 id3TagSize(const byte *data) {
	if (data[0] == 'I' && data[1] == 'D' && data[2] == '3' && data[3] != 0xFF && data[4] != 0xFF && data[6] < 0x80 && data[7] < 0x80 &&
			data[8] < 0x80 && data[9] < 0x80)
		return (uint32)(((data[6] << 21) | (data[7] << 14) | (data[8] << 7) | data[9]) + 10);

	return 0;
}

// A pack header: its marker bits tell the system stream of MPEG-1 from the program stream of MPEG-2
bool packHeaderKind(DetectionWindow &window, MpegStreamKind &kind) {
	if (!window.require(8, 8))
		return false;

	const byte marker = window.at()[4];
	if ((marker & 0xC0) == 0x40)
		kind = kMpegSystemStream2;
	else
		kind = (marker & 0xF0) == 0x20 ? kMpegSystemStream : kMpegNoStream;

	return true;
}

// A packet with no pack header before it: the packet is believed when a start code follows it. Its
// length is read as a little endian number.
bool packetKind(DetectionWindow &window, MpegStreamKind &kind) {
	if (!window.require(0x105B8, 0x80))
		return false;

	const byte *packet = window.at();
	const uint32 length = (uint32)packet[4] | ((uint32)packet[5] << 8);
	MpegStreamKind found = (packet[6] & 0xC0) == 0x80 ? kMpegSystemStream2 : kMpegSystemStream;

	if (!window.require(length + 14, length + 14))
		return false;

	const byte *end = window.at() + length + 6;
	const uint32 code = READ_BE_UINT32(end);
	if (code && (code & 0xFFFFFF00) != 0x100) {
		// a start code within eight bytes of where the packet ends makes it a packet as well
		bool foundCode = false;
		for (int delta = -1; delta >= -8 && !foundCode; delta--) {
			const uint32 nearby = READ_BE_UINT32(end + delta);
			foundCode = (nearby & 0xFFFFFF00) == 0x100 && nearby >= 0x1B9;
		}

		for (int delta = 1; delta <= 8 && !foundCode; delta++) {
			const uint32 nearby = READ_BE_UINT32(end + delta);
			foundCode = (nearby & 0xFFFFFF00) == 0x100 && nearby >= 0x1B9;
		}

		if (!foundCode)
			found = kMpegNoStream;
	}

	kind = found;
	return true;
}

// A sequence header: MPEG-2 has its extension in one of the places that follow it
bool sequenceHeaderKind(DetectionWindow &window, MpegStreamKind &kind) {
	if (!window.require(0x90, 0x90))
		return false;

	const byte *header = window.at();
	kind = kMpegVideoStream;
	if (READ_BE_UINT32(header + 12) == 0x1B5 || READ_BE_UINT32(header + 76) == 0x1B5 || READ_BE_UINT32(header + 140) == 0x1B5)
		kind = kMpegVideoStream2;

	return true;
}

// A frame of audio of layer I or II: a stream of sound when the frame that follows it is one too,
// or when it is the last of the file
bool audioFrameKind(DetectionWindow &window, MpegStreamKind &kind) {
	kind = kMpegNoStream;

	const uint32 bytesAfter = window.bytesAfterPosition();
	if (bytesAfter <= 4)
		return true;

	if (!window.require(4, 4))
		return false;

	// the header is the one before the window is asked for more: a window that is read again holds
	// the same bytes
	const byte *header = window.at();
	MpegAudioHeader parsed;
	if (!parseMpegAudioHeader(header, parsed) || parsed.layer == 3 || parsed.frameBytes > bytesAfter)
		return true;

	const MpegStreamKind found = parsed.mpeg1 ? kMpegAudioStream : kMpegAudioStream2;
	if (bytesAfter <= parsed.frameBytes + 4) {
		kind = found;
		return true;
	}

	if (!window.require(parsed.frameBytes + 4, parsed.frameBytes + 4))
		return false;

	const uint16 sync = (uint16)((header[parsed.frameBytes] << 8) | (header[parsed.frameBytes + 1] & 0xF6));
	if (sync == 0xFFF4 || sync == 0xFFF6)
		kind = found;

	return true;
}

}  // End of anonymous namespace

MpegDetection detectMpegStream(Common::SeekableReadStream *stream) {
	MpegDetection detection;
	const uint64 fileSize = (uint64)stream->size();
	uint32 piecesLeft = (uint32)MIN<uint64>(fileSize, kScanLimit);

	// the first word that is not zero, looked for in pieces
	byte piece[kPieceSize];
	uint64 pieceOffset = 0;
	uint64 scanStart = 0;
	for (bool found = false; !found;) {
		uint32 pieceSize = MIN<uint32>(piecesLeft, kPieceSize);
		pieceSize -= pieceSize % 4;

		if (readMpegBytes(stream, pieceOffset, piece, pieceSize) != pieceSize) {
			detection.streamError = pieceSize != 0;
			return detection;
		}

		for (uint32 word = 0; word < pieceSize && !found; word += 4) {
			if (piece[word] || piece[word + 1] || piece[word + 2] || piece[word + 3]) {
				found = true;
				scanStart = pieceOffset + word >= 4 ? pieceOffset + word - 4 : 0;
			}
		}

		if (found)
			break;

		if (piecesLeft <= kPieceSize)
			return detection;

		piecesLeft -= kPieceSize;
		pieceOffset += kPieceSize;
	}

	DetectionWindow window(stream);
	window.setPosition(scanStart);
	if (!window.require(24, 24))
		return detection;

	// the stream may follow a tag of ID3
	const uint64 searchStart = scanStart + id3TagSize(window.at());
	window.setPosition(searchStart);
	if (searchStart >= fileSize)
		return detection;

	const uint32 searchSize = MIN<uint32>((uint32)MIN<uint64>(fileSize - 4, 0x7FFFFFFF), kPieceSize);
	if (!window.require(searchSize, searchSize))
		return detection;

	// the first place where something has the shape of the start of a stream
	MpegStreamKind kind = kMpegNoStream;
	for (uint32 searched = 0; searched < searchSize; searched++) {
		const uint32 code = READ_BE_UINT32(window.at());
		bool answered = true;

		if (code == 0x1BA)
			answered = packHeaderKind(window, kind);
		else if (code >= 0x1C0 && code <= 0x1EF)
			answered = packetKind(window, kind);
		else if (code == 0x1B3)
			answered = sequenceHeaderKind(window, kind);
		else if (((code >> 16) & 0xFFF6) == 0xFFF4 || ((code >> 16) & 0xFFF6) == 0xFFF6)
			answered = audioFrameKind(window, kind);

		if (!answered)
			return detection;

		if (kind != kMpegNoStream) {
			detection.kind = kind;
			detection.start = window.position() + window.cursor();
			return detection;
		}

		window.advance();
	}

	return detection;
}

}  // End of namespace QuickTime
