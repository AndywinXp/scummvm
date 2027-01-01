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

#include "video/quicktime/modern/sound_rate.h"

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"

namespace QuickTimeModern {

namespace {

// The rate of 22254.54 Hz that the rate command of the sound channel counts in, 16.16
const uint32 kChannelRate = 0x56EE8BA3;

// A 16.16 product as 32 bit arithmetic gives it, cut off
uint32 mulFixedTruncated(uint32 a, uint32 b) {
	return (uint32)(((uint64)a * b) >> 16);
}

// A number of 32 unsigned bits over a rate, as a 16.16 quotient: a number with the top bit set is
// divided in two parts that fit
QuickTime::Fixed unsignedQuotient(uint32 value, uint32 divisor) {
	if ((int32)value >= 0)
		return QuickTime::fixDiv((int32)value, (int32)divisor);

	const QuickTime::Fixed rest = QuickTime::fixDiv((int32)(value - 0x7FFF0000u), (int32)divisor);
	return (QuickTime::Fixed)((uint32)rest + (uint32)QuickTime::fixDiv(0x7FFF0000, (int32)divisor));
}

} // End of anonymous namespace

bool entryRates(QuickTime::Fixed editRate, QuickTime::Fixed rateAbs, uint32 sourceRate16, EntryRates &rates) {
	int32 rate = (int32)mulFixedTruncated((uint32)editRate, (uint32)rateAbs);
	int32 sourceRate = (int32)sourceRate16;
	if (sourceRate < 0) {
		sourceRate = (int32)((uint32)sourceRate >> 1);
		rate *= 2;
	}

	int baseFrequency = 60;
	while (rate > 0x20000) {
		rate >>= 1;
		baseFrequency -= 12;
		if (baseFrequency < 0)
			baseFrequency = 0;
	}

	rates.rate16 = mulFixedTruncated((uint32)rate, (uint32)sourceRate);
	rates.multiplier = (QuickTime::Fixed)(0x10000 << ((60 - baseFrequency) / 12));
	return rates.rate16 != 0;
}

QuickTime::Fixed retunedMultiplier(QuickTime::Fixed editRate, QuickTime::Fixed rateAbs, uint32 sourceRate16, uint32 headerRate16) {
	const uint32 normalized = mulFixedTruncated((uint32)unsignedQuotient(sourceRate16, kChannelRate), (uint32)editRate);
	const uint32 wanted = mulFixedTruncated((uint32)rateAbs, normalized);
	if (headerRate16 == 0)
		return 0x10000;

	const uint64 product = (uint64)wanted * kChannelRate;
	return (QuickTime::Fixed)((uint32)(product >> 32) < headerRate16 ? (uint32)(product / headerRate16) : 0x7FFFFFFFu);
}

uint32 rateStepFor(uint32 sourceRate16, QuickTime::Fixed rateMultiplier, uint32 outputRate16) {
	if (outputRate16 == 0)
		return kLargestRateStep;

	const uint64 product = (uint64)sourceRate16 * (uint32)rateMultiplier;

	// A quotient that does not fit 32 bits is the largest number there is
	uint32 step = (uint32)(product >> 32) < outputRate16 ? (uint32)(product / outputRate16) : 0x7FFFFFFFu;
	if (step > kLargestRateStep)
		step = kLargestRateStep;

	return step;
}

LinearRateConverter::LinearRateConverter(bool interpolate, uint32 blockFrames) : _interpolate(interpolate), _blockFrames(blockFrames), _bits(16),
		_channels(1), _firstFrame(0), _position(0), _fraction(0), _havePrevious(false) {
	_previous[0] = _previous[1] = 0;
}

void LinearRateConverter::setFormat(uint8 bits, uint16 channels) {
	if (bits == _bits && channels == _channels)
		return;

	reset();
	_bits = bits;
	_channels = channels;
}

void LinearRateConverter::reset() {
	_data.clear();
	_stretches.clear();
	_blockEnds.clear();
	_pieceStarts.clear();
	_firstFrame = 0;
	_position = 0;
	_fraction = 0;
	_havePrevious = false;
	_previous[0] = _previous[1] = 0;
}

void LinearRateConverter::append(const int16 *samples, uint32 frames, const RateParameters &parameters) {
	if (frames == 0)
		return;

	Stretch stretch;
	stretch.first = totalFrames();
	stretch.step16 = parameters.step();
	_stretches.push_back(stretch);

	if (_blockFrames) {
		for (uint64 end = stretch.first + _blockFrames; end < stretch.first + frames; end += _blockFrames)
			_blockEnds.push_back(end);

		_blockEnds.push_back(stretch.first + frames);
	} else {
		_pieceStarts.push_back(stretch.first);
	}

	const uint32 first = _data.size();
	_data.resize(first + frames * _channels);
	memcpy(_data.data() + first, samples, frames * _channels * sizeof(int16));
}

uint32 LinearRateConverter::pendingFrames() const {
	const uint64 total = totalFrames();
	const uint64 position = !_blockEnds.empty() && _position >= _blockEnds[0] ? _blockEnds[0] : _position;
	return position < total ? (uint32)(total - position) : 0;
}

void LinearRateConverter::retune(const RateParameters &parameters) {
	settlePosition();
	stepAt(_position);
	if (!_stretches.empty())
		_stretches[0].step16 = parameters.step();
}

void LinearRateConverter::dropFrames() {
	_data.clear();
	_stretches.clear();
	_blockEnds.clear();
	_pieceStarts.clear();
	_firstFrame = 0;
	_position = 0;
}

void LinearRateConverter::takeUnused(Common::Array<int16> &frames) {
	settlePosition();
	const uint64 total = totalFrames();
	frames.clear();
	if (_position < total) {
		const uint32 first = (uint32)(_position - _firstFrame) * _channels;
		frames.resize(_data.size() - first);
		memcpy(frames.data(), _data.data() + first, frames.size() * sizeof(int16));
		_data.resize(first);
	}

	// What it has passed and the fraction stay: a sound that is appended later goes on from there
	while (_stretches.size() > 1 && _stretches.back().first >= totalFrames())
		_stretches.pop_back();

	while (!_blockEnds.empty() && _blockEnds.back() > totalFrames())
		_blockEnds.pop_back();
}

uint32 LinearRateConverter::stepAt(uint64 position) {
	while (_stretches.size() > 1 && _stretches[1].first <= position)
		_stretches.remove_at(0);

	return _stretches.empty() ? 0x10000 : _stretches[0].step16;
}

// Whether the position is after the first frame of the piece that it is in
bool LinearRateConverter::insidePiece() {
	while (_pieceStarts.size() > 1 && _pieceStarts[1] <= _position)
		_pieceStarts.remove_at(0);

	return !_pieceStarts.empty() && _position > _pieceStarts[0];
}

// What the position went past the end of a block is lost: the next block starts at its first frame,
// which can be before the position
void LinearRateConverter::settlePosition() {
	while (!_blockEnds.empty() && _position >= _blockEnds[0]) {
		_position = _blockEnds[0];
		_blockEnds.remove_at(0);
	}
}

// What the position has passed is not needed again, but the frame before it is; a position past the
// last frame keeps that one
void LinearRateConverter::dropPlayed() {
	const uint64 kept = 1;
	const uint64 position = MIN(_position, totalFrames());
	if (position <= _firstFrame + kept)
		return;

	const uint64 keep = position - kept;
	const uint32 drop = (uint32)(keep - _firstFrame);
	if (drop < 4096)
		return;

	_data.erase(_data.begin(), _data.begin() + (uint32)drop * _channels);
	_firstFrame += drop;
}

uint32 LinearRateConverter::generate(int16 *out, uint32 frames) {
	const uint64 total = totalFrames();
	uint32 made = 0;

	while (made < frames && _position < total) {
		settlePosition();
		if (_position >= total)
			break;

		const uint32 step = stepAt(_position);
		const bool interpolate = _interpolate && (step & 0xFFFF) != 0;
		const int16 *current = _data.data() + (uint32)(_position - _firstFrame) * _channels;

		// The frame before the position is the one of the piece when the position is inside it,
		// else the one that was kept; the first frame that is interpolated has itself before it
		if (interpolate && !_blockFrames && insidePiece()) {
			const int16 *before = current - _channels;
			for (uint c = 0; c < _channels; c++)
				_previous[c] = before[c];

			_havePrevious = true;
		} else if (interpolate && !_havePrevious) {
			for (uint c = 0; c < _channels; c++)
				_previous[c] = current[c];

			_havePrevious = true;
		}

		for (uint c = 0; c < _channels; c++) {
			if (!interpolate) {
				out[c] = current[c];
				continue;
			}

			// The fraction of the distance from the previous frame to the current one, cut off, in
			// 32 bit arithmetic
			const int32 difference = (int32)current[c] - (int32)_previous[c];
			const uint32 moved = (_fraction * (uint32)difference) >> 16;
			const uint32 value = (uint32)(int32)_previous[c] + moved;
			out[c] = _bits == 8 ? (int16)(uint8)value : (int16)(uint16)value;
		}

		out += _channels;
		made++;

		_fraction += step;
		const uint32 advance = _fraction >> 16;
		_position += advance;
		_fraction &= 0xFFFF;

		if (interpolate && advance) {
			const uint64 before = MIN<uint64>(_position - 1, total - 1);
			const int16 *passed = _data.data() + (uint32)(before - _firstFrame) * _channels;
			for (uint c = 0; c < _channels; c++)
				_previous[c] = passed[c];
		}
	}

	settlePosition();
	dropPlayed();
	return made;
}

} // End of namespace QuickTimeModern
