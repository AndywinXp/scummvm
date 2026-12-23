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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/vec3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/character_data.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/interface/app.h"
#include "gk3/interface/camera_bar.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/thumbnail.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int kCameraBarThumbnailCount = 6;
static const int kCameraBarColumns = 3;
static const int32 kCameraBarMaxAngles = 5;
static const int kCameraBarLayerIndex = 15;

CameraBar::CameraBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _spec(spec), _numCameras(0) {
	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->camBackSprite);

	for (int i = 0; i < kCameraBarThumbnailCount; i++) {
		int32 offsetY = i / kCameraBarColumns * _spec->camOffset.y + _rect.top;
		int32 offsetX = i % kCameraBarColumns * _spec->camOffset.x + _rect.left;
		Rect rect(_spec->camRect.left + offsetX, _spec->camRect.top + offsetY, _spec->camRect.right + offsetX, _spec->camRect.bottom + offsetY);
		Notify notify(static_cast<GNotifyTarget *>(this), i);

		_thumbs[i] = new Thumbnail(&rect, &notify);
		addChildLast(_thumbs[i], true);
		_thumbs[i]->setMode(3);
		_thumbs[i]->setAntialiasScale(2, 2);
		_thumbs[i]->setRenderOptions(0xFFFF);
		_thumbs[i]->markDirty();
	}

	_numCameras = getAvailableAngleCount();
}

CameraBar::CameraBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _spec(), _numCameras(0) {
	for (int i = 0; i < kCameraBarThumbnailCount; i++)
		_thumbs[i] = nullptr;
}

CameraBar::~CameraBar() {
	for (int i = 0; i < kCameraBarThumbnailCount; i++)
		delete _thumbs[i];
}

CameraBar *CameraBar::createInstance() {
	return new CameraBar(0);
}

void CameraBar::serializeFieldsCallback(CameraBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraBar::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistPtrArray("mThumbs", _thumbs, _thumbs + kCameraBarThumbnailCount, 0);
	persist->serializeStringVector("mCameraAngles", &_cameraAngles, 1);
	Persist::persistValue(persist, "mNumCameras", &_numCameras, &defaultZero);
}

void CameraBar::draw(int surface, const RectList *clip) {
	WaitCursor *waitCursor = nullptr;

	if (_thumbs[0]->getNeedsRender() && _numCameras > 0)
		waitCursor = new WaitCursor();

	ParentControl::draw(surface, clip);
	delete waitCursor;
}

int32 CameraBar::getAvailableAngleCount() {
	if (g_engine->getApp()->getLayerMgr()->getTopLayerIndex() != kCameraBarLayerIndex)
		return 0;

	int32 count = g_engine->getApp()->getCameraAngleMgr()->getAngleNamesByType(&_cameraAngles, 1, false);
	if (count >= kCameraBarMaxAngles)
		return kCameraBarMaxAngles;

	return count;
}

void CameraBar::refreshThumbnails() {
	CameraAngle angle;

	for (int i = 0; i < kCameraBarThumbnailCount; i++) {
		Thumbnail *thumbnail = _thumbs[i];

		if (i >= _numCameras + 1) {
			if (thumbnail->isVisible())
				thumbnail->hide();
		} else {
			if (i == 0) {
				Scene *scene = g_engine->getCurrentScene();
				if (!scene || !scene->getEgo()) {
					warning("CameraBar::refreshThumbnails(): no scene or ego");
				} else {
					const char *name = scene->getEgo()->getWalkerMgr()->getCharacterData()->modelName.c_str();
					ModelObject *model = scene->getSceneData()->getModelFromName(name);

					model->fillInspectCameraAngle(&angle);
					thumbnail->getCameraAngle()->copySpecFrom(&angle);
					thumbnail->markDirty();
				}
			} else {
				CameraAngle *source = g_engine->getApp()->getCameraAngleMgr()->getAngle(_cameraAngles[i - 1].c_str());

				thumbnail->getCameraAngle()->copySpecFrom(source);
				thumbnail->markDirty();
			}

			if (!thumbnail->isVisible())
				thumbnail->setVisible(true);
		}
	}
}

void CameraBar::onNotifyTarget(int code) {
	if (code) {
		g_engine->getApp()->getCameraAngleMgr()->cutTo(_cameraAngles[code - 1].c_str(), false, false);
	} else {
		Scene *scene = g_engine->getCurrentScene();
		if (!scene || !scene->getEgo()) {
			warning("CameraBar::onNotifyTarget(): no scene or ego");
			return;
		}

		CameraAngle angle;
		const char *name = scene->getEgo()->getWalkerMgr()->getCharacterData()->modelName.c_str();
		ModelObject *model = scene->getSceneData()->getModelFromName(name);
		Vec3 position;

		model->fillInspectCameraAngle(&angle);
		angle.spec.getPosition(&position.x);

		if (g_engine->getApp()->getCamera()->isPathInBounds(&position.x))
			g_engine->getApp()->getCamera()->cutTo(&angle, false, false);
	}
}

} // End of namespace Gk3
