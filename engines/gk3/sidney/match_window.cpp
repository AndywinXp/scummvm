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
#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/config/config_file.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/match_window.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_suspects_screen.h"

namespace Gk3 {

const char *const MatchWindow::kPrintSpriteNames[30] = {
	nullptr, "s_abe_fprint", "s_vit_fprint", "s_mad_fprint", "s_est_fprint", "s_lho_fprint", "s_mon_fprint", "s_wil_fprint", "s_mos_fprint", "s_lar_fprint",
	"s_vit_fprint", "s_wil_fprint", "buch_bld_print", "buth_bld_print", "mos_bld_print", nullptr, nullptr, nullptr, nullptr, "est_lsr_print",
	nullptr, nullptr, "buch_red_bld_print", "buth_red_bld_print", "mos_red_bld_print", nullptr, nullptr, nullptr, nullptr, "est_red_lsr_print"
};

static const Point kOriginPoint(0, 0);

MatchWindow::MatchWindow() : SidneyWindow(), _matchMovie(&kOriginPoint), _parent(nullptr), _sidneyFile(nullptr) {
	addChildFirst(&_statusText, true);
	addChildFirst(&_textBox, true);
	addChildFirst(&_titleText, true);
	addChildFirst(&_printFrame, true);
	addChildFirst(&_printSprite, true);
	addChildFirst(&_compareSprite, true);
	addChildFirst(&_matchMovie, true);
	addChildFirst(&_linkButton, true);
	addChildFirst(&_closeButton, true);
}

MatchWindow::MatchWindow(int dynamicCtor) : SidneyWindow(dynamicCtor), _statusText(dynamicCtor), _textBox(dynamicCtor), _titleText(dynamicCtor), _printFrame(dynamicCtor), _printSprite(dynamicCtor), _compareSprite(dynamicCtor), _matchMovie(dynamicCtor), _linkButton(dynamicCtor), _closeButton(dynamicCtor), _parent(nullptr), _sidneyFile(nullptr) {
}

MatchWindow::~MatchWindow() {
}

MatchWindow *MatchWindow::createInstance() {
	return new MatchWindow(0);
}

void MatchWindow::serializeFieldsCallback(MatchWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MatchWindow::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "MatchWindow");
	persist->comment("member: type=%s, owner type=%s", "TextBox", "MatchWindow");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "MatchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "MatchWindow");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "MatchWindow");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "MatchWindow");
	persist->comment("member: type=%s, owner type=%s", "MovieControl", "MatchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "MatchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "MatchWindow");
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneySuspectsScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
}

void MatchWindow::setup(int32 left, int32 top, int32 right, int32 bottom) {
	init(left, top, right, bottom, nullptr);
	setTitle(_sidneyFile->getString("MatchTitle", "").c_str());

	int32 statusTextX = _sidneyFile->getInt("kMatchStatusTextX", 0);
	int32 statusTextWidth = _sidneyFile->getInt("kMatchStatusTextWidth", 0);
	int32 printBoxX = _sidneyFile->getInt("kMatchPrintBoxX", 0);
	int32 printBoxY = _sidneyFile->getInt("kMatchPrintBoxY", 0);

	_statusText.setFontByName("sid_text_14_grn");
	_statusText.setCentering(1, 1, 1, 2);

	Rect statusRect(left + statusTextX, printBoxY + top + 18, statusTextX + left + statusTextWidth, printBoxY + top + 36);

	_statusText.setRect(&statusRect);
	_statusText.setVisible(true);

	int32 textBoxX = _sidneyFile->getInt("kTextBoxX", 0);
	int32 textBoxY = _sidneyFile->getInt("kTextBoxY", 0);
	int32 textBoxHeight = _sidneyFile->getInt("kTextBoxHeight", 0);
	Rect textBoxRect(left + textBoxX, textBoxY + top, right - textBoxX, textBoxHeight + textBoxY + top);

	_textBox.setup("", &textBoxRect, g_engine->getFontMgr()->getFont("sid_text_14"));
	_titleText.setFontByName("sid_text_14");

	Rect frameRect(printBoxX + left, printBoxY + top + 18, printBoxX + left + 49, printBoxY + top + 77);

	_printFrame.setRect(&frameRect);
	_printFrame.setVisible(true);

	Point position(printBoxX + left + 4, top + printBoxY + 22);

	_printSprite.setSprite(&position, g_engine->getSprite("est_lsr_print", 0, 0));
	_printSprite.setVisible(true);

	int compareHandle = g_engine->getSprite("est_lsr_compare", 0, 0);

	g_engine->setSpriteTransparent(compareHandle, 1);
	_compareSprite.setSprite(&position, compareHandle);

	int32 windowWidth = _sidneyFile->getInt("kMatchWindowWidth", 0);
	int32 buttonWidth = _sidneyFile->getInt("kMatchButtonWidth", 0);
	int32 buttonSpace = _sidneyFile->getInt("kMatchButtonSpace", 0);
	int32 closeButtonY = _sidneyFile->getInt("kMatchCloseButtonY", 0);
	int32 linkX = left + (windowWidth - 2 * buttonWidth - buttonSpace) / 2;
	int32 buttonTop = closeButtonY + top;
	SidneyButtonSpec spec;

	spec.origin = Point(linkX, buttonTop);
	spec.text = _sidneyFile->getString("MatchLink", "");
	spec.center = true;
	spec.width = buttonWidth;
	spec.commandId = 15;
	_linkButton.init(&spec, static_cast<GNotifyTarget *>(_parent));
	spec.origin = Point(buttonSpace + buttonWidth + linkX, buttonTop);
	spec.text = _sidneyFile->getString("MatchClose", "");
	spec.center = true;
	spec.width = buttonWidth;
	spec.commandId = 16;
	_closeButton.init(&spec, static_cast<GNotifyTarget *>(_parent));
}

