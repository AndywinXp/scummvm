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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_VOICE_H
#define VIDEO_QUICKTIME_MODERN_DLS_VOICE_H

#include "common/array.h"

#include "video/quicktime/modern/dls_device_channels.h"
#include "video/quicktime/modern/dls_envelope.h"
#include "video/quicktime/modern/dls_instrument.h"
#include "video/quicktime/modern/dls_lfo.h"
#include "video/quicktime/modern/dls_wave.h"

namespace QuickTimeModern {

class DLSMusicDevice;
class DLSVoice;

/**
 * One region that sounds as a part of a note: its wave, its envelope and its two oscillators,
 * and the gains and the pitch that follow the controllers of the channel.
 */
class DLSVoiceLayer {
public:
	DLSVoiceLayer *previous; // The lists of the pool of layers.
	DLSVoiceLayer *next;
	DLSVoice *voice;
	const DLSRegion *region;
	const DLSWave *wave;
	double sampleRate;
	int32 startTime;
	int32 startDelay;  // The frames to wait before the first sample; -1 until the first block works it out.
	int32 releaseTime; // The time of the note off; -1 while the key is down.
	float position;    // The position in the wave, in samples.
	double pitchRatio; // The step of the end of the last block, where the ramp of the next one starts.
	double gainLeft;
	double gainRight;
	double velocityGain;
	DLSEnvelope volumeEnvelope;
	DLSLfo lfo1;
	DLSLfo lfo2;
	double cachedMasterControl1;
	bool firstBlock;
	bool active;
	bool lfo2GainActive;
	bool lfo2PitchActive;
	bool lfo1PitchActive;
	DLSWordController cachedPan;
	double panLeft;
	double panRight;
	DLSWordController cachedVolume;
	DLSWordController cachedExpression;
	double gain;
	double outputLevel; // The envelope times the gain at the end of the last block.
	DLSWordController cachedPitchBend;
	double playbackStep; // Wave samples for each output sample.
	double lfo1PitchDepth;
	double lfo1PitchModDepth;
	double lfo2PitchDepth;
	double lfo2PitchModDepth;
	double lfo2GainDepth;
	double lfo2GainModDepth;

	DLSVoiceLayer();

	void construct(DLSVoice *owner, const DLSRegion *playedRegion, const DLSWave *playedWave, int32 time);

	void setReleaseTime(int32 time) { releaseTime = time; }
	void startFastRelease();
	void stop();

	/**
	 * Mix the next frames of the layer into two blocks of interleaved samples.
	 *
	 * @param blockOffset   The time of the first frame of the block.
	 * @param output        The dry mix.
	 * @param reverbOutput  The mix that is sent to the reverb.
	 */
	void render(int32 blockOffset, float *output, float *reverbOutput, int32 frameCount);

private:
	DLSMusicDevice *device() const;
	double regionPitchCents(const DLSChannelState *channel) const;
	double regionAttenuation(const DLSChannelState *channel) const;
	double regionPan(const DLSChannelState *channel) const;
	double getPlaybackStep(bool force);
	double getGain(bool force);
	void getPanGains(double *left, double *right, bool force);
};

/**
 * A note: up to 16 layers, one for each region of the instrument that holds the
 * key and the velocity.
 */
class DLSVoice {
public:
	static const int kLayerCapacity = 16;

	bool starting;
	const DLSInstrument *instrument;
	int32 layerCount;
	int32 activeLayerCount;
	DLSVoiceLayer *layers[kLayerCapacity];
	bool releasing;
	bool sustainPending; // The note off came while the sustain pedal was down.
	bool killed;         // The layers were told to stop at once.
	int32 channel;       // -1 for a voice that is free.
	uint16 bus;          // The output that the voice is mixed into.
	DLSChannelState *channelState;
	uint16 key;
	uint16 keyWithChannelOffset; // The key moved by the coarse tuning of the channel.
	uint8 velocity;
	int32 startTime;
	int32 eventTag;
	DLSMusicDevice *musicDevice;

	DLSVoice();

	void start(DLSMusicDevice *owner, const DLSInstrument *played, int16 playedChannel, uint16 playedBus, uint8 playedKey, uint8 playedVelocity,
			int32 time, int32 frameOffset);
	void layerFinished();
	bool isActive() const { return activeLayerCount > 0; }
	void release(int32 frameOffset);
	void releaseSustained(int32 frameOffset);
	void allSoundOff();
	void kill();
	void render(int32 stamp, float *dry, float *reverb, int32 frameCount);
};

/**
 * The layers that the voices use: a fixed number of them, taken and given back
 * one at a time.
 */
class DLSVoiceLayerPool {
public:
	static const int kLayerCount = 256;

	DLSVoiceLayerPool();

	/** @return a layer, 0 when all are in use */
	DLSVoiceLayer *allocate();
	void free(DLSVoiceLayer *layer);

private:
	Common::Array<DLSVoiceLayer> _layers;
	DLSVoiceLayer *_freeList;
	DLSVoiceLayer *_usedList;
};

} // End of namespace QuickTimeModern

#endif
