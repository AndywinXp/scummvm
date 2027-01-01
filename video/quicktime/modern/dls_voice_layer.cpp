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

#include "video/quicktime/modern/dls_device.h"

#include "video/quicktime/modern/dls_voice.h"
#include "video/quicktime/modern/dls_voice_math.h"

namespace QuickTimeModern {

// The comparison with zero of the original takes a number that is not a number for a zero
static inline bool isNotZero(float value) {
	return value < 0.0f || value > 0.0f;
}

// The level under which a layer in its release is stopped: -25 decibels
static float releaseThreshold() {
	return (float)pow(10.0, -1.25);
}

// The block is mixed in pieces, each as long as the stretch of the volume envelope that keeps its
// stage. The position and the gains are kept as doubles and rounded to floats where they are stored.
// A layer that ends, or goes to its fast release, in the middle of a block keeps the values that the
// block started with, and the rest of the block stays empty.
void DLSVoiceLayer::render(int32 blockOffset, float *output, float *reverbOutput, int32 frameCount) {
	if (!output)
		return;

	if (!active)
		return;

	DLSChannelState *channel = voice->channelState;
	int32 gainScaleFlag = device()->property1991Value();

	if (startDelay == -1)
		startDelay = startTime - blockOffset;

	if (releaseTime != -1) {
		int32 timeToRelease = releaseTime - blockOffset;

		if (startDelay > 0)
			timeToRelease -= startDelay;

		if (timeToRelease < 0)
			timeToRelease = 0;

		volumeEnvelope.timeToRelease = timeToRelease;
		releaseTime = -1;
	}

	int32 remaining = frameCount;
	float *out = output;
	float *reverb = reverbOutput;

	if (startDelay > 0) {
		int32 skipped = startDelay;

		if (skipped >= frameCount)
			skipped = frameCount;

		startDelay -= skipped;
		remaining = frameCount - skipped;
		out += 2 * skipped;
		reverb += 2 * skipped;

		if (frameCount == skipped)
			return;
	}

	double pitchStep = getPlaybackStep(false);
	float gainScale = 0.0078125f;

	if (!gainScaleFlag)
		gainScale = 0.0054687499f;

	double baseGain = (double)gainScale * getGain(false);
	float seconds = (float)((double)remaining / sampleRate);

	lfo1.advance(seconds);
	lfo2.advance(seconds);

	double left = 1.0;
	double right = 1.0;

	getPanGains(&left, &right, false);

	float targetGainLeft = (float)(baseGain * left);
	float targetGainRight = (float)(baseGain * right);

	if (firstBlock) {
		pitchRatio = pitchStep;
		firstBlock = false;
		gainLeft = (double)targetGainLeft;
		gainRight = (double)targetGainRight;
	}

	float reverbSend = (float)channel->reverbSend.evaluate(false, false, kDLSCurveConcave);
	double framesInverse = 1.0 / (double)remaining;
	float startPosition = position;
	float startStep = (float)pitchRatio;
	float startGainLeft = (float)gainLeft;
	float startGainRight = (float)gainRight;
	float stepSlope = (float)((pitchStep - startStep) * framesInverse);
	float gainSlopeLeft = (float)(((double)targetGainLeft - startGainLeft) * framesInverse);
	float gainSlopeRight = (float)(((double)targetGainRight - startGainRight) * framesInverse);

	int32 dataBytes = (int32)wave->byteCount();
	int16 channelCount = (int16)wave->channels();
	int16 bytesPerSample = (int16)(wave->bitsPerSample() >> 3);
	double lastSample = (double)(dataBytes / (bytesPerSample * channelCount)) - 1.0;
	float lastIndex = (float)lastSample;

	if (lastSample < 0.0)
		lastIndex = 0.0f;

	int32 loopStart = (int32)region->waveSample.loopStart;
	int32 loopEnd = (int32)region->waveSample.loopLength + loopStart;
	float loopEndF = (float)loopEnd;
	double loopSpan = (double)loopEndF - (double)loopStart;
	float loopSpanF = (float)loopSpan;
	int32 loopSpanSamples = (int32)loopSpan;
	bool wrapping = loopStart != loopEnd;

	int32 startSample = (int32)startPosition;
	float basePosition = (float)startSample;
	const float *samples = wave->samples();

	if (!samples)
		return;

	// The samples that the wave has; the interpolation reads one past the position
	const int32 sampleCount = (int32)wave->sampleCount();
	int32 cursor = startSample;

	bool rampingGain = isNotZero(gainSlopeLeft) || isNotZero(gainSlopeRight);
	double positionNow = startPosition;
	float base = basePosition;
	float step = startStep;
	float gainNowLeft = startGainLeft;
	float gainNowRight = startGainRight;
	float level = volumeEnvelope.level;
	bool stopped = false;
	const float threshold = releaseThreshold();
	bool keepRunning = true; // False: the values that the block started with are stored.

	while (remaining > 0) {
		bool sustaining = volumeEnvelope.stage == DLSEnvelope::kStageSustain;
		int32 piece = volumeEnvelope.advance(&remaining);

		level = volumeEnvelope.level;

		float levelTarget = volumeEnvelope.target;
		float levelCoefficient = volumeEnvelope.coefficient;

		for (int32 frame = 0; frame < piece; frame++) {
			double fraction = positionNow - (double)base;

			while (fraction >= 1.0) {
				base = (float)((double)base + 1.0);
				fraction = positionNow - (double)base;
				cursor++;
			}

			double first = cursor >= 0 && cursor < sampleCount ? (double)samples[cursor] : 0.0;
			double second = cursor + 1 >= 0 && cursor + 1 < sampleCount ? (double)samples[cursor + 1] : 0.0;
			double interpolated = (fraction * (second - first) + first) * level;
			float leftSample = (float)(interpolated * gainNowLeft);
			double rightSample = interpolated * gainNowRight;

			out += 2;
			reverb += 2;
			out[-2] = (float)((double)out[-2] + leftSample);
			out[-1] = (float)((double)out[-1] + rightSample);

			if (!sustaining)
				level = (float)(((double)levelTarget - level) * levelCoefficient + level);

			reverb[-2] = (float)((double)reverb[-2] + (double)leftSample * reverbSend);
			reverb[-1] = (float)((double)reverb[-1] + rightSample * reverbSend);

			if (rampingGain) {
				gainNowLeft = (float)(gainNowLeft + gainSlopeLeft);
				gainNowRight = (float)(gainNowRight + gainSlopeRight);
			}

			positionNow += step;
			step = (float)(step + stepSlope);

			if (!wrapping) {
				if (!(positionNow < lastIndex)) {
					stopped = true;
					break;
				}
			} else if (!(positionNow < loopEndF)) {
				positionNow -= loopSpanF;
				base -= loopSpanF;
				cursor -= loopSpanSamples;
			}
		}

		if (stopped) {
			volumeEnvelope.stage = DLSEnvelope::kStageFinished;
			volumeEnvelope.timeToRelease = 0;
			keepRunning = false;
			break;
		}

		volumeEnvelope.level = level;

		if (volumeEnvelope.stage == DLSEnvelope::kStageRelease && level < threshold) {
			volumeEnvelope.stage = DLSEnvelope::kStageFastRelease;
			volumeEnvelope.stageRemaining = volumeEnvelope.fastReleaseSamples;
			keepRunning = false;
			break;
		}

		if (volumeEnvelope.timeToRelease == 0) {
			volumeEnvelope.timeToRelease = DLSEnvelope::kHeld;
			volumeEnvelope.stage = DLSEnvelope::kStageRelease;
			volumeEnvelope.stageRemaining = volumeEnvelope.releaseSamples;
		}
	}

	if (keepRunning) {
		position = (float)positionNow;
		pitchRatio = (double)step;
		gainLeft = (double)gainNowLeft;
		gainRight = (double)gainNowRight;
	} else {
		position = startPosition;
		pitchRatio = (double)startStep;
		gainLeft = (double)startGainLeft;
		gainRight = (double)startGainRight;
	}

	outputLevel = (double)level * baseGain;
	active = volumeEnvelope.stage != DLSEnvelope::kStageFinished;

	if (!active) {
		outputLevel = 0.0;

		voice->layerFinished();
	}
}

} // End of namespace QuickTimeModern
