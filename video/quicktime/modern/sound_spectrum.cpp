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

#include "video/quicktime/modern/sound_spectrum.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

const int32 kParamErr = -50;

// The 16.16 numbers of the bands that a new analysis has: 200, 400, 800, 1600, 3200, 6400, 12800 and 21000 Hz
const uint32 kStartBands[8] = {0x00C80000u, 0x01900000u, 0x03200000u, 0x06400000u, 0x0C800000u, 0x19000000u, 0x32000000u, 0x52080000u};

// value * multiplier / divisor in 64 bits; the largest number when the answer does not fit
uint32 mulDiv(uint32 value, uint32 multiplier, uint32 divisor) {
	if (divisor != 0) {
		const uint64 product = (uint64)value * multiplier;
		if ((uint32)(product >> 32) < divisor)
			return (uint32)(product / divisor);
	}

	return 0x7FFFFFFFu;
}

// A byte of an 8 bit sound as the 16 bit number that the analysis works on: unsigned turned to signed, and the byte written
// in both halves
int16 widenByte(uint8 sample) {
	const uint8 flipped = (uint8)(sample ^ 0x80);
	return (int16)(uint16)((flipped << 8) | flipped);
}

} // End of anonymous namespace

SoundSpectrum::SoundSpectrum() : _version(QuickTime::kVersion4_12), _on(false), _changed(false), _rate16(0), _channels(1), _bandCount(0),
		_cachedBandCount(0), _cachedRate16(0), _frames(0) {
	memset(_frequency, 0, sizeof(_frequency));
	memset(_bin, 0, sizeof(_bin));
	memset(_transform, 0, sizeof(_transform));
	memset(_window, 0, sizeof(_window));
	memset(_history, 0, sizeof(_history));
	memset(_power, 0, sizeof(_power));
	memset(_levels, 0, sizeof(_levels));
}

void SoundSpectrum::setVersion(QuickTime::Version version) {
	_version = version;
}

int SoundSpectrum::maxBands() const {
	return _version >= QuickTime::kVersion5_02 ? kMaxBands : 8;
}

void SoundSpectrum::setOn(bool on) {
	if (!on) {
		_on = false;
		return;
	}

	if (_on)
		return;

	memset(_frequency, 0, sizeof(_frequency));
	memset(_bin, 0, sizeof(_bin));
	memset(_transform, 0, sizeof(_transform));
	memset(_history, 0, sizeof(_history));
	memset(_power, 0, sizeof(_power));
	memset(_levels, 0, sizeof(_levels));
	_cachedBandCount = 0;
	_cachedRate16 = 0;
	_frames = 0;

	// The window is a raised cosine, the half of it that the analysis reads, in 15 bit fixed point
	for (int i = 0; i <= kPoints / 2; i++)
		_window[i] = (int16)(0x4000 - kSpectrumSineTable[256 + 2 * i]);

	_bandCount = 8;
	for (int i = 0; i < 8; i++)
		_frequency[i] = kStartBands[i];

	_on = true;
	_changed = true;
}

int32 SoundSpectrum::setBands(int16 count, const uint32 *frequencies) {
	if (count > maxBands())
		return kParamErr;

	if (!_on)
		return kParamErr;

	_bandCount = count;
	for (int i = 0; i < count; i++)
		_frequency[i] = frequencies[i];

	_changed = true;
	return 0;
}

int32 SoundSpectrum::bands(Common::Array<uint32> &frequencies) const {
	frequencies.clear();
	if (!_on)
		return kParamErr;

	for (int i = 0; i < _bandCount; i++)
		frequencies.push_back(_frequency[i]);

	return 0;
}

void SoundSpectrum::startSound(uint32 rate16) {
	_rate16 = rate16;
	_changed = true;
}

// The last bin of each band: the bin of its frequency, the first bin when the frequency is below the first, the last one
// when it is above half the rate of the sound
void SoundSpectrum::updateBins() {
	_changed = false;
	if (_bandCount == _cachedBandCount && _rate16 == _cachedRate16)
		return;

	const uint32 firstBinFrequency = mulDiv(_rate16, 1, kPoints);
	for (int i = 0; i < _bandCount; i++) {
		const uint32 frequency = _frequency[i];
		if (frequency < firstBinFrequency)
			_bin[i] = 1;
		else if (frequency > (_rate16 >> 1))
			_bin[i] = kPoints / 2 - 1;
		else
			_bin[i] = MIN<int32>((int32)mulDiv(frequency, kPoints, _rate16), kPoints / 2 - 1);
	}

	_cachedBandCount = _bandCount;
	_cachedRate16 = _rate16;
}

