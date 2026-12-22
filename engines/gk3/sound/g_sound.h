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

#ifndef GK3_SOUND_G_SOUND_H
#define GK3_SOUND_G_SOUND_H

#include "common/scummsys.h"

#include "gk3/base/notify.h"
#include "gk3/base/vec3.h"

namespace Gk3 {

class GSound {
public:
	explicit GSound(int channelType);
	virtual ~GSound();

	virtual void updateVolume();
	virtual bool openSource() = 0;
	virtual void startPlayback() = 0;
	virtual void stopPlayback() = 0;
	virtual void pauseBuffer(int kind) = 0;
	virtual void resumeBuffer(int kind) = 0;
	virtual void onFadeChanged() = 0;
	virtual bool updateStream() = 0;
	virtual void applyVolumeDb(int centibels) = 0;
	virtual void applyPosition(const Vec3 *position) = 0;
	virtual void applyPan(int centibels) = 0;
	virtual void readPlayInfo(int32 *positionMs, uint32 *sample) = 0;
	virtual bool isCompressed() = 0;

	void setVolume(float volume);
	void setPosition(const Vec3 *position);
	void setDistances(float minDistance, float maxDistance);
	void setPositionMode(int mode);
	int computeSoftware3D(int volumeDb, const Vec3 *listenerPos, float yaw, float pitch);
	void refreshVolume();
	bool stepFade(uint32 elapsedMs);
	bool update();
	bool load(const char *name);
	void pause(int kind);
	void resume(int kind);
	void setFading(bool fading);
	void fadeTo(float target, int ms, int mode, const Notify *notify);
	bool isFadingOut() const;
	void stop(bool postNotify);
	void setFinishedNotify(const Notify *notify);
	void setFadeNotify(const Notify *notify);
	void play(const Notify *notify);
	void getPlayInfo(int32 *positionMs, uint32 *sample);
	void postFinishedNotify();
	void postFadeNotify();
	void clearFinishedNotify();
	void clearFadeNotify();

	int getId() const { return _id; }
	const char *getName() const { return _name; }
	int getChannelType() const { return _channelType; }
	uint32 getFlags() const { return _flags; }
	void setFlags(uint32 flags) { _flags = flags; }
	float getVolume() const { return _volume; }
	float getEffectiveVolume() const { return _effectiveVolume; }
	int getPriority() const { return _priority; }
	void setPriority(int priority) { _priority = priority; }
	int getFadeMode() const { return _fadeMode; }

protected:
	int _id;
	char _name[32];
	int _channelType;
	uint32 _flags;
	float _volume;
	float _effectiveVolume;
	float _fadeTarget;
	float _fadeStepPerMs;
	Vec3 _position;
	float _minDistance;
	float _maxDistance;
	int _priority;
	int _fadeMode;
	Notify _finishedNotify;
	Notify _fadeNotify;
};

} // End of namespace Gk3

#endif // GK3_SOUND_G_SOUND_H
