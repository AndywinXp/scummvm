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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_PUREVOICE_H
#define VIDEO_QUICKTIME_MODERN_SOUND_PUREVOICE_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * Decoder of the Qualcomm PureVoice format ('Qclp'), a speech coder of 160
 * samples to the frame at 8000 Hz.
 *
 * A packet starts with a byte for its rate and then has the bits of the
 * frame: a full rate packet is 35 bytes, a half rate one 17, a quarter rate
 * one 8 and an eighth rate one 4; a blank frame is one byte. A frame says the
 * line spectrum of the voice (which becomes the coefficients of a filter) and
 * for every pitch subframe the lag and the gain of the pitch and the pulses
 * of the codebook to excite the filter with. The quarter and eighth rates have
 * noise instead of pulses. The sound is made loud, and the pitch and the
 * formants are strengthened by filters that follow the synthesis.
 *
 * A frame that cannot be decoded is made up from the ones before it.
 *
 * The arithmetic is done in double precision, with the results kept as floats,
 * in the order in which the original did it; the last bit of the sound
 * depends on it.
 */
class PureVoiceDecoder {
public:
	enum {
		kFrameSamples = 160,
		kMaxPacketBytes = 35
	};

	PureVoiceDecoder();

	/**
	 * Start over: the filters are empty and the line spectrum goes back to even
	 * steps.
	 */
	void restart();

	/**
	 * Decode a packet.
	 *
	 * @param packet  The rate byte and the frame
	 * @param size    The bytes there are; what is missing reads as zero
	 * @param out     Receives kFrameSamples samples
	 */
	void decodePacket(const byte *packet, uint32 size, int16 *out);

private:
	enum {
		kRateBlank = 0,
		kRateEighth = 1,
		kRateQuarter = 2,
		kRateHalf = 3,
		kRateFull = 4,
		kRateErased = 14,
		kPitchHistory = 150,
		kMaxTaps = 21
	};

	// The numbers that a packet carries
	struct Frame {
		int rate;
		byte bytes[36];
		int lsp[10];
		int pitchGain[4];
		int pitchLag[4];
		int pitchFraction[4];
		int gain[16];
		int index[16];
		int sign[16];
		int noiseSeed;
	};

	struct Pitch {
		int lag;
		int mode;
		float gain;
		int lagIndex;
		int gainIndex;
		int fractionIndex;
	};

	// The pulse or the noise that excites the synthesis for a stretch of samples
	struct Excitation {
		float gain;
		int index;
		int gainIndex;
		int rawIndex;
		int sign;
		int noiseSeed;
	};

	// A filter of up to 21 taps, with the samples that it needs from the stretch before
	struct Filter {
		int length;
		float history[kMaxTaps];
		float taps[kMaxTaps];
	};

	struct PitchFilter {
		int lag;
		int mode;
		float gain;
		float history[kPitchHistory];
	};

	Frame _frame;

	// What goes from a frame to the next
	float _lspSmoothing[10];
	float _lastLsp[10];
	float _gainHistory[3];          // The dB of the last three gains of the codebook
	int _gainIndexHistory[2];
	float _lastPitchGain;
	int _lastPitchLag;
	int _lastPitchMode;
	float _lastGain;
	int _eighthRates;               // The eighth rate frames in a row
	int _erasures;                  // The frames that were lost in a row, up to 3
	int _previousRate;
	float _postfilterGainMemory;

	Filter _synthesis;
	Filter _formantPoles;
	Filter _formantZeros;
	Filter _tilt;
	Filter _noiseShaping;
	PitchFilter _pitchSynthesis;
	PitchFilter _pitchPostfilter;

	void decodeFrame(float *output);
	void concealFrame(float *output, float *lsp, float lpc[][10], Pitch &pitch, Excitation *excitations);
	void unpack();
	void getPitch(Pitch &pitch, int subframe) const;
	void getExcitation(int rate, Excitation *excitations, int pitchSubframe, int subframe) const;

	// The line spectrum
	void decodeLsp(int rate, float *lsp);
	bool lspIsLost(int rate) const;
	static void lspToLpc(const float *lsp, float *lpc);
	void interpolateLsp(int rate, const float *lsp, float lpc[][10]) const;

	// The gains and the pitch
	void dequantizeGain(int rate, Excitation &excitation, int subframe);
	void decodeEighthRateGain(Excitation &excitation);
	static void resolveLag(Pitch &pitch);
	static int roundHalfUp(float value);
	static void resolveGain(Pitch &pitch);

	// The synthesis and its filters
	void synthesize(int rate, const float *lpc, const Pitch &pitch, Excitation *excitations, float *out, int count, int blocks, int pulses);
	void postfilter(float *signal, const float *lpc, int count);
	void filterPitch(const float *input, float *output, int count, PitchFilter &filter);
	void filterIir(const float *input, float *output, int count, Filter &filter);
	void filterFir(const float *input, float *output, int count, Filter &filter);
	void filterSymmetric(const float *input, float *output, int count, Filter &filter);
	static void controlGain(const float *reference, const float *signal, float *out, int count);
	static void controlAdaptiveGain(const float *reference, const float *signal, float *out, int count, float *memory);
};

} // End of namespace QuickTimeModern

#endif
