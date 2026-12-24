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

#ifndef GK3_GAME_USER_SCENE_CONTROLLER_H
#define GK3_GAME_USER_SCENE_CONTROLLER_H

#include "common/scummsys.h"

#include "gk3/game/user_camera_controller.h"
#include "gk3/interface/locked_drag_util.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class UserSceneController : public UserCameraController {
public:
	UserSceneController();
	explicit UserSceneController(int dynamicCtor);
	~UserSceneController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(UserSceneController *object, Persist *persist, int version);
	static UserSceneController *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

	void invalidate() override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onEvent(int id) override;
	void onGameProgressEvent(int value) override;
	void onDisable(int value) override;
	void update(uint32 now) override;
	int onChar(int key, int modifiers) override;

private:
	LockedDragUtil _lockedDrag;
};

} // End of namespace Gk3

#endif // GK3_GAME_USER_SCENE_CONTROLLER_H
