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
#include "gk3/config/config_file.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/arcadia_input_box.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_translate_screen.h"

namespace Gk3 {

ArcadiaInputBox::ArcadiaInputBox() : ParentControl(), GNotifyTarget(), _parent(nullptr), _sidneyFile(nullptr), _trap(nullptr) {
	_fontStr = "sid_text_14";
	addChildFirst(&_background, true);
	addChildFirst(&_prompt, true);
	addChildFirst(&_edit, true);
}

ArcadiaInputBox::ArcadiaInputBox(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _background(dynamicCtor), _prompt(dynamicCtor), _edit(dynamicCtor), _parent(nullptr), _sidneyFile(nullptr), _trap(nullptr) {
}

ArcadiaInputBox::~ArcadiaInputBox() {
	if (_trap) {
		_parent->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
}

ArcadiaInputBox *ArcadiaInputBox::createInstance() {
	return new ArcadiaInputBox(0);
}

void ArcadiaInputBox::serializeFieldsCallback(ArcadiaInputBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ArcadiaInputBox::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mFontStr", &_fontStr);
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "ArcadiaInputBox");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "ArcadiaInputBox");
	persist->comment("member: type=%s, owner type=%s", "ArcadiaEditControl", "ArcadiaInputBox");
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyTranslateScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
}

void ArcadiaInputBox::onNotifyTarget(int code) {
}

void ArcadiaInputBox::setup() {
	if (!_sidneyFile) {
		warning("ArcadiaInputBox::setup(): there is no text file");
		return;
	}

	SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	int32 left = sidneyMgr->getOrigin().x + 268;
	int32 top = sidneyMgr->getOrigin().y + 65;
	Rect boxRect(left, top, left + 250, top + 60);

	setRect(&boxRect);
	_background.setRect(&_rect);
	_background.setVisible(true);
	_sidneyFile->setSection("Translate Screen");
	_prompt.setFontByName(_fontStr.c_str());

	Point position(left + 20, top + 20);

	_prompt.moveTo(&position);
	_prompt.setText(_sidneyFile->getString("Input", "").c_str());
	_prompt.setVisible(true);

	int32 promptLeft = _prompt.getRect().left;
	int32 promptWidth = _prompt.getRect().right - _prompt.getRect().left;
	int32 promptTop = _prompt.getRect().top;

	_edit.setParent(_parent);
	_edit.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_edit.setCaretColor(0x2FABC1);
	_edit.limitToChars(8);

	Rect editRect(0, 0, 62, 14);

	_edit.setRect(&editRect);
	position = Point(promptWidth + promptLeft + 10, promptTop);
	_edit.moveTo(&position);
	_edit.setVisible(true);
}

void ArcadiaInputBox::setParent(SidneyTranslateScreen *parent) {
	_parent = parent;
}

void ArcadiaInputBox::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

void ArcadiaInputBox::setVisible(bool visible) {
	_edit.clear();

	if (visible && !_trap) {
		if (!_parent) {
			warning("ArcadiaInputBox::setVisible(): there is no parent screen");
			return;
		}

		Point zero(0, 0);

		_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), nullptr, 1);
		_parent->addChildAfter(this, _trap, true);
		_trap->setVisible(true);
	}

	Control::setVisible(visible);
}

void ArcadiaInputBox::hide() {
	if (_trap) {
		_parent->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

} // End of namespace Gk3
