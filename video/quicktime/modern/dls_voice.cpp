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

#include "video/quicktime/modern/dls_collection.h"

#include "video/quicktime/modern/dls_device.h"
#include "video/quicktime/modern/dls_voice.h"
#include "video/quicktime/modern/dls_voice_manager.h"
#include "video/quicktime/modern/dls_voice_math.h"

namespace QuickTimeModern {

// The slots of the articulation that a layer reads
enum {
	kSlotKeyToDecay = 12,
	kSlotVelocityToAttack = 11,
	kSlotLfo2GainDepth = 33,
	kSlotLfo2GainModDepth = 34,
	kSlotVelocityBase = 36,
	kSlotPitchWheelToPitch = 42,
	kSlotLfo1PitchDepth = 43,
	kSlotLfo1PitchModDepth = 44,
	kSlotLfo2PitchDepth = 46,
	kSlotLfo2PitchModDepth = 47,
	kSlotPanOffset = 50,
	kSlotPanScale = 51
};

DLSVoiceLayer::DLSVoiceLayer() : previous(nullptr), next(nullptr), voice(nullptr), region(nullptr), wave(nullptr), sampleRate(0.0),
		startTime(0), startDelay(-1), releaseTime(-1), position(0.0f), pitchRatio(1.0), gainLeft(1.0), gainRight(1.0), velocityGain(1.0),
		cachedMasterControl1(-100.0), firstBlock(true), active(false), lfo2GainActive(false), lfo2PitchActive(false), lfo1PitchActive(false),
		panLeft(1.0), panRight(1.0), gain(1.0), outputLevel(0.0), playbackStep(1.0), lfo1PitchDepth(0.0), lfo1PitchModDepth(0.0),
		lfo2PitchDepth(0.0), lfo2PitchModDepth(0.0), lfo2GainDepth(0.0), lfo2GainModDepth(0.0) {
}

DLSMusicDevice *DLSVoiceLayer::device() const {
	return voice->musicDevice;
}

void DLSVoiceLayer::construct(DLSVoice *owner, const DLSRegion *playedRegion, const DLSWave *playedWave, int32 time) {
	voice = owner;
	startDelay = -1;
	releaseTime = -1;
	startTime = time;
	region = playedRegion;
	wave = playedWave;
	position = 0.0f;
	pitchRatio = 1.0;
	gainLeft = 1.0;
	gainRight = 1.0;
	velocityGain = 1.0;

	volumeEnvelope.params = region->envelope;
	volumeEnvelope.stage = DLSEnvelope::kStageFinished;

	lfo1.params = &DLSLfoParams::standard();
	lfo1.reset();
	lfo2.params = &DLSLfoParams::standard();
	lfo2.reset();

	cachedMasterControl1 = -100.0;
	firstBlock = true;
	active = false;
	cachedPan = DLSWordController();
	panLeft = 1.0;
	panRight = 1.0;
	cachedVolume = DLSWordController();
	cachedExpression = DLSWordController();
	gain = 1.0;
	outputLevel = 0.0;
	cachedPitchBend = DLSWordController();
	playbackStep = 1.0;

	sampleRate = device()->sampleRate();

	// The velocity goes through the concave curve and, as the original does it, through decibels and back
	double transformed = dlsControllerTransform((float)((double)voice->velocity * 0.0078740157), false, false, kDLSCurveConcave);
	double decibels = dlsLinearToDecibels(transformed);

	transformed = dlsDecibelsToLinear(decibels);
	velocityGain = transformed;

	const DLSArticulation &articulation = region->articulation;

	// The depths of the oscillators are 16.16 numbers (12.19 for the gain)
	lfo1PitchDepth = (double)articulation.value(kSlotLfo1PitchDepth) * 0.0000152587890625;
	lfo1PitchModDepth = (double)articulation.value(kSlotLfo1PitchModDepth) * 0.0000152587890625;
	lfo1PitchActive = lfo1PitchDepth > 0.0 || lfo1PitchModDepth > 0.0;
	lfo2PitchDepth = (double)articulation.value(kSlotLfo2PitchDepth) * 0.0000152587890625;
	lfo2PitchModDepth = (double)articulation.value(kSlotLfo2PitchModDepth) * 0.0000152587890625;
	lfo2PitchActive = lfo2PitchDepth > 0.0 || lfo2PitchModDepth > 0.0;
	lfo2GainDepth = (double)articulation.value(kSlotLfo2GainDepth) * 0.00000152587890625;
	lfo2GainModDepth = (double)articulation.value(kSlotLfo2GainModDepth) * 0.00000152587890625;
	lfo2GainActive = lfo2GainDepth > 0.0 || lfo2GainModDepth > 0.0;

	getPanGains(&panLeft, &panRight, true);
	gain = getGain(true);
	playbackStep = getPlaybackStep(true);

	volumeEnvelope.applyKeyToDecay((uint8)(int16)voice->keyWithChannelOffset, articulation.value(kSlotKeyToDecay));
	volumeEnvelope.applyVelocityToAttack(voice->velocity, articulation.value(kSlotVelocityToAttack));

	volumeEnvelope.sampleRate = (float)sampleRate;
	volumeEnvelope.prepare();

	volumeEnvelope.timeToRelease = DLSEnvelope::kHeld;
	volumeEnvelope.stage = DLSEnvelope::kStageDelay;
	volumeEnvelope.level = 0.0f;
	volumeEnvelope.target = 0.0f;
	volumeEnvelope.stageRemaining = 0;
	active = true;
}

void DLSVoiceLayer::startFastRelease() {
	volumeEnvelope.stageRemaining = volumeEnvelope.fastReleaseSamples;
	volumeEnvelope.stage = DLSEnvelope::kStageFastRelease;
}

void DLSVoiceLayer::stop() {
	volumeEnvelope.stage = DLSEnvelope::kStageFinished;
	volumeEnvelope.timeToRelease = 0;
	outputLevel = 0.0;
	active = false;

	voice->layerFinished();
}

// The pitch of the region in cents: its fine tuning, the tuning of the wheel and the bend, from its unity note
double DLSVoiceLayer::regionPitchCents(const DLSChannelState *channel) const {
	double fineTune = (double)region->waveSample.fineTune;
	double wheelDepth = (double)region->articulation.value(kSlotPitchWheelToPitch) * 0.0000152587890625;
	double fineTuning = channel->fineTuning.evaluate(true, false, 0);

	wheelDepth = fineTuning * wheelDepth;

	double pitchBend = channel->pitchBend.evaluate(true, false, 0);
	double bendRange = (double)channel->pitchBendRange.msb * 100.0 + (double)channel->pitchBendRange.lsb;

	return bendRange * pitchBend + (fineTune + wheelDepth) + (double)(uint8)region->waveSample.unityNote * -100.0;
}

// The gain of the region in decibels: the volume and the expression of the channel, and the attenuation of the wave
double DLSVoiceLayer::regionAttenuation(const DLSChannelState *channel) const {
	double waveAttenuation = (double)region->waveSample.attenuation * 0.00000152587890625;
	double volume = channel->volume.evaluate(false, false, kDLSCurveConcave);
	double volumeDecibels = dlsLinearToDecibels(volume);
	double expression = channel->expression.evaluate(false, false, kDLSCurveConcave);
	double expressionDecibels = dlsLinearToDecibels(expression);

	return volumeDecibels + waveAttenuation + expressionDecibels;
}

// The pan in tenths of a percent, within the limits that the format allows
double DLSVoiceLayer::regionPan(const DLSChannelState *channel) const {
	double offset = (double)region->articulation.value(kSlotPanOffset) * 0.1;
	double scale = (double)region->articulation.value(kSlotPanScale) * 0.1;
	double pan = channel->pan.evaluate(true, false, 0);
	double result = pan * scale + offset;

	if (result < -50.8)
		return -50.8;

	if (result > 50.8)
		return 50.8;

	return result;
}

// The ratio of the wave samples to the output samples. The pitch bend is looked at on every call.
double DLSVoiceLayer::getPlaybackStep(bool force) {
	DLSChannelState *channel = voice->channelState;
	bool pitchBendChanged = cachedPitchBend != channel->pitchBend;

	cachedPitchBend = channel->pitchBend;

	if (pitchBendChanged || force || lfo2PitchActive || lfo1PitchActive) {
		double modulation = channel->modulation.evaluate(false, false, 0);

		double regionCents = regionPitchCents(channel);

		double lfo1Value = lfo1.evaluate(true, false, 0);
		double lfo1Cents = (modulation * lfo1PitchModDepth + lfo1PitchDepth) * lfo1Value;
		double lfo2Value = lfo2.evaluate(true, false, 0);
		double lfo2Cents = (modulation * lfo2PitchModDepth + lfo2PitchDepth) * lfo2Value;
		int16 key = (int16)voice->keyWithChannelOffset;
		double cents = regionCents + lfo1Cents + lfo2Cents + (double)(key + 1) * 100.0 + device()->masterControl0();
		double ratio = dlsCentsToRatio(cents);
		double waveRate = (double)wave->samplesPerSecond();

		playbackStep = ratio * (waveRate / sampleRate);
	}

	return playbackStep;
}

// A change of the master control computes the gain at once and leaves the caches of the volume and
// the expression alone, as the original does.
double DLSVoiceLayer::getGain(bool force) {
	DLSChannelState *channel = voice->channelState;
	double masterControl1 = device()->masterControl1();
	bool compute;

	if (cachedMasterControl1 < masterControl1 || cachedMasterControl1 > masterControl1) {
		compute = true;
	} else {
		bool volumeChanged = cachedVolume != channel->volume;

		cachedVolume = channel->volume;

		if (volumeChanged) {
			compute = true;
		} else {
			bool expressionChanged = cachedExpression != channel->expression;

			cachedExpression = channel->expression;
			compute = expressionChanged || force || lfo2GainActive;
		}
	}

	if (compute) {
		double attenuation = regionAttenuation(channel);

		cachedMasterControl1 = masterControl1;

		double lfo2Value = lfo2.evaluate(false, true, 0);
		double modulation = channel->modulation.evaluate(false, false, 0);
		double decibels = (modulation * lfo2GainModDepth + lfo2GainDepth) * lfo2Value + (attenuation + masterControl1);
		double linear = dlsDecibelsToLinear(decibels);

		gain = velocityGain * linear;
	}

	return (double)channel->gain * gain;
}

// The pan is 0.01 per step around the middle, over a quarter circle
void DLSVoiceLayer::getPanGains(double *left, double *right, bool force) {
	DLSChannelState *channel = voice->channelState;
	bool panChanged = cachedPan != channel->pan;

	cachedPan = channel->pan;

	if (panChanged || force) {
		double panPosition = regionPan(channel);

		double angle = (panPosition * 0.01 + 0.5) * 1.570795;

		panLeft = cos(angle);
		panRight = sin(angle);
	}

	*left = panLeft;
	*right = panRight;
}

DLSVoice::DLSVoice() : starting(false), instrument(nullptr), layerCount(0), activeLayerCount(0), releasing(false), sustainPending(false),
		killed(false), channel(-1), bus(0), channelState(nullptr), key(0), keyWithChannelOffset(0), velocity(0), startTime(0), eventTag(0),
		musicDevice(nullptr) {
	for (int i = 0; i < kLayerCapacity; i++)
		layers[i] = nullptr;
}

// The voice stays in its starting state, and without layers, when the pool of the device has no state for its channel.
void DLSVoice::start(DLSMusicDevice *owner, const DLSInstrument *played, int16 playedChannel, uint16 playedBus, uint8 playedKey,
		uint8 playedVelocity, int32 time, int32 frameOffset) {
	const DLSRegion *regions[kLayerCapacity];

	bus = playedBus;
	velocity = playedVelocity;
	key = playedKey;
	eventTag = frameOffset;
	starting = true;
	channel = playedChannel;
	channelState = nullptr;
	startTime = time;
	musicDevice = owner;
	layerCount = 0;
	activeLayerCount = 0;
	releasing = false;
	sustainPending = false;
	killed = false;

	channelState = owner->channelPool()->acquire((uint32)(int32)playedChannel);

	if (!channelState)
		return;

	instrument = played;

	if (played) {
		layerCount = (int32)played->findRegions((byte)key, velocity, regions, kLayerCapacity);

		if (layerCount > kLayerCapacity)
			layerCount = kLayerCapacity;

		activeLayerCount = layerCount;
		keyWithChannelOffset = (uint16)((uint16)channelState->coarseTuneMSB + key - 64);

		for (int32 i = 0; i < layerCount; i++) {
			DLSVoiceLayer *layer = owner->voiceManager()->layerPool().allocate();

			if (layer) {
				layer->construct(this, regions[i], owner->collection()->regionWave(*regions[i]), eventTag);
				layers[i] = layer;
			} else {
				layers[i] = nullptr;
			}
		}
	}

	starting = false;
}

void DLSVoice::layerFinished() {
	activeLayerCount--;

	if (activeLayerCount == 0) {
		for (int32 i = 0; i < layerCount; i++)
			musicDevice->voiceManager()->layerPool().free(layers[i]);

		if (channel != -1) {
			if (channelState)
				musicDevice->channelPool()->release((uint32)channel);
		}

		musicDevice->voiceManager()->decrementActiveVoiceCount();
	}
}

void DLSVoice::release(int32 frameOffset) {
	if (!isActive())
		return;

	if (channelState->sustainPedal) {
		sustainPending = true;
	} else {
		releasing = true;

		for (int32 i = 0; i < layerCount; i++)
			layers[i]->setReleaseTime(frameOffset);
	}
}

void DLSVoice::releaseSustained(int32 frameOffset) {
	if (sustainPending)
		release(frameOffset);
}

void DLSVoice::allSoundOff() {
	if (isActive()) {
		releasing = true;
		killed = true;

		for (int32 i = 0; i < layerCount; i++)
			layers[i]->startFastRelease();
	}
}

void DLSVoice::kill() {
	if (!isActive())
		return;

	killed = true;

	for (int32 i = 0; i < layerCount; i++)
		layers[i]->stop();
}

void DLSVoice::render(int32 stamp, float *dry, float *reverb, int32 frameCount) {
	if (!isActive())
		return;

	if (starting)
		return;

	if (!instrument)
		return;

	if (!dry)
		return;

	for (int32 i = 0; i < layerCount; i++) {
		if (activeLayerCount <= 0)
			break;

		if (layers[i]->active)
			layers[i]->render(stamp, dry, reverb, frameCount);
	}
}

DLSVoiceLayerPool::DLSVoiceLayerPool() : _freeList(nullptr), _usedList(nullptr) {
	_layers.resize(kLayerCount);

	_layers[0].previous = nullptr;

	for (int i = 0; i < kLayerCount - 1; i++) {
		_layers[i].next = &_layers[i + 1];
		_layers[i + 1].previous = &_layers[i];
	}

	_layers[kLayerCount - 1].next = nullptr;
	_freeList = &_layers[0];
}

DLSVoiceLayer *DLSVoiceLayerPool::allocate() {
	DLSVoiceLayer *layer = _freeList;

	if (layer) {
		DLSVoiceLayer *following = layer->next;

		_freeList = following;

		if (following)
			following->previous = nullptr;

		layer->previous = nullptr;
		layer->next = _usedList;

		if (_usedList)
			_usedList->previous = layer;

		_usedList = layer;
	}

	return layer;
}

void DLSVoiceLayerPool::free(DLSVoiceLayer *layer) {
	if (!layer)
		return;

	if (_usedList == layer)
		_usedList = layer->next;

	DLSVoiceLayer *before = layer->previous;
	DLSVoiceLayer *after = layer->next;

	if (before)
		before->next = after;

	if (after)
		after->previous = before;

	layer->previous = nullptr;
	layer->next = _freeList;

	if (_freeList)
		_freeList->previous = layer;

	_freeList = layer;
}

} // End of namespace QuickTimeModern
