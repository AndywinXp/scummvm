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

#ifndef GK3_DEV_POSITION_GIZMO_H
#define GK3_DEV_POSITION_GIZMO_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/timer.h"
#include "gk3/dev/gizmo.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class Position;
class Primitive;

class PositionGizmo : public Gizmo, public GNotifyTarget {
public:
	PositionGizmo();
	explicit PositionGizmo(const char *positionName);
	explicit PositionGizmo(bool dynamicCtor);
	~PositionGizmo() override;

	void update(uint32 now) override;
	Menu *createMenu(const MenuSpec *spec, Primitive *primitive) override;
	Common::String getMinimumText() override;
	Common::String getNormalText() override;
	Common::String getFullText() override;
	void onNotifyTarget(int code) override;
	void onPrimitiveChanged(Primitive *primitive, int index) override;
	void onDataSubjectChanged(Subject *subject) override;

	void init(const char *positionName);
	void initFromMainCamera();
	void updatePositionFromPrimitive();
	void updatePrimitiveFromPosition();
	void updateBoundsAndColor(bool updateBounds);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PositionGizmo *object, Persist *persist, int version);
	static PositionGizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Primitive *_primitive;
	Position *_position;
	Timer _flashTimer;
	bool _isIllegal;
	bool _flash;
};

} // End of namespace Gk3

#endif // GK3_DEV_POSITION_GIZMO_H
