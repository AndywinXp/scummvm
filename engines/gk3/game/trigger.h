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

#ifndef GK3_GAME_TRIGGER_H
#define GK3_GAME_TRIGGER_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class PositionSpec;
class ReportScope;

class Trigger : public GNotifyTarget {
public:
	Trigger(int noun, const Vec4 &rect, bool enable);
	explicit Trigger(int dynamicCtor);
	~Trigger() override;

	void onNotifyTarget(int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Trigger *object, Persist *persist, int version);
	static Trigger *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	bool isActiveAt(const Vec2 *posXZ);
	bool hasSameNoun(const Trigger *other) const;

	int getNoun() const { return _noun; }

private:
	bool persistRects(Persist *persist, const char *name, int32 kind);

	int _noun;
	Common::Array<Vec4> _rects;
	bool _enable;
};

class Position : public Subject {
public:
	Position();
	explicit Position(const PositionSpec &spec);
	explicit Position(int dynamicCtor);
	~Position() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Position *object, Persist *persist, int version);
	static Position *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	void dump(const ReportScope *parent) const;
	void dumpBrief(const ReportScope *parent) const;
	Common::String toString() const;

	void setPosition(const Vec3 &position) { _position = position; }
	void setHeading(float heading) { _heading = heading; }
	const Vec3 &getPosition() const { return _position; }
	float getHeading() const { return _heading; }
	const Common::String &getCamera() const { return _camera; }
	void setPlacement(float x, float z, float heading) {
		_position.x = x;
		_position.z = z;
		_heading = heading;
	}

private:
	Vec3 _position;
	float _heading;
	Common::String _camera;
};

class PositionSpec {
public:
	PositionSpec();

	bool persist(Persist *persist, const char *name);
	bool operator==(const PositionSpec &other) const;

	Common::String label;
	Vec3 position;
	float heading;
	Common::String camera;
};

class RegionColl {
public:
	RegionColl();
	explicit RegionColl(int dynamicCtor);
	~RegionColl();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(RegionColl *object, Persist *persist, int version);
	static RegionColl *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	void setRegion(const char *name, const Vec4 *rect);
	Vec4 *getRegion(const char *name);

private:
	Common::StableMap<Common::String, Vec4, StringLessNoCase> _regions;
};

class RegionSpec {
public:
	RegionSpec();

	bool persist(Persist *persist, const char *name);
	bool operator==(const RegionSpec &other) const;

	Common::String label;
	Vec4 rect;
};

class TriggerColl {
public:
	TriggerColl();
	explicit TriggerColl(int dynamicCtor);
	~TriggerColl();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TriggerColl *object, Persist *persist, int version);
	static TriggerColl *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	Trigger *findByNoun(int noun);
	void removeByNoun(int noun);
	Trigger *findTriggerAt(const Vec2 *posXZ);
	Trigger *notifyTriggerAt(const Vec2 *posXZ);

	StdDeque<Trigger *> &getTriggers() { return _triggers; }

private:
	StdDeque<Trigger *> _triggers;
};

class TriggerSpec {
public:
	TriggerSpec();

	bool persist(Persist *persist, const char *name);
	bool operator==(const TriggerSpec &other) const;
	Common::String describe() const;

	int noun;
	Vec4 rect;
};

template<>
struct StdDequeDescribe<TriggerSpec> {
	static Common::String describe(const TriggerSpec &value) {
		return value.describe();
	}
};

} // End of namespace Gk3

#endif // GK3_GAME_TRIGGER_H
