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

#include "common/scummsys.h"

#include "gk3/sound/g_sound.h"
#include "gk3/sound/sound_source.h"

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

} // End of namespace Gk3

#endif // GK3_SOUND_GD_SOUND_H
