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

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/interface/hook_control.h"
#include "gk3/interface/locked_drag_util.h"
#include "gk3/interface/move_resize_util.h"

namespace Gk3 {

class Actor;
class ClassInfo;
class Collision;
class ModelObject;
class Notify;
class Persist;
class Position;
class RegionColl;
class SceneData;
class SifData;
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

} // End of namespace Gk3

#endif // GK3_GAME_SCENE_H
