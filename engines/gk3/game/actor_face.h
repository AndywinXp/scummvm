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

#ifndef GK3_GAME_ACTOR_FACE_H
#define GK3_GAME_ACTOR_FACE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/config/string_less_no_case.h"
#include "gk3/game/actor_face_component.h"
#include "gk3/game/actor_face_eyelids.h"
#include "gk3/game/actor_face_eyes.h"
#include "gk3/game/actor_face_forehead.h"
#include "gk3/game/actor_face_mouth.h"
#include "gk3/game/actor_face_state_set.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_auto_texture.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class GAnimEventsX;
class GSurface;
class LookTarget;

struct ActorFaceMoodPair {
	RefPtr<ActorFaceStateSet> on;
	RefPtr<ActorFaceStateSet> off;
};

struct ActorFaceTextureOverride {
	int componentId;
	uint32 mask;
};

typedef Common::StableMap<Common::String, ActorFaceMoodPair, StringLessNoCase> ActorFaceStatePairMap;
typedef Common::StableMap<Common::String, RefPtr<ActorFaceStateSet>, StringLessNoCase> ActorFaceStateMap;

class ActorFace : public ActorFaceComponent {
public:
	ActorFace();
	~ActorFace() override;

	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();
	static void registerFacesInit();
	static void registerFacesFree();
	static void initFaces();
	static void loadEyeSpecs(ConfigFile *config);
	static void purgeUnusedEyeSprites();
	static void freeEyeSpecs();
	static bool onStateSetLoaded(GAnimEventsX *event, void *stateSet);
	static RefPtr<ActorFaceStateSet> loadStateSet(const char *name);

	bool attach(Actor *owner, const RefPtr<FaceData> &faceData) override;
	void setTexture(int id, const char *name, const BlitFx *colorKey) override;
	void resetTexture(int id) override;
	virtual void refreshTexture();

	void updateTime(uint32 time) override;

	void updateTexture(bool force);
	void detach();
	void setMood(const char *name);
	void playExpression(const char *name);
	void pushTextureOverride(int componentId, uint32 extraMask, const char *name, const BlitFx *blitFx);
	void popTextureOverride(int componentId);
	void preloadTexture(int id, const char *name);
	void acquireTexture(int id, const char *name);
	void releaseTexture(int id, const char *name);
	ActorFaceMoodPair *preloadMood(const char *name);
	RefPtr<ActorFaceStateSet> *preloadExpression(const char *name);
	void removeTextureOverride(int index);
	ActorFaceComponent *getComponent(int id);
	ActorFaceMoodPair *findOrLoadMood(const char *name);
	RefPtr<ActorFaceStateSet> *findOrLoadExpression(const char *name);
	void lookAt(const RefPtr<LookTarget> &target, bool lowPriority, int priority);

	using ActorFaceComponent::setMood;
	using ActorFaceComponent::playExpression;
	using ActorFaceComponent::preloadTexture;
	using ActorFaceComponent::acquireTexture;
	using ActorFaceComponent::releaseTexture;

	ActorFaceEyes *getEyes() { return &_eyes; }
	ActorFaceForehead *getForehead() { return &_forehead; }
	ActorFaceEyelids *getEyelids() { return &_eyelids; }
	ActorFaceMouth *getMouth() { return &_mouth; }

private:
	int32 _faceMeshIndex;
	int32 _faceGroupIndex;
	int _baseTexture;
	ActorFaceStatePairMap _moodMap;
	ActorFaceStateMap _expressionMap;
	ActorFaceEyes _eyes;
	ActorFaceForehead _forehead;
	ActorFaceEyelids _eyelids;
	ActorFaceMouth _mouth;
	GAutoSprite _faceSprite;
	GAutoTexture _faceTexture;
	GSurface *_faceSurface;
	Common::Array<ActorFaceTextureOverride> _textureOverrides;
	int _currentTexture;
	int _wantedTexture;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_FACE_H
