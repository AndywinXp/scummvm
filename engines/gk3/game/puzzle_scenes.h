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

#ifndef GK3_GAME_PUZZLE_SCENES_H
#define GK3_GAME_PUZZLE_SCENES_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/camera.h"
#include "gk3/game/scene.h"
#include "gk3/graphics/viewports.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/text_controls.h"

namespace Gk3 {

class CameraController;
class ClassInfo;
class GAnim;
class ModelDirtyCollector;
class ModelRectRecorder;
class MouseTrap;
class Notify;
class Persist;
class SceneData;
class StateLock;
class Timer;

class AngelScene : public Scene, public GNotifyTarget {
public:
	AngelScene();
	explicit AngelScene(int dynamicCtor);
	~AngelScene() override;

	void setupCamera() override;
	void init() override;
	void shutdown() override;
	bool onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) override;
	bool onModelHover(const Point *point, const Common::String *modelName) override;
	void onNotifyTarget(int code) override;
	void callSceneFunction(Notify *notify, const char *name) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AngelScene *object, Persist *persist, int version);
	static AngelScene *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	void checkAngelProgress(int angelNum);
	void hideAllLasers();

	Notify _externalNotify;
	Timer *_tempTimer;
	int _angelLineFlags;
	int _lastAngelNum;
	bool _spokeMessLine;
	bool _veryFirstTime;
	bool _hasBeenCompleted;
};

class BridgeScene : public Scene, public GNotifyTarget {
public:
	BridgeScene();
	explicit BridgeScene(int dynamicCtor);
	~BridgeScene() override;

	void update(uint32 time) override;
	void onCameraMotionBegin() override;
	void onCameraMotionEnd() override;
	void onCameraChanged() override;
	void callSceneFunction(Notify *notify, const char *name) override;
	Viewport *createViewport() override;
	void setupCamera() override;
	void init() override;
	void shutdown() override;
	bool onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) override;
	bool onModelHover(const Point *point, const Common::String *modelName) override;
	void onNotifyTarget(int code) override;

	Common::String getTurnAnimName(int index, bool flag);
	void refreshHover();
	void resetGabeToStand();
	void createBridgeBlocks();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BridgeScene *object, Persist *persist, int version);
	static BridgeScene *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	friend class BridgeViewport;

	static const Vec3 kBlockOffsets[9];

	static bool persistBlockHandles(Persist *persist, const char *name, Common::Array<int> *blocks, int32 kind);
	bool getBlockHandle(int index, const char *function, int *handle) const;

	CameraController *_cameraController;
	CameraAngle _cameraAngle;
	Notify _pendingNotify;
	Common::Array<int> _bridgeBlocks;
	bool _gabeAnimating;
	bool _blockAnimating;
	bool _glimmerOn;
	bool _glimmerStart;
	bool _approachedPuzzle;
	uint32 _startTime;
	uint32 _beginTime;
	uint32 _checkTime;
	int _timeBetweenTiles;
	int _oldCurTile;
	int _stillGlowing;
	int _curBlockPos;
	int _showTile[9];
};

class BridgeViewport : public Viewport {
public:
	BridgeViewport(SceneData *sceneData, const Rect *rect);
	explicit BridgeViewport(int dynamicCtor);
	~BridgeViewport() override;

	void addExtraModels(ModelDirtyCollector *collector) override;
	void refreshExtraModels(ModelRectRecorder *recorder) override;
	int pickObject(const Point *point, Common::String *outName1, Common::String *outName2, Vec3 *outPosition) override;

	void setScene(BridgeScene *scene) { _scene = scene; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BridgeViewport *object, Persist *persist, int version);
	static BridgeViewport *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	BridgeScene *_scene;
};

class ChessScene : public Scene, public GNotifyTarget {
public:
	ChessScene();
	explicit ChessScene(int dynamicCtor);
	~ChessScene() override;

	void onEvent(int eventId) override;
	void setupCamera() override;
	void init() override;
	void shutdown() override;
	void update(uint32 time) override;
	bool onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) override;
	bool onModelHover(const Point *point, const Common::String *modelName) override;
	void onNotifyTarget(int code) override;
	void callSceneFunction(Notify *notify, const char *name) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ChessScene *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ChessScene *createInstance();
	static ClassInfo *initClassInfo();

private:
	static const int kBoardSize = 64;
	static const int kSwordAnimCount = 32;
	static const int32 kInitialBoard[kBoardSize];

	void restart();
	void addSwordTileSprites(int row, int column);
	void createSwordSprites();
	void destroySwordSprites();
	bool getBoardIndex(int row, int column, int *index, const char *function);

	Notify _externalNotify;
	Timer *_tempTimer;
	int _swordAnims[kSwordAnimCount];
	Common::String _tempName;
	int32 _animCount;
	int32 _board[kBoardSize];
};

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
	static void operator delete(void *block);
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
	static void operator delete(void *block);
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

class HolyScene : public Scene, public GNotifyTarget {
public:
	HolyScene();
	explicit HolyScene(int dynamicCtor);
	~HolyScene() override;

	void setupCamera() override;
	void init() override;
	bool onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) override;
	bool onModelHover(const Point *point, const Common::String *modelName) override;
	void callSceneFunction(Notify *notify, const char *name) override;
	void onNotifyTarget(int code) override;

	static HolyScene *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();
};

class LangolierScene : public Scene {
public:
	LangolierScene();
	explicit LangolierScene(int dynamicCtor);
	~LangolierScene() override;

	bool onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) override;

	static LangolierScene *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();
};

struct LaserData {
	LaserData();

	bool persist(Persist *persist, const char *name);

	int beam;
	int model;
	Vec3 beamStart;
	Vec3 headPos;
	float heading[5];
	int turn;
};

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
	static void operator delete(void *block);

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

#endif // GK3_GAME_PUZZLE_SCENES_H
