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

#ifndef ZEROCOMICO_SOUND_SOUND_DRIVER_H
#define ZEROCOMICO_SOUND_SOUND_DRIVER_H

#include "audio/audiostream.h"
#include "audio/mixer.h"
#include "common/array.h"
#include "common/mutex.h"
#include "common/noncopyable.h"
#include "common/scummsys.h"
#include "common/stream.h"

namespace ZeroComico {

enum SoundLoopMode {
	kSoundLoopOff = 1,
	kSoundLoopNormal = 2,
	kSoundLoopBidirectional = 4
};

enum SoundMixerKind {
	kSoundMixerFloat = 0,
	kSoundMixerInterpolated = 1,
	kSoundMixerNearest = 2
};

enum SoundBusKind {
	kSoundBusMusic = 0,
	kSoundBusSpeech = 1,
	kSoundBusSfx = 2,
	kSoundBusCount = 3
};

class SoundDriver;

class SoundSample : public Common::NonCopyable {
	friend class SoundDriver;

public:
	SoundSample();
	~SoundSample();

private:
	int16 *_data;
	uint32 _frames;
	int _channels;
	int _rate;
	int _loopMode;
	uint32 _loopStart;
	uint32 _loopLength;
	int _defaultFrequency;
	int _defaultVolume;
	int _defaultPan;
	int _defaultPriority;
	bool _isStream;
	uint32 _mpegBytes;
	bool _streamPlaying;
	int _streamHandle;
	int _streamChannel;
};

class SoundChannel {
	friend class SoundDriver;

public:
	SoundChannel();

private:
	SoundSample *_sample;
	int _index;
	int _handle;
	int _generation;
	int _bus;
	int _requestedVolume;
	int _volume;
	int _requestedFrequency;
	int _frequency;
	int _requestedPan;
	int _pan;
	int _priority;
	bool _reservedByStream;
	uint32 _position;
	uint32 _fraction;
	uint32 _stepInteger;
	uint32 _stepFraction;
	byte _gainLeft;
	byte _gainRight;
	byte _rampTargetLeft;
	byte _rampTargetRight;
	byte _mixedLeft;
	byte _mixedRight;
	float _rampStepLeft;
	float _rampStepRight;
	uint32 _rampRemaining;
};

class SoundBus : public Audio::AudioStream {
public:
	SoundBus(SoundDriver *driver, int bus);

	int readBuffer(int16 *buffer, const int numSamples) override;
	bool isStereo() const override;
	int getRate() const override;
	bool endOfData() const override;

private:
	SoundDriver *_driver;
	int _bus;
};

class SoundDriver : public Common::NonCopyable {
	friend class SoundBus;

public:
	enum {
		kMixRate = 44100,
		kMixBlockFrames = 1024,
		kRampFrames = (kMixRate << 7) / 44100,
		kDecodeChunk = 4608,
		kMpegGuardBytes = 16
	};

	SoundDriver();
	~SoundDriver();

	bool init(Audio::Mixer *mixer, int maxChannels, int quality = 0);
	void close();
	bool isInitialized() const;

	SoundSample *loadSample(Common::SeekableReadStream *file);
	SoundSample *openMusicStream(Common::SeekableReadStream *file, bool loop);
	void freeSample(SoundSample *sample);
	void closeStream(SoundSample *stream);

	uint32 getSampleLength(const SoundSample *sample) const;
	uint32 getStreamLength(const SoundSample *stream) const;
	bool getSampleDefaults(const SoundSample *sample, int *frequency, int *volume, int *pan, int *priority) const;
	bool setSampleLoopMode(SoundSample *sample, int mode);

	int playSound(SoundSample *sample, int bus);
	int playSoundAttrib(SoundSample *sample, int frequency, int volume, int pan, int bus);
	int playStream(SoundSample *stream, int bus);
	bool stopStream(SoundSample *stream);
	bool stopSound(int handle);
	void stopAllChannels();
	bool isPlaying(int handle) const;
	bool setVolume(int handle, int volume);

	int getMasterVolume() const;
	void setMasterVolume(int volume);

private:
	SoundChannel *resolveHandle(int handle) const;
	SoundChannel *allocateChannel(int priority);
	int makeHandle(SoundChannel *channel);
	void startChannel(SoundChannel *channel);
	void stopChannel(SoundChannel *channel);
	void applyFrequency(SoundChannel *channel, int frequency);
	void applyVolume(SoundChannel *channel, int volume);
	void applyPan(SoundChannel *channel, int pan);
	int playSample(SoundSample *sample, int frequency, int volume, int pan, int bus);
	bool stopStreamInternal(SoundSample *stream);
	void freeSampleInternal(SoundSample *sample);
	SoundSample *decodeMpeg(Common::SeekableReadStream *file);
	void mixBus(int bus, int16 *buffer, int32 frames);
	void mixBusInteger(int bus, int16 *buffer, int32 frames);
	void mixChannel(SoundChannel *channel, float *buffer, int32 frames);
	void mixChannelInterpolated(SoundChannel *channel, int16 *buffer, int32 frames);
	void mixChannelNearest(SoundChannel *channel, int16 *buffer, int32 frames);
	static int32 roundToNearestEven(double value);
	static int16 applyGain(int32 sample, byte gain);
	static void addSaturated(int16 *destination, int16 value);

	mutable Common::Mutex _mutex;
	Audio::Mixer *_mixer;
	bool _initialized;
	SoundChannel *_channels;
	int _channelCount;
	int _cursor;
	int _masterVolume;
	int _mixRate;
	int _rampFrames;
	int _mixerKind;
	Common::Array<SoundSample *> _samples;
	SoundBus *_buses[kSoundBusCount];
	Audio::SoundHandle _busHandles[kSoundBusCount];
	float _mixBuffer[2 * kMixBlockFrames];
	int16 _mixBufferInteger[2 * kMixBlockFrames];
};

} // End of namespace ZeroComico

#endif
