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

#ifndef GK3_GAME_CIRCLE_SCENE_H
#define GK3_GAME_CIRCLE_SCENE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/game/scene.h"

namespace Gk3 {

class ClassInfo;
class GAnim;
class Notify;
class Persist;
class StateLock;
class Timer;

class CircleScene : public Scene, public GNotifyTarget {
public:
	CircleScene();
	explicit CircleScene(int dynamicCtor);
	~CircleScene() override;

	void update(uint32 time) override;
	void callSceneFunction(Notify *notify, const char *name) override;
	void setupCamera() override;
	void init() override;
	void shutdown() override;
	bool onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) override;
	bool onModelHover(const Point *point, const Common::String *modelName) override;
	void onNotifyTarget(int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CircleScene *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static CircleScene *createInstance();
	static ClassInfo *initClassInfo();

private:
	static const int kBlockCount = 24;

	void killGabeByPendulum();
	void grabPendulum();
	void finishJumpToAltar();
	void checkUpswingHit(int block);
	void checkDownswingHit(int block);
	void classifyPendulumPhase(float phase, int *state, int *side);
	bool clickWhileAtEntry(const char *modelName);
	void landOnRingFromEntry();
	void startMiddleJump(const char *direction);
	bool clickWhileOnRing(const char *modelName);
	bool clickWhileOnPendulum(const char *modelName);
	bool clickWhileOnPillar(const char *modelName);
	bool hoverAtEntry(const char *modelName);
	bool hoverOnRing(const char *modelName);
	bool hoverOnPendulum(const char *modelName);
	bool hoverOnPillar(const char *modelName);
	void updatePendulum(uint32 time);
	void restart();

	int _gabeState;
	int _lastState;
	int _currState;
	int _predState;
	Timer *_tempTimer;
	GAnim *_onPendAnim;
	GAnim *_offPendAnim;
	StateLock *_actionLock;
	int _blocks[kBlockCount];
	int _pendulum;
	int _gabe;
	int _gabePend;
	int _normPend;
	uint32 _lastUpdate;
	uint32 _startCycle;
	uint32 _lastTime;
	int _currTarget;
	int _predTarget;
	int _tgtBlock;
	uint32 _timeDelta;
	int _gabeBlock;
	int _angRamp;
	int _frame;
	bool _pendOn;
	bool _gabeWillHit;
	bool _gabeWillGrab;
	bool _gabeWasHit;
	bool _high;
	bool _canFall;
	int32 _timeLeft;
	uint32 _startTime;
	uint32 _startJumpRingTime;
	uint32 _nextUpdate;
	float _pendAngle;
	float _pendSpd;
	float _pendHeight;
	float _floorRot;
	float _floorDelta;
	float _pendMult;
	float _pendInit;
	float _pendSwing;
	float _gabeHt;
	float _predRot;
	float _predAng;
	float _highDSStart;
	float _highDSEnd;
	float _lowUSStart;
	float _lowUSEnd;
	float _lowDSStart;
	float _lowDSEnd;
	float _highUSStart;
	float _highUSEnd;
	float _startSafe;
	float _endSafe;
	float _landDist;
	float _pendDecel;
	float _gabeAngV;
	float _totAng;
};

} // End of namespace Gk3

#endif // GK3_GAME_CIRCLE_SCENE_H
