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

#ifndef VIDEO_QUICKTIME_MODERN_SYNTH_ENGINE_H
#define VIDEO_QUICKTIME_MODERN_SYNTH_ENGINE_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/synth_data.h"
#include "video/quicktime/modern/synth_instrument.h"
#include "video/quicktime/modern/synth_modulation.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * A circular buffer of 32 bit words that the voices add into: it holds the samples of a few
 * slices, and the slice that is made is a chunk of it that moves on by one slice at a time.
 */
struct SynthMixBuffer {
	Common::Array<int32> data;
	uint32 mask;            // The size of the buffer in bytes, less one.
	uint32 offset;          // The start of the chunk of the slice that is made, in bytes.
	bool dirty;             // A voice has mixed into the chunk.
	bool hasReverbTail;
	int16 silentSlices;     // The slices since a voice mixed into the buffer.

	SynthMixBuffer() : mask(0), offset(0), dirty(false), hasReverbTail(false), silentSlices(0) {}

	bool isAllocated() const { return !data.empty(); }
	int32 *chunk() { return data.data() + offset / 4; }
};

/** A note that plays. */
struct SynthVoice {
	int32 knobs[kSynthKnobCount];   // The knobs of the part when the note started, with those of the region.
	int32 partIndex;
	int32 regionIndex;
	int32 instrumentIndex;
	const SynthWave *sample;
	uint32 samplePosition;          // The low 16 bits are the fraction between two frames.
	int32 sampleBits;
	int32 sampleFrame;              // The frame that is played.
	int32 limitFrame;               // The end of the sample, or the end of its loop.
	int32 loopStartFrame;
	int32 loopEndFrame;
	bool hasLoop;
	int32 age;
	int32 controlCountdown;
	SynthEnvelope volumeEnvelope;   // Its stage says whether the voice is in use.
	SynthLFO lfoA;
	SynthEnvelope envelopeB;
	SynthEnvelope envelopeC;
	int32 cachedPartGain;
	int32 cachedPartPan;
	int32 velocityGain;
	int32 combinedGain;
	int32 panBalance;
	int32 gainLeft;
	int32 gainLeftTarget;
	int32 gainLeftStep;
	int32 gainRight;
	int32 gainRightTarget;
	int32 gainRightStep;
	SynthLFO lfoB;
	int32 notePitch;                // The note, 8 bits of fraction.
	int32 pitchBase;
	int32 pitchCurrent;
	int32 pitchSlideActive;
	int32 stepCurrent;              // The step in the sample per output frame, 16.16.
	int32 stepTarget;
	int32 stepDelta;
	int32 pitchCacheKey;            // The pitch that stepTarget was made for.
	SynthMixBuffer *destination;
	int32 filterHistory1;
	int32 filterHistory2;
	int32 sampleRootKey;
	int32 sampleRate;
	int32 filterCoefficientA;
	int32 filterCoefficientB;
	int32 filterGain;
};

/** One of the parts as the calls on the synthesizer see it. */
struct SynthPart {
	int32 polyphony;              // 0 for a part that is not in use.
	int32 requestedInstrumentID;
	int32 resolvedInstrumentID;
	int32 pendingInstrumentID;
	int32 instrumentIndex;
	Common::String name;
	bool nameStale;
	int32 controllers[kSynthControllerCount];
	int32 knobs[kSynthKnobCount];
};

/** One of the parts as the mixer sees it. */
struct SynthPartRuntime {
	int32 instrumentIndex;
	int32 knobs[kSynthKnobCount];
	int32 controllers[kSynthControllerCount];
	int32 lfoBDepth;
	int32 lfoADepth;
	int32 lastPitch;
	int32 outputGain;             // 0x12345678: it has to be computed again.
	int32 portamentoStep;         // 0xFFFF: no glide.
};

/**
 * The wavetable synthesizer of QuickTime 3.0 and 4.1.2: 48 parts that play up to 48 notes of 8 or
 * 16 bit samples, mixed in slices of 128 frames with interpolation, a filter for each voice, a
 * reverb, into 16 bit stereo. The calls are those of the music component that the original exposes,
 * with part numbers counted from 1; each one takes effect before the next slice is made.
 */
class SynthEngine {
public:
	enum {
		kSliceFrames = 128,
		kVoiceCount = 48,
		kMaxPartPolyphony = 184   // The most that the parts can ask for together.
	};

	/**
	 * @param data    The tables of the original; they must outlive the engine.
	 * @param bank    The instruments, 0 for none; not owned, it must outlive the engine.
	 * @param rate    The rate of the output in Hz.
	 */
	SynthEngine(const SynthData &data, SsaiBank *bank, uint rate, QuickTime::Version version);

	uint rate() const { return _rate; }

