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

#ifndef GK3_GAME_BINOCS_H
#define GK3_GAME_BINOCS_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/game/camera.h"
#include "gk3/game/generic_fsm.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"

namespace Gk3 {

class BinocsLayer;
class CameraAngleSpec;
class ClassInfo;
class ModelObject;
class MouseTrap;
class Persist;
class StateLock;

class BinocsVoLoc {
public:
	BinocsVoLoc();

	bool persist(Persist *persist, const char *name);

	Rect voRect;
	Common::String voLic;
};

class BinocsZoomLoc {
public:
	BinocsZoomLoc();
	~BinocsZoomLoc();

	bool persist(Persist *persist, const char *name);

	Rect locRect;
	CameraAngleSpec *camSpec;
	Common::String loc;
	Common::String floor;
	Common::String enterSheep;
	Common::String exitSheep;
};

class BinocsController : public CameraController, public GNotifyTarget {
public:
	explicit BinocsController(BinocsLayer *layer);
	explicit BinocsController(int dynamicCtor);
	~BinocsController() override;

	void onNotifyTarget(int code) override;
	void update(uint32 now) override;

	static const char *getClassName();

	void loadLocations();
	void zoomIn();
	void enterZoomLocation();
	void zoomOut();
	void finishZoomOut();
	void updateCurrentLoc();
	void updateCamera();
	void layoutForScreenSize();
	void updateMaskSprite();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BinocsController *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static BinocsController *createInstance();
	static ClassInfo *initClassInfo();

private:
	static void recenterControl(Control *control);

	SpriteControl _maskSprite;
	SpriteControl _buttonAreaSprite;
	Button _buttons[7];
	Point _currentViewCenter;
	MouseTrap *_trap;
	bool _zoomed;
	Vec2 _moveHistory[2];
	Notify _notify;
	StateLock *_actionLock;
	CameraAngle _curAngle;
	CameraAngle _savedAngle;
	float _curCamVert;
	float _curCamHoriz;
	float _initZoomCamVert;
	float _initZoomCamHoriz;
	BinocsLayer *_binocsLayer;
	Common::StableMap<Common::String, BinocsZoomLoc, StringLessNoCase> _zoomLocMap;
	Common::String _curLoc;
	int _origScene;
	Common::StableMap<Common::String, BinocsVoLoc, StringLessNoCase> _voMap;
	Common::String _origFloorName;
	Common::String _zoomFloorName;
};

class BinocsLayer : public Layer {
public:
	BinocsLayer();
	explicit BinocsLayer(int dynamicCtor);
	~BinocsLayer() override;

	void onEvent(int id) override;
	void draw(int surface, const RectList *clip) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;

	void hideSceneObjects(bool store);
	void showHiddenObjects();

	static const char *getClassName();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BinocsLayer *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static BinocsLayer *createInstance();
	static ClassInfo *initClassInfo();

private:
	static bool isObjectTypeBelow4(uint32 type);

	template<class T>
	static void hideSceneObjects(StdDeque<ModelObject *> *stored, const StdDeque<T *> &source, bool store);

	static void showStoredSceneObjects(StdDeque<ModelObject *> *stored);

	CameraAngle _savedCameraAngle;
	BinocsController *_binocsController;
	StdDeque<ModelObject *> _showObjects;
	GenericWaiter _waiter;
};

} // End of namespace Gk3

#endif // GK3_GAME_BINOCS_H
