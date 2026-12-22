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

#ifndef GK3_SOUND_SOUND_SPEC_H
#define GK3_SOUND_SOUND_SPEC_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/vec3.h"

namespace Gk3 {

class Notify;

class SoundSpec {
public:
	static const int kSoundFadeOutDurationMs = 1250;

	SoundSpec();
	explicit SoundSpec(const char *name);
	SoundSpec &operator=(const SoundSpec &other);

	void play(int channelType, const Notify *notify);
	void stop();
	void updatePosition();
	void getPosition(Vec3 *out);

	int getHandle() const { return _handle; }
	void setHandle(int handle) { _handle = handle; }
	const Common::String &getName() const { return _name; }
	void setName(const Common::String &name) { _name = name; }
	float getVolume() const { return _volume; }
	void setVolume(float volume) { _volume = volume; }
	int getRepeat() const { return _repeat; }
	void setRepeat(int repeat) { _repeat = repeat; }
	uint8 getRandom() const { return _random; }
	void setRandom(uint8 random) { _random = random; }
	bool isLoop() const { return _loop; }
	void setLoop(bool loop) { _loop = loop; }
	int getStopMethod() const { return _stopMethod; }
	void setStopMethod(int stopMethod) { _stopMethod = stopMethod; }
	int getFadeInMs() const { return _fadeInMs; }
	void setFadeInMs(int fadeInMs) { _fadeInMs = fadeInMs; }
	int getFadeOutMs() const { return _fadeOutMs; }
	void setFadeOutMs(int fadeOutMs) { _fadeOutMs = fadeOutMs; }
	bool is3D() const { return _is3D; }
	void set3D(bool enabled) { _is3D = enabled; }
	float getMinDist() const { return _minDist; }
	void setMinDist(float minDist) { _minDist = minDist; }
	float getMaxDist() const { return _maxDist; }
	void setMaxDist(float maxDist) { _maxDist = maxDist; }
	const Vec3 *getFixedPosition() const { return &_position; }
	void setFixedPosition(const Vec3 *position) { _position = *position; }
	int getFollowModel() const { return _followModel; }
	void setFollowModel(int followModel) { _followModel = followModel; }

private:
	void setDefaults();

	int _handle;
	Common::String _name;
	float _volume;
	int _repeat;
	uint8 _random;
	bool _loop;
	int _stopMethod;
	int _fadeInMs;
	int _fadeOutMs;
	bool _is3D;
	float _minDist;
	float _maxDist;
	Vec3 _position;
	int _followModel;
};

} // End of namespace Gk3

#endif // GK3_SOUND_SOUND_SPEC_H
