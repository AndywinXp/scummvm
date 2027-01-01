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

#include "video/quicktime/modern/synth_modulation.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/synth_data.h"
#include "video/quicktime/modern/synth_math.h"

namespace QuickTimeModern {

namespace {

const uint32 kInitialRandomState[17] = {
	0x092DDB6E, 0x3075744C, 0xF59BAFB8, 0x908F24FA, 0x55E6F4B6, 0x7F3523F4, 0x766CC650, 0x040BC817, 0x25EB4BA9,
	0x7EDD90AC, 0x690C8702, 0x1CAA40B5, 0x87E1E899, 0x2FA36A6C, 0xCD2D70EB, 0xDAA4BF16, 0x0C7058C3};

// The next level of a segment: the level times a factor for the exponential ones, a step with half
// a step of look ahead for the others. The limit is not passed.
QuickTime::Fixed applyStep(QuickTime::Fixed level, QuickTime::Fixed step, QuickTime::Fixed limit, bool exponential) {
	if (exponential) {
		QuickTime::Fixed result = QuickTime::fixMul(level, step);
		if (step > 0x10000) {
			if (limit < result)
				return limit;
		} else if (limit > result) {
			return limit;
		}

		return result;
	}

	QuickTime::Fixed lookAhead = (step >> 1) + step + level;
	if (step > 0) {
		if (limit < lookAhead)
			return limit;
	} else if (limit > lookAhead) {
		return limit;
	}

	return step + level;
}

} // End of anonymous namespace

SynthRandom::SynthRandom() : _tapA(0), _tapB(9) {
	for (uint i = 0; i < kLength; i++)
		_state[i] = kInitialRandomState[i];
}

uint32 SynthRandom::next() {
	uint32 result = _state[_tapA];
	_state[_tapB] += result;

	if (++_tapA >= kLength)
		_tapA = 0;

	if (++_tapB >= kLength)
		_tapB = 0;

	return result;
}

QuickTime::Fixed SynthEnvelope::computeStep(int32 levelChange, int32 time, int32 curveFlags) const {
	if (curveFlags) {
		if (curveFlags & 0x100)
			return 0x10000;

		int32 exponent = QuickTime::fixDiv(tickRate, time);
		if (levelChange >= 0)
			exponent = -exponent;

		return synthFixPow(1, exponent);
	}

	int32 ticks = ((tickRate >> 1) + time) / tickRate;
	if (ticks < 1)
		ticks = 1;

	return (levelChange + (ticks >> 1)) / ticks;
}

void SynthEnvelope::initialize(int32 rate, int32 attack, int32 decay, QuickTime::Fixed sustainScale, int32 sustainSlope, uint32 curveFlags,
		int32 release) {
	memset(this, 0, sizeof(*this));
	tickRate = rate;
	attackTime = attack;
	decayTime = decay;
	peakLevel = 0x4000000;
	sustainLevel = QuickTime::fixMul(0x4000000, sustainScale);
	sustainSlopeTime = sustainSlope;
	releaseTime = release;
	flags = curveFlags;
	attackStep = computeStep(peakLevel, attackTime, (int32)(flags & 1));
	decayStep = computeStep(sustainLevel - peakLevel, decayTime, (int32)(flags & 2));
	sustainStep = computeStep(-sustainLevel, sustainSlopeTime, (int32)(flags & 0x104));
	releaseStep = computeStep(-sustainLevel, releaseTime, (int32)(flags & 8));
	restart();
}

void SynthEnvelope::restart() {
	gate = 0;
	level = 0;
	stage = kEnvelopeAttack;
	tickCount = 0;
}

void SynthEnvelope::keyChange(bool keyDown) {
	if (keyDown) {
		gate |= kEnvelopeKeyDown;
		stage = kEnvelopeAttack;

		if (flags & 1) {
			// An exponential attack cannot start from zero: it starts from the first step
			nextLevel = (QuickTime::fixDiv(0x10000, (int32)((uint32)attackStep & 0xFFFF)) + 0x8000) >> 16;
			if (nextLevel < 1024)
				nextLevel = 1024;
		} else {
			nextLevel = 0;
		}
	} else {
		gate = (uint16)(gate & ~kEnvelopeKeyDown);
		if ((gate & kEnvelopePedalHold) == 0)
			beginRelease();
	}
}

void SynthEnvelope::pedalChange(bool pedalDown) {
	if (pedalDown) {
		gate |= kEnvelopePedalHold;
		return;
	}

	gate = (uint16)(gate & ~kEnvelopePedalHold);
	if ((gate & kEnvelopeKeyDown) == 0)
		beginRelease();
}

// A key released before the first tick of a fast attack jumps straight to the peak.
void SynthEnvelope::beginRelease() {
	if (tickCount == 0 && stage == kEnvelopeAttack && attackTime <= (tickRate >> 1)) {
		nextLevel = peakLevel;
		level = peakLevel;
	}

	stage = kEnvelopeRelease;
	releaseStep = computeStep(-nextLevel, releaseTime, (int32)(flags & 8));
}

// A segment that is finished goes on with the next one in the same tick.
void SynthEnvelope::tick() {
	int32 current = nextLevel;
	level = current;
	tickCount++;

	switch (stage) {
	case kEnvelopeAttack:
		if (attackTime && current != peakLevel) {
			nextLevel = applyStep(current, attackStep, peakLevel, (flags & 1) != 0);
			return;
		}

		stage = kEnvelopeDecay;
		current = peakLevel;
		level = current;
		// fall through
	case kEnvelopeDecay:
		if (decayTime && current != sustainLevel) {
			nextLevel = applyStep(level, decayStep, sustainLevel, (flags & 2) != 0);
			return;
		}

		stage = kEnvelopeSustain;
		current = sustainLevel;
		level = current;
		// fall through
	case kEnvelopeSustain:
		if (current == 1024) {
			nextLevel = 0;
			level = 0;
			stage = kEnvelopeIdle;
			return;
		}

		nextLevel = applyStep(level, sustainStep, 1024, (flags & 4) != 0);
		return;
	case kEnvelopeRelease:
		if (!releaseTime || current == 1024) {
			nextLevel = 0;
			level = 0;
			stage = kEnvelopeIdle;
			return;
		}

		nextLevel = applyStep(current, releaseStep, 1024, (flags & 8) != 0);
		return;
	case kEnvelopeFastRelease:
		nextLevel = 0;
		if (!current) {
			level = 0;
			stage = kEnvelopeIdle;
		}

		return;
	default:
		return;
	}
}

void SynthLFO::reset() {
	elapsed = 0;
	phase = 0;
	output = 0;
	previousOutput = 0;
	stepDirty = 1;
}

void SynthLFO::tick(int32 length, const SynthTables &tables, SynthRandom &random) {
	previousOutput = output;
	if (tickLength != length)
		stepDirty = 1;

	if (stepDirty) {
		tickLength = length;
		phaseStep = QuickTime::fixDiv(length, rate);
		stepDirty = 0;
	}

	if (delay + fadeInTime >= elapsed)
		elapsed += length;

	phase = (int32)(uint16)(phaseStep + phase);
	if (elapsed < delay)
		return;

	QuickTime::Fixed shaped;
	int32 value;

	switch (waveform) {
	case kLFOSine:
		shaped = QuickTime::fixMul(tables.sine[phase >> 8], depth);
		break;
	case kLFOTriangle:
		value = 4 * phase;
		value = value >= 0x20000 ? 196608 - value : value - 0x10000;
		shaped = QuickTime::fixMul(value, depth);
		break;
	case kLFOSawUp:
		shaped = QuickTime::fixMul(2 * phase - 0x10000, depth);
		break;
	case kLFOSawDown:
		shaped = QuickTime::fixMul(2 * (0x8000 - phase), depth);
		break;
	case kLFOSquareHalf:
		shaped = phase <= 0x8000 ? 0 : depth;
		break;
	case kLFOSquare:
		shaped = phase <= 0x8000 ? -depth : depth;
		break;
	case kLFONoise:
		// A new random number each time the phase wraps; the original reads an unset word in
		// between
		value = phase >= phaseStep ? 0 : (int32)(random.next() & 0x1FFFF) - 0x10000;
		shaped = QuickTime::fixMul(value, depth);
		break;
	default:
		shaped = 0;
		break;
	}

	int32 result = offset + shaped;
	if (fadeInTime + delay >= elapsed)
		result = synthMulDivRound(result, elapsed - delay, fadeInTime);

	output = result;
}

} // End of namespace QuickTimeModern
