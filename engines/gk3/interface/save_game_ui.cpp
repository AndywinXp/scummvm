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

#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/generics.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/game_help.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/load_save.h"
#include "gk3/interface/modal_message_layer.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/game_saver.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

SaveGameEditControl::SaveGameEditControl() : SingleLineEditBox(), _parent(nullptr) {
	ClassInfo::registerObject("SaveGameEditControl", this);
}

SaveGameEditControl::SaveGameEditControl(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _parent(nullptr) {
	ClassInfo::registerObject("SaveGameEditControl", this);
}

SaveGameEditControl::~SaveGameEditControl() {
	ClassInfo::unregisterObject("SaveGameEditControl", this);
}

ClassInfo *SaveGameEditControl::initClassInfo() {
	static const char *const parents[] = {"SingleLineEditBox"};

	return new ClassInfo("SaveGameEditControl", 1, 124, 500, reinterpret_cast<CreateInstanceFunction>(&SaveGameEditControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&SaveGameEditControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *SaveGameEditControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SaveGameEditControl", kInstanceKindHeap);
}

void SaveGameEditControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SaveGameEditControl *SaveGameEditControl::createInstance() {
	return new SaveGameEditControl(0);
}

void SaveGameEditControl::serializeFieldsCallback(SaveGameEditControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SaveGameEditControl::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SaveGameLayer"));
}

int SaveGameEditControl::onChar(int key, int modifiers) {
	if (key != 27)
		return SingleLineEditBox::onChar(key, modifiers);

	if (!_parent) {
		warning("SaveGameEditControl::onChar(): there is no parent layer");
		return 1;
	}

	_parent->cancelEdit();
	return 1;
}

void SaveGameEditControl::onReturnKey() {
	if (!_parent) {
		warning("SaveGameEditControl::onReturnKey(): there is no parent layer");
		return;
	}

	_parent->commitSave(_text.c_str());
}

void SaveGameEditControl::setParent(SaveGameLayer *parent) {
	_parent = parent;
}

SaveGameLayer::SaveGameLayer() : LoadSaveLayer(1), _editControl(), _savePending(false) {
	ClassInfo::registerObject("SaveGameLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("SaveLayer");

	_editControl.setParent(this);
	_editControl.setFont(g_engine->getFontMgr()->getFont(g_engine->getStringDefaultSection("SaveLoadFont", true).c_str()));
	_editControl.setCaretColor(0x2FABC1);
}

SaveGameLayer::SaveGameLayer(int dynamicCtor) : LoadSaveLayer(dynamicCtor, true), _editControl(dynamicCtor), _savePending(false) {
	ClassInfo::registerObject("SaveGameLayer", this);
}

SaveGameLayer::~SaveGameLayer() {
	ClassInfo::unregisterObject("SaveGameLayer", this);
}

ClassInfo *SaveGameLayer::initClassInfo() {
	static const char *const parents[] = {"LoadSaveLayer"};

	return new ClassInfo("SaveGameLayer", 3, 1012, 500, reinterpret_cast<CreateInstanceFunction>(&SaveGameLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&SaveGameLayer::serializeFieldsCallback), nullptr, 1, parents);
}

void *SaveGameLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SaveGameLayer", kInstanceKindHeap);
}

void SaveGameLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SaveGameLayer *SaveGameLayer::createInstance() {
	return new SaveGameLayer(0);
}

void SaveGameLayer::serializeFieldsCallback(SaveGameLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SaveGameLayer::serializeFields(Persist *persist, int version) {
	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "SaveGameEditControl", "SaveGameLayer");

	if (!persist->isSaving())
		_savePending = false;
}

void SaveGameLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	if (_editControl.isVisible())
		cancelEdit();

	LoadSaveLayer::onLayerDeactivated(layer, other);
}

int SaveGameLayer::onLeftClick(const Point *point, int buttons) {
	if (_editControl.isVisible())
		return 0;

	return LoadSaveLayer::onLeftClick(point, buttons);
}

void SaveGameLayer::loadSelected() {
	if (_selectedNum < 0 || _selectedNum >= (int32)_entries.size()) {
		warning("SaveGameLayer::loadSelected(): there is no selected entry");
		return;
	}

	if (_entries[_selectedNum].descriptionText->isVisible()) {
		LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
		Common::String description;

		if (_selectedNum != _entryCount - 1 || _entries.size() == 9999) {
			description = _entries[_selectedNum].description;

			ModalMessageLayer *modal = static_cast<ModalMessageLayer *>(*layerMgr->getLayerSlot(11, true));

			modal->setMessage(g_engine->getStringDefaultSection("OverwriteSave", true));
			modal->setType(4);
			modal->setTarget(this);
			modal->buildLayout();
			layerMgr->push(11, 0);
		}

		_editControl.setRect(&_backgrounds[0]->getRect());
		_editControl.moveBy(_lineExtra, _lineExtra);
		_editControl.limitToWidth();
		_editControl.setCaretPos(0);
		_editControl.setText(description.c_str());
		_editControl.setCaretPos(_editControl.getText().size());

		if (!layerMgr->isTop(11))
			beginEdit();
	} else {
		commitSave(_editControl.getText().c_str());
	}
}

void SaveGameLayer::beginEdit() {
	_entries[_selectedNum].descriptionText->hide();
	_entries[_selectedNum].timeblockText->hide();
	_entries[_selectedNum].scoreText->hide();
	_editControl.setVisible(true);
	_keyboardMovement = false;

	if (_scrollBar->isVisible())
		_scrollBar->hide();

	addChildFirst(&_editControl, true);
}

void SaveGameLayer::commitSave(const char *description) {
	if (_selectedNum != _entryCount - 1 || _entries.size() == 9999) {
		g_system->getSavefileManager()->removeSavefile(GameSaver::makeSaveFilePath(_entries[_selectedNum].fileName));
	} else {
		int32 counter = 0;
		int32 tries = 0;

		while (true) {
			counter++;
			_entries[_selectedNum].fileName = Common::String::format("save%04d", counter) + ".gk3";
			if (!g_system->getSavefileManager()->exists(GameSaver::makeSaveFilePath(_entries[_selectedNum].fileName)))
				break;

			tries++;
			if (tries >= 9999)
				break;
		}
	}

	removeChild(&_editControl);
	_editControl.hide();
	_keyboardMovement = true;

	if (!_scrollBar->isVisible())
		_scrollBar->setVisible(true);

	_savedFileName = _entries[_selectedNum].fileName;
	_savedDescription = description;
	_savePending = true;
	g_engine->getApp()->getLayerMgr()->popIfTopMode1(14);

	Notify notify(static_cast<GNotifyTarget *>(this), 3);

	g_engine->postNotify(&notify);
}

void SaveGameLayer::onNotifyTarget(int code) {
	LoadSaveLayer::onNotifyTarget(code);

	if (code == 3) {
		if (_savePending) {
			g_engine->doFrame(0, 0, 1);
			g_engine->doFrame(0, 0, 1);
			g_engine->getApp()->getGenerics()->saveGame(_savedFileName.c_str(), _savedDescription.c_str());
		}
	} else if (code == 0x4D535953) {
		beginEdit();
	}
}

void SaveGameLayer::cancelEdit() {
	_entries[_selectedNum].descriptionText->setVisible(true);
	_entries[_selectedNum].timeblockText->setVisible(true);
	_entries[_selectedNum].scoreText->setVisible(true);
	removeChild(&_editControl);
	_editControl.hide();
	_keyboardMovement = true;

	if (!_scrollBar->isVisible())
		_scrollBar->setVisible(true);
}

} // End of namespace Gk3
