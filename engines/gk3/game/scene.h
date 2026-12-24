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

#ifndef GK3_GAME_SCENE_H
#define GK3_GAME_SCENE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"
#include "common/util.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/config/config.h"
#include "gk3/game/actor.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/graphics/model_support.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/specs.h"

namespace Gk3 {

class Actor;
class ActorSpec;
class AnimGasProp;
class ClassInfo;
class Collision;
class ModelObject;
class ModelSpec;
class Notify;
class Persist;
class Position;
class PositionSpec;
class RegionColl;
class SceneData;
class SifData;
class Trigger;
class TriggerColl;
class Viewport;

class Scene : public HookControl {
public:
	Scene();
	explicit Scene(int dynamicCtor);
	~Scene() override;

	virtual void loadScene(SifData *sif);
	virtual void unloadScene();
	virtual void onSceneShown();
	virtual void onSceneUnloading();
	virtual void shutdown();
	virtual void init();
	virtual void applyInitialVisibility();
	virtual void validateModelGroups();
	virtual Viewport *createViewport();
	virtual void setupCamera();
	virtual void startSoundTracks();
	virtual void initSceneObjects();
	virtual void onCameraMotionBegin();
	virtual void onCameraMotionEnd();
	virtual void onCameraChanged();
	virtual void callSceneFunction(Notify *notify, const char *name);
	virtual bool onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition);
	virtual bool onModelHover(const Point *point, const Common::String *modelName);

	void update(uint32 time) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void onGameProgressEvent(int eventId) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onDisable(int time) override;
	int onLeftDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	CursorSpec *getCursorAt(const Point *point) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Scene *object, Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static Scene *createInstance();
	static ClassInfo *initClassInfo();

	void setAspectRatio(float aspect);
	void applyConfiguredAspectRatio();
	void setIncrementalRendering(bool enabled);
	void onGraphicsSceneChanged();
	void invalidateViewport();
	void setEgo(Actor *actor);
	void setGraphicsScene(int sceneHandle, bool noPreloadTextures);
	RegionColl *getRegions();
	TriggerColl *getTriggers();
	Collision *getCollision();
	bool hasCollision();
	Position *findPosition(const char *name);
	Position *getOrCreatePosition(const char *name);
	Actor *getEgo() const { return _ego; }
	Actor *getEgoChecked();
	bool snapPointToFloor(Vec3 *point, uint32 *colorBytes);
	bool setModelGroupVisible(const char *group, bool visible);
	bool isViewportDragMode();
	void updateCursorAtPoint(const Point *point);
	void refreshBoundaryBox();
	void invalidateHotSpot() { _hotSpotInvalid = true; }

	SceneData *getSceneData() const { return _sceneData; }
	Viewport *getViewport() const { return _viewport; }
	const BoundingBox &getLastBoundaryBox() const { return _lastBoundaryBox; }

protected:
	bool handleModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition);
	bool setCursorForModel(const Point *point, const Common::String *modelName);

private:
	static void applyObjectVisibility(ModelObject *object, int graphicsScene);
	static bool initModelObject(ModelObject *object);
	static void startActorInScene(Actor *actor);

	Viewport *_viewport;
	SceneData *_sceneData;
	Actor *_ego;
	bool _hotSpotInvalid;
	uint32 _lastHotSpotUpdate;
	Point _lastCursorUpdate;
	BoundingBox _lastBoundaryBox;
	bool _boundaryBoxInvalid;
	int _selectNoun;
	bool _firstSelectCursor;
	Rect _leftBorder;
	Rect _topBorder;
	Rect _rightBorder;
	Rect _bottomBorder;
	LockedDragUtil _lockedDrag;
	MoveResizeUtil _moveResize;
	bool _isDragMode;
};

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
	static void operator delete(void *block);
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

class SceneFlagScope {
public:
	SceneFlagScope();
	SceneFlagScope(const char *name, int visible, int force);
	~SceneFlagScope();

	void set(const char *name, int visible, int force);

private:
	int _sceneHandle;
	Common::Array<Common::Pair<Common::String, int> > _savedVisibility;
};

class SceneLoad {
public:
	SceneLoad();
	explicit SceneLoad(int dynamicCtor);
	~SceneLoad();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SceneLoad *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SceneLoad *createInstance();
	static ClassInfo *initClassInfo();

	int location;
	uint32 firstFrame;
	uint32 lastFrame;
};

} // End of namespace Gk3

#endif // GK3_GAME_SCENE_H
