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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_ENVELOPE_H
#define VIDEO_QUICKTIME_MODERN_DLS_ENVELOPE_H

#include "video/quicktime/modern/dls_articulation.h"

namespace QuickTimeModern {

/**
 * The volume envelope of a voice layer: delay, attack, hold, decay, sustain and
 * release, and a fast release that stops a voice quickly. Within a stage the level
 * moves toward a target by a fixed fraction of the distance at every sample.
 */
class DLSEnvelope {
public:
	enum Stage {
		kStageDelay = 0,
		kStageAttack = 1,
		kStageHold = 2,
		kStageDecay = 3,
		kStageSustain = 4,
		kStageRelease = 5,
		kStageFastRelease = 6,
		kStageFinished = 7
	};

	/** timeToRelease while the key is down: four hours at 44100 Hz. */
	static const int32 kHeld = 635040000;

	DLSEnvelopeTimes params;
	float sampleRate;
	float coefficient; // The fraction of the distance to the target that one sample covers.
	float level;
	float target;
	int32 delaySamples;
	int32 attackSamples;
	int32 holdSamples;
	int32 decaySamples;
	float sustainLevel;
	int32 releaseSamples;
	int32 fastReleaseSamples;
	float attackScale;
	float attackCoefficient;
	float decayCoefficient;
	float releaseCoefficient;
	float fastReleaseCoefficient;
	int32 stageRemaining; // The samples that the current stage still has.
	int32 timeToRelease;  // The samples until the release starts.
	int32 stage;
	int32 nextStage;

	DLSEnvelope();

	/** Turn the times in seconds into sample counts and coefficients. */
	void prepare();

	/**
	 * The time of the decay is longer for a higher key (the scale is a time per
	 * octave... of 128 keys).
	 */
	void applyKeyToDecay(uint8 key, int32 scale);

	/** The time of the attack is longer for a harder note. */
	void applyVelocityToAttack(uint8 velocity, int32 scale);

	/**
	 * The samples that can be made before the stage ends, the release starts or the block
	 * ends; the stage state moves on. The coefficient and the target are set for them.
	 *
	 * @param frames  The samples left in the block; the samples taken are subtracted.
	 * @return the samples taken
	 */
	int32 advance(int32 *frames);
};

} // End of namespace QuickTimeModern

#endif
