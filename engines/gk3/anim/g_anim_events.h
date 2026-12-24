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

#ifndef GK3_ANIM_G_ANIM_EVENTS_H
#define GK3_ANIM_G_ANIM_EVENTS_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/anim/g_anim_events_x.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"

namespace Gk3 {

class GAnimEventsXLipSynch;
class GModel;

class GAnimModelTextureEvent : public GAnimEventsX {
public:
	GAnimModelTextureEvent(int32 frame, int model, int mesh, int group, int texture);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

	GModel *getModel();

private:
	int _model;
	int _mesh;
	int _group;
	int _texture;
};

class GAnimModelVisibilityEvent : public GAnimEventsX {
public:
	GAnimModelVisibilityEvent(int32 frame, int model, int mesh, int group, bool visible);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

	GModel *getModel();

private:
	int _model;
	int _mesh;
	int _group;
	bool _visible;
};

class GAnimMorphEvent : public GAnimEventsX {
public:
	GAnimMorphEvent(int32 frame, int animHandle, int32 targetFrame, int32 frameCount);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

private:
	int _animHandle;
	int32 _targetFrame;
	int32 _frameCount;
	int _acquireCount;
};

struct GAnimMouthEvent {
	GAnimMouthEvent() : timeMs(0x7FFFFFFF), mouthIndex(0) {}

	uint32 timeMs;
	int32 mouthIndex;
};

class GAnimMouthEvents : public GAnimEventsXDerived {
public:
	explicit GAnimMouthEvents(int actorId);
	explicit GAnimMouthEvents(const GAnimMouthEvents *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void stop() override;
	void update(int32 frame) override;
	void preload() override;
	void acquire() override;
	void release() override;

	void setEndTimeFromFrames(int32 frames);
	void addMouthEvent(const GAnimEventsXLipSynch *lipSynch);
	uint32 mouthIndexFromName(const Common::String &name);
	const Common::String *selectMouth(uint32 playedMs, uint32 amplitude);

	static bool collectItem(GAnimEventsX *event, void *list);

private:
	void resolveSoundHandle();
	void sortMouthEvents();

	Common::Array<GAnimMouthEvent> _events;
	uint32 _currentEvent;
	uint32 _lastTimeMs;
	int32 _currentMouth;
	int _actorId;
	GAnim *_ownerAnim;
	int _soundHandle;
	bool _soundLookupFailed;
	Common::Array<Common::String> _mouthNames;
	uint32 _endTimeMs;
};

class GAnimNotifyEvent : public GAnimEventsX {
public:
	GAnimNotifyEvent(int32 frame, int target, int code, const char *text);
	~GAnimNotifyEvent() override;

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

private:
	Notify _notify;
	char *_text;
};

class GAnimSceneTextureEvent : public GAnimEventsX {
public:
	GAnimSceneTextureEvent(int32 frame, int scene, const char *modelName, int texture);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

private:
	int _scene;
	int _texture;
	char _modelName[32];
};

class GAnimSceneVisibilityEvent : public GAnimEventsX {
public:
	GAnimSceneVisibilityEvent(int32 frame, int scene, const char *modelName, bool visible);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

private:
	int _scene;
	char _modelName[32];
	bool _visible;
};

class GAnimSoundEvent : public GAnimEventsX {
public:
	GAnimSoundEvent(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void pause() override;
	void resume() override;

	virtual void stopSound(bool immediate);

	const char *getSoundName() const { return _soundName; }
	int getSoundHandle() const { return _soundHandle; }

private:
	char _soundName[31];
	uint8 _soundNameLength;
	int _channelType;
	int _soundHandle;
	int _volume;
	bool _positional;
	Vec3 _position;
	int _model;
	float _minDistance;
	float _maxDistance;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_EVENTS_H
