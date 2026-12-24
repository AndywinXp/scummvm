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

#ifndef GK3_GAME_USER_CAMERA_CONTROLLER_H
#define GK3_GAME_USER_CAMERA_CONTROLLER_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/game/camera_controller.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class UserCameraController : public CameraController {
public:
	explicit UserCameraController(const char *name);
	explicit UserCameraController(int dynamicCtor);
	~UserCameraController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(UserCameraController *object, Persist *persist, int version);
	static UserCameraController *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

	void invalidate() override;
	void onDisable(int value) override;
	void onGameProgressEvent(int value) override;
	int pollKeys() override;

	void beginMouseMotion();
	void endMouseMotion();
	void beginKeyMotion();
	void endKeyMotion();
	void applyInputMotion(int32 dx, int32 dy, int flags);

private:
	bool _keyMotion;
	bool _mouseMotion;
	Point _keyHistory[2];
	float _motionScale;
	float _rotateFactor;
	float _translateFactor;
	uint32 _lastKeyPoll;
};

} // End of namespace Gk3

#endif // GK3_GAME_USER_CAMERA_CONTROLLER_H
