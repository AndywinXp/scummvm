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

#ifndef GK3_SIDNEY_SIDNEY_LIST_BOX_H
#define GK3_SIDNEY_SIDNEY_LIST_BOX_H

#include "gk3/game/std_deque.h"
#include "gk3/interface/appearance_util.h"
#include "gk3/interface/list_box.h"
#include "gk3/sidney/sidney_button.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class MouseTrap;
class Persist;
class SidneyFile;
class SidneyListBoxData;
class SidneyMgr;

class SidneyListBox : public ListBox {
public:
	explicit SidneyListBox(const Rect *rect);
	explicit SidneyListBox(int dynamicCtor);
	~SidneyListBox() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	void setVisible(bool visible) override;
	void hide() override;

	void init(GNotifyTarget *target, bool hasTitleBar, const char *title, int titleNotifyId, ParentControl *owner);
	void addFileItems(SidneyFile *folder, int depth);
	void addCloseButton(int commandId);

	void setListBoxId(int32 id) { _listBoxId = id; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyListBox *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneyListBox *createInstance();
	static ClassInfo *initClassInfo();

private:
	bool _canClose;
	SidneyButton _closeButton;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	StdDeque<SidneyListBoxData *> _sidneyFileData;
	MouseTrap *_trap;
	ParentControl *_owner;
	AppearanceUtil _appearance;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_LIST_BOX_H
