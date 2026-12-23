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

#ifndef GK3_GAME_INSET_DATA_H
#define GK3_GAME_INSET_DATA_H

#include "common/str.h"

#include "gk3/game/std_deque.h"
#include "gk3/interface/hot_spot_spec.h"
#include "gk3/interface/plate_spec.h"

namespace Gk3 {

class ActionData;
class ClassInfo;
class NounList;
class Persist;

class InsetData {
public:
	InsetData(const char *name, NounList *nouns, ActionData *actions);
	explicit InsetData(int dynamicCtor);
	~InsetData();

	bool load(const char *fileName);

	const Common::String &getName() const { return _name; }
	const StdDeque<PlateSpec> &getCyclers() const { return _cyclers; }
	const StdDeque<HotSpotSpec> &getHotSpots() const { return _hotSpots; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(InsetData *object, Persist *persist, int version);
	static InsetData *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	bool parseGeneral(char *line);
	bool parseSprites(char *line);
	bool parseHotSpots(char *line);

	Common::String _name;
	int _type;
	StdDeque<PlateSpec> _cyclers;
	StdDeque<HotSpotSpec> _hotSpots;
	NounList *_nouns;
	ActionData *_actions;
};

} // End of namespace Gk3

#endif // GK3_GAME_INSET_DATA_H
