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

#include "video/quicktime/modern/sound_mp3_conceal.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

// A third and 1e-9, as floats
const float kOneThird = 0.33333334f;
const float kRandomScale = 9.9999997e-10f;

// The generator is the subtractive method of Knuth
const int kRandomModulus = 1000000000;
const int kRandomSeedBase = 161803398;

} // End of anonymous namespace

Mp3Concealment::Mp3Concealment() {
	memset(_randomTable, 0, sizeof(_randomTable));
	_randomNext = 0;
	_randomLagged = 0;
	reset();
}

void Mp3Concealment::clearEntry(Entry &entry) {
	memset(&entry.granule, 0, sizeof(entry.granule));
	memset(entry.spectrum, 0, sizeof(entry.spectrum));
	memset(entry.bandEnergy, 0, sizeof(entry.bandEnergy));
	entry.bandEnergyValid = false;
}

void Mp3Concealment::reset() {
	for (int channelIndex = 0; channelIndex < 2; channelIndex++) {
		Channel &channel = _channel[channelIndex];
		channel.writeIndex = 0;
		for (int entryIndex = 0; entryIndex < 4; entryIndex++)
			clearEntry(channel.history[entryIndex]);

		clearEntry(channel.average);
	}

	_randomInitialized = false;
	_randomSeed = 42;
	_signState = 1044180;
}

void Mp3Concealment::processGranule(bool synthesize, const Mp3FrameParameters &params, Mp3SideInfo &sideInfo, float *spectrum,
	int granuleIndex, int channelIndex) {
	if (synthesize)
		synthesizeGranule(params, sideInfo, spectrum, granuleIndex, channelIndex);
	else
		storeGranule(sideInfo, spectrum, granuleIndex, channelIndex);
}

// The granules of short blocks are not kept, and the first line of a kept spectrum is cleared
void Mp3Concealment::storeGranule(Mp3SideInfo &sideInfo, const float *spectrum, int granuleIndex, int channelIndex) {
	const Mp3GranuleInfo &granule = sideInfo.channel[channelIndex].granule[granuleIndex];
	if (granule.blockType == 2)
		return;

	Channel &channel = _channel[channelIndex];
	Entry &entry = channel.history[channel.writeIndex];
	memcpy(entry.spectrum, spectrum, sizeof(entry.spectrum));
	entry.spectrum[0] = 0.0f;
	entry.granule = granule;
	entry.bandEnergyValid = false;
	channel.average.bandEnergyValid = false;
	channel.writeIndex = (channel.writeIndex + 1) % 4;
}

// A band whose average energy is zero (or not a number) stays zero
void Mp3Concealment::synthesizeGranule(const Mp3FrameParameters &params, Mp3SideInfo &sideInfo, float *spectrum, int granuleIndex, int channelIndex) {
	Channel &channel = _channel[channelIndex];
	const int newest = (channel.writeIndex + 3) % 4;
	if (!channel.average.bandEnergyValid)
		averageHistory(params, channel);

	Mp3GranuleInfo &granule = sideInfo.channel[channelIndex].granule[granuleIndex];
	granule = channel.history[newest].granule;

	const int group = params.samplingFrequencyIndex + 3 * params.bandTableGroup;
	for (int line = 0; line < kMp3BandBoundaries[group][0]; line++)
		spectrum[line] = 0.0f;

	int line = 0;
	for (int band = 0; band < 22; band++) {
		const int bandStart = kMp3BandBoundaries[group][band];
		const int bandEnd = kMp3BandBoundaries[group][band + 1];
		const double targetEnergy = channel.average.bandEnergy[band];

		if (!(targetEnergy > 0.0)) {
			line = bandStart;
			if (bandStart < bandEnd) {
				memset(&spectrum[bandStart], 0, sizeof(float) * (size_t)(bandEnd - bandStart));
				line = bandEnd;
			}

			continue;
		}

		double energy = 0.0;
		line = bandStart;
		if (bandStart < bandEnd) {
			for (; line < bandEnd; line++) {
				if (band <= 0) {
					float value = channel.average.spectrum[line];
					if (_signState >= 0) {
						_signState = (int)((uint)_signState << 1);
						value = -value;
					} else {
						_signState = (int)((uint)(_signState ^ 9) << 1) | 1;
					}

					spectrum[line] = value;
				} else {
					spectrum[line] = (float)(nextRandom(_randomSeed) - 0.5);
				}

				const float value = spectrum[line];
				energy = (double)value * (double)value + energy;
			}

			if (energy < 0.0 || energy > 0.0) {
				const double scale = sqrt(targetEnergy / energy);
				for (line = bandStart; line < bandEnd; line++)
					spectrum[line] = (float)(scale * (double)spectrum[line]);

				line = bandEnd;
			}
		}
	}

	if (line < 576)
		memset(&spectrum[line], 0, sizeof(float) * (size_t)(576 - line));

	granule.nonzeroLineCount = kMp3BandBoundaries[group][22];
	granule.subbandCount = 22;
}

