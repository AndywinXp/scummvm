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

#ifndef GK3_GAME_VERB_H
#define GK3_GAME_VERB_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/game/action_data.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class Button;
class ClassInfo;
class Layer;
class MouseTrap;
class NounObject;
class Persist;

class VerbChooser : public ParentControl, public GNotifyTarget {
public:
	VerbChooser(NounObject *object, const Point *position, bool topics);
	VerbChooser(NounObject *object, bool topics);
	explicit VerbChooser(int dynamicCtor);
	~VerbChooser() override;

	void onEnable(int value) override;
	void onDisable(int value) override;
	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	void onGameProgressEvent(int value) override;
	void onNotifyTarget(int code) override;

	static VerbChooser *create(NounObject *object, const Point *position, bool topics);
	static VerbChooser *create(NounObject *object, bool topics);
	static VerbChooser *getCurrent();
	static bool isOpen();
	static void closeCurrent();
	static void callEndConversation(bool skipAction);
	static void serializeStatics(Persist *persist);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(VerbChooser *object, Persist *persist, int version);
	static VerbChooser *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	class ButtonArray : public PtrArray {
	public:
		ButtonArray() : PtrArray(20) {}
		~ButtonArray() override;

		void deleteItem(void *item) override;
	};

	void initialize();
	void addButton(int verb, bool enabled);
	void buildButtons();
	static bool serializePoint(Persist *persist, const char *name, Point *point);
	static bool persistActionMap(Persist *persist, const char *name, Common::StableMap<int, ActionEntry> *map, int32 kind);

	Common::StableMap<int, ActionEntry> _actions;
	NounObject *_object;
	MouseTrap *_trap;
	Point _position;
	Point _buttonPosition;
	Point _buttonSize;
	bool _topics;
	Layer *_owningLayer;
	Button *_inspectButton;
	Button *_unInspectButton;
	ButtonArray _buttons;
};

class VerbEntry {
public:
	VerbEntry();

	const char *getCursor(int verb);
	const char *getUpIcon(int verb);
	const char *getDownIcon(int verb);
	const char *getHoverIcon(int verb);
	const char *getDisabledIcon(int verb);

	Common::String cursorName;
	Common::String upIcon;
	Common::String downIcon;
	Common::String hoverIcon;
	Common::String disabledIcon;
	int verbType;
	bool warnedNoCursor;
	bool warnedNoUpIcon;
	bool warnedNoDownIcon;
	bool warnedNoHoverIcon;
	bool warnedNoDisabledIcon;
};

class VerbTable {
public:
	enum {
		kVerbCount = 346
	};

	VerbTable();
	~VerbTable();

	static VerbTable *instance();

	bool parseLine(char *line);
	const char *getEntryCursor(int verb);
	const char *getEntryUpIcon(int verb);
	const char *getEntryDownIcon(int verb);
	const char *getEntryHoverIcon(int verb);
	const char *getEntryDisabledIcon(int verb);
	int getEntryType(int verb);
	bool entryHasIcon(int verb);

	static bool isValid(int verb);
	static const char *getCursor(int verb);
	static const char *getUpIcon(int verb);
	static const char *getDownIcon(int verb);
	static const char *getHoverIcon(int verb);
	static const char *getDisabledIcon(int verb);
	static int getType(int verb);
	static bool hasIcon(int verb);
	static bool isTopic(int verb);
	static bool isRecurringTopic(int verb);
	static bool isInventoryItem(int verb);
	static bool isCoded(int verb);

private:
	VerbEntry *getEntry(int verb);

	VerbEntry _entries[kVerbCount];
};

} // End of namespace Gk3

#endif // GK3_GAME_VERB_H
