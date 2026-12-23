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

#ifndef GK3_GAME_ACTOR_FACE_EYELIDS_H
#define GK3_GAME_ACTOR_FACE_EYELIDS_H

#include "common/scummsys.h"

#include "gk3/game/actor_face_component.h"

namespace Gk3 {

class ActorFaceEyelids : public ActorFaceComponent {
public:
	ActorFaceEyelids(int16 type, int flags);
	~ActorFaceEyelids() override;

	bool attach(Actor *owner, const RefPtr<FaceData> &faceData) override;
	void setTexture(int id, const char *name, const BlitFx *colorKey) override;
	void resetTexture(int id) override;

	void updateTime(uint32 time) override;
	void onNotifyTarget(int code) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void resetBlinkTimer();
	void blink(int animHandle, bool immediate);
	void stopEvent(const RefPtr<ActorFaceEvent> &event, int mode);

private:
	int _defaultSpriteHandle;
	uint32 _nextBlinkTime;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_FACE_EYELIDS_H
