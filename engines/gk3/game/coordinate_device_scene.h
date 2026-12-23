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

#ifndef GK3_GAME_COORDINATE_DEVICE_SCENE_H
#define GK3_GAME_COORDINATE_DEVICE_SCENE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/game/scene.h"
#include "gk3/interface/button.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"

namespace Gk3 {

class ClassInfo;
class MouseTrap;
class Persist;

class CoordinateDeviceScene : public Scene, public GNotifyTarget {
public:
	CoordinateDeviceScene();
	explicit CoordinateDeviceScene(int dynamicCtor);
	~CoordinateDeviceScene() override;

	void update(uint32 time) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void callSceneFunction(Notify *notify, const char *name) override;
	void init() override;
	void shutdown() override;
	void onNotifyTarget(int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CoordinateDeviceScene *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static CoordinateDeviceScene *createInstance();
	static ClassInfo *initClassInfo();

private:
	void loadConfig();
	void showMap();
	void showReadouts();
	void hideReadouts();
	void hideMap();

	SpriteControl _mapControl;
	SpriteControl _vLineControl;
	SpriteControl _hLineControl;
	SpriteControl _targetControl;
	Button _powerButton;
	uint32 _turnOnOffTimer;
	int _turnOnOffState;
	Notify _sceneFuncNotify;
	bool _playSheep;
	TextControl _latitudeText;
	TextControl _longitudeText;
	int32 _cornerHeight;
	int32 _cornerWidth;
	int32 _mapWidth;
	int32 _targetWidth;
	int32 _textStartWidth;
	int32 _latHeight;
	int32 _lngHeight;
	int32 _sigLatDeg;
	int32 _sigLngDeg;
	int32 _sigLatMin;
	int32 _sigLngMin;
	float _mapOriginXPct;
	float _mapOriginYPct;
	float _sigLatSec;
	float _sigLngSec;
	float _angXtoN;
	float _worldWidth;
	float _sigX;
	float _sigZ;
	uint32 _lastUpdate;
	MouseTrap *_trap;
};

} // End of namespace Gk3

#endif // GK3_GAME_COORDINATE_DEVICE_SCENE_H
