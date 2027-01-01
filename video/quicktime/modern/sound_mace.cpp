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

#include "video/quicktime/modern/sound_mace.h"

#include "common/util.h"

#include "video/quicktime/modern/sound_mace_tables.h"

namespace QuickTimeModern {

namespace {

const int32 kPeak = 0x7FFF;

int32 clipValue(int32 value) {
	return CLIP<int32>(value, -kPeak, kPeak);
}

} // End of anonymous namespace

MaceDecoder::MaceDecoder() : _sixToOne(false), _channels(1) {
	restart();
}

void MaceDecoder::configure(bool sixToOne, uint32 channels) {
	_sixToOne = sixToOne;
	_channels = channels;
	restart();
}

void MaceDecoder::restart() {
	memset(_state, 0, sizeof(_state));
}

// The level of a code at a step size: the codes above the middle mirror the ones below
int32 MaceDecoder::level(int32 stepSize, int32 code, bool twoBit) {
	const int32 row = (stepSize >> 4) & (kMaceStepRows - 1);
	if (twoBit)
		return code < 2 ? kMaceLevels2[row][code] : -kMaceLevels2[row][3 - code] - 1;

	return code < 4 ? kMaceLevels3[row][code] : -kMaceLevels3[row][7 - code] - 1;
}

// The step size moves by the code and decays by a 32nd of itself, and does not go below 0
int32 MaceDecoder::nextStep(int32 stepSize, int32 code, bool twoBit) {
	const int32 next = (twoBit ? kMaceStepAdapt2[code] : kMaceStepAdapt3[code]) - (stepSize >> 5) + stepSize;
	return MAX<int32>(next, 0);
}

// The high byte of a sample, as an unsigned number
byte MaceDecoder::sampleByte(int32 value) {
	return (byte)((clipValue(value) >> 8) ^ 0x80);
}

// 3:1: the value is the level on top of the running value, which keeps seven eighths of it
int32 MaceDecoder::expandThreeToOne(Channel &channel, int32 code, bool twoBit) {
	const int32 value = clipValue(channel.runningValue + level(channel.stepSize, code, twoBit));
	channel.stepSize = nextStep(channel.stepSize, code, twoBit);
	channel.runningValue = value - (value >> 3);
	return value;
}

// 6:1: the value is the level on top of the running value, which is the value times a gain; the
// gain grows while the levels keep their sign and falls when it changes
int32 MaceDecoder::expandSixToOne(Channel &channel, int32 code, bool twoBit) {
	const int32 step = level(channel.stepSize, code, twoBit);
	channel.stepSize = nextStep(channel.stepSize, code, twoBit);
	const int32 value = clipValue(step + channel.runningValue);

	if (((channel.lastValue ^ step) & 0x8000) != 0)
		channel.gain = MAX<int32>(channel.gain - 314, -kPeak);
	else
		channel.gain = MIN<int32>(channel.gain + 506, kPeak);

	channel.lastValue = value;
	channel.runningValue = (channel.gain * value) >> 15;
	return value;
}

// Two bytes: three codes of three, two and three bits each
void MaceDecoder::expandPacketThree(Channel &channel, const byte *bytes, byte *samples) {
	for (uint i = 0; i < 2; i++) {
		const byte code = bytes[i];
		samples[3 * i] = sampleByte(expandThreeToOne(channel, code & 7, false));
		samples[3 * i + 1] = sampleByte(expandThreeToOne(channel, (code & 0x18) >> 3, true));
		samples[3 * i + 2] = sampleByte(expandThreeToOne(channel, code >> 5, false));
	}
}

// One byte: three values, of which every two make three samples with the one that came before them
void MaceDecoder::expandPacketSix(Channel &channel, byte code, byte *samples) {
	const int32 first = expandSixToOne(channel, code >> 5, false);
	const int32 firstEighth = first >> 3;
	const int32 firstThreeEighths = (first * 3) >> 3;

	samples[0] = sampleByte(((channel.carry[1] * 3) >> 3) + firstEighth + (channel.carry[2] >> 1));
	samples[1] = sampleByte((channel.carry[1] >> 3) + firstThreeEighths + (channel.carry[2] >> 1));
	channel.carry[0] = first;

	const int32 second = expandSixToOne(channel, (code & 0x18) >> 3, true);
	samples[2] = sampleByte(((channel.carry[2] * 3) >> 3) + (second >> 3) + (channel.carry[0] >> 1));
	samples[3] = sampleByte(((second * 3) >> 3) + (channel.carry[2] >> 3) + (channel.carry[0] >> 1));
	channel.carry[1] = second;

	const int32 third = expandSixToOne(channel, code & 7, false);
	channel.carry[2] = third;
	samples[4] = sampleByte((third >> 3) + firstThreeEighths + (second >> 1));
	samples[5] = sampleByte(((third * 3) >> 3) + firstEighth + (second >> 1));
}

void MaceDecoder::decode(const byte *packets, uint32 count, int16 *out) {
	const uint32 bytesPerChannel = _sixToOne ? 1 : 2;

	for (uint32 packet = 0; packet < count; packet++) {
		for (uint32 channel = 0; channel < _channels; channel++) {
			const byte *bytes = packets + (packet * _channels + channel) * bytesPerChannel;
			byte samples[6];

			if (_sixToOne)
				expandPacketSix(_state[channel], bytes[0], samples);
			else
				expandPacketThree(_state[channel], bytes, samples);

			for (uint i = 0; i < 6; i++)
				out[(packet * 6 + i) * _channels + channel] = samples[i];
		}
	}
}

} // End of namespace QuickTimeModern
