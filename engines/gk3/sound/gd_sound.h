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

#ifndef GK3_SOUND_GD_SOUND_H
#define GK3_SOUND_GD_SOUND_H

#include "common/mutex.h"
#include "common/scummsys.h"

#include "audio/audiostream.h"
#include "audio/mixer.h"

#include "gk3/sound/g_sound.h"

namespace Gk3 {

class GDSoundBuffer;

class GDSound : public GSound {
public:
	explicit GDSound(int channelType);
	~GDSound() override;

	void releaseBuffers();
	void applyVolumeDb(int centibels) override;
	void applyPosition(const Vec3 *position) override;
	void applyPan(int centibels) override;
	bool openSource() override;
	bool createBuffer(const WaveFormat *format);
	bool prepare(bool hardware);
	void pauseBuffer(int kind) override;
	void resumeBuffer(int kind) override;
	void onFadeChanged() override;
	bool advanceVirtual();
	bool pollBuffer();
	bool updateStream() override;
	void resetCounters();
	void stopPlayback() override;
	void readPlayInfo(int32 *positionMs, uint32 *sample) override;
	uint32 getTotalPlayed(uint32 cursor);
	bool readSource(void *buffer, int32 size, int32 *count);
	void startPlayback() override;
	bool isCompressed() override;
	void fillRegion(void *buffer, uint32 size);
	void fillUpTo(uint32 target);

private:
	SoundSource _source;
	GDSoundBuffer *_buffer;
	uint32 _bufferSize;
	uint32 _writeCursor;
	uint32 _lastPlayCursor;
	uint32 _totalWritten;
	uint32 _totalPlayed;
	int32 _pauseTime;
};

class GDSoundBuffer : public Audio::AudioStream {
public:
	GDSoundBuffer(uint32 size, uint32 sampleRate, uint16 channels, uint16 bitsPerSample, Audio::Mixer::SoundType soundType);
	~GDSoundBuffer() override;

	int readBuffer(int16 *buffer, const int numSamples) override;
	bool isStereo() const override { return true; }
	int getRate() const override { return _sampleRate; }
	bool endOfData() const override { return false; }

	void play();
	void pause(bool releaseChannel);
	void release();
	uint32 getCurrentPosition();
	void setCurrentPosition(uint32 position);
	bool lockRegion(uint32 offset, uint32 count, byte **first, uint32 *firstSize, byte **second, uint32 *secondSize);
	void notifyFilled();
	void setVolume(int centibels);
	void setPan(int centibels);

	uint32 getSize() const { return _size; }

private:
	static float centibelsToGain(int centibels);
	void updateGains();

	Common::Mutex _mutex;
	byte *_data;
	uint32 _size;
	uint32 _sampleRate;
	uint16 _channels;
	uint16 _bitsPerSample;
	uint32 _blockAlign;
	Audio::Mixer::SoundType _soundType;
	Audio::SoundHandle _handle;
	bool _channelExists;
	uint32 _playCursor;
	uint32 _consumedSinceFill;
	int _volumeCentibels;
	int _panCentibels;
	float _leftGain;
	float _rightGain;
};

class GDSoundMgr : public GSoundMgr {
public:
	GDSoundMgr();
	~GDSoundMgr() override;

	bool initialize() override;
	GSound *createSound(int channelType, const char *name, bool positional) override;
	void updateListener() override;
	void preload(const char *name, int positional, bool decode) override;
	void update() override;
	void dump() override;

	void setDumpSoundCache(bool dump) { _dumpSoundCache = dump; }

private:
	SoundThread _thread;
	bool _dumpSoundCache;
};

} // End of namespace Gk3

#endif // GK3_SOUND_GD_SOUND_H
