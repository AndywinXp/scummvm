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

#include "common/util.h"

#include "video/quicktime/modern/sound_purevoice.h"
#include "video/quicktime/modern/sound_purevoice_tables.h"

namespace QuickTimeModern {

namespace {

inline double d(float value) {
	return (double)value;
}

// The noise of the quarter and eighth rates is whole numbers of 16 bits, which the gain brings down
// to the size of the pulses of the codebook
const double kNoiseScale = 6.103515625e-05;

// The decibels (and the gain index that is one of them) a quantizer level stands for
float levelOf(float low, float high, int levels, int index) {
	return (float)((d(high) - d(low)) * (double)index / (double)(levels - 1) + d(low));
}

// The generator of the noise: the seed times 521 plus 259, as a number of 16 bits
int nextNoiseSeed(int seed) {
	return (int)(uint16)(521u * (uint32)seed + 259u);
}

} // End of anonymous namespace

// The gain of a pulse of the codebook, from the number that the frame has for it and the gains
// before. A gain is in dB, steps of 4 from 0 to 60 in all but the fourth gain of a subframe group
// of the full rate, which is a step of 4 dB from -6 to 22 around the average of the last three,
// held between 6 and 38.
void PureVoiceDecoder::dequantizeGain(int rate, Excitation &excitation, int subframe) {
	_gainIndexHistory[1] = _gainIndexHistory[0];

	float decibel;
	if (rate != kRateFull || (subframe + 1) % 4) {
		decibel = levelOf(0.0f, 60.0f, 16, excitation.gainIndex);
	} else {
		double sum = d(0.0f);
		for (int j = 0; j < 3; j++)
			sum = sum + d(1.0f) * d(_gainHistory[j]);

		const double predicted = (double)(int)(int64)(sum * d(0.333333343f));
		float clamped = (float)predicted;
		if (predicted <= d(38.0f)) {
			if (d(clamped) < d(6.0f))
				clamped = 6.0f;
		} else {
			clamped = 38.0f;
		}

		decibel = (float)(d(levelOf(-6.0f, 22.0f, 8, excitation.gainIndex)) + d(clamped));
	}

	_gainHistory[2] = _gainHistory[1];
	_gainHistory[1] = _gainHistory[0];
	_gainHistory[0] = decibel;
	_gainIndexHistory[0] = (int)(int64)decibel;

	const float linear = kPureVoiceGainOfDecibel[(int)(int64)decibel];
	excitation.gain = excitation.sign == 1 ? (float)(d(linear) * d(-1.0f)) : linear;
}

// The gain of the eighth rate: the average of the last two gains, held between 4 and 58, and a step
// that the frame gives
void PureVoiceDecoder::decodeEighthRateGain(Excitation &excitation) {
	static const int kSteps[4] = {-4, -2, 0, 2};

	double sum = d(0.0f);
	for (int j = 0; j < 2; j++)
		sum = sum + (double)_gainIndexHistory[j];

	const float mean = (float)(sum * d(0.5f));
	const int level = CLIP(roundHalfUp(mean) - 1, 4, 58);
	_gainIndexHistory[1] = _gainIndexHistory[0];
	_gainIndexHistory[0] = level + kSteps[excitation.gainIndex];
	excitation.gain = kPureVoiceGainOfDecibel[level + kSteps[excitation.gainIndex]];
}

void PureVoiceDecoder::resolveLag(Pitch &pitch) {
	if (!pitch.lagIndex) {
		pitch.lag = 143;
		pitch.mode = 0;
	} else if (!pitch.fractionIndex) {
		pitch.lag = pitch.lagIndex + 16;
		pitch.mode = 0;
	} else if (pitch.fractionIndex == 1) {
		pitch.lag = pitch.lagIndex + 16;
		pitch.mode = 2;
	}
}

void PureVoiceDecoder::resolveGain(Pitch &pitch) {
	if (pitch.gainIndex)
		pitch.gain = (float)((double)(pitch.gainIndex + 1) * 0.25);
	else if (pitch.lagIndex)
		pitch.gain = 0.25f;
	else
		pitch.gain = 0.0f;
}

// Bring the signal to the energy of the reference
void PureVoiceDecoder::controlGain(const float *reference, const float *signal, float *out, int count) {
	double referenceEnergy = 0.0;
	double signalEnergy = 0.0;
	float gain = 0.0f;

	for (int i = 0; i < count; i++) {
		gain = reference[i];
		referenceEnergy = referenceEnergy + d(gain) * d(gain);
		signalEnergy = signalEnergy + d(signal[i]) * d(signal[i]);
	}

	if (referenceEnergy != 0.0 && signalEnergy != 0.0)
		gain = (float)sqrt(referenceEnergy / signalEnergy);

	for (int i = 0; i < count; i++)
		out[i] = (float)(d(signal[i]) * d(gain));
}

// Like controlGain, but the gain moves a sixteenth of the way to the new one at every call
void PureVoiceDecoder::controlAdaptiveGain(const float *reference, const float *signal, float *out, int count, float *memory) {
	double referenceEnergy = 0.0;
	double signalEnergy = 0.0;

	for (int i = 0; i < count; i++) {
		referenceEnergy = referenceEnergy + d(reference[i]) * d(reference[i]);
		signalEnergy = signalEnergy + d(signal[i]) * d(signal[i]);
	}

	if (referenceEnergy != 0.0 && signalEnergy != 0.0)
		*memory = (float)(d(*memory) * 0.9375 - sqrt(referenceEnergy / signalEnergy) * -0.0625);

	for (int i = 0; i < count; i++)
		out[i] = (float)(d(signal[i]) * d(*memory));
}

// Strengthen the formants: the zeros and the poles are the synthesis filter with its taps worn down
// by a factor to the power of their number, and a tilt takes some of the highs back
void PureVoiceDecoder::postfilter(float *signal, const float *lpc, int count) {
	float scratch[kFrameSamples];
	double zeroDecay = 1.0;
	double poleDecay = 1.0;

	for (int i = 0; i < 10; i++) {
		_formantZeros.taps[i] = (float)-(d(lpc[i]) * (zeroDecay * d(0.625f)));
		zeroDecay = zeroDecay * d(0.625f);
		poleDecay = poleDecay * d(0.775f);
		_formantPoles.taps[i] = (float)(d(lpc[i]) * poleDecay);
	}

	filterFir(signal, scratch, count, _formantZeros);
	filterIir(scratch, scratch, count, _formantPoles);
	filterIir(scratch, scratch, count, _tilt);
	controlAdaptiveGain(signal, scratch, signal, count, &_postfilterGainMemory);
}

// The sound of a stretch of the frame. The excitation (the pulses of the codebook, or noise at the
// quarter and eighth rates) goes through the pitch filter and the synthesis filter, and then the
// postfilters. A stretch has blocks, one for every excitation record; a block of the half and full
// rate has pulses of its own.
void PureVoiceDecoder::synthesize(int rate, const float *lpc, const Pitch &pitch, Excitation *excitations, float *out, int count, int blocks, int pulses) {
	float reference[kFrameSamples];
	float excitation[kFrameSamples];
	float signal[2 * kFrameSamples];
	const int blockSamples = count / blocks;

	for (int block = 0, offset = 0; block < blocks; block++, offset += blockSamples) {
		Excitation &record = excitations[block];
		float *blockOut = &excitation[offset];
		memset(blockOut, 0, blockSamples * sizeof(float));

		if (rate == kRateQuarter) {
			float *noise = &signal[offset + kFrameSamples];
			for (int n = 0; n < blockSamples; n++) {
				excitations[0].noiseSeed = nextNoiseSeed(excitations[0].noiseSeed);
				noise[n] = (float)(int16)excitations[0].noiseSeed;
			}

			filterSymmetric(noise, blockOut, blockSamples, _noiseShaping);
			for (int n = 0; n < blockSamples; n++) {
				const double halved = floor(d(blockOut[n]) * 0.5);
				const double scaled = floor(halved * 1.375);
				blockOut[n] = (float)(floor(d(record.gain) * scaled) * kNoiseScale);
			}
		} else if (rate == kRateEighth) {
			for (int n = 0; n < blockSamples; n++) {
				excitations[0].noiseSeed = nextNoiseSeed(excitations[0].noiseSeed);
				blockOut[n] = (float)floor((double)(int16)excitations[0].noiseSeed * 0.5);
				const double scaled = floor(d(blockOut[n]) * 1.375);
				blockOut[n] = (float)(floor(d(excitations[0].gain) * scaled) * kNoiseScale);
			}
		} else {
			const float *codebook = (rate == kRateFull || rate == kRateBlank) ? kPureVoiceCodebookFull : kPureVoiceCodebookHalf;
			for (int r = 0; r < pulses; r++) {
				const Excitation &at = excitations[block + r];
				for (int i = 0; i < blockSamples; i++) {
					const int position = offset + r * blockSamples + i;
					excitation[position] = (float)(d(codebook[(i - at.index + 128) % 128]) * d(at.gain) + d(excitation[position]));
				}
			}
		}
	}

	_pitchSynthesis.lag = pitch.lag;
	_pitchSynthesis.gain = pitch.gain;
	_pitchSynthesis.mode = pitch.mode;
	filterPitch(excitation, reference, count, _pitchSynthesis);

	// The pitch postfilter works with half the gain, held to 1
	const float gain = d(pitch.gain) <= 1.0 ? pitch.gain : 1.0f;
	_pitchPostfilter.gain = (float)(d(gain) * d(0.5f));
	_pitchPostfilter.mode = pitch.mode;
	_pitchPostfilter.lag = pitch.lag;
	filterPitch(reference, signal, count, _pitchPostfilter);
	controlGain(reference, signal, reference, count);

	memcpy(_synthesis.taps, lpc, 10 * sizeof(float));
	filterIir(reference, out, count, _synthesis);
	postfilter(out, lpc, count);
}

} // End of namespace QuickTimeModern
