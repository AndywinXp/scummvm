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

#ifndef GK3_GAME_LASER_SCENE_H
#define GK3_GAME_LASER_SCENE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/game/laser_data.h"
#include "gk3/game/scene.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class Timer;

class LaserScene : public Scene, public GNotifyTarget {
public:
	LaserScene();
	explicit LaserScene(int dynamicCtor);
	~LaserScene() override;

	void setupCamera() override;
	void init() override;
	void shutdown() override;
	void update(uint32 time) override;
	bool onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) override;
	bool onModelHover(const Point *point, const Common::String *modelName) override;
	void callSceneFunction(Notify *notify, const char *name) override;
	void onNotifyTarget(int code) override;

	void startTurn(const Notify *notify, bool left, int index);
	void prepareTurn();
	void updateBeam(int index);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LaserScene *object, Persist *persist, int version);
	static LaserScene *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	LaserData _heads[5];
	Notify _externalNotify;
	Timer *_localTimer;
	int _grace;
	int _hitModels[6];
	bool _turnLeft;
	bool _animFinished;
	bool _lasersOn;
	int _turnHead;
	int _currHead;
	uint32 _lastUpdate;
	float _turnRate;
	float _currHeading;
	float _tgtHeading;
};

} // End of namespace Gk3

#endif // GK3_GAME_LASER_SCENE_H
