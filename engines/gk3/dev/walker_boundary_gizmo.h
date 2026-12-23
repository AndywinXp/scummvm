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

#ifndef GK3_DEV_WALKER_BOUNDARY_GIZMO_H
#define GK3_DEV_WALKER_BOUNDARY_GIZMO_H

#include "common/scummsys.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/dev/gizmo.h"
#include "gk3/graphics/g_auto_sprite.h"

namespace Gk3 {

class ClassInfo;
class Collision;
class Persist;
class Primitive;

class WalkerBoundaryGizmo : public Gizmo, public GNotifyTarget {
public:
	WalkerBoundaryGizmo();
	explicit WalkerBoundaryGizmo(int dynamicCtor);
	~WalkerBoundaryGizmo() override;

	Menu *createMenu(const MenuSpec *spec, Primitive *primitive) override;
	void onNotifyTarget(int code) override;
	void onDataSubjectChanged(Subject *subject) override;

	void init(const char *name);
	void updateSprite();

	static const char *getDefaultName();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(WalkerBoundaryGizmo *object, Persist *persist, int version);
	static WalkerBoundaryGizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	static void constrainPrimitiveToFloorMap(Primitive *primitive, const Collision *floorMap);

	Primitive *_primitive;
	Collision *_walkerBoundary;
	bool _useOriginalBoundary;
	GAutoSprite _sprite;
};

} // End of namespace Gk3

#endif // GK3_DEV_WALKER_BOUNDARY_GIZMO_H
