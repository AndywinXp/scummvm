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

#ifndef GK3_GAME_ANIM_RECORD_H
#define GK3_GAME_ANIM_RECORD_H

#include "common/scummsys.h"

#include "gk3/base/notify.h"
#include "gk3/base/ptr_array.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class Actor;
class ClassInfo;
class Persist;
class ReportScope;

class AnimRecord {
public:
	AnimRecord(int handle, bool moveAllowed, bool loop, bool fromAutoscript, const Notify *notify);
	AnimRecord(int handle, int animStartFrame, int morphFrames, const Notify *notify);
	explicit AnimRecord(int dynamicCtor);
	~AnimRecord();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimRecord *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static AnimRecord *createInstance();
	static ClassInfo *initClassInfo();

	void start(bool waitForFidgets);
	void clearActors();
	void stop(bool fireNotify);
	void finishAnim();
	void handleNotify();
	void dump(const ReportScope *parent);
	void signalNotify();
	void stopActorFidgets();
	void startPlayback();
	void stopConflictingAnims();
	void saveActorPositions();
	void resetModelTransforms();
	void restoreActorPositions();

	int getId() const { return _id; }
	int getHandle() const { return _handle; }
	uint32 getWaitState() const { return _waitState; }
	bool isMorph() const { return _isMorph; }
	int32 getModelNameCount() const { return _modelNames.getCount(); }
	const char *getModelName(int32 index);
	bool hasModelName(const char *name);

private:
	class NameArray : public PtrArray {
	public:
		NameArray() : PtrArray(20) {}

		void deleteItem(void *item) override { delete[] static_cast<char *>(item); }
	};

	class TypeArray : public PtrArray {
	public:
		TypeArray() : PtrArray(20) {}

		void deleteItem(void *item) override {}
	};

	void init(int handle, const Notify *notify);

	int _id;
	int _handle;
	uint32 _waitState;
	int32 _waitFidgets;
	NameArray _modelNames;
	StdDeque<Actor *> _actors;
	TypeArray _animTypes;
	bool _isMorph;
	Notify _extNotify;
	bool _moveAllowed;
	bool _loop;
	bool _fromAutoscript;
	int32 _animStartFrame;
	int32 _morphFrames;
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_RECORD_H
