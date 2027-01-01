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

void SynthEngine::startOrStopVoice(int32 partIndex, int32 note, int32 velocity) {
	if (velocity > 255)
		velocity = 255;

	const SynthPartRuntime &runtime = _runtime[partIndex];
	if (!runtime.instrumentIndex)
		return;

	if (velocity)
		startVoiceForMatchingRegion(partIndex, note, velocity, runtime.controllers[1]);
	else
		releaseMatchingVoices(partIndex, note);
}

// A note that ends lets go of the voices that play it: the envelopes go to their release.
void SynthEngine::releaseMatchingVoices(int32 partIndex, int32 note) {
	if (note < 128)
		note <<= 8;

	for (int i = 0; i < kVoiceCount; i++) {
		SynthVoice &voice = _voices[i];
		if (voice.volumeEnvelope.stage > 0 && voice.notePitch == note && voice.partIndex == partIndex) {
			voice.volumeEnvelope.keyChange(false);
			voice.envelopeB.keyChange(false);
			voice.envelopeC.keyChange(false);
		}
	}
}

// Every region of the instrument that holds the note gets a voice.
void SynthEngine::startVoiceForMatchingRegion(int32 partIndex, int32 note, int32 velocity, int32 volumeController) {
	int32 instrumentIndex = _runtime[partIndex].instrumentIndex;
	const SynthInstrument *instrument = _cache.instrument(instrumentIndex);
	if (!instrument)
		return;

	if (note < 128)
		note <<= 8;

	int32 key = (int16)(note >> 8);
	for (uint i = 0; i < instrument->regions.size(); i++) {
		const SynthRegion &region = instrument->regions[i];
		const SynthWave *wave = _cache.wave(instrumentIndex, i);
		if (wave && region.lowKey <= key && region.highKey >= key)
			initializeVoice(partIndex, i + 1, instrumentIndex, region, *wave, note, velocity, volumeController);
	}
}

