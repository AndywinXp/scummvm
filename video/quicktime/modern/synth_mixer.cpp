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

#include "video/quicktime/modern/synth_engine.h"

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/synth_math.h"

namespace QuickTimeModern {

namespace {

// The arithmetic of the original wraps at 32 bits.
inline int32 wrapAdd(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

inline int32 wrapSub(int32 a, int32 b) {
	return (int32)((uint32)a - (uint32)b);
}

inline int32 wrapMul(int32 a, int32 b) {
	return (int32)((uint32)a * (uint32)b);
}

// The level of one of the two envelopes that can modulate a voice.
inline int32 modulationLevel(const SynthVoice &voice, int32 source) {
	return source == 1 ? voice.envelopeB.level : voice.envelopeC.level;
}

} // End of anonymous namespace

// The filter of a voice is a cut off that follows the pitch of the voice: this is the cosine of
// the angle that the cut off makes in a sample, for every step of 16 of the pitch.
void SynthEngine::buildFilterCosineTable() {
	_filterCosine.resize(2048);

	int32 pitch = 0;
	for (uint i = 0; i < _filterCosine.size(); i++, pitch += 0x1000) {
		QuickTime::Fixed power = synthFixPow(0x20000, pitch / 12);
		QuickTime::Fixed cutoff = QuickTime::fixMul(0x105A02, power);
		QuickTime::Fixed radians = synthUnsignedMulDiv(0x3243F, (uint32)cutoff, _sampleRate);
		_filterCosine[i] = synthFracCos(radians);
	}
}

void SynthEngine::resetMixBuffer(SynthMixBuffer &buffer) {
	if (!buffer.isAllocated())
		return;

	int32 *chunk = buffer.chunk();
	memset(chunk, 0, kSliceFrames * 2 * sizeof(int32));
	buffer.dirty = false;
}

void SynthEngine::mixActiveVoices() {
	resetMixBuffer(_reverbBuffer);
	resetMixBuffer(_mixBuffer);

	for (int i = 0; i < kVoiceCount; i++) {
		SynthVoice &voice = _voices[i];
		if (voice.volumeEnvelope.stage > 0) {
			voice.age = wrapAdd(voice.age, _blockMilliseconds16);
			mixVoice(voice);
		}
	}
}

// A voice is brought up to date at the start of the slice: its gains, envelopes, oscillators, pitch
// and filter are moved on by one control tick, and then it is mixed.
void SynthEngine::mixVoice(SynthVoice &voice) {
	SynthPartRuntime &part = _runtime[voice.partIndex];

	voice.controlCountdown--;
	if (voice.controlCountdown > 0) {
		mixKernel(voice);
		return;
	}

	voice.controlCountdown = _controlInterval;

	if (part.outputGain == kSentinel) {
		QuickTime::Fixed gain = QuickTime::fixMul(2 * _masterVolume, part.controllers[1]);
		gain = QuickTime::fixMul(gain, part.controllers[2]);
		gain = QuickTime::fixMul(gain, part.controllers[8]);
		part.outputGain = QuickTime::fixMul(gain, part.controllers[9]);
	}

	if (voice.cachedPartGain != part.outputGain) {
		voice.cachedPartGain = part.outputGain;
		QuickTime::Fixed combined = QuickTime::fixMul(part.outputGain, voice.velocityGain);

		if (combined > 0x3FFFF)
			combined = 0x3FFFF;

		// A quiet voice is made quieter again, a square law
		if (combined < 0x10000)
			combined = QuickTime::fixMul(combined, combined);

		voice.combinedGain = combined;
	}

	voice.volumeEnvelope.tick();
	voice.lfoA.depth = part.lfoADepth;
	voice.lfoA.tick(_controlMilliseconds16, _data.tables(), _random);
	voice.envelopeB.tick();
	voice.envelopeC.tick();

	int32 shift = _blockShift;
	if (_controlInterval == 2)
		shift++;

	updateVoiceGains(voice, part, shift);
	updateVoicePitch(voice, part, shift);
	updateVoiceFilter(voice, part);

	if (_reverbBuffer.isAllocated() && (part.controllers[13] >= voice.knobs[62] || _globalKnobValues[16]))
		voice.destination = &_reverbBuffer;
	else
		voice.destination = &_mixBuffer;

	voice.destination->dirty = true;
	voice.destination->silentSlices = 0;

	mixKernel(voice);
}

// The gain of each side at the start and at the end of the slice, from the envelope, the
// oscillator, the pan and the volume. The step is for each block.
void SynthEngine::updateVoiceGains(SynthVoice &voice, const SynthPartRuntime &part, int32 shift) {
	int32 pan = part.controllers[11];
	if (voice.cachedPartPan != pan) {
		voice.cachedPartPan = pan;

		int32 spread = pan;
		if (spread < 0x100) {
			spread = voice.knobs[25];
			if (spread < 0x100)
				spread = 0x180;
		}

		if (spread > 0x200)
			spread = 0x180;

		int32 balance = wrapAdd(QuickTime::fixMul((int32)((uint32)voice.knobs[26] << 11), voice.pitchBase - 0x3C00), (int32)((uint32)spread << 9)) - 0x20000;
		balance = CLIP<int32>(balance, 0, 0x20000);
		voice.panBalance = balance;
	}

	QuickTime::Fixed base = QuickTime::fixMul(voice.combinedGain, voice.volumeEnvelope.level >> 10);
	QuickTime::Fixed previous = QuickTime::fixMul(voice.lfoA.previousOutput + 0x10000, base);
	QuickTime::Fixed leftStart, rightStart, leftTarget, rightTarget;

	if (voice.knobs[31]) {
		leftStart = QuickTime::fixMul(previous, voice.panBalance);
		rightStart = QuickTime::fixMul(wrapSub(2 * base, previous), 0x20000 - voice.panBalance);
	} else {
		leftStart = QuickTime::fixMul(previous, voice.panBalance);
		rightStart = wrapSub(2 * previous, leftStart);
	}

	base = QuickTime::fixMul(voice.combinedGain, voice.volumeEnvelope.nextLevel >> 10);
	QuickTime::Fixed current = QuickTime::fixMul(voice.lfoA.output + 0x10000, base);

	if (voice.knobs[31]) {
		leftTarget = QuickTime::fixMul(current, voice.panBalance);
		rightTarget = QuickTime::fixMul(wrapSub(2 * base, current), 0x20000 - voice.panBalance);
	} else {
		leftTarget = QuickTime::fixMul(current, voice.panBalance);
		rightTarget = wrapSub(2 * current, leftTarget);
	}

	leftStart = MIN<int32>(leftStart, 0x3FFFF);
	leftTarget = MIN<int32>(leftTarget, 0x3FFFF);
	rightStart = MIN<int32>(rightStart, 0x3FFFF);
	rightTarget = MIN<int32>(rightTarget, 0x3FFFF);

	voice.gainLeftTarget = leftTarget;
	voice.gainLeft = leftStart;
	voice.gainRight = rightStart;
	voice.gainRightTarget = rightTarget;

	// The step of the left gain is first made for the left side and then, over it, for the right
	// side: the left gain follows the right one, and the right gain does not move at all.
	if (leftTarget < leftStart)
		voice.gainLeftStep = -((leftStart - leftTarget) >> shift);
	else
		voice.gainLeftStep = (leftTarget - leftStart) >> shift;

	if (rightTarget < rightStart)
		voice.gainLeftStep = -((rightStart - rightTarget) >> shift);
	else
		voice.gainLeftStep = (rightTarget - rightStart) >> shift;
}

void SynthEngine::updateVoicePitch(SynthVoice &voice, SynthPartRuntime &part, int32 shift) {
	int32 distance = voice.pitchCurrent - voice.pitchBase;

	// The glide moves the pitch toward the note
	if (distance != 0) {
		int32 rate = part.portamentoStep;
		if (rate < distance)
			voice.pitchCurrent -= rate;
		else if (-rate > distance)
			voice.pitchCurrent += rate;
		else
			voice.pitchCurrent = voice.pitchBase;
	}

	if (voice.pitchSlideActive)
		part.lastPitch = voice.pitchCurrent;

	voice.lfoB.depth = part.lfoBDepth;
	voice.lfoB.tick(_controlMilliseconds16, _data.tables(), _random);

	int32 pitch = voice.knobs[18] + part.controllers[5] + part.controllers[6] + _masterTune + part.controllers[7] + voice.lfoB.output +
			voice.pitchCurrent;

	if (voice.knobs[53])
		pitch += QuickTime::fixMul(voice.knobs[54], modulationLevel(voice, voice.knobs[53]) >> 10);

	pitch = CLIP<int32>(pitch, 0, 0x7E00);

	voice.stepCurrent = voice.stepTarget;
	if (voice.pitchCacheKey != pitch) {
		int32 fine = pitch & 0xFF;
		int32 note = (pitch >> 8) - voice.sampleRootKey + 72;

		// The table covers 14 octaves: the note is brought into it by octaves
		if (note < 0)
			note += (int32)(12u * ((uint32)(11 - note) / 12u));

		if (note >= 168)
			note -= (int32)(12u * ((uint32)(note - 156) / 12u));

		const SynthTables &tables = _data.tables();
		voice.stepTarget = tables.semitoneRatio1024[CLIP<int32>(note, 0, SynthTables::kSemitoneRatio1024 - 1)];
		if (fine)
			voice.stepTarget = QuickTime::fixMul(voice.stepTarget, tables.fineTuneRatio[(fine & 0xFE) >> 1]);

		voice.stepTarget = synthUnsignedMulDiv((uint32)voice.stepTarget, (uint32)voice.sampleRate >> 2, _sampleRate >> 2);
		voice.pitchCacheKey = pitch;
	}

	if (voice.stepCurrent == 0)
		voice.stepCurrent = voice.stepTarget;

	voice.stepDelta = (voice.stepTarget - voice.stepCurrent) >> shift;
}

// The filter is a resonator of two taps. Its cut off follows the pitch and the part's brightness
// controller, its resonance is a knob, and either can be moved by an envelope.
void SynthEngine::updateVoiceFilter(SynthVoice &voice, SynthPartRuntime &part) {
	int32 position = voice.pitchCacheKey + part.controllers[14];
	if (voice.knobs[55] != 100)
		position = synthMulDivRound(position, voice.knobs[55], 100);

	position += voice.knobs[56];
	if (voice.knobs[58])
		position += QuickTime::fixMul(voice.knobs[59], modulationLevel(voice, voice.knobs[58]) >> 10);

	position = CLIP<int32>(position, 0, 0x7E00);

	int32 resonance = voice.knobs[57];
	if (voice.knobs[60])
		resonance += QuickTime::fixMul(voice.knobs[61], modulationLevel(voice, voice.knobs[60]) >> 10);

	if (resonance > 0xD999)
		resonance = 0xD999;

	voice.filterCoefficientA = 2 * QuickTime::fracMul(resonance, _filterCosine[position >> 4]);
	voice.filterCoefficientB = -QuickTime::fixMul(resonance, resonance);

	int32 sum = voice.filterCoefficientA;
	if (sum < 0)
		sum = -sum;

	if (voice.filterCoefficientB < 0)
		sum -= voice.filterCoefficientB;
	else
		sum += voice.filterCoefficientB;

	voice.filterGain = QuickTime::fixDiv(0x10000, sum + 0x10000);
}

// Adds the voice into its buffer for the slice: for every frame the sample is read between two
// frames, goes through the filter, and is added into the two words of the frame with the gains of
// the two sides, which move toward their targets once per block. A sample that ends stops the
// voice.
void SynthEngine::mixKernel(SynthVoice &voice) {
	const SynthWave &sample = *voice.sample;
	const bool sixteen = voice.sampleBits == 16;
	// An 8 bit sample is brought to the level of the 16 bit ones by the product, a 16 bit sample by
	// a shift of its value
	const uint productShift = sixteen ? 0 : (uint)(8 - _outputShift) & 31;
	const uint valueShift = (uint)_outputShift & 31;

	int32 gainLeft = voice.gainLeft;
	int32 gainLeftStep = voice.gainLeftStep;
	int32 gainRight = voice.gainRight;
	int32 gainRightStep = voice.gainRightStep;
	int32 step = voice.stepCurrent;
	uint32 position = voice.samplePosition;
	int32 frame = voice.sampleFrame;
	int32 history1 = voice.filterHistory1;
	int32 history2 = voice.filterHistory2;
	const int32 coefficientA = voice.filterCoefficientA;
	const int32 coefficientB = voice.filterCoefficientB;
	const int32 filterGain = voice.filterGain;
	int32 *dest = voice.destination->chunk();

	for (int32 block = 0; block < _blocksPerSlice; block++) {
		for (int32 count = _blockLastFrame; count >= 0; count--) {
			int32 first, second;

			position &= 0xFFFF;
			if (sixteen) {
				first = sample.at16(frame) >> valueShift;
				second = sample.at16(frame + 1) >> valueShift;
			} else {
				first = sample.at8(frame);
				second = sample.at8(frame + 1);
			}

			int32 value = first + (((second - first) * (int32)(uint16)position + 0x8000) >> 16);
			value += wrapMul(coefficientB, history2) >> 16;
			value += wrapMul(coefficientA, history1) >> 16;
			history2 = history1;
			history1 = value;
			value = wrapMul(filterGain, value) >> 16;

			dest[0] = synthSaturatingAdd(dest[0], (int32)(((uint32)gainRight * (uint32)value) << productShift));
			dest[1] = synthSaturatingAdd(dest[1], (int32)(((uint32)gainLeft * (uint32)value) << productShift));
			dest += 2;

			position += (uint32)step;
			frame += (int32)position >> 16;

			while (frame >= voice.limitFrame) {
				if (!voice.hasLoop) {
					voice.volumeEnvelope.stage = kEnvelopeIdle;
					return;
				}

				frame = voice.loopStartFrame + (frame - voice.loopEndFrame);
			}
		}

		gainLeft = wrapAdd(gainLeft, gainLeftStep);
		if (gainLeft < 0)
			gainLeft = 0;

		gainRight = wrapAdd(gainRight, gainRightStep);
		if (gainRight < 0)
			gainRight = 0;

		step = wrapAdd(step, voice.stepDelta);
	}

	voice.sampleFrame = frame;
	voice.samplePosition = position;
	voice.gainLeft = gainLeft;
	voice.gainRight = gainRight;
	voice.stepCurrent = step;
	voice.filterHistory1 = history1;
	voice.filterHistory2 = history2;
}

} // End of namespace QuickTimeModern
