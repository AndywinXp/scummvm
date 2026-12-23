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

#include "gk3/gk3.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

App *App::createInstance() {
	return new App(0);
}

void App::serializeFieldsCallback(App *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void App::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mIsClosing", &_isClosing, &defaultFalse);
	Persist::persistBool(persist, "mFastQuit", &_fastQuit, &defaultFalse);
	Persist::persistBool(persist, "mMainReady", &_mainReady, &defaultFalse);
	persist->persistInstanceReference("mActionMgr", (void **)&_actionMgr, ClassInfo::findByName("ActionMgr"));
	persist->persistInstanceReference("mAnimator", (void **)&_animator, ClassInfo::findByName("Animator"));
	persist->persistInstanceReference("mCallbackMgr", (void **)&_callbackMgr, ClassInfo::findByName("CallbackMgr"));
	persist->persistInstanceReference("mCamera", (void **)&_camera, ClassInfo::findByName("Camera"));
	persist->persistInstanceReference("mCameraAngleMgr", (void **)&_cameraAngleMgr, ClassInfo::findByName("CameraAngleMgr"));
	persist->persistInstanceReference("mCursorMgr", (void **)&_cursorMgr, ClassInfo::findByName("CursorMgr"));
	persist->persistInstanceReference("mDialogueMgr", (void **)&_dialogueMgr, ClassInfo::findByName("DialogueMgr"));
	persist->persistInstanceReference("mFlagMgr", (void **)&_flagMgr, ClassInfo::findByName("FlagMgr"));
	persist->persistInstanceReference("mGameState", (void **)&_gameState, ClassInfo::findByName("GameState"));
	persist->persistInstanceReference("mGenerics", (void **)&_generics, ClassInfo::findByName("Generics"));
	persist->persistInstanceReference("mInterfaceMgr", (void **)&_interfaceMgr, ClassInfo::findByName("InterfaceMgr"));
	persist->persistInstanceReference("mLayerMgr", (void **)&_layerMgr, ClassInfo::findByName("LayerMgr"));
	persist->persistInstanceReference("mReportMgr", (void **)&_reportMgr, ClassInfo::findByName("ReportMgr"));
	persist->persistInstanceReference("mScoreMgr", (void **)&_scoreMgr, ClassInfo::findByName("ScoreMgr"));
	persist->persistInstanceReference("mSheepEngine", (void **)&_sheepEngine, ClassInfo::findByName("SheepEngine"));
	persist->persistInstanceReference("mSoundTrackMgr", (void **)&_soundTrackMgr, ClassInfo::findByName("SoundTrackMgr"));
	persist->persistInstanceReference("mStageMgr", (void **)&_stageMgr, ClassInfo::findByName("StageMgr"));
	persist->persistInstanceReference("mStaticConfig", (void **)&_staticConfig, ClassInfo::findByName("StaticConfig"));
	persist->persistInstanceReference("mMiniConsole", (void **)&_miniConsole, ClassInfo::findByName("MiniConsole"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->persistInstanceReference("mDebugMgr", (void **)&_debugMgr, ClassInfo::findByName("DebugMgr"));
		persist->persistInstanceReference("mDevControl", (void **)&_devControl, ClassInfo::findByName("DevControl"));
		persist->persistInstanceReference("mPrimitiveMgr", (void **)&_primitiveMgr, ClassInfo::findByName("PrimitiveMgr"));
	}

	if (!persist->isSaving()) {
		fireCallbacks(1);
		fireCallbacks(2);

		if (_mainReady)
			fireCallbacks(3);
	}
}

} // End of namespace Gk3
