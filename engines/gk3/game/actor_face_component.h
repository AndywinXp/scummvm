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

#ifndef GK3_GAME_ACTOR_FACE_COMPONENT_H
#define GK3_GAME_ACTOR_FACE_COMPONENT_H

#include "common/scummsys.h"

#include "gk3/game/actor_face_event.h"
#include "gk3/game/event_queue.h"
#include "gk3/game/face_data.h"
#include "gk3/game/sprite_node.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Actor;
class BlitFx;
class GAnim;

class ActorFaceComponent : public SpriteNode, public EventQueue {
public:
	ActorFaceComponent(int16 type, int flags);
	~ActorFaceComponent() override;

	virtual bool attach(Actor *owner, const RefPtr<FaceData> &faceData);
	virtual bool isAttached();
	virtual void setTexture(int id, const char *name, const BlitFx *colorKey) = 0;
	virtual void resetTexture(int id) = 0;
	virtual void preloadTexture(const char *name);
	virtual void acquireTexture(const char *name);
	virtual void releaseTexture(const char *name);
	virtual void setMood(const RefPtr<GAnim> &on, const RefPtr<GAnim> &off);
	virtual void playExpression(const RefPtr<GAnim> &anim);

	void onNotifyTarget(int code) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void stopEvent(const RefPtr<ActorFaceEvent> &event, int mode);
	const RefPtr<FaceData> &getFaceDataRef() const { return _faceData; }
	Actor *getOwner() const { return _owner; }

protected:
	Actor *_owner;
	RefPtr<FaceData> _faceData;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_FACE_COMPONENT_H
