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

#include "video/quicktime/codecs/svq3_decoder.h"

namespace QuickTime {

namespace {

// What the pictures hold before the first frame is decoded
const byte kInitialLuma = 88;
const byte kInitialChroma = 127;

// The largest picture a sequence header can describe has 4095 pixels on a side.
const int kMaxSize = 4096;

} // End of anonymous namespace

Svq3Decoder::Svq3Decoder(uint16 width, uint16 height)
		: _width(width), _height(height), _alignedWidth(0), _alignedHeight(0), _columns(0), _rows(0), _lumaStride(0), _chromaStride(0),
		_ready(false), _headerWidth(0), _headerHeight(0), _precisionCount(1), _reordered(false), _currentSlot(0), _outputSlot(0),
		_previousSlot(0), _lastReferenceSlot(0), _referenceValid(false), _frameCount(0), _firstSlice(true), _positionedSlices(false),
		_startMacroblock(0), _lastMacroblock(-1), _skipBidirectional(true), _pictureValid(false), _sliceType(kSvq3Intra),
		_newestNumber(0), _olderNumber(0), _distanceBetween(0), _distanceToCurrent(0), _past(nullptr), _future(nullptr), _frameNumber(0),
		_quantizer(0), _chromaQuantizer(0), _adaptiveQuantizer(false) {
	memset(_precisionCodes, 0, sizeof(_precisionCodes));
	if (width == 0 || height == 0 || width > kMaxSize || height > kMaxSize)
		return;

	_alignedWidth = 16 * ((width + 15) / 16);
	_alignedHeight = 16 * ((height + 15) / 16);
	_columns = _alignedWidth / 16;
	_rows = _alignedHeight / 16;
	_lumaStride = _alignedWidth;
	_chromaStride = _alignedWidth / 2;

	const uint lumaSize = _lumaStride * _alignedHeight;
	const uint chromaSize = _chromaStride * (_alignedHeight / 2);
	for (int i = 0; i < 3; i++) {
		_pictures[i].plane[0].resize(lumaSize);
		memset(_pictures[i].plane[0].data(), kInitialLuma, lumaSize);
		for (int p = 1; p < 3; p++) {
			_pictures[i].plane[p].resize(chromaSize);
			memset(_pictures[i].plane[p].data(), kInitialChroma, chromaSize);
		}
	}

	_intraModes.resize(_columns * 4, _rows * 4);
	_decoded.resize(_columns * 4, _rows * 4);
	_refs.resize(_columns * 4, _rows * 4);
	_forwardRefs.resize(_columns * 4, _rows * 4);
	_backwardRefs.resize(_columns * 4, _rows * 4);
	_motion.resize(_columns * 4, _rows * 4);
	_forwardMotion.resize(_columns * 4, _rows * 4);
	_backwardMotion.resize(_columns * 4, _rows * 4);
	_partitions.resize(_columns * _rows);
	memset(_partitions.data(), 0, _partitions.size());
}

Svq3Decoder::~Svq3Decoder() {
}

Svq3Frame Svq3Decoder::output() const {
	Svq3Frame frame;
	if (!_alignedWidth)
		return frame;

	const Picture &picture = _pictures[_outputSlot];
	frame.y = picture.plane[0].data();
	frame.cb = picture.plane[1].data();
	frame.cr = picture.plane[2].data();
	frame.lumaStride = _lumaStride;
	frame.chromaStride = _chromaStride;
	frame.width = _width;
	frame.height = _height;
	return frame;
}

bool Svq3Decoder::decodeFrame(const byte *data, uint32 size) {
	_frameCount++;
	if (!_ready || !data || size == 0)
		return false;

	const bool shown = decodeUnits(data, size);
	_skipBidirectional = false;
	return shown;
}

bool Svq3Decoder::decodeUnits(const byte *data, uint32 size) {
	_firstSlice = true;
	_pictureValid = false;
	_startMacroblock = 0;
	_lastMacroblock = -1;

	bool anySlice = false;
	uint32 pos = 0;
	Unit unit;
	while (pos < size) {
		if (!readUnit(data, size, pos, unit))
			return false;

		if (unit.kind == kUnitEnd)
			break;

		if (unit.kind == kUnitSlice) {
			const SliceResult result = decodeSlice(unit);
			if (result == kSliceFailed)
				return false;

			// A picture that is not decoded leaves the one that is shown as it was
			if (result == kSliceStop)
				return true;

			anySlice = true;
		}

		pos = unit.next;
	}

	if (!anySlice)
		return false;

	finishFrame();
	return true;
}

Svq3Decoder::SliceResult Svq3Decoder::decodeSlice(const Unit &unit) {
	_bits.reset(unit.payload.data(), unit.payload.size());

	SliceHeader header;
	if (!readSliceHeader(unit.type, header))
		return kSliceFailed;

	// Every slice of a frame is of the same kind; the pictures that were chosen for the first one
	// are the ones the others use.
	if (!_firstSlice && header.type != _sliceType)
		return kSliceFailed;

	_sliceType = header.type;
	_frameNumber = header.frameNumber;
	_quantizer = header.quantizer;
	_chromaQuantizer = kSvq3ChromaQuantizer[_quantizer];
	_adaptiveQuantizer = header.adaptiveQuantizer;
	_decoded.clear();

	bool decoded = false;
	switch (header.type) {
	case kSvq3Predicted:
		decoded = decodePredictedSlice();
		break;
	case kSvq3Bidirectional:
		if (!_reordered)
			return kSliceFailed;

		if (_skipBidirectional)
			return kSliceStop;

		// A picture that is not due is left out, and the next slice of the frame can still be the
		// first one that is decoded.
		if (!isBidirectionalDue())
			return kSliceDone;

		decoded = decodeBidirectionalSlice();
		break;
	case kSvq3Intra:
		decoded = decodeIntraSlice();
		break;
	default:
		break;
	}

	_firstSlice = false;
	return decoded ? kSliceDone : kSliceFailed;
}

bool Svq3Decoder::readSliceHeader(int unitType, SliceHeader &header) {
	header.type = (int)MIN<uint32>(_bits.readCode(), 255);
	if (unitType == 2) {
		// This slice says where it starts, in as many bits as the macroblocks of a picture need.
		const int total = _columns * _rows;
		uint count = 6;
		for (int limit = 63; limit < total; limit = 2 * limit + 1)
			count++;

		_startMacroblock = (int)_bits.readBits(count);
		_positionedSlices = true;
		if (_startMacroblock >= total)
			return false;
	} else if (_bits.readBit()) {
		// An encrypted slice
		return false;
	}

	header.frameNumber = (int)_bits.readBits(8);
	header.quantizer = (int)_bits.readBits(5);
	header.adaptiveQuantizer = _bits.readBit() != 0;
	_bits.skipBits(1);
	if (_bits.readBit())
		return false; // the macroblocks have the extra data of an alpha channel

	_bits.skipBits(2);
	while (_bits.readBit())
		_bits.skipBits(8);

	return !_bits.overrun();
}

bool Svq3Decoder::decodeIntraSlice() {
	if (_headerWidth != _width || _headerHeight != _height)
		return false;

	if (_firstSlice) {
		advanceBuffers(kSvq3Intra);
		selectPictures(false);
	}

	_intraModes.clear();
	_motion.clear();
	const int first = _positionedSlices ? _startMacroblock : 0;
	copySkippedIntra(_lastMacroblock, first);
	if (!decodeMacroblocks(first))
		return false;

	if (_firstSlice && _frameNumber != _newestNumber) {
		_olderNumber = _newestNumber;
		_newestNumber = _frameNumber;
	}

	_pictureValid = true;
	return true;
}

bool Svq3Decoder::decodePredictedSlice() {
	if (_firstSlice) {
		advanceBuffers(kSvq3Predicted);
		selectPictures(false);
	}

	_intraModes.clear();
	_refs.clear();
	const int first = _positionedSlices ? _startMacroblock : 0;
	copySkippedPredicted(_lastMacroblock, first);
	if (!decodeMacroblocks(first))
		return false;

	if (_firstSlice) {
		_olderNumber = _newestNumber;
		_newestNumber = _frameNumber;
	}

	_pictureValid = true;
	return true;
}

bool Svq3Decoder::isBidirectionalDue() const {
	// The frame numbers count modulo 256. A picture shown between the two references has a number
	// before the newest reference, except for the numbers that wrapped around; a picture that does
	// not is not decoded.
	const bool before = _frameNumber < _newestNumber || (_frameNumber > 250 && _newestNumber < 5);
	const bool notWrapped = _frameNumber >= 5 || _newestNumber <= 250;
	return before && notWrapped;
}

bool Svq3Decoder::decodeBidirectionalSlice() {
	if (_firstSlice) {
		advanceBuffers(kSvq3Bidirectional);
		selectPictures(true);
		computeTemporalDistances();
	}

	_intraModes.clear();
	_forwardRefs.clear();
	_backwardRefs.clear();
	const int first = _positionedSlices ? _startMacroblock : 0;
	copySkippedBidirectional(_lastMacroblock, first);
	if (!decodeMacroblocks(first))
		return false;

	_pictureValid = true;
	return true;
}

void Svq3Decoder::finishFrame() {
	if (!_pictureValid)
		return;

	const int total = _columns * _rows;
	switch (_sliceType) {
	case kSvq3Predicted:
		copySkippedPredicted(_lastMacroblock, total);
		break;
	case kSvq3Bidirectional:
		copySkippedBidirectional(_lastMacroblock, total);
		break;
	default:
		copySkippedIntra(_lastMacroblock, total);
		svq3DeblockPlane(currentPlane(0), _alignedWidth, _alignedHeight, _lumaStride, _quantizer);
		svq3DeblockPlane(currentPlane(1), _alignedWidth / 2, _alignedHeight / 2, _chromaStride, _chromaQuantizer);
		svq3DeblockPlane(currentPlane(2), _alignedWidth / 2, _alignedHeight / 2, _chromaStride, _chromaQuantizer);

		// The first frame of a sequence is shown even when the pictures are reordered.
		if (_frameCount == 1)
			_outputSlot = _currentSlot;

		break;
	}
}

void Svq3Decoder::advanceBuffers(int pictureType) {
	if (pictureType == kSvq3Bidirectional) {
		// The B picture goes to the third buffer and is shown at once; the references stay.
		_outputSlot = 2;
		if (_currentSlot != 2) {
			_previousSlot = _currentSlot;
			_currentSlot = 2;
		}

		return;
	}

	// A reference picture is decoded over the older of the two reference buffers.
	if (_currentSlot == 2)
		_currentSlot = _previousSlot;

	_currentSlot ^= 1;
	if (!_reordered) {
		_outputSlot = _currentSlot;
	} else if (_referenceValid) {
		// With reordered pictures the one that is shown is the previous reference.
		_outputSlot = _lastReferenceSlot;
		_lastReferenceSlot = _currentSlot;
	} else {
		_referenceValid = true;
		_lastReferenceSlot = _currentSlot;
		_outputSlot = _currentSlot;
	}
}

int Svq3Decoder::referenceSlot(int which) const {
	if (_currentSlot != 2)
		return _currentSlot ^ 1;

	return which == 0 ? _previousSlot ^ 1 : _previousSlot;
}

void Svq3Decoder::selectPictures(bool bidirectional) {
	_past = &_pictures[referenceSlot(0)];
	_future = bidirectional ? &_pictures[referenceSlot(1)] : nullptr;
}

void Svq3Decoder::computeTemporalDistances() {
	// How many frames lie between the two references and between the older one and this picture
	if (_newestNumber >= 5 || _olderNumber <= 250) {
		_distanceBetween = _newestNumber - _olderNumber;
		_distanceToCurrent = _frameNumber - _olderNumber;
	} else {
		_distanceBetween = _newestNumber - _olderNumber + 256;
		_distanceToCurrent = _frameNumber >= 5 ? _frameNumber - _olderNumber : _frameNumber - _olderNumber + 256;
	}
}

void Svq3Decoder::copyMacroblock(int x, int y, const Picture &from) {
	Picture &to = _pictures[_currentSlot];
	for (int row = 0; row < 16; row++)
		memcpy(to.plane[0].data() + (y + row) * _lumaStride + x, from.plane[0].data() + (y + row) * _lumaStride + x, 16);

	for (int p = 1; p < 3; p++) {
		for (int row = 0; row < 8; row++)
			memcpy(to.plane[p].data() + (y / 2 + row) * _chromaStride + x / 2, from.plane[p].data() + (y / 2 + row) * _chromaStride + x / 2, 8);
	}
}

void Svq3Decoder::copySkippedIntra(int last, int end) {
	if (!_positionedSlices)
		return;

	// The macroblocks between two slices repeat the macroblock above, or the reference picture in
	// the first row.
	for (int macroblock = last + 1; macroblock < end; macroblock++) {
		const int x = 16 * (macroblock % _columns);
		const int y = 16 * (macroblock / _columns);
		if (y == 0) {
			copyMacroblock(x, y, *_past);
			continue;
		}

		Picture &picture = _pictures[_currentSlot];
		for (int row = 0; row < 16; row++)
			memcpy(picture.plane[0].data() + (y + row) * _lumaStride + x, picture.plane[0].data() + (y - 16 + row) * _lumaStride + x, 16);

		for (int p = 1; p < 3; p++) {
			for (int row = 0; row < 8; row++)
				memcpy(picture.plane[p].data() + (y / 2 + row) * _chromaStride + x / 2, picture.plane[p].data() + (y / 2 - 8 + row) * _chromaStride + x / 2, 8);
		}
	}
}

void Svq3Decoder::copySkippedPredicted(int last, int end) {
	if (!_positionedSlices)
		return;

	// The macroblocks between two slices move like the macroblock of the picture before.
	for (int macroblock = last + 1; macroblock < end; macroblock++) {
		const int x = 16 * (macroblock % _columns);
		const int y = 16 * (macroblock / _columns);
		const Motion &motion = _motion.at(x / 4, y / 4);
		compensateFull(*_past, x, y, 16, 16, sixthsToPixels(motion.x), sixthsToPixels(motion.y));
	}
}

void Svq3Decoder::copySkippedBidirectional(int last, int end) {
	if (!_positionedSlices || last + 1 >= end)
		return;

	// The macroblocks between two slices move like the macroblock of the next reference, scaled by
	// the distances in time.
	for (int macroblock = last + 1; macroblock < end; macroblock++) {
		const int x = 16 * (macroblock % _columns);
		const int y = 16 * (macroblock / _columns);
		const Motion &motion = _motion.at(x / 4, y / 4);
		const int scaledX = divideOrZero(_distanceToCurrent * 8 * motion.x, _distanceBetween);
		const int scaledY = divideOrZero(_distanceToCurrent * 8 * motion.y, _distanceBetween);
		compensateFull(*_past, x, y, 16, 16, eighthsToPixels(scaledX), eighthsToPixels(scaledY));
	}
}

} // End of namespace QuickTime
