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

#include "gk3/base/g_notify_target.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec4.h"

namespace Gk3 {

class ClassInfo;
class Persist;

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

} // End of namespace Gk3

#endif // GK3_GAME_TRIGGER_H