void MatchWindow::setStatusText(const char *text) {
	_statusText.setText(text);
	invalidate();
}

void MatchWindow::setPrintSprite(int fileType, bool matched) {
	const char *spriteName = nullptr;
	int index = fileType;

	if (matched) {
		if (_compareSprite.isVisible())
			_compareSprite.hide();

		index = fileType + 10;
	}

	if (index >= 0 && index < 30)
		spriteName = kPrintSpriteNames[index];

	if (!spriteName) {
		warning("MatchWindow::setPrintSprite(): there is no print sprite for file type %d", fileType);
		return;
	}

	int sprite = g_engine->getSprite(spriteName, 0, 0);
	Point position(_printSprite.getRect().left, _printSprite.getRect().top);

	_printSprite.setSprite(&position, sprite);
}

void MatchWindow::setComparisonSprite(int fileType) {
	int sprite;

	switch (fileType) {
	case 12:
		sprite = g_engine->getSprite("buch_bld_compare", 0, 0);
		break;
	case 13:
		sprite = g_engine->getSprite("buth_bld_compare", 0, 0);
		break;
	case 14:
		sprite = g_engine->getSprite("mos_bld_compare", 0, 0);
		break;
	default:
		sprite = g_engine->getSprite("est_lsr_compare", 0, 0);
		break;
	}

	Point position(_compareSprite.getRect().left, _compareSprite.getRect().top);

	_compareSprite.setSprite(&position, sprite);

	if (!_compareSprite.isVisible())
		_compareSprite.setVisible(true);
}

void MatchWindow::setCandidateName(int profile) {
	if (profile < 0) {
		_titleText.setText("");
	} else {
		Common::String key = Common::String::format("Name%d", profile + 1);

		_titleText.setText(_sidneyFile->getString(key.c_str(), "").c_str());
	}

	int32 statusWidth = _statusText.getRect().right - _statusText.getRect().left;
	int32 titleWidth = _titleText.getRect().right - _titleText.getRect().left;
	Point position(_statusText.getRect().left + (statusWidth - titleWidth) / 2, _statusText.getRect().bottom + 8);

	_titleText.moveTo(&position);

	if (!_titleText.isVisible())
		_titleText.setVisible(true);
}

void MatchWindow::playScan(int fileType) {
	const char *movieName;

	switch (fileType) {
	case 12:
		movieName = "BuchBldScan.avi";
		break;
	case 13:
		movieName = "ButhBldScan.avi";
		break;
	case 14:
		movieName = "MosBldScan.avi";
		break;
	default:
		movieName = "EstLSRScan.avi";
		break;
	}

	_matchMovie.setMovie(movieName, true);

	Point position(_printSprite.getRect().left, _printSprite.getRect().top);

	_matchMovie.moveTo(&position);

	if (!_matchMovie.isVisible())
		_matchMovie.setVisible(true);

	if (!_parent) {
		warning("MatchWindow::playScan(): there is no parent screen");
		return;
	}

	Notify notify(static_cast<GNotifyTarget *>(_parent), 18);

	_matchMovie.play(false, notify);
}

void MatchWindow::hide() {
	if (_textBox.isVisible())
		_textBox.hide();

	_titleText.stopBlinkAndHide();

	if (_compareSprite.isVisible())
		_compareSprite.hide();

	setVisible(false);
}

void MatchWindow::activateButton(int button) {
	if (button == 1)
		_linkButton.setActive(true);
	else if (button == 2)
		_closeButton.setActive(true);
}

void MatchWindow::deactivateButton(int button) {
	if (button == 1)
		_linkButton.setActive(false);
	else if (button == 2)
		_closeButton.setActive(false);
}

void MatchWindow::setParent(SidneySuspectsScreen *parent) {
	_parent = parent;
}

void MatchWindow::setConfigFile(ConfigFile *text) {
	_sidneyFile = text;
}

} // End of namespace Gk3
