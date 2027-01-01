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

// The volume of the device (0..65535) of each of the 256 steps of the volume of a movie
const uint16 kDeviceVolumeSteps[256] = {
	0, 8191, 12983, 16383, 19020, 21175, 22997, 24575, 25967, 27212, 28339, 29367,
	30313, 31189, 32004, 32767, 33483, 34159, 34798, 35404, 35981, 36531, 37056, 37559,
	38041, 38505, 38951, 39381, 39796, 40196, 40584, 40959, 41323, 41675, 42018, 42351,
	42675, 42990, 43297, 43596, 43888, 44173, 44451, 44723, 44988, 45248, 45502, 45751,
	45995, 46233, 46468, 46697, 46922, 47143, 47360, 47573, 47782, 47988, 48190, 48388,
	48584, 48776, 48965, 49151, 49334, 49515, 49692, 49867, 50040, 50210, 50378, 50543,
	50706, 50867, 51025, 51182, 51337, 51489, 51640, 51788, 51935, 52080, 52223, 52365,
	52505, 52643, 52780, 52915, 53048, 53180, 53311, 53440, 53568, 53694, 53819, 53943,
	54065, 54187, 54307, 54425, 54543, 54660, 54775, 54889, 55002, 55114, 55225, 55335,
	55444, 55552, 55659, 55765, 55870, 55974, 56077, 56180, 56281, 56382, 56481, 56580,
	56678, 56776, 56872, 56968, 57063, 57157, 57250, 57343, 57435, 57526, 57617, 57707,
	57796, 57884, 57972, 58059, 58146, 58232, 58317, 58402, 58486, 58570, 58653, 58735,
	58817, 58898, 58979, 59059, 59138, 59217, 59296, 59374, 59452, 59529, 59605, 59681,
	59757, 59832, 59906, 59980, 60054, 60127, 60200, 60272, 60344, 60415, 60486, 60557,
	60627, 60697, 60766, 60835, 60903, 60972, 61039, 61107, 61174, 61240, 61306, 61372,
	61438, 61503, 61568, 61632, 61696, 61760, 61823, 61886, 61949, 62011, 62073, 62135,
	62196, 62257, 62318, 62379, 62439, 62499, 62558, 62617, 62676, 62735, 62793, 62852,
	62909, 62967, 63024, 63081, 63138, 63194, 63250, 63306, 63362, 63417, 63472, 63527,
	63582, 63636, 63690, 63744, 63797, 63851, 63904, 63957, 64009, 64062, 64114, 64166,
	64218, 64269, 64321, 64372, 64422, 64473, 64523, 64574, 64624, 64673, 64723, 64772,
	64821, 64870, 64919, 64968, 65016, 65064, 65112, 65160, 65207, 65255, 65302, 65349,
	65396, 65442, 65489, 65535
};

} // End of anonymous namespace

uint32 deviceGain(int16 volume, bool stepped) {
	int32 magnitude = volume < 0 ? -volume : volume;
	if (magnitude > 0xFF)
		magnitude = 0xFF;

	return stepped ? kDeviceVolumeSteps[magnitude] : (uint32)magnitude * 0x101u;
}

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
