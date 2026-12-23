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

#ifndef GK3_GAME_BINOCS_CONTROLLER_H
#define GK3_GAME_BINOCS_CONTROLLER_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/base/vec2.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/game/binocs_vo_loc.h"
#include "gk3/game/binocs_zoom_loc.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_controller.h"
#include "gk3/interface/button.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class BinocsLayer;
class ClassInfo;
class MouseTrap;
class Persist;
class StateLock;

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

} // End of namespace Gk3

#endif // GK3_GAME_BINOCS_CONTROLLER_H