	int32 setPart(int32 partNumber, int32 midiChannel, int32 polyphony);
	int32 getPart(int32 partNumber, int32 &midiChannel, int32 &polyphony) const;
	int32 setPartInstrumentNumber(int32 partNumber, uint32 instrumentNumber);
	int32 getPartInstrumentNumber(int32 partNumber) const;
	int32 playNote(int32 partNumber, int32 pitch, int32 velocity);
	int32 setPartController(int32 partNumber, int32 controller, int32 value);
	int32 getPartController(int32 partNumber, int32 controller) const;
	int32 resetPart(int32 partNumber);
	int32 setPartKnob(int32 partNumber, int32 knobID, int32 value);
	int32 getPartKnob(int32 partNumber, int32 knobID) const;
	int32 setKnob(int32 knobID, int32 value);
	int32 getKnob(int32 knobID) const;
	int32 setMasterTune(uint16 masterTune);
	int32 getMasterTune() const { return _masterTune; }

	/**
	 * Read the instrument that a number names from the bank ahead of its use;
	 * any thread.
	 */
	void prepareInstrument(int32 number) { _cache.prepare(number); }

	/** Make the next slice: kSliceFrames frames of left and right samples. */
	void renderSlice(int16 *out);

	/** The number of voices that are playing. */
	uint activeVoiceCount() const;

private:
	enum {
		kSentinel = 0x12345678   // A cached value that has to be computed again.
	};

	const SynthData &_data;
	uint _rate;
	uint32 _sampleRate;          // 16.16
	SynthInstrumentCache _cache;
	SynthRandom _random;

	// What follows from the rate
	int32 _blockMilliseconds16;
	int32 _controlMilliseconds16;
	int32 _blocksPerSlice;
	int32 _blockLastFrame;
	int32 _blockShift;
	int32 _outputShift;
	int32 _headroomShift;
	int32 _controlInterval;

	SynthPart _parts[kSynthPartCount];
	SynthPartRuntime _runtime[kSynthPartCount];
	SynthVoice _voices[kVoiceCount];
	int32 _masterTune;
	int32 _masterVolume;
	int32 _globalKnobValues[kSynthGlobalKnobCount];
	int32 _statisticKnobValues[kSynthStatisticKnobCount];
	SynthMixBuffer _mixBuffer;
	SynthMixBuffer _reverbBuffer;
	int32 _reverbHistory1;
	int32 _reverbHistory2;
	Common::Array<int32> _filterCosine;   // The cosine of the cut off of the voice filter, by pitch.

	// Parts and commands (synth_parts.cpp)
	int32 setPartInstrument(int32 partIndex, uint32 instrumentNumber);
	void setPartInstrumentIndex(int32 partIndex, int32 entry);
	void applyDefaultControllers(int32 partIndex);
	void rebuildPartKnobs(int32 partIndex);
	void cancelPartNotes(int32 partIndex);
	int32 resolveController(int32 requested, int32 &resolved, int32 *value, bool clamp) const;
	void applyController(int32 partIndex, int32 slot, int32 value);
	void applyKnob(int32 partIndex, int32 knobID, int32 value);
	void updateVoiceDerivedPosition(SynthPartRuntime &runtime);
	void updateVoiceRateIndex(SynthPartRuntime &runtime);
	void updateMatchingVoices(int32 partIndex, int32 value);

	// Voices (synth_voices.cpp)
	void startOrStopVoice(int32 partIndex, int32 note, int32 velocity);
	void startVoiceForMatchingRegion(int32 partIndex, int32 note, int32 velocity, int32 volumeController);
	void initializeVoice(int32 partIndex, int32 regionIndex, int32 instrumentIndex, const SynthRegion &region, const SynthWave &wave, int32 note,
			int32 velocity, int32 volumeController);
	void releaseMatchingVoices(int32 partIndex, int32 note);

	void allocateMixBuffer(SynthMixBuffer &buffer, uint32 frames);
	void restartRenderer();

	// Mixing (synth_mixer.cpp)
	void mixActiveVoices();
	void mixVoice(SynthVoice &voice);
	void updateVoiceGains(SynthVoice &voice, const SynthPartRuntime &part, int32 shift);
	void updateVoicePitch(SynthVoice &voice, SynthPartRuntime &part, int32 shift);
	void updateVoiceFilter(SynthVoice &voice, SynthPartRuntime &part);
	void mixKernel(SynthVoice &voice);
	void resetMixBuffer(SynthMixBuffer &buffer);
	void buildFilterCosineTable();

	// The output (synth_output.cpp)
	void processReverb();
	void accumulateReverb();
	void convertToOutput(int16 *out);
};

} // End of namespace QuickTimeModern

#endif
