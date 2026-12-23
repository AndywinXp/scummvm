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

#ifndef GK3_DEV_KILL_GIZMO_H
#define GK3_DEV_KILL_GIZMO_H

#include "common/scummsys.h"

#include "gk3/base/callback.h"

namespace Gk3 {

class ClassInfo;
class Gizmo;
class Persist;

class KillGizmo : public Callback {
public:
	explicit KillGizmo(bool dynamicCtor);
	explicit KillGizmo(Gizmo *gizmo);
	~KillGizmo() override;

	void execute() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(KillGizmo *object, Persist *persist, int version);
	static KillGizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Gizmo *_gizmo;
};

} // End of namespace Gk3

#endif // GK3_DEV_KILL_GIZMO_H
