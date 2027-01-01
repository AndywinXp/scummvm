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

#ifndef VIDEO_QUICKTIME_MODERN_SYNTH_MODULATION_H
#define VIDEO_QUICKTIME_MODERN_SYNTH_MODULATION_H

#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

struct SynthTables;

/**
 * The generator of the random numbers of the synthesizer: each number is added
 * to another one of a ring of seventeen.
 */
class SynthRandom {
public:
	SynthRandom();

	uint32 next();

private:
	enum {
		kLength = 17
	};

	uint32 _state[kLength];
	uint _tapA;
	uint _tapB;
};

enum SynthEnvelopeStage {
	kEnvelopeIdle = 0,   // the voice that has it is free
	kEnvelopeAttack = 1,
	kEnvelopeDecay = 2,
	kEnvelopeSustain = 3,
	kEnvelopeRelease = 4,
	kEnvelopeFastRelease = 5
};

enum {
	kEnvelopeKeyDown = 1,
	kEnvelopePedalHold = 2
};

/**
 * A generator of segments that gives the level of a voice (or of a modulation) at every control
 * tick: attack, decay, a slope while the key is held, and a release when the key and the pedal are
 * both up. Levels are 6.26 numbers (0x4000000 is the peak), the steps are per tick.
 */
struct SynthEnvelope {
	int32 tickRate;
	uint32 flags;          // Bits 0 to 3: the segment (attack, decay, sustain, release) is exponential. 0x100: the sustain is instant.
	int32 attackTime;
	int32 peakLevel;
	int32 decayTime;
	int32 sustainLevel;
	int32 sustainSlopeTime;
	int32 releaseTime;
	int32 attackStep;
	int32 decayStep;
	int32 sustainStep;
	int32 releaseStep;
	uint16 gate;
	int16 stage;           // SynthEnvelopeStage; -1 while a voice is being set up
	int32 level;           // The level of the tick that is mixed.
	int32 nextLevel;       // The level that the next tick starts from.
	int32 tickCount;

	/**
	 * @param sustainScale  The sustain level as a part of the peak, 16.16.
	 */
	void initialize(int32 tickRate, int32 attackTime, int32 decayTime, QuickTime::Fixed sustainScale, int32 sustainSlopeTime, uint32 flags,
			int32 releaseTime);

	void restart();
	void keyChange(bool keyDown);
	void pedalChange(bool pedalDown);
	void fastRelease() { stage = kEnvelopeFastRelease; }

	/** Move to the next tick. */
	void tick();

private:
	QuickTime::Fixed computeStep(int32 level, int32 time, int32 curveFlags) const;
	void beginRelease();
};

enum SynthLFOWave {
	kLFOSine = 1,
	kLFOTriangle = 2,
	kLFOSawUp = 3,
	kLFOSawDown = 4,
	kLFOSquareHalf = 5,
	kLFOSquare = 6,
	kLFONoise = 7
};

/** A low frequency oscillator with a delay and a fade in. */
struct SynthLFO {
	int32 waveform;
	int32 delay;
	int32 fadeInTime;
	int32 rate;
	int32 depth;
	int32 offset;
	int32 stepDirty;
	int32 tickLength;
	int32 phaseStep;
	int32 elapsed;
	int32 phase;           // 16 bits
	int32 output;
	int32 previousOutput;

	/** Start again from the beginning of the delay. */
	void reset();

	/**
	 * Move on by one control tick.
	 *
	 * @param tickLength  The length of a tick in milliseconds, 16.16.
	 */
	void tick(int32 tickLength, const SynthTables &tables, SynthRandom &random);
};

} // End of namespace QuickTimeModern

#endif