// The frames that the chain hands on are kept as they are, up to 512; what was kept before moves to the start. The
// frames are counted where a place of the history is meant, also for two channels.
void SoundSpectrum::store(const int16 *block, uint8 bits, uint16 channels, uint32 remaining, uint32 maxFrames) {
	if (_changed)
		updateBins();

	_channels = channels;
	int32 count = (int32)MIN<uint32>(remaining, kPoints);
	int32 frames = (int32)maxFrames;
	if (frames >= (int16)count)
		frames = (int16)count;

	int16 kept = _frames;
	if (_frames >= kPoints - (int16)frames)
		kept = (int16)(kPoints - frames);

	if (kept > 0 && (int16)frames != 0)
		memmove(_history, &_history[_frames - kept], 2 * (uint32)kept);

	int16 *destination = &_history[kept];
	for (int32 i = 0; i < (int16)frames; i++) {
		if (bits == 8) {
			destination[i * channels] = widenByte((uint8)block[i * channels]);
			if (channels == 2)
				destination[2 * i + 1] = widenByte((uint8)block[2 * i + 1]);
		} else {
			destination[i * channels] = block[i * channels];
			if (channels == 2)
				destination[2 * i + 1] = block[2 * i + 1];
		}
	}

	_frames = (int16)(frames + kept);
}

void SoundSpectrum::append(const int16 *filtered, uint32 frames, uint16 channels) {
	if (_changed)
		updateBins();

	_channels = channels;
	int16 count = (int16)MIN<uint32>(frames, kPoints);
	int16 kept = _frames;
	if (_frames >= kPoints - count)
		kept = (int16)(kPoints - count);

	if (kept > 0)
		memmove(_history, &_history[_frames - kept], 2 * (uint32)kept * channels);

	memcpy(&_history[kept], filtered, 2 * (uint32)count * channels);
	_frames = (int16)(count + kept);
}

void SoundSpectrum::clear() {
	if (!_on)
		return;

	memset(_levels, 0, sizeof(_levels));
	_frames = 0;
}

int32 SoundSpectrum::levels(Common::Array<uint8> &levels) {
	levels.clear();
	if (!_on)
		return kParamErr;

	analyze();
	for (int i = 0; i < _bandCount; i++)
		levels.push_back(_levels[i]);

	return 0;
}

void SoundSpectrum::analyze() {
	if (_frames != kPoints)
		return;

	applyWindow();
	powerSpectrum();
	bandLevels();
}

// The window is applied to the first and the last half of the history: the frame at i and at 512 - i take the same number
// of the window. A sound of two channels is mixed into one by the words of the channel that the history holds.
void SoundSpectrum::applyWindow() {
	if (_channels == 1) {
		_transform[0] = (int16)((_window[0] * _history[0] + 0x4000) >> 15);
		for (int i = 1; i < kPoints / 2; i++) {
			_transform[i] = (int16)((_window[i] * _history[i] + 0x4000) >> 15);
			_transform[kPoints - i] = (int16)((_window[i] * _history[kPoints - i] + 0x4000) >> 15);
		}

		_transform[kPoints / 2] = (int16)((_history[kPoints / 2] * _window[kPoints / 2] + 0x4000) >> 15);
		return;
	}

	_transform[0] = (int16)(((uint32)(2 * (int32)_window[0] * (int32)_history[0]) + 0x8000u) >> 16);
	for (int i = 1; i < kPoints / 2; i++) {
		_transform[i] = (int16)(((uint32)(2 * (int32)_window[i] * (int32)_history[2 * i]) + 0x8000u) >> 16);
		_transform[kPoints - i] = (int16)(((uint32)(2 * (int32)_window[i] * (int32)_history[2 * kPoints + 1 - 2 * i]) + 0x8000u) >> 16);
	}

	_transform[kPoints / 2] = (int16)(((uint32)(2 * (int32)_history[kPoints] * (int32)_window[kPoints / 2]) + 0x8000u) >> 16);
}

// The transform of 256 complex numbers in 16 bit fixed point: the numbers are put in the order of their bits turned round, then
// combined in steps that halve them, so that the result is not larger than the numbers were
void SoundSpectrum::fft(int32 complexCount) {
	int16 *data = _transform;
	const int32 valueCount = 2 * complexCount;
	int32 reversed = 0;

	for (int32 position = 0; position < valueCount; position += 2) {
		if (reversed > position) {
			SWAP(data[reversed], data[position]);
			SWAP(data[reversed + 1], data[position + 1]);
		}

		int32 step = complexCount;
		while (step >= 2) {
			if (reversed <= step - 1)
				break;

			reversed -= step;
			step /= 2;
		}

		reversed += step;
	}

	int32 half = 2;
	int32 tableStep = 512;
	while (valueCount > half) {
		int32 angle = 256;
		int16 cosine = 0x4000;
		int16 sine = 0;
		const int32 span = 2 * half;

		for (int32 offset = 0; offset < half; offset += 2) {
			for (int32 group = offset; group < valueCount; group += span) {
				int16 *top = &data[group];
				int16 *bottom = &data[group + half];
				const int32 bottomReal = bottom[0];
				const int32 bottomImaginary = bottom[1];
				const int32 rotatedImaginary = (cosine * bottomImaginary + sine * bottomReal + 0x4000) >> 15;
				const int32 rotatedReal = (cosine * bottomReal - sine * bottomImaginary + 0x4000) >> 15;
				const int32 topReal = (top[0] + 1) >> 1;
				const int32 topImaginary = (top[1] + 1) >> 1;

				bottom[0] = (int16)(topReal - rotatedReal);
				bottom[1] = (int16)(topImaginary - rotatedImaginary);
				top[0] = (int16)(rotatedReal + topReal);
				top[1] = (int16)(rotatedImaginary + topImaginary);
			}

			angle += tableStep;
			cosine = kSpectrumSineTable[(int16)angle];
			sine = kSpectrumSineTable[(int16)(angle - 256)];
		}

		tableStep = (int16)tableStep >> 1;
		half = span;
	}
}

