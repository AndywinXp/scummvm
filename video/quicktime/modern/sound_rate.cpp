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

namespace QuickTimeModern {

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

LinearRateConverter::LinearRateConverter(bool interpolate) : _interpolate(interpolate), _bits(16), _channels(1), _firstFrame(0), _position(0),
		_fraction(0) {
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
	_firstFrame = 0;
	_position = 0;
	_fraction = 0;
}

void LinearRateConverter::append(const int16 *samples, uint32 frames, const RateParameters &parameters) {
	if (frames == 0)
		return;

	Stretch stretch;
	stretch.first = totalFrames();
	stretch.step16 = parameters.step();
	_stretches.push_back(stretch);

	const uint32 first = _data.size();
	_data.resize(first + frames * _channels);
	memcpy(_data.data() + first, samples, frames * _channels * sizeof(int16));
}

uint32 LinearRateConverter::pendingFrames() const {
	const uint64 total = totalFrames();
	return _position < total ? (uint32)(total - _position) : 0;
}

uint32 LinearRateConverter::stepAt(uint64 position) {
	while (_stretches.size() > 1 && _stretches[1].first <= position)
		_stretches.remove_at(0);

	return _stretches.empty() ? 0x10000 : _stretches[0].step16;
}

// What the position has passed is not needed again, but the frame before it is
void LinearRateConverter::dropPlayed() {
	if (_position <= _firstFrame + 1)
		return;

	const uint64 keep = _position - 1;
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
		const uint32 step = stepAt(_position);
		const bool interpolate = _interpolate && (step & 0xFFFF) != 0;
		const int16 *current = _data.data() + (uint32)(_position - _firstFrame) * _channels;
		const int16 *previous = _data.data() + (uint32)((_position == 0 ? 0 : _position - 1) - _firstFrame) * _channels;

		for (uint c = 0; c < _channels; c++) {
			if (!interpolate) {
				out[c] = current[c];
				continue;
			}

			// The fraction of the distance from the previous frame to the current one, cut off, in 32 bit arithmetic
			const int32 difference = (int32)current[c] - (int32)previous[c];
			const uint32 moved = (_fraction * (uint32)difference) >> 16;
			const uint32 value = (uint32)(int32)previous[c] + moved;
			out[c] = _bits == 8 ? (int16)(uint8)value : (int16)(uint16)value;
		}

		out += _channels;
		made++;

		_fraction += step;
		_position += _fraction >> 16;
		_fraction &= 0xFFFF;
	}

	dropPlayed();
	return made;
}

} // End of namespace QuickTimeModern
