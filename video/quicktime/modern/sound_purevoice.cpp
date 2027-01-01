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

const float kLspStep = 0.0909090936f;

// The bytes that follow the rate byte in a packet of every rate; a number that is no rate has none
int dataBytesOf(int rate) {
	static const int kBytes[5] = {0, 3, 7, 16, 34};
	return rate >= 0 && rate <= 4 ? kBytes[rate] : 0;
}

// The samples are a quarter of the size of the whole numbers that the decoder makes; what is out of
// the range of a sample is held at its end
int16 toSample(float value) {
	if (d(value) > -8192.0) {
		if (d(value) < 8191.0)
			return (int16)(4 * (int64)value);

		return 32764;
	}

	return -32768;
}

} // End of anonymous namespace

PureVoiceDecoder::PureVoiceDecoder() {
	restart();
}

void PureVoiceDecoder::restart() {
	memset(&_frame, 0, sizeof(_frame));
	memset(_lspSmoothing, 0, sizeof(_lspSmoothing));
	memset(_gainHistory, 0, sizeof(_gainHistory));
	memset(_gainIndexHistory, 0, sizeof(_gainIndexHistory));
	for (int i = 0; i < 10; i++)
		_lastLsp[i] = (float)((double)(i + 1) * d(kLspStep));

	_lastPitchGain = 0.0f;
	_lastPitchLag = 0;
	_lastPitchMode = 0;
	_lastGain = 0.0f;
	_eighthRates = 0;
	_erasures = 0;
	_previousRate = 0;
	_postfilterGainMemory = 1.0f;

	memset(&_synthesis, 0, sizeof(_synthesis));
	memset(&_formantPoles, 0, sizeof(_formantPoles));
	memset(&_formantZeros, 0, sizeof(_formantZeros));
	memset(&_tilt, 0, sizeof(_tilt));
	memset(&_noiseShaping, 0, sizeof(_noiseShaping));
	memset(&_pitchSynthesis, 0, sizeof(_pitchSynthesis));
	memset(&_pitchPostfilter, 0, sizeof(_pitchPostfilter));
	_synthesis.length = 10;
	_formantPoles.length = 10;
	_formantZeros.length = 10;
	_tilt.length = 1;
	_tilt.taps[0] = -0.300000012f;
	_noiseShaping.length = 21;
	memcpy(_noiseShaping.taps, kPureVoiceNoiseShaping, sizeof(kPureVoiceNoiseShaping));
}

void PureVoiceDecoder::decodePacket(const byte *packet, uint32 size, int16 *out) {
	// The rate byte and the bytes that its rate has
	int rate = size ? packet[0] : (int)kRateErased;
	if (rate > kRateFull && rate != kRateErased)
		rate = kRateErased;

	_frame.bytes[0] = (byte)rate;
	const uint32 dataBytes = dataBytesOf(rate);
	for (uint32 i = 0; i < dataBytes; i++)
		_frame.bytes[1 + i] = 1 + i < size ? packet[1 + i] : 0;

	float output[kFrameSamples] = {};
	decodeFrame(output);
	for (int i = 0; i < kFrameSamples; i++)
		out[i] = toSample(output[i]);
}

