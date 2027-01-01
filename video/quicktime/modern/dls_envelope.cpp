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

#pragma STDC FP_CONTRACT OFF

#include "video/quicktime/modern/dls_envelope.h"

#include "video/quicktime/modern/dls_voice_math.h"

namespace QuickTimeModern {

DLSEnvelope::DLSEnvelope() : sampleRate(0.0f), coefficient(0.0f), level(0.0f), target(0.0f), delaySamples(0), attackSamples(0),
		holdSamples(0), decaySamples(0), sustainLevel(0.0f), releaseSamples(0), fastReleaseSamples(0), attackScale(0.0f),
		attackCoefficient(0.0f), decayCoefficient(0.0f), releaseCoefficient(0.0f), fastReleaseCoefficient(0.0f),
		stageRemaining(0), timeToRelease(0), stage(kStageFinished), nextStage(kStageFinished) {
	params.delay = 0.0f;
	params.attack = 0.0f;
	params.hold = 0.0f;
	params.decay = 0.0f;
	params.sustain = 1.0f;
	params.release = 0.0f;
}

void DLSEnvelope::prepare() {
	// The level that a curve reaches when it is over: -96 decibels
	const double floorLevel = pow(10.0, -4.8);
	double rate = (double)sampleRate;

	delaySamples = dlsTruncate((double)params.delay * rate);
	attackSamples = dlsTruncate((double)params.attack * rate);
	holdSamples = dlsTruncate((double)params.hold * rate);
	decaySamples = dlsTruncate((double)params.decay * rate);
	sustainLevel = params.sustain;
	releaseSamples = dlsTruncate((double)params.release * rate);
	fastReleaseSamples = dlsTruncate(rate * (double)0.0049999999f);

	// A decay or a release shorter than 5 samples lasts 5
	if (decaySamples < 5)
		decaySamples = 5;

	if (releaseSamples < 5)
		releaseSamples = 5;

	if (attackSamples <= 0)
		attackScale = 1.0f;
	else
		attackScale = (float)(1.0 / (double)attackSamples);

	attackCoefficient = (float)(1.0 - pow(floorLevel, 1.0 / (double)attackSamples));
	decayCoefficient = (float)(1.0 - pow(floorLevel, 1.0 / (double)decaySamples));
	releaseCoefficient = (float)(1.0 - pow(floorLevel, 1.0 / (double)releaseSamples));
	fastReleaseCoefficient = (float)(1.0 - pow(floorLevel, 1.0 / (double)fastReleaseSamples));
}

void DLSEnvelope::applyKeyToDecay(uint8 key, int32 scale) {
	double seconds = 0.0;

	if (scale && scale != kDLSNoTime)
		seconds = dlsTimeToSeconds(scale);

	params.decay = (float)((double)key * seconds * 0.0078125 + (double)params.decay);
}

void DLSEnvelope::applyVelocityToAttack(uint8 velocity, int32 scale) {
	double seconds = 0.0;

	if (scale && scale != kDLSNoTime)
		seconds = dlsTimeToSeconds(scale);

	params.attack = (float)((double)velocity * seconds * 0.0078125 + (double)params.attack);
}

int32 DLSEnvelope::advance(int32 *frames) {
	int32 stageLength;

	switch (stage) {
	case kStageDelay:
		coefficient = 0.0f;
		target = 0.0f;
		stageLength = delaySamples;
		nextStage = kStageAttack;
		break;
	case kStageAttack:
		coefficient = attackCoefficient;
		target = 1.0f;
		stageLength = attackSamples;
		nextStage = kStageHold;
		break;
	case kStageHold:
		coefficient = attackCoefficient;
		target = 1.0f;
		stageLength = holdSamples;
		nextStage = kStageDecay;
		break;
	case kStageDecay:
		coefficient = decayCoefficient;
		target = sustainLevel;
		stageLength = decaySamples;
		nextStage = kStageSustain;
		break;
	case kStageSustain:
		coefficient = decayCoefficient;
		target = sustainLevel;
		stageLength = timeToRelease;
		nextStage = kStageRelease;
		break;
	case kStageRelease:
		coefficient = releaseCoefficient;
		target = 0.0f;
		stageLength = releaseSamples;
		nextStage = kStageFinished;
		break;
	case kStageFastRelease:
		coefficient = fastReleaseCoefficient;
		target = 0.0f;
		stageLength = fastReleaseSamples;
		nextStage = kStageFinished;
		break;
	default:
		// The finished stage keeps itself
		coefficient = 0.8f;
		target = 0.0f;
		stageLength = kHeld;
		nextStage = kStageFinished;
		break;
	}

	if (!stageRemaining)
		stageRemaining = stageLength;

	int32 taken = stageRemaining;

	if (taken >= *frames)
		taken = *frames;

	if (taken >= timeToRelease)
		taken = timeToRelease;

	*frames -= taken;
	timeToRelease -= taken;
	stageRemaining -= taken;

	if (!stageRemaining) {
		stage = nextStage;

		if (nextStage == kStageHold)
			level = 1.0f;
	}

	return taken;
}

} // End of namespace QuickTimeModern
