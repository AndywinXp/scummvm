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

#ifndef GK3_INTERFACE_LIST_ITEM_H
#define GK3_INTERFACE_LIST_ITEM_H

namespace Gk3 {

class ClassInfo;
class Control;
class ListItemData;
class Persist;

class ListItem {
public:
	ListItem();
	explicit ListItem(int dynamicCtor);
	~ListItem();

	Control *getControl() const { return _control; }
	ListItemData *getExtraData() const { return _extraData; }
	int getId() const { return _id; }
	void setControl(Control *control) { _control = control; }
	void setExtraData(ListItemData *extraData) { _extraData = extraData; }
	void setId(int id) { _id = id; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ListItem *object, Persist *persist, int version);
	static ListItem *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Control *_control;
	ListItemData *_extraData;
	int _id;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LIST_ITEM_H