// Takes the voice that is the best to give up: a free one, then one that is letting go, then the
// oldest. A part that plays softly (a volume of a sixteenth or less) does not take a voice that is
// playing.
void SynthEngine::initializeVoice(int32 partIndex, int32 regionIndex, int32 instrumentIndex, const SynthRegion &region, const SynthWave &wave,
		int32 note, int32 velocity, int32 volumeController) {
	SynthPartRuntime &part = _runtime[partIndex];
	const SynthWave *sample = &wave;
	const SynthTables &tables = _data.tables();

	int32 threshold = volumeController <= 0x1000 ? 0x1FFFFFFF : 0;

	// The note that is played again is let go
	for (int i = 0; i < kVoiceCount; i++) {
		SynthVoice &voice = _voices[i];
		if (voice.volumeEnvelope.stage > 0 && voice.partIndex == partIndex && voice.notePitch == note && voice.regionIndex == regionIndex)
			voice.volumeEnvelope.fastRelease();
	}

	int32 best = -1;
	int bestIndex = 0;

	for (int i = 0; i < kVoiceCount; i++) {
		const SynthVoice &candidate = _voices[i];
		int32 score = 0;
		int16 stage = candidate.volumeEnvelope.stage;

		if (stage == kEnvelopeIdle)
			score = 0x20000000;
		else if (stage == kEnvelopeRelease)
			score = 0x8000000;
		else if (stage == kEnvelopeFastRelease)
			score = 0x10000000;

		// A voice an octave away from the note, of the same part more than of another, is a poor
		// choice to keep
		if (note - 0xC00 == candidate.notePitch || note + 0xC00 == candidate.notePitch)
			score += candidate.partIndex == partIndex ? 0x4000000 : 0x2000000;

		int32 age = (int32)((uint32)candidate.age >> 5);
		if ((uint32)age > 0xFF)
			age = 0xFF;

		score += age;
		if (best < score) {
			best = score;
			bestIndex = i;
		}
	}

	if (best < threshold)
		return;

	SynthVoice &voice = _voices[bestIndex];
	voice.volumeEnvelope.stage = -1;
	voice.partIndex = partIndex;
	voice.regionIndex = regionIndex;
	voice.instrumentIndex = instrumentIndex;
	voice.sample = sample;
	voice.sampleBits = sample->sampleSize;
	voice.sampleFrame = 0;
	voice.loopStartFrame = 0;
	voice.loopEndFrame = 0;
	voice.limitFrame = 0;
	voice.hasLoop = false;
	voice.notePitch = note;

	for (int k = 0; k < kSynthKnobCount; k++)
		voice.knobs[k] = part.knobs[k];

	for (uint i = 0; i < region.knobs.size(); i++) {
		uint32 index = region.knobs[i].index();
		if (index < kSynthKnobCount)
			voice.knobs[index] = region.knobs[i].value;
	}

	int32 oldKnob28 = voice.knobs[28];
	voice.knobs[28] = -1;

	// The region is for the velocities that its knobs say
	if (voice.knobs[32] > velocity || voice.knobs[33] < velocity) {
		voice.volumeEnvelope.stage = kEnvelopeIdle;
		return;
	}

	int32 tickRate = (int32)((uint32)_blockMilliseconds16 >> 16);
	QuickTime::Fixed attack = QuickTime::fixMul(voice.knobs[1], synthFixPow(voice.knobs[63], (int32)((uint32)velocity << 9)));
	QuickTime::Fixed decay = QuickTime::fixMul(voice.knobs[2], synthFixPow(voice.knobs[5], 2 * note));
	voice.volumeEnvelope.initialize(tickRate, attack, decay, voice.knobs[3], voice.knobs[29], ((uint32)voice.knobs[30] << 8) + (uint32)voice.knobs[38],
			voice.knobs[6]);
	voice.envelopeB.initialize(tickRate, voice.knobs[39], voice.knobs[40], voice.knobs[41], voice.knobs[42],
			((uint32)voice.knobs[43] << 8) + (uint32)voice.knobs[45], voice.knobs[44]);
	voice.envelopeC.initialize(tickRate, voice.knobs[46], voice.knobs[47], voice.knobs[48], voice.knobs[49],
			((uint32)voice.knobs[50] << 8) + (uint32)voice.knobs[52], voice.knobs[51]);

	voice.sampleRootKey = sample->rootKey;
	voice.sampleRate = (int32)sample->sampleRate;
	voice.stepCurrent = 0;
	voice.stepTarget = 0;
	voice.pitchCacheKey = kSentinel;
	voice.pitchBase = synthMulDivRound(note - 0x3C00, voice.knobs[35], 100) + 0x3C00;

	// A glide starts from the pitch of the last note of the part
	if (part.lastPitch) {
		voice.pitchCurrent = part.lastPitch;
	} else {
		voice.pitchCurrent = voice.pitchBase;
		part.lastPitch = voice.pitchBase;
	}

	for (int i = 0; i < kVoiceCount; i++) {
		if (_voices[i].partIndex == partIndex)
			_voices[i].pitchSlideActive = 0;
	}

	voice.pitchSlideActive = 1;

	// Voices of the part that share the exclusive class of the new one (knob 28) are let go
	if (oldKnob28) {
		for (int i = 0; i < kVoiceCount; i++) {
			SynthVoice &other = _voices[i];
			if (other.volumeEnvelope.stage > 0 && other.partIndex == partIndex && other.knobs[28] == oldKnob28)
				other.volumeEnvelope.fastRelease();
		}
	}

	voice.knobs[28] = oldKnob28;

	voice.lfoB.waveform = voice.knobs[22];
	voice.lfoB.delay = (int32)((uint32)voice.knobs[19] << 16);
	voice.lfoB.fadeInTime = (int32)((uint32)voice.knobs[20] << 16);
	voice.lfoB.rate = (int32)((uint32)voice.knobs[21] << 16);
	voice.lfoB.depth = voice.knobs[23];
	voice.lfoB.offset = voice.knobs[27];
	voice.lfoB.reset();

	voice.lfoA.waveform = voice.knobs[10];
	voice.lfoA.delay = (int32)((uint32)voice.knobs[7] << 16);
	voice.lfoA.fadeInTime = (int32)((uint32)voice.knobs[8] << 16);
	voice.lfoA.rate = (int32)((uint32)voice.knobs[9] << 16);
	voice.lfoA.depth = voice.knobs[11];
	voice.lfoA.offset = 0;
	voice.lfoA.reset();

	voice.age = 0;
	voice.controlCountdown = 0;
	voice.filterHistory2 = 0;
	voice.filterHistory1 = 0;

	// The loudness for the velocity, with the knob that says how much it counts
	voice.velocityGain = QuickTime::fixMul(synthMulDivRound((int32)((uint32)(velocity + 1) << 9) - 0x8000, voice.knobs[34], 100) + 0x8000,
			tables.wholeToneRatio(voice.knobs[12]));
	voice.cachedPartGain = kSentinel;
	voice.cachedPartPan = kSentinel;
	voice.gainLeft = 0;
	voice.gainRight = 0;
	voice.samplePosition = 0;

	if (sample->loopEnd != sample->loopStart) {
		voice.hasLoop = true;
		voice.loopStartFrame = (int32)sample->loopStart;
		voice.loopEndFrame = (int32)sample->loopEnd;
		voice.limitFrame = (int32)sample->loopEnd;
	} else {
		voice.limitFrame = (int32)sample->frameCount;
	}

	bool pedalDown = part.controllers[10] >= 0x4000;
	voice.volumeEnvelope.restart();
	voice.volumeEnvelope.keyChange(true);
	voice.volumeEnvelope.pedalChange(pedalDown);
	voice.envelopeB.keyChange(true);
	voice.envelopeB.pedalChange(pedalDown);
	voice.envelopeC.keyChange(true);
	voice.envelopeC.pedalChange(pedalDown);
}

} // End of namespace QuickTimeModern
