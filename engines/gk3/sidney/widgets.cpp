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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/config/config.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sidney/email.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/widgets.h"

namespace Gk3 {

SidneyControl::SidneyControl() : Control(), _appearance() {
	ClassInfo::registerObject("SidneyControl", this);
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);
}

SidneyControl::SidneyControl(int dynamicCtor) : Control(dynamicCtor), _appearance(dynamicCtor) {
	ClassInfo::registerObject("SidneyControl", this);
}

SidneyControl::~SidneyControl() {
	ClassInfo::unregisterObject("SidneyControl", this);
}

ClassInfo *SidneyControl::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("SidneyControl", 1, 92, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyControl", kInstanceKindHeap);
}

void SidneyControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyControl *SidneyControl::createInstance() {
	return new SidneyControl(0);
}

void SidneyControl::serializeFieldsCallback(SidneyControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyControl::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneyControl");
}

void SidneyControl::draw(int surface, const RectList *clip) {
	if (_visible)
		_appearance.draw(surface, clip);
}

void SidneyControl::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

SidneyListBoxData::SidneyListBoxData() : ListItemData(), _file(nullptr) {
	ClassInfo::registerObject("SidneyListBoxData", this);
}

SidneyListBoxData::SidneyListBoxData(int dynamicCtor) : ListItemData(dynamicCtor), _file(nullptr) {
	ClassInfo::registerObject("SidneyListBoxData", this);
}

SidneyListBoxData::~SidneyListBoxData() {
	ClassInfo::unregisterObject("SidneyListBoxData", this);
}

