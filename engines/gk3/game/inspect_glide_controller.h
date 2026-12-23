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

#ifndef GK3_GAME_INSPECT_GLIDE_CONTROLLER_H
#define GK3_GAME_INSPECT_GLIDE_CONTROLLER_H

#include "common/scummsys.h"

#include "gk3/game/glide_controller.h"

namespace Gk3 {

class ClassInfo;
class ModelObject;
class Persist;

class InspectGlideController : public GlideController {
public:
	InspectGlideController(const CameraAngle *angle, ModelObject *object, const Notify *notify);
	explicit InspectGlideController(int dynamicCtor);
	~InspectGlideController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(InspectGlideController *object, Persist *persist, int version);
	static InspectGlideController *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

	void finish() override;

private:
	ModelObject *_target;
};

} // End of namespace Gk3

#endif // GK3_GAME_INSPECT_GLIDE_CONTROLLER_H
