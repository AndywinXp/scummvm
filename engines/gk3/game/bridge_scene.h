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

#ifndef GK3_GAME_BRIDGE_SCENE_H
#define GK3_GAME_BRIDGE_SCENE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/base/vec3.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/scene.h"

namespace Gk3 {

class CameraController;
class ClassInfo;
class Persist;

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

} // End of namespace Gk3

#endif // GK3_GAME_BRIDGE_SCENE_H
