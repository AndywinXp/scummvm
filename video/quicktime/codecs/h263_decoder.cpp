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

#include "video/quicktime/codecs/h263_decoder.h"

#include "common/util.h"

namespace QuickTime {

namespace {

// The code that starts a picture: 22 bits, the 17 bits of a start code and the five bits that stand
// for the picture
const uint32 kPictureStartCode = 32;
const uint kPictureStartBits = 22;

// The code that starts a group of blocks: sixteen zero bits and a one
const uint kGroupStartBits = 17;

// The size classes of the standard source formats
const int kFormatSubQcif = 1;
const int kFormatQcif = 2;
const int kFormatCif = 3;
const int kFormatExtended = 7;

// The row after the ones that are left when the groups of blocks do not come in order: the first
// one that is not done and at or after a place
int nextPendingRow(uint32 pending, int &searchStart, int lastRow) {
	int row = searchStart;
	if (row <= lastRow) {
		while (row <= lastRow && !((pending >> row) & 1))
			row++;

		searchStart = row;
	}

	return row;
}

} // End of anonymous namespace

void H263Plane::create(int width, int height, int border, byte fill) {
	_width = width;
	_height = height;
	_border = border;
	_stride = width + 2 * border;
	_origin = border * _stride + border;
	_data.resize((size_t)_stride * (height + 2 * border));
	memset(_data.data(), fill, _data.size());
}

bool H263Plane::holds(int x, int y, int width, int height) const {
	const int64 first = (int64)_origin + (int64)y * _stride + x;
	const int64 last = (int64)_origin + (int64)(y + height - 1) * _stride + x + width - 1;
	return first >= 0 && last < (int64)_data.size();
}

byte H263Plane::sample(int64 index) const {
	if (index < 0)
		index = 0;

	if (index >= (int64)_data.size())
		index = (int64)_data.size() - 1;

	return _data[(size_t)index];
}

void H263Plane::extendBorder() {
	for (int y = 0; y < _height; y++) {
		byte *row = at(0, y);
		memset(row - _border, row[0], _border);
		memset(row + _width, row[_width - 1], _border);
	}

	const byte *first = at(-_border, 0);
	const byte *last = at(-_border, _height - 1);
	for (int i = 1; i <= _border; i++) {
		memcpy(at(-_border, -i), first, _stride);
		memcpy(at(-_border, _height - 1 + i), last, _stride);
	}
}

H263Decoder::H263Decoder(int width, int height, const H263Behaviour &behaviour) : _behaviour(behaviour), _width(0), _height(0), _rows(0), _columns(0),
		_pictureSize(0), _work(0), _hasPicture(false), _quantizer(8), _groupHeader(0) {
	// the size class follows the size of the video, as the sample description gives it
	if (width > 176 || height > 144) {
		_pictureSize = kFormatCif;
		_width = 352;
		_height = 288;
		_rows = 18;
		_columns = 22;
	} else if (width > 128 || height > 96) {
		_pictureSize = kFormatQcif;
		_width = 176;
		_height = 144;
		_rows = 9;
		_columns = 11;
	} else {
		_pictureSize = kFormatSubQcif;
		_width = 128;
		_height = 96;
		_rows = 6;
		_columns = 8;
	}

	for (int i = 0; i < 2; i++) {
		_frames[i].plane[0].create(_width, _height, _behaviour.border, 0);
		_frames[i].plane[1].create(_width / 2, _height / 2, _behaviour.border / 2, 0x80);
		_frames[i].plane[2].create(_width / 2, _height / 2, _behaviour.border / 2, 0x80);
	}

	memset(_motion, 0, sizeof(_motion));
	memset(_types, 0, sizeof(_types));
	memset(_flags, 0, sizeof(_flags));
	memset(_quantizers, 0, sizeof(_quantizers));
	memset(&_mb, 0, sizeof(_mb));

	const size_t samples = (size_t)_frames[0].plane[0].size();
	_residual.resize(samples);
	_prediction.resize(samples);
}

void H263Decoder::extendReference() {
	// 3.0 fills the border of the frame that the picture is about to replace, so that the picture
	// is predicted from a border that is two pictures old
	H263Frame &frame = _frames[_behaviour.extendsWorkFrame ? _work : _work ^ 1];
	for (int i = 0; i < 3; i++)
		frame.plane[i].extendBorder();
}

bool H263Decoder::parseHeader() {
	// the start code can be anywhere in the data: it is looked for at every bit
	while (_bits.position() + kPictureStartBits <= _bits.limit() && _bits.peek(kPictureStartBits) != kPictureStartCode)
		_bits.skip(1);

	if (_bits.position() + kPictureStartBits > _bits.limit())
		return false;

	_bits.skip(kPictureStartBits);

	// the temporal reference
	_bits.skip(8);

	if (_behaviour.strictHeader) {
		if (_bits.get(2) != 2)
			return false;

		_bits.skip(3);
	} else {
		_bits.skip(5);
	}

	_header = PictureHeader();
	_header.sourceFormat = (int)_bits.get(3);
	if (_header.sourceFormat == kFormatExtended && _behaviour.strictHeader) {
		if (!parsePlusHeader())
			return false;

		_header.quantizer = (int)_bits.get(5);
	} else {
		_header.predicted = _bits.getBit() != 0;
		_header.unrestrictedVectors = _bits.getBit() != 0;
		_header.arithmeticCoding = _bits.getBit() != 0;
		_header.advancedPrediction = _bits.getBit() != 0;
		_header.pairedPictures = _bits.getBit() != 0;
		_header.quantizer = (int)_bits.get(5);

		// the earlier release leaves the bit of the continuous presence and what follows it unread
		const bool continuousPresence = _bits.getBit() != 0;
		if (_behaviour.strictHeader) {
			_header.continuousPresence = continuousPresence;
			if (continuousPresence)
				_bits.skip(2);
		}
	}

	// the second picture of a pair has a temporal reference and a quantizer of its own
	if (_header.pairedPictures)
		_bits.skip(5);

	// the extra bytes of the picture header are skipped
	while (_bits.getBit()) {
		_bits.skip(8);
		if (_bits.atEnd())
			break;
	}

	return true;
}

bool H263Decoder::parsePlusHeader() {
	// the extended type of the picture: a size, four options and then the type of the picture
	_header.extendedFormat = (int)_bits.get(3);
	if (_header.extendedFormat >= 4)
		return false;

	// only the first of the four options has an effect on the decoding
	_header.unrestrictedVectors = _bits.getBit() != 0;
	_bits.skip(3);

	// the other types of picture are decoded as pictures that are not predicted
	_header.predicted = _bits.get(3) == 1;
	return true;
}

bool H263Decoder::decodeFrame(const byte *data, uint32 size) {
	// the picture that was decoded last is what the new one is predicted from, whatever becomes of
	// the new one
	_work ^= 1;
	_bits.reset(data, size);

	if (!parseHeader())
		return false;

	if (_behaviour.strictHeader) {
		const int format = _header.sourceFormat == kFormatExtended ? _header.extendedFormat : _header.sourceFormat;
		if (format != _pictureSize)
			return false;
	}

	if (_header.arithmeticCoding)
		return false;

	if (_header.predicted && (_header.unrestrictedVectors || (_header.advancedPrediction && _behaviour.extendForAdvancedPrediction)))
		extendReference();

	_quantizer = _header.quantizer;

	// the predictions of the macroblocks of a picture with advanced prediction are added up in
	// these
	if (_header.advancedPrediction) {
		memset(_residual.data(), 0, _residual.size() * sizeof(int32));
		memset(_prediction.data(), 0, _prediction.size() * sizeof(int32));
	}

	if (decodeRows() != kOk)
		return false;

	_hasPicture = true;
	return true;
}

int H263Decoder::readGroupHeader(int &row) {
	bool found = _bits.get(kGroupStartBits) == 1;
	if (!found) {
		_bits.unget(kGroupStartBits);

		// the code is on a byte boundary, after the filling zeros of the group before
		const uint padding = _bits.bitsToByte();
		_bits.skip(padding);
		found = _bits.get(kGroupStartBits) == 1;
		if (!found) {
			_bits.unget(padding + kGroupStartBits);
			return 0;
		}
	}

	row = (int)_bits.get(5);

	// the number of the video source and the identifier of the picture
	if (_header.continuousPresence)
		_bits.skip(2);

	_bits.skip(2);
	_quantizer = (int)_bits.get(5);
	return 1;
}

void H263Decoder::concealRow(int row) {
	// a group number that the picture does not have has no macroblocks to conceal
	if (row < 0 || row >= _rows)
		return;

	for (int column = 0; column < _columns; column++) {
		clearVectors(row, column);
		_types[row + 1][column + 1] = _header.predicted ? kH263Inter : kH263Intra;
		copyMacroblock(row, column, true);
		markMacroblock(row, column, 1);
	}
}

bool H263Decoder::skipToGroupStart() {
	while (_bits.position() + kGroupStartBits <= _bits.limit()) {
		if (_bits.peek(kGroupStartBits) == 1)
			return true;

		_bits.skip(1);
	}

	return false;
}

bool H263Decoder::skipToGroupStartByBytes() {
	// Sixteen zero bits and a one: the bits are taken a byte at a time, and a byte with a one in it
	// tells where the zeros can begin again.
	do {
		const uint32 first = _bits.get(8);
		const uint32 second = _bits.get(8);

		if (second != 0) {
			_bits.unget(8);
		} else if (first == 0) {
			if (_bits.getBit() == 1)
				return true;

			_bits.unget(16);
		} else {
			uint shift = 1;
			if (first & 0x7F) {
				do {
					shift++;
				} while ((byte)(first << shift) != 0);
			}

			_bits.unget(16 - shift);
		}
	} while (_bits.position() < _bits.limit());

	return false;
}

bool H263Decoder::resynchronize() {
	if (_behaviour.byteScanResync) {
		// the search leaves the position after the zeros of the code, with the one still to be
		// read, which a header is not read from
		if (!skipToGroupStartByBytes())
			return false;

		_bits.unget(1);
	} else if (!skipToGroupStart()) {
		return false;
	}

	// a start code of a picture is not one of a group: the picture is over
	const uint32 code = _bits.get(22);
	if (code & 0x1F) {
		_bits.unget(22);
		return true;
	}

	return false;
}

int H263Decoder::decodeRowsByNumber() {
	const bool advanced = _header.advancedPrediction && _header.predicted;
	const int lastRow = _rows - 1;
	uint32 pending = (1u << _rows) - 1;
	int searchStart = 0;
	int row = 0;

	while (!_bits.atEnd()) {
		// the first group of blocks follows the header of the picture; the others have a header
		// that names the row, whether or not it was done
		if (row > 0)
			_groupHeader = readGroupHeader(row);

		// a number that the picture has no row for leaves nothing to decode
		int status = kUnusedGroup;
		if (row >= 0 && row < _rows) {
			status = decodeRow(row, advanced);
			if (advanced) {
				if (status != kOk)
					return status;

				overlapRow(row);
			}
		}

		pending &= ~(1u << (row & 31));
		if (status != kOk) {
			concealRow(row);

			// what follows is looked at from the next group; when there is none the rows that are
			// left are replaced
			bool concealRest = false;
			if (_bits.atEnd())
				concealRest = true;
			else if (pending)
				concealRest = !resynchronize();

			if (concealRest) {
				for (int rest = 0; rest < _rows; rest++) {
					if ((pending >> rest) & 1) {
						concealRow(rest);
						pending &= ~(1u << rest);
					}
				}
			}
		}

		row = nextPendingRow(pending, searchStart, lastRow);
		if (!pending)
			break;
	}

	return kOk;
}

int H263Decoder::decodeRows() {
	// 3.0 takes the groups as they come
	if (_behaviour.repeatsGroups)
		return decodeRowsByNumber();

	const bool advanced = _header.advancedPrediction && _header.predicted;
	const int lastRow = _rows - 1;
	uint32 pending = (1u << _rows) - 1;
	int searchStart = 0;
	int row = 0;

	while (pending && !_bits.atEnd()) {
		bool conceal = false;
		bool recover = false;

		// the first group of blocks follows the header of the picture; the others have a header of
		// their own, which may be left out
		if (row > 0)
			_groupHeader = readGroupHeader(row);

		if (_groupHeader && _behaviour.strictHeader && (_quantizer < 1 || _quantizer > 31))
			conceal = true;

		if (!conceal) {
			if (row >= 0 && row < _rows && ((pending >> row) & 1)) {
				const int status = decodeRow(row, advanced);
				if (advanced) {
					if (status != kOk)
						return status;

					overlapRow(row);
				}

				pending &= ~(1u << row);
				if (status == kOk) {
					row = nextPendingRow(pending, searchStart, lastRow);
					continue;
				}

				conceal = true;
			} else {
				// a group that is not expected: the rest of the data is looked at from the start of
				// a group
				row = 0;
				recover = true;
			}
		}

		if (conceal) {
			concealRow(row);
			recover = true;
		}

		if (recover) {
			bool concealRest = false;
			if (_bits.atEnd()) {
				concealRest = pending != 0;
			} else if (pending) {
				concealRest = !resynchronize();
			}

			if (concealRest) {
				for (int rest = 0; rest < _rows; rest++) {
					if ((pending >> rest) & 1) {
						concealRow(rest);
						pending &= ~(1u << rest);
					}
				}
			}

			row = nextPendingRow(pending, searchStart, lastRow);
		}
	}

	return kOk;
}

} // End of namespace QuickTime