void Mp3Concealment::computeBandEnergies(const Mp3FrameParameters &params, Entry &entry) {
	const int group = params.samplingFrequencyIndex + 3 * params.bandTableGroup;
	for (int band = 0; band < 22; band++) {
		double sum = 0.0;
		const int bandStart = kMp3BandBoundaries[group][band];
		const int bandEnd = kMp3BandBoundaries[group][band + 1];
		for (int line = bandStart; line < bandEnd; line++)
			sum += (double)entry.spectrum[line] * (double)entry.spectrum[line];

		entry.bandEnergy[band] = (float)sum;
	}

	entry.bandEnergyValid = true;
}

// The average is the mean of the magnitudes of the three newest granules of the ring: every
// position but the one that the next granule goes to
void Mp3Concealment::averageHistory(const Mp3FrameParameters &params, Channel &channel) {
	float *average = channel.average.spectrum;
	memset(average, 0, sizeof(channel.average.spectrum));
	for (int index = channel.writeIndex + 1; index != channel.writeIndex + 4; index++) {
		const float *history = channel.history[index % 4].spectrum;
		for (int line = 0; line < 576; line++)
			average[line] = (float)(fabs((double)history[line]) + (double)average[line]);
	}

	for (int line = 0; line < 576; line++)
		average[line] = (float)((double)average[line] * (double)kOneThird);

	computeBandEnergies(params, channel.average);
}

// A negative seed, or a generator that was not started yet, starts the table from the seed
double Mp3Concealment::nextRandom(int &seed) {
	if (seed < 0 || !_randomInitialized) {
		_randomInitialized = true;
		int value = seed;
		if (value < 0)
			value = -value;

		int current = (kRandomSeedBase - value) % kRandomModulus;
		_randomTable[55] = current;
		int previous = 1;
		for (int index = 21; index <= 1134; index += 21) {
			const int slot = index % 55;
			const int next = current - previous;
			_randomTable[slot] = previous;
			previous = next;
			current = _randomTable[slot];
			if (next < 0)
				previous += kRandomModulus;
		}

		for (int pass = 0; pass < 4; pass++) {
			for (int index = 1; index <= 55; index++) {
				value = _randomTable[index] - _randomTable[1 + (index + 30) % 55];
				_randomTable[index] = value;
				if (value < 0)
					_randomTable[index] = value + kRandomModulus;
			}
		}

		_randomNext = 0;
		_randomLagged = 31;
		seed = 1;
	}

	_randomNext++;
	if (_randomNext == 56)
		_randomNext = 1;

	_randomLagged++;
	if (_randomLagged == 56)
		_randomLagged = 1;

	int value = _randomTable[_randomNext] - _randomTable[_randomLagged];
	if (value < 0)
		value += kRandomModulus;

	_randomTable[_randomNext] = value;
	return (double)value * (double)kRandomScale;
}

} // End of namespace QuickTimeModern
