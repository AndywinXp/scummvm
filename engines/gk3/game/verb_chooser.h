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

#ifndef GK3_GAME_VERB_CHOOSER_H
#define GK3_GAME_VERB_CHOOSER_H

#include "common/scummsys.h"
#include "common/stablemap.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/point.h"
#include "gk3/base/ptr_array.h"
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

} // End of namespace Gk3

#endif // GK3_GAME_VERB_CHOOSER_H
