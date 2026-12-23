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

#ifndef GK3_GAME_ACTOR_FACE_EYES_H
#define GK3_GAME_ACTOR_FACE_EYES_H

#include "common/scummsys.h"

#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vector3.h"
#include "gk3/game/actor_face_component.h"
#include "gk3/game/actor_face_eyes_look_queue.h"
#include "gk3/game/sub_sprite_sheet.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class LookTarget;

class ActorFaceEyes : public ActorFaceComponent {
public:
	ActorFaceEyes(int16 type, int flags);
	~ActorFaceEyes() override;

	bool attach(Actor *owner, const RefPtr<FaceData> &faceData) override;
	void adjustHideCount(bool enable) override;
	void setTexture(int id, const char *name, const BlitFx *colorKey) override;
	void resetTexture(int id) override;
	void preloadTexture(const char *name) override;
	void acquireTexture(const char *name) override;
	void releaseTexture(const char *name) override;

	void updateTime(uint32 time) override;
	void onNotifyTarget(int code) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void resetJitterTimer();
	bool checkLookLimits(const float *direction, const float *fov, Vec2 *outOvershoot);
	void directionToEyeAngles(const float *direction, Vec2 *outLeft, Vec2 *outRight);
	bool computeEyeAngles(const float *direction, Vec2 *outLeft, Vec2 *outRight, const Vec2 *ratio);
	static double clampScaleRange(bool *inRange, float value, float maxLook, float scale, float low, float high);
	void setJitterDisabled(bool disabled);
	void jitter(bool reset);
	void glance(int32 x, int32 y, int32 durationMs, int priority, const Notify *notify);
	void glance(const int32 *left, const int32 *right, int32 durationMs, int priority, const Notify *notify);
	void lookAt(const RefPtr<LookTarget> &target, bool lowPriority, int priority);
	void cancelLookAt();
	void setSprites(const char *left, const char *right);
	void setLook(const Vec2 *left, const Vec2 *right, bool force);
	static RefPtr<SubSpriteSheet> loadEyeSprite(const char *name);
	void applyLook(const Vec2 *left, const Vec2 *right);
	void positionEyeSprites(int32 leftX, int32 leftY, int32 leftCellX, int32 leftCellY, int32 rightX, int32 rightY, int32 rightCellX, int32 rightCellY);
	void refreshLook();
	void getLook(Vec2 *left, Vec2 *right);
	bool checkEyeFieldOfView(const float *direction, Vec2 *outOvershoot);
	bool checkEyeShortFieldOfView(const float *direction, Vec2 *outOvershoot);

	ActorFaceEyesLookQueue *getLookQueue() { return &_lookQueue; }

private:
	ActorFaceEyesLookQueue _lookQueue;
	Vector3 _leftEyePos;
	Vector3 _rightEyePos;
	Vec2 _leftLook;
	Vec2 _rightLook;
	Point _jitterOffset;
	bool _jitterDisabled;
	uint32 _nextJitterTime;
	SpriteNode _leftEyeSprite;
	SpriteNode _rightEyeSprite;
	RefPtr<SubSpriteSheet> _leftEyeSpec;
	RefPtr<SubSpriteSheet> _rightEyeSpec;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_FACE_EYES_H