// Decode the frame that the bytes hold into 160 samples
void PureVoiceDecoder::decodeFrame(float *output) {
	float lsp[10] = {};
	float lpc[4][10] = {};
	Pitch pitch = {};
	Excitation excitations[20] = {};
	bool erased = false;

	unpack();
	int rate = _frame.rate;

	switch (rate) {
	case kRateEighth: {
		decodeLsp(rate, lsp);
		interpolateLsp(rate, lsp, lpc);
		pitch.gain = 0.0f;
		pitch.lag = 0;
		pitch.mode = 0;
		getExcitation(rate, excitations, 0, 0);
		decodeEighthRateGain(excitations[0]);
		const float average = (float)((fabs(d(excitations[0].gain)) + d(_lastGain)) * 0.5);
		excitations[0].noiseSeed = _frame.noiseSeed;

		// The gain moves from the one of the frame before to the new one in eight steps
		for (int step = 0; step < 8; step++) {
			excitations[0].gain = (float)(((double)(7 - step) * d(_lastGain) + ((double)step - -1.0) * d(average)) * 0.125);
			synthesize(rate, lpc[0], pitch, excitations, output + 20 * step, 20, 1, 1);
		}

		_lastGain = excitations[0].gain;
		_eighthRates++;
		_erasures = 0;
		break;
	}
	case kRateQuarter: {
		erased = lspIsLost(rate);
		if (!erased) {
			for (int i = 0; i < 5; i++)
				getExcitation(rate, excitations, 0, i);

			// The gains of five parts of the frame that are far from each other are not a voice
			for (int i = 0; i < 4 && !erased; i++)
				erased = fabs((double)excitations[i + 1].gainIndex - (double)excitations[i].gainIndex) > 10.0;

			for (int i = 1; i < 4 && !erased; i++)
				erased = fabs((double)excitations[i + 1].gainIndex - (double)(2 * excitations[i].gainIndex) + (double)excitations[i - 1].gainIndex) > 12.0;
		}

		if (erased)
			break;

		decodeLsp(rate, lsp);
		interpolateLsp(rate, lsp, lpc);
		pitch.gain = 0.0f;
		pitch.lag = 0;
		pitch.mode = 0;

		float gains[5];
		for (int i = 0; i < 5; i++) {
			getExcitation(rate, excitations, 0, i);
			dequantizeGain(rate, excitations[i], 0);
			gains[i] = excitations[i].gain;
		}

		const byte *b = _frame.bytes;
		excitations[0].noiseSeed = (b[2] >> 3) | (16 * ((b[4] & 0xfc) | (2 * (((b[3] & 0xf) << 7) | (b[1] & 1)))));

		// The gains are those of the middle of the frame; every pitch subframe has one at its start
		// and one at its end
		for (int subframe = 0; subframe < 4; subframe++) {
			switch (subframe) {
			case 0:
				excitations[0].gain = gains[0];
				excitations[1].gain = (float)(d(gains[0]) * 0.6 - d(gains[1]) * -0.4);
				break;
			case 1:
				excitations[0].gain = gains[1];
				excitations[1].gain = (float)(d(gains[2]) * 0.8 - d(gains[1]) * -0.2);
				break;
			case 2:
				excitations[1].gain = gains[3];
				excitations[0].gain = (float)(d(gains[3]) * 0.2 - d(gains[2]) * -0.8);
				break;
			default:
				excitations[1].gain = gains[4];
				excitations[0].gain = (float)(d(gains[4]) * 0.6 - d(gains[3]) * -0.4);
				break;
			}

			synthesize(rate, lpc[subframe], pitch, excitations, output + 40 * subframe, 40, 2, 1);
		}

		_lastGain = (float)fabs(d(gains[4]));
		_eighthRates = 0;
		_erasures = 0;
		break;
	}
	case kRateBlank: {
		excitations[0].gain = 0.0f;
		_lastGain = 0.0f;
		excitations[0].index = 0;
		pitch.gain = _lastPitchGain;
		pitch.mode = _lastPitchMode;
		if (d(_lastPitchGain) > 1.0)
			pitch.gain = 1.0f;

		pitch.lag = _lastPitchLag;
		memcpy(lsp, _lastLsp, sizeof(lsp));
		lspToLpc(lsp, lpc[0]);
		double expansion = d(1.0f);
		for (int i = 0; i < 10; i++) {
			expansion = expansion * d(0.98830003f);
			lpc[0][i] = (float)(expansion * d(lpc[0][i]));
		}

		synthesize(rate, lpc[0], pitch, excitations, output, kFrameSamples, 1, 1);
		break;
	}
	case kRateHalf:
	case kRateFull: {
		erased = lspIsLost(rate);
		if (erased)
			break;

		decodeLsp(rate, lsp);
		interpolateLsp(rate, lsp, lpc);
		excitations[0].noiseSeed = _frame.noiseSeed;
		const int pitchSubframes = 4;
		const int codebookParts = rate == kRateFull ? 4 : 1;

		for (int subframe = 0; subframe < pitchSubframes; subframe++) {
			getPitch(pitch, subframe);
			resolveLag(pitch);
			resolveGain(pitch);

			for (int part = 0; part < codebookParts; part++) {
				getExcitation(rate, excitations, subframe, part);
				dequantizeGain(rate, excitations[part], part);
				excitations[part].index = excitations[part].rawIndex;
			}

			synthesize(rate, lpc[subframe], pitch, excitations, output + 40 * subframe, 40, codebookParts, 1);
			_eighthRates = 0;
			_erasures = 0;
			_lastGain = (float)fabs(d(excitations[codebookParts - 1].gain));
		}

		break;
	}
	default:
		break;
	}

	if (erased) {
		rate = kRateErased;
		_frame.rate = kRateErased;
	}

	if (rate == kRateErased)
		concealFrame(output, lsp, lpc, pitch, excitations);

	_lastPitchGain = pitch.gain;
	_lastPitchLag = pitch.lag;
	_lastPitchMode = pitch.mode;
	_previousRate = rate;
	memcpy(_lastLsp, lsp, sizeof(lsp));
}

} // End of namespace QuickTimeModern
