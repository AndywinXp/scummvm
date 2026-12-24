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

#ifndef GK3_INTERFACE_APP_H
#define GK3_INTERFACE_APP_H

#include "gk3/base/notify_targets.h"
#include "gk3/interface/app_callback.h"

namespace Gk3 {

class ActionMgr;
class Animator;
class CallbackMgr;
class Camera;
class CameraAngleMgr;
class ClassInfo;
class CursorMgr;
class DebugMgr;
class DevControl;
class DialogueMgr;
class FlagMgr;
class GameState;
class Generics;
class InterfaceMgr;
class LayerMgr;
class MiniConsole;
class Persist;
class PrimitiveMgr;
class ReportMgr;
class ScoreMgr;
class SheepEngine;
class SoundTrackMgr;
class StageMgr;
class StaticConfig;

class App : public EventHandler, public GNotifyTarget {
public:
	App();
	explicit App(int dynamicCtor);
	~App() override;

	int onKeyDown(int key, int modifiers) override;
	void onNotifyTarget(int code) override {}

	void initialize();
	void initMainManagers();
	void shutdown();
	void requestClose(bool closing, bool fastQuit);
	int handleCloseInput();
	bool handlesClose();
	int onCommand(int commandId);

	static void addCallback(int event, AppCallbackFunction function, bool oneShot);
	static void fireCallbacks(int event);
	static void destroyCallbackList();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(App *object, Persist *persist, int version);
	static App *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	InterfaceMgr *getInterfaceMgr() const { return _interfaceMgr; }
	ActionMgr *getActionMgr() const { return _actionMgr; }
	Animator *getAnimator() const { return _animator; }
	Camera *getCamera() const { return _camera; }
	CallbackMgr *getCallbackMgr() const { return _callbackMgr; }
	CameraAngleMgr *getCameraAngleMgr() const { return _cameraAngleMgr; }
	CursorMgr *getCursorMgr() const { return _cursorMgr; }
	DevControl *getDevControl() const { return _devControl; }
	FlagMgr *getFlagMgr() const { return _flagMgr; }
	GameState *getGameState() const { return _gameState; }
	LayerMgr *getLayerMgr() const { return _layerMgr; }
	StaticConfig *getStaticConfig() const { return _staticConfig; }
	SheepEngine *getSheepEngine() const { return _sheepEngine; }
	SoundTrackMgr *getSoundTrackMgr() const { return _soundTrackMgr; }
	StageMgr *getStageMgr() const { return _stageMgr; }
	ScoreMgr *getScoreMgr() const { return _scoreMgr; }
	DialogueMgr *getDialogueMgr() const { return _dialogueMgr; }
	Generics *getGenerics() const { return _generics; }
	DebugMgr *getDebugMgr() const { return _debugMgr; }
	MiniConsole *getMiniConsole() const { return _miniConsole; }
	PrimitiveMgr *getPrimitiveMgr() const { return _primitiveMgr; }
	ReportMgr *getReportMgr() const { return _reportMgr; }

private:
	void initAnimator();
	void initCamera();
	void initDevControl();
	void shutdownAnimator();
	void shutdownCamera();

protected:
	bool _isClosing;
	bool _fastQuit;
	bool _mainReady;
	ActionMgr *_actionMgr;
	Animator *_animator;
	CallbackMgr *_callbackMgr;
	Camera *_camera;
	CameraAngleMgr *_cameraAngleMgr;
	CursorMgr *_cursorMgr;
	DialogueMgr *_dialogueMgr;
	FlagMgr *_flagMgr;
	GameState *_gameState;
	Generics *_generics;
	InterfaceMgr *_interfaceMgr;
	LayerMgr *_layerMgr;
	MiniConsole *_miniConsole;
	ReportMgr *_reportMgr;
	ScoreMgr *_scoreMgr;
	SheepEngine *_sheepEngine;
	SoundTrackMgr *_soundTrackMgr;
	StageMgr *_stageMgr;
	StaticConfig *_staticConfig;
	DebugMgr *_debugMgr;
	DevControl *_devControl;
	PrimitiveMgr *_primitiveMgr;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_APP_H
