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

#ifndef GK3_GAME_CAMERA_CONTROLLER_H
#define GK3_GAME_CAMERA_CONTROLLER_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class CameraController : public ParentControl {
public:
	explicit CameraController(const char *name);
	explicit CameraController(int dynamicCtor);
	~CameraController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraController *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

	virtual void applyRect(const Rect *rect);
	virtual bool getCanAbort() const;
	virtual Common::String getName() const;
	virtual void onAborted();

protected:
	Common::String _name;
	bool _canAbort;
};

} // End of namespace Gk3

#endif // GK3_GAME_CAMERA_CONTROLLER_H