// The transform of 512 real numbers goes through the transform of 256 complex ones; the two halves that it mixes are
// split with the factors of the split table, and the power of each bin is the sum of the squares, scaled down
void SoundSpectrum::powerSpectrum() {
	const int32 complexCount = kPoints / 2;
	int16 *data = _transform;

	fft(complexCount);
	for (int32 i = 0; i < 2 * complexCount; i++)
		data[i] = (int16)(data[i] * 2);

	const int32 pairs = (complexCount - 2) >> 1;
	for (int32 m = 0; m < pairs; m++) {
		const int32 low = m + 1;
		const int32 high = complexCount - 1 - m;
		const int32 lowImaginary = data[2 * low + 1];
		const int32 highImaginary = data[2 * high + 1];
		const int32 lowReal = data[2 * low];
		const int32 highReal = data[2 * high];
		const int16 cosine = kSpectrumSplitTable[m];
		const int16 sine = kSpectrumSplitTable[127 - 1 - m];
		const int32 sumReal = (lowReal + highReal + 1) >> 1;
		const int32 differenceImaginary = (lowImaginary - highImaginary + 1) >> 1;
		const int16 sumImaginary = (int16)((lowImaginary + highImaginary + 1) >> 1);
		const int16 differenceReal = (int16)((highReal - lowReal - 1) >> 1);
		const int32 rotatedReal = (sumImaginary * cosine - differenceReal * sine + 0x2000) >> 14;
		const int32 rotatedImaginary = (sine * sumImaginary + differenceReal * cosine + 0x2000) >> 14;

		data[2 * low] = (int16)(rotatedReal + sumReal);
		data[2 * high] = (int16)(sumReal - rotatedReal);
		data[2 * low + 1] = (int16)(rotatedImaginary + differenceImaginary);
		data[2 * high + 1] = (int16)(rotatedImaginary - differenceImaginary);
	}

	const int16 real = data[0];
	const int16 imaginary = data[1];
	data[0] = (int16)(real + imaginary);
	data[1] = (int16)(real - imaginary);

	for (int32 i = 1; i < complexCount; i++) {
		const int32 re = data[2 * i];
		const int32 im = data[2 * i + 1];
		_power[i] = (int32)((uint32)(re * re) + (uint32)(im * im)) >> 4;
	}
}

// The level of a band is the logarithm of the sum of the power of its bins, counted from a floor that rises by one for each
// band, times 20: the bands are measured against the power that a flat spectrum would have in them. The release 4.1.2 takes the
// whole number of the logarithm, 5.02 the logarithm itself.
void SoundSpectrum::bandLevels() {
	const bool exact = _version >= QuickTime::kVersion5_02;
	int32 firstBin = 1;
	int32 threshold = 9;

	for (int32 band = 0; band < _bandCount; band++, threshold--) {
		const int32 lastBin = _bin[band];

		if (firstBin >= kPoints / 2) {
			_levels[band] = 0;
			continue;
		}

		if (firstBin > lastBin)
			firstBin = lastBin;

		uint32 sum = 0;
		for (int32 bin = firstBin; bin <= lastBin; bin++)
			sum += (uint32)_power[bin];

		firstBin = lastBin + 1;
		if (!((double)(int32)sum > 1.0)) {
			_levels[band] = 0;
			continue;
		}

		const double logarithm = log((double)(int32)sum);
		if (exact) {
			if (!(logarithm >= (double)threshold)) {
				_levels[band] = 0;
				continue;
			}

			const double level = (logarithm - 9.0 + (double)band) * 20.0;
			_levels[band] = level > 255.0 ? 0xFF : (uint8)(int64)level;
		} else {
			const int32 whole = (int32)(int64)logarithm;
			if ((int16)whole < threshold) {
				_levels[band] = 0;
				continue;
			}

			const int32 level = 20 * (band + whole - 9);
			_levels[band] = (int16)level <= 255 ? (uint8)level : 0xFF;
		}
	}
}

} // End of namespace QuickTimeModern
