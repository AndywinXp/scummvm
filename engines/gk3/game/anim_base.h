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

#ifndef GK3_GAME_ANIM_BASE_H
#define GK3_GAME_ANIM_BASE_H

#include "common/scummsys.h"

#include "gk3/anim/g_anim.h"

namespace Gk3 {

class ClassInfo;
class GAnimAction;
class GAnimActionList;
class GAnimEventList;
class GAnimEventsX;
class Persist;

class AnimBase : public GAnim {
public:
	AnimBase(const char *name, int factoryId, int allowedEventMask, const char *extension);
	AnimBase(void *unused, const char *name, int factoryId, int allowedEventMask, const char *extension);
	AnimBase(AnimBase *source, const char *name, int typeMask);
	~AnimBase() override;

	static ClassInfo *initClassInfo();
	static void serializeStatics(Persist *persist);
	static void registerAnimTypes();
	static GAnim *create(const char *name, int type, bool persistConstructor, void *extra);
	static GAnimEventsX *createEventFromEntry(int32 frame, const char *section, const char *keyword, char *rest, int allowedMask, const char *extension);
	static bool collectLipSynchEvent(GAnimEventsX *event, void *list);
	static bool eventLess(const GAnimEventsX *first, const GAnimEventsX *second);
	static void sortEventList(GAnimEventList *list);
	static void sortActionList(GAnimActionList *list);

	GAnim *clone(const char *name, int typeMask) override;
	int load() override;
	void addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) override;
	int checkSection(const char *sectionName) override;
	int parseSectionLine(int32 frame, const char *sectionName, const char *rest) override;

	virtual bool isKnownSection(const char *sectionName);
	virtual bool parseEntry(int32 frame, const char *section, const char *keyword, char *rest);

	int32 getMorphFrames() const { return _morphFrames; }

protected:
	int _allowedEventMask;
	int32 _morphFrames;

private:
	void buildMouthEvents();
	static void sortPointers(GAnimEventsX **first, int32 count);
	static void introSortPointers(GAnimEventsX **first, GAnimEventsX **last);
	static void insertionSortPointers(GAnimEventsX **first, GAnimEventsX **last);
	static GAnimEventsX *medianOfThree(GAnimEventsX *first, GAnimEventsX *second, GAnimEventsX *third);
	static GAnimEventsX **partitionPointers(GAnimEventsX **first, GAnimEventsX **last, GAnimEventsX *pivot);
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_BASE_H
