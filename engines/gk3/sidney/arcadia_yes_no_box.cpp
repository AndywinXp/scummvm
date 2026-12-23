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
#include "gk3/sidney/arcadia_yes_no_box.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_translate_screen.h"

namespace Gk3 {

ArcadiaYesNoBox::ArcadiaYesNoBox() : ParentControl(), GNotifyTarget(), _file(nullptr), _parent(nullptr), _sidneyFile(nullptr), _trap(nullptr) {
	_fontStr = "sid_text_14";
	addChildFirst(&_background, true);
	addChildFirst(&_subjectText, true);
	addChildFirst(&_questionText, true);
	addChildFirst(&_yesButton, true);
	addChildFirst(&_noButton, true);
}

ArcadiaYesNoBox::ArcadiaYesNoBox(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _background(dynamicCtor), _subjectText(dynamicCtor), _questionText(dynamicCtor), _yesButton(dynamicCtor), _noButton(dynamicCtor), _file(nullptr), _parent(nullptr), _sidneyFile(nullptr), _trap(nullptr) {
}

ArcadiaYesNoBox::~ArcadiaYesNoBox() {
	if (_trap) {
		_parent->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
}

ArcadiaYesNoBox *ArcadiaYesNoBox::createInstance() {
	return new ArcadiaYesNoBox(0);
}

void ArcadiaYesNoBox::serializeFieldsCallback(ArcadiaYesNoBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ArcadiaYesNoBox::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mFontStr", &_fontStr);
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "ArcadiaYesNoBox");
	persist->comment("member: type=%s, owner type=%s", "TextBox", "ArcadiaYesNoBox");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "ArcadiaYesNoBox");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "ArcadiaYesNoBox");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "ArcadiaYesNoBox");
	persist->persistInstanceReference("mpFile", (void **)&_file, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyTranslateScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
}

void ArcadiaYesNoBox::onNotifyTarget(int code) {
}

void ArcadiaYesNoBox::setup() {
	if (!_sidneyFile) {
		warning("ArcadiaYesNoBox::setup(): there is no text file");
		return;
	}

	SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	int32 left = sidneyMgr->getOrigin().x + 268;
	int32 top = sidneyMgr->getOrigin().y + 45;
	Rect boxRect(left, top, left + 280, top + 120);

	setRect(&boxRect);
	_background.setRect(&_rect);
	_background.setVisible(true);
	_subjectText._center = false;

	Rect textRect(left + 20, top + 20, _rect.right - 20, SidneyMgr::kAreaHeight);

	_subjectText.setup("", &textRect, g_engine->getFontMgr()->getFont(_fontStr.c_str()));

	Point size(_subjectText.getRect().right - _subjectText.getRect().left, _subjectText._yOffset);

	_subjectText.setSize(&size);
	_subjectText.setVisible(true);
	_questionText.setFontByName(_fontStr.c_str());

	Point position(left + 20, top + 50);

	_questionText.moveTo(&position);
	_questionText.setVisible(true);
	_sidneyFile->setSection("Translate Screen");

	Common::String buttonText = _sidneyFile->getString("Yes", "");
	int32 buttonTop = top + 90;
	SidneyButtonSpec spec;

	spec.origin = Point(left + 60, buttonTop);
	spec.text = buttonText;
	spec.width = 50;
	spec.commandId = 11;
	_yesButton.init(&spec, static_cast<GNotifyTarget *>(_parent));
	buttonText = _sidneyFile->getString("No", "");
	spec.origin = Point(left + 140, buttonTop);
	spec.text = buttonText;
	spec.width = 50;
	spec.commandId = 12;
	_noButton.init(&spec, static_cast<GNotifyTarget *>(_parent));
}

void ArcadiaYesNoBox::setSubject(const Common::String &text) {
	_subjectText.setText(text.c_str());

	Point size(_subjectText.getRect().right - _subjectText.getRect().left, _subjectText._yOffset);

	_subjectText.setSize(&size);

	Point position(_questionText.getRect().left, _subjectText.getRect().bottom + 8);

	_questionText.moveTo(&position);
}

void ArcadiaYesNoBox::setQuestion(const Common::String &text) {
	_questionText.setText(text.c_str());
}

void ArcadiaYesNoBox::setParent(SidneyTranslateScreen *parent) {
	_parent = parent;
}

void ArcadiaYesNoBox::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

void ArcadiaYesNoBox::setVisible(bool visible) {
	if (visible && !_trap) {
		if (!_parent) {
			warning("ArcadiaYesNoBox::setVisible(): there is no parent screen");
			return;
		}

		Point zero(0, 0);

		_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), nullptr, 1);
		_parent->addChildAfter(this, _trap, true);
		_trap->setVisible(true);
	}

	Control::setVisible(visible);
}

void ArcadiaYesNoBox::hide() {
	if (_trap) {
		_parent->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

} // End of namespace Gk3