ClassInfo *SidneyListBoxData::initClassInfo() {
	static const char *const parents[] = {"ListItemData"};

	return new ClassInfo("SidneyListBoxData", 1, 8, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyListBoxData::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyListBoxData::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyListBoxData::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyListBoxData", kInstanceKindHeap);
}

void SidneyListBoxData::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyListBoxData *SidneyListBoxData::createInstance() {
	return new SidneyListBoxData(0);
}

void SidneyListBoxData::serializeFieldsCallback(SidneyListBoxData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyListBoxData::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpFile", (void **)&_file, ClassInfo::findByName("SidneyFile"));
}

SidneyListBox::SidneyListBox(const Rect *rect) : ListBox(rect), _canClose(false), _sidneyText(nullptr), _trap(nullptr), _owner(nullptr) {
	ClassInfo::registerObject("SidneyListBox", this);
	setLeftMargin(10);
	setBorder(1);
	_scrollBar->setArrowScrollByValue(18);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

	Common::String name = _sidneyMgr->getLocalizeFile();
	Common::String fileName = name + ".txt";

	_sidneyText = new ConfigFile(fileName.c_str(), name.c_str());

	if (_sidneyText->load(true)) {
		_sidneyText->setSection("Main Screen");
		_appearance.setControl(this);
		_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
		_appearance.setBackground(0, 1.0f);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("SidneyListBox::SidneyListBox(): Unable to find/load/read Sidney text file '%s'.", name.c_str());
	}
}

SidneyListBox::SidneyListBox(int dynamicCtor) : ListBox(dynamicCtor), _canClose(false), _closeButton(dynamicCtor), _sidneyMgr(nullptr), _sidneyText(nullptr), _trap(nullptr), _owner(nullptr), _appearance(dynamicCtor) {
	ClassInfo::registerObject("SidneyListBox", this);
}

SidneyListBox::~SidneyListBox() {
	ClassInfo::unregisterObject("SidneyListBox", this);

	for (uint32 index = 0; index < _sidneyFileData.size(); index++)
		delete _sidneyFileData[index];

	_sidneyFileData.clear();

	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	delete _sidneyText;
}

ClassInfo *SidneyListBox::initClassInfo() {
	static const char *const parents[] = {"ListBox"};

	return new ClassInfo("SidneyListBox", 2, 804, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyListBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyListBox::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyListBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyListBox", kInstanceKindHeap);
}

void SidneyListBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyListBox *SidneyListBox::createInstance() {
	return new SidneyListBox(0);
}

void SidneyListBox::serializeFieldsCallback(SidneyListBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyListBox::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mCanClose", &_canClose, &defaultFalse);
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "SidneyListBox");
	persist->persistInstanceReference("mpSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));
	persist->persistPointerDeque("mSidneyFileData", &_sidneyFileData, false, "SidneyListBoxData");
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneyListBox");
	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	persist->persistInstanceReference("mpOwner", (void **)&_owner, ClassInfo::findByName("ParentControl"));
}

void SidneyListBox::init(GNotifyTarget *target, bool hasTitleBar, const char *title, int titleNotifyId, ParentControl *owner) {
	_owner = owner;
	_target = target;
	_hasTitleBar = hasTitleBar;

	if (hasTitleBar && *title)
		_titleName = title;

	if (_hasTitleBar) {
		Rect rect(_rect.left, _rect.top, _rect.left + (_rect.right - _rect.left), _rect.top + 20);
		Point size(_rect.right - _rect.left, _rect.bottom - _rect.top + 20);

		setSize(&size);
		_titleBar = new SidneyTitleBar();

		Font *font = g_engine->getFontMgr()->getFont(_titleFont.c_str());

		_titleBar->init(_titleName.c_str(), &rect, font, this, titleNotifyId, _target);
		addChildLast(_titleBar, true);

		Point scrollPosition(_scrollBar->getRect().left, _scrollBar->getRect().top + 20);

		_scrollBar->moveTo(&scrollPosition);
	}
}

void SidneyListBox::addFileItems(SidneyFile *folder, int depth) {
	Common::String text;

	_sidneyText->setSection("Main Screen");

	for (uint32 index = 0; index < folder->getChildCount(); index++) {
		SidneyFile *child = folder->getChild(index);

		if (child->getFileType() != 0)
			text = "";
		else
			text = "-";

		for (int level = 0; level < depth; level++)
			text += " ";

		text += child->getFileName();

		if (child->getFileType() != 0) {
			if (child->getFileType() < 38 || child->getFileType() >= 44) {
				SidneyListBoxData *data = new SidneyListBoxData();

				data->setFile(child);
				_sidneyFileData.push_back(data);
				addTextItem(text.c_str(), data, 0);
			} else {
				SidneyEMailFile *mail = static_cast<SidneyEMailFile *>(child);

				if (mail->isAvailable()) {
					SidneyListBoxData *data = new SidneyListBoxData();

					data->setFile(child);
					_sidneyFileData.push_back(data);
					addTextItem(text.c_str(), data, mail->isRead() ? 0 : 1);
				}
			}
		} else {
			Common::String shapeDirName = _sidneyText->getString("ShapeDir", "");

			if (scumm_stricmp(child->getFileName().c_str(), shapeDirName.c_str()) != 0) {
				SidneyListBoxData *data = new SidneyListBoxData();

				data->setFile(child);
				_sidneyFileData.push_back(data);
				addTextItem(text.c_str(), data, 2);
				addFileItems(child, depth + 1);
			}
		}
	}
}

void SidneyListBox::addCloseButton(int commandId) {
	if (_canClose)
		return;

	_canClose = true;
	_sidneyText->setSection("Main Screen");

	SidneyButtonSpec spec;

	spec.text = _sidneyText->getString("CloseButton", "");
	spec.commandId = commandId;
	spec.width = 50;
	spec.center = true;
	_closeButton.init(&spec, _target);

	int32 buttonWidth = _closeButton.getRect().right - _closeButton.getRect().left;
	int32 buttonHeight = _closeButton.getRect().bottom - _closeButton.getRect().top;
	Point position(_rect.right - (_scrollBar->getRect().right - _scrollBar->getRect().left) - buttonWidth, _rect.bottom - buttonHeight - 1);

	_closeButton.moveTo(&position);
	addChildFirst(&_closeButton, true);
}

void SidneyListBox::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void SidneyListBox::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance.draw(surface, clip);
		ListBox::draw(surface, clip);
	}
}

void SidneyListBox::setVisible(bool visible) {
	if (visible && !_trap && _owner) {
		Point origin(0, 0);

		_trap = new MouseTrap(static_cast<GNotifyTarget *>(this), &origin, g_engine->getScreenSize(), nullptr, 1);
		_owner->addChildAfter(this, _trap, true);
		_trap->setVisible(true);
	}

	Control::setVisible(visible);
}

void SidneyListBox::hide() {
	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

} // End of namespace Gk3
