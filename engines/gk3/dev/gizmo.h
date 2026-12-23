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

#ifndef GK3_DEV_GIZMO_H
#define GK3_DEV_GIZMO_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/broadcast_target.h"
#include "gk3/dev/gizmo_base.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class Primitive;

class Gizmo : public GizmoBase, public BroadcastTarget {
public:
	enum {
		kKindPosition = 0,
		kKindCameraAngle = 1,
		kKindWalkerBoundary = 2,
		kKindGlobalLight = 3,
		kKindCount = 4
	};

	Gizmo(const char *name, int kind);
	explicit Gizmo(int kind);
	explicit Gizmo(bool dynamicCtor);
	~Gizmo() override;

	void onSubjectUpdate(Subject *subject) override;
	void onSubjectChanged(Subject *subject) override;
	void onSubjectDestroyed(Subject *subject) override;
	Menu *createMenu(const MenuSpec *spec, Primitive *primitive) override;
	Common::String describe(Primitive *primitive) override;
	Common::String getName() override;

	virtual Common::String getMinimumText();
	virtual Common::String getNormalText();
	virtual Common::String getFullText();
	virtual void onPrimitiveChanged(Primitive *primitive, int index);
	virtual void onDataSubjectChanged(Subject *subject);

	void addPrimitive(Primitive *primitive);
	void deleteAllPrimitives();
	Common::String getDisplayName();
	Common::String describe();
	bool isSameGizmo(const Gizmo *other) const;
	Common::String &getNameString() { return _name; }

	uint32 getType() const { return _type; }
	Subject *getDataSubject() const { return _dataSubject; }

	static void deletePrimitive(Primitive *primitive);
	static void serializeStatics(Persist *persist);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Gizmo *object, Persist *persist, int version);
	static Gizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	Common::String _name;
	uint32 _type;
	Common::Array<Primitive *> _primitives;
	Subject *_dataSubject;

private:
	static void hideAllPrimitives(Common::Array<Primitive *> *primitives);
};

template<>
struct StdDequeCompare<Gizmo *> {
	static bool same(Gizmo *const &first, Gizmo *const &second) {
		return first->isSameGizmo(second);
	}
};

template<>
struct StdDequeDescribe<Gizmo *> {
	static Common::String describe(Gizmo *const &value) {
		return value->describe();
	}
};

} // End of namespace Gk3

#endif // GK3_DEV_GIZMO_H
