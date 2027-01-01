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

// A buffer of a power of two number of frames that holds at least the given ones, of stereo words.
void SynthEngine::allocateMixBuffer(SynthMixBuffer &buffer, uint32 frames) {
	uint32 size = frames;
	if (((size - 1) & size) != 0) {
		uint32 rounded = 1;
		for (; size; rounded *= 2)
			size >>= 1;

		size = rounded;
	}

	// Two words of 4 bytes for each frame
	uint32 bytes = size << 3;
	buffer.data.clear();
	buffer.data.resize(bytes / 4);
	buffer.mask = bytes - 1;
	buffer.offset = 0;
	buffer.dirty = false;
	buffer.hasReverbTail = false;
	buffer.silentSlices = 0;
}

SynthEngine::SynthEngine(const SynthData &data, SsaiBank *bank, uint rate, QuickTime::Version version)
		: _data(data), _rate(rate), _sampleRate(rate << 16), _cache(bank, rate << 16), _masterTune(0), _masterVolume(0x7FFF),
		_reverbHistory1(0), _reverbHistory2(0) {
	// The mixer works on slices of 128 frames made of eight blocks, with a control update for each
	// slice
	_blockShift = 3;
	_controlInterval = 1;
	_outputShift = 6;
	_headroomShift = 5;
	_blocksPerSlice = 1 << _blockShift;
	_blockLastFrame = (kSliceFrames - 1) >> _blockShift;
	_blockMilliseconds16 = synthUnsignedMulDiv(kSliceFrames << 8, 0x3E80000, _sampleRate >> 8);
	_controlMilliseconds16 = _controlInterval * _blockMilliseconds16;

	memset(_runtime, 0, sizeof(_runtime));
	memset(_voices, 0, sizeof(_voices));

	for (int i = 0; i < kSynthPartCount; i++) {
		SynthPart &part = _parts[i];
		part.polyphony = 0;
		part.requestedInstrumentID = 0;
		part.resolvedInstrumentID = 0;
		part.pendingInstrumentID = 0;
		part.instrumentIndex = 0;
		part.nameStale = false;

		for (int k = 0; k < kSynthControllerCount; k++)
			part.controllers[k] = _data.controllerDefault(k);

		for (int k = 0; k < kSynthKnobCount; k++)
			part.knobs[k] = _data.instrumentKnobDefault(k);
	}

	for (int i = 0; i < kSynthGlobalKnobCount; i++)
		_globalKnobValues[i] = _data.globalKnobDefault(i);

	for (int i = 0; i < kSynthStatisticKnobCount; i++)
		_statisticKnobValues[i] = _data.statisticKnobDefault(i);

	for (int i = 0; i < kVoiceCount; i++) {
		_voices[i].pitchCacheKey = kSentinel;
		_voices[i].controlCountdown = 0;
	}

	// The reverb keeps 300 milliseconds
	allocateMixBuffer(_mixBuffer, kSliceFrames * 4);
	allocateMixBuffer(_reverbBuffer, kSliceFrames * (uint32)(QuickTime::fixDiv(300, _blockMilliseconds16) + 1));
	buildFilterCosineTable();
}

uint SynthEngine::activeVoiceCount() const {
	uint count = 0;
	for (int i = 0; i < kVoiceCount; i++) {
		if (_voices[i].volumeEnvelope.stage > 0)
			count++;
	}

	return count;
}

void SynthEngine::renderSlice(int16 *out) {
	mixActiveVoices();
	processReverb();
	convertToOutput(out);

	// The next slice is made in the next chunk of the buffers
	const uint32 chunkBytes = kSliceFrames * 8;
	_mixBuffer.offset = _mixBuffer.mask & (chunkBytes + _mixBuffer.offset);
	_reverbBuffer.offset = _reverbBuffer.mask & (chunkBytes + _reverbBuffer.offset);
}

} // End of namespace QuickTimeModern
