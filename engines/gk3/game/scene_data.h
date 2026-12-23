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

#ifndef GK3_GAME_SCENE_DATA_H
#define GK3_GAME_SCENE_DATA_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/ptr_array.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/game/actor.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/model_group.h"

namespace Gk3 {

class Actor;
class AnimGasProp;
class ClassInfo;
class Collision;
class ModelObject;
class ModelSpec;
class ActorSpec;
class Persist;
class Position;
class PositionSpec;
class RegionColl;
class SifData;
class Trigger;
class TriggerColl;
class Viewport;

template<>
struct StdDequeCompare<ModelObject *> {
	static bool same(ModelObject *const &first, ModelObject *const &second);
};

template<>
struct StdDequeCompare<AnimGasProp *> {
	static bool same(AnimGasProp *const &first, AnimGasProp *const &second);
};

template<>
struct StdDequeCompare<Trigger *> {
	static bool same(Trigger *const &first, Trigger *const &second);
};

class SceneData {
public:
	explicit SceneData(const SifData *sif);
	explicit SceneData(int dynamicCtor);
	~SceneData();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SceneData *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SceneData *createInstance();
	static ClassInfo *initClassInfo();

	void loadFromSif(const SifData *sif);
	void initFromSifData(SifData *sif);
	bool addModel(const ModelSpec *spec);
	void addPosition(const PositionSpec *spec);
	Actor *addActor(const ActorSpec *spec);
	void deleteActors();
	ModelObject *getModelFromNoun(int noun);
	ModelObject *getModelFromName(const char *name);
	AnimGasProp *getAnimGasPropFromNoun(int noun);
	bool hasBoundaryMapName() const;
	bool loadBoundaryMap();
	void buildCameraBounds();

	int getGraphicsScene() const { return _curScene; }
	void setGraphicsScene(int scene) { _curScene = scene; }
	const Common::String &getFloorName() const { return _floorName; }
	void setFloorName(const Common::String &name) { _floorName = name; }
	const Common::String &getDefaultCam() const { return _defaultCam; }
	float getDefaultFov() const { return _defaultFov; }
	Collision *getCollision() const { return _collision; }
	RegionColl *getRegions() const { return _regions; }
	TriggerColl *getTriggers() const { return _triggers; }
	float getCameraRadius() const { return _cameraRadius; }
	const PtrArray *getCameraBoundModels() const { return &_cameraBoundModels; }
	const PtrArray *getCameraBoundMeshes() const { return &_cameraBoundOwned; }
	const StdDeque<Common::String> &getSoundTracks() const { return _soundTracks; }
	const Common::StableMap<Common::String, ModelGroup, StringLessNoCase> &getGroups() const { return _groups; }
	Common::StableMap<Common::String, Position *, StringLessNoCase> &getPositions() { return _positions; }
	StdDeque<Actor *> &getActors() { return _actors; }
	const StdDeque<Actor *> &getActors() const { return _actors; }
	const StdDeque<ModelObject *> &getModelObjects() const { return _modelObjects; }
	const StdDeque<AnimGasProp *> &getAnimGasProps() const { return _animGasProps; }

private:
	friend class Camera;
	friend class Scene;
	friend class Viewport;

	class BoundaryMeshArray : public PtrArray {
	public:
		BoundaryMeshArray() : PtrArray(20) {}
		void deleteItem(void *item) override;
	};

	class ModelHandleArray : public PtrArray {
	public:
		ModelHandleArray() : PtrArray(20) {}
		void deleteItem(void *item) override {}
	};

	int _curScene;
	Common::String _floorName;
	Common::String _defaultCam;
	float _defaultFov;
	Common::String _boundaryMapName;
	Vec2 _boundWorldSize;
	Vec2 _boundWorldOffset;
	Collision *_collision;
	Vec3 _gblLightPos;
	bool _useSkybox;
	Common::String _skyNames[6];
	StdDeque<ModelObject *> _modelObjects;
	StdDeque<AnimGasProp *> _animGasProps;
	StdDeque<Actor *> _actors;
	Common::StableMap<Common::String, ModelGroup, StringLessNoCase> _groups;
	float _cameraRadius;
	Common::Array<int32> _cameraBoundTypes;
	BoundaryMeshArray _cameraBoundOwned;
	ModelHandleArray _cameraBoundModels;
	TriggerColl *_triggers;
	RegionColl *_regions;
	StdDeque<Common::String> _soundTracks;
	Common::StableMap<Common::String, Position *, StringLessNoCase> _positions;
};

} // End of namespace Gk3

#endif // GK3_GAME_SCENE_DATA_H
