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

#include "video/quicktime/legacy/sound_device.h"

namespace QuickTimeLegacy {

namespace {

const int32 kDriftTolerance = 1843;  // bytes the device may be off before the rate moves
const int32 kDamping = 30;           // the correction is this part of the drift
const uint32 kLongWindow = 30000;    // milliseconds between two windows of measurement
const uint32 kShortWindow = 3000;
const int32 kMinimumInterval = 1000; // milliseconds the device has to have run before it is looked at

} // End of anonymous namespace

uint32 roundOutputRate(uint32 rate) {
	if (rate >= 16537)
		return rate >= 33075 ? 44100 : 22050;
	return 11025;
}

OutputRates evaluateOutputRates(const FixMath &math, uint32 sampleRate16, bool keepDevice16) {
	OutputRates rates;
	rates.rate = roundOutputRate(sampleRate16 >> 16);
	rates.ratio = math.fromInt8_24(rates.rate << 16, sampleRate16);
	rates.device16 = keepDevice16 ? (Fixed)(rates.rate << 16) : 0;
	return rates;
}

RateAdjuster::RateAdjuster(const FixMath &math) : _math(math), _measuring(false), _rate(0), _measuredRate(0), _idealPosition(0), _idealTime(0),
		_writtenBytes(0), _windowPositionOld(0), _windowTimeOld(0), _windowPosition(0), _windowTime(0), _longTermTime(0), _adjustments(0) {
}

void RateAdjuster::start(int32 position, uint32 time, int32 rate) {
	_measuring = true;
	_rate = rate;
	_measuredRate = rate;
	_idealPosition = position;
	_idealTime = time;
	_writtenBytes = 0;
	_windowPositionOld = position;
	_windowTimeOld = time;
	_windowPosition = position;
	_windowTime = time;
	_longTermTime = time;
	_adjustments = 0;
}

void RateAdjuster::stop() {
	_measuring = false;
}

void RateAdjuster::written(int32 bytes) {
	_writtenBytes += bytes;
}

void RateAdjuster::clearWritten() {
	_writtenBytes = 0;
}

bool RateAdjuster::adjust(int32 position, uint32 now, uint frameShift) {
	if (!_measuring)
		return false;

	// the original also works out a long term rate here and does nothing with it
	if (now - _longTermTime > kLongWindow)
		_longTermTime = now;

	const int32 sinceIdeal = (int32)(now - _idealTime);
	if (sinceIdeal <= kMinimumInterval)
		return false;

	// bytes the device should have played since the ideal point, against what it has played
	const int32 expected = _math.mulDiv(sinceIdeal, _rate, 1000) << frameShift;
	const int32 drift = (_idealPosition - position) + expected;
	if (drift <= kDriftTolerance && drift >= -kDriftTolerance)
		return false;

	const uint32 window = now - _windowTimeOld;
	const int32 measured = _math.mulDiv(1000, (int32)((uint32)(position - _windowPositionOld) >> frameShift), (int32)window);
	const int32 driftFrames = drift >> frameShift;
	const int32 correction = (driftFrames / kDamping) / (int32)(window / 6000 + 1);
	const int32 rate = measured - correction;

	if (window > kShortWindow)
		_measuredRate = measured;

	bool changed = false;
	if (rate != _rate && rate > 0) {
		_idealPosition += _writtenBytes;
		_idealTime += _math.mulDiv((int32)((uint32)_writtenBytes >> frameShift), 1000, _rate);
		_rate = rate;
		_adjustments++;
		_writtenBytes = 0;
		changed = true;
	}

	if (now - _windowTime > kLongWindow) {
		_windowTimeOld = _windowTime;
		_windowTime = now;
		_windowPositionOld = _windowPosition;
		_windowPosition = position;
	}
	return changed;
}

} // End of namespace QuickTimeLegacy
