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
#include "gk3/game/flag_mgr.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_list_box.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_translate_screen.h"
#include "gk3/sidney/translate_window.h"

namespace Gk3 {

static const char *const kTranslateTextNames[5] = {
	"SUMScript",
	"AbbeTape",
	"BuchTape",
	"ArcadiaText",
	"ArcSUMText"
};

static const char *const kTranslateTextNameSumUpdate = "ArcSUMText";
static const char *const kSingleSpace = " ";

TranslateWindow::TranslateWindow() : SidneyWindow(), _didTranslation(false), _fromLanguage(0), _toLanguage(0), _translateArea(nullptr), _textHeight(0), _sidneyMgr(nullptr), _file(nullptr), _parent(nullptr), _sidneyFile(nullptr) {
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	_fontStr = "sid_text_14";
	addChildFirst(&_selectionPanel, true);
	addChildFirst(&_fromLabel, true);
	addChildFirst(&_toLabel, true);
	addChildFirst(&_languageButtons[0], true);
	addChildFirst(&_languageButtons[1], true);
	addChildFirst(&_languageButtons[2], true);
	addChildFirst(&_languageButtons[3], true);
	addChildFirst(&_arrows, true);
	addChildFirst(&_languageButtons[4], true);
	addChildFirst(&_languageButtons[5], true);
	addChildFirst(&_languageButtons[6], true);
	addChildFirst(&_languageButtons[7], true);
	addChildFirst(&_translateButton, true);
}

TranslateWindow::TranslateWindow(int dynamicCtor) : SidneyWindow(dynamicCtor), _selectionPanel(dynamicCtor), _fromLabel(dynamicCtor), _toLabel(dynamicCtor), _translateButton(dynamicCtor), _languageButtons{SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor)}, _arrows(dynamicCtor), _didTranslation(false), _messageTimer(dynamicCtor), _fromLanguage(0), _toLanguage(0), _translateArea(nullptr), _textHeight(0), _sidneyMgr(nullptr), _file(nullptr), _parent(nullptr), _sidneyFile(nullptr) {
}

TranslateWindow::~TranslateWindow() {
	if (_translateArea)
		delete _translateArea;
}

TranslateWindow *TranslateWindow::createInstance() {
	return new TranslateWindow(0);
}

void TranslateWindow::serializeFieldsCallback(TranslateWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TranslateWindow::serializeFields(Persist *persist, int version) {
	const int defaultZeroInt = 0;
	const bool defaultFalse = false;

	Persist::persistString(persist, "mFontStr", &_fontStr);
	Persist::persistValue(persist, "mFromLanguage", &_fromLanguage, &defaultZeroInt);
	Persist::persistValue(persist, "mToLanguage", &_toLanguage, &defaultZeroInt);
	persist->persistInstanceReference("mpTranslateArea", (void **)&_translateArea, ClassInfo::findByName("SidneyListBox"));
	Persist::persistValue(persist, "mTextHeight", &_textHeight, &defaultZeroInt);

	if (Gk3Engine::isDeveloperMode()) {
		ClassInfo *windowClass = ClassInfo::findByName("TranslateWindow");
		ClassInfo *textControlClass = ClassInfo::findByName("TextControl");
		ClassInfo *stickyButtonClass = ClassInfo::findByName("SidneyStickyButton");

		persist->comment("member: type=%s, owner type=%s", "SidneyControl", "TranslateWindow");
		persist->logMember(this, windowClass, &_fromLabel, textControlClass);
		persist->logMember(this, windowClass, &_toLabel, textControlClass);
		persist->logMember(this, windowClass, &_translateButton, ClassInfo::findByName("SidneyButton"));
		persist->logMember(this, windowClass, &_languageButtons[0], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[1], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[2], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[3], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[4], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[5], stickyButtonClass);
		persist->comment("member: type=%s, owner type=%s", "SidneyStickyButton", "TranslateWindow");
		persist->logMember(this, windowClass, &_languageButtons[7], stickyButtonClass);
		persist->logMember(this, windowClass, &_arrows, ClassInfo::findByName("SpriteControl"));
	}

	Persist::persistBool(persist, "mDidTranslation", &_didTranslation, &defaultFalse);

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "Timer", "TranslateWindow");

	persist->persistInstanceReference("mpSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpFile", (void **)&_file, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyTranslateScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
}

void TranslateWindow::setup(int32 left, int32 top, int32 right, int32 bottom) {
	SidneyWindow::init(left, top, right, bottom, nullptr);

	Rect listRect(left, top + 17, left + 526, top + 256);

	_translateArea = new SidneyListBox(&listRect);
	_translateArea->setSelectionEnabled(false);
	_translateArea->setLeftMargin(19);
	_translateArea->setTopMargin(13);
	_translateArea->setVisible(true);
	addChildFirst(_translateArea, true);

	Rect panelRect(left, top + 255, left + 526, top + 340);

	_selectionPanel.setRect(&panelRect);
	_selectionPanel.setVisible(true);
	_sidneyFile->setSection("Translate Screen");
	_fromLabel.setFontByName("sid_pdn_10_ul");
	_fromLabel.setText(_sidneyFile->getString("From", "").c_str());

	Point position(left + 50, top + 258);

	_fromLabel.moveTo(&position);
	_fromLabel.setVisible(true);
	_toLabel.setFontByName("sid_pdn_10_ul");
	_toLabel.setText(_sidneyFile->getString("To", "").c_str());
	position = Point(left + 170, top + 258);
	_toLabel.moveTo(&position);
	_toLabel.setVisible(true);
	position = Point(left + 105, top + 271);
	_arrows.setSprite(&position, g_engine->getSprite("s_from_to", 0, 0));
	_arrows.setVisible(true);

	GNotifyTarget *target = nullptr;

	if (_parent)
		target = static_cast<GNotifyTarget *>(_parent);

	SidneyButtonSpec spec;
	Common::String label = _sidneyFile->getString("English", "");

	label.toUppercase();
	spec.origin = Point(left + 32, top + 271);
	spec.text = label;
	spec.commandId = 2;
	spec.width = 70;
	_languageButtons[0].init(&spec, target);
	_languageButtons[0].enable();
	_languageButtons[0].invalidate();
	_fromLanguage = 2;

	label = _sidneyFile->getString("Latin", "");
	label.toUppercase();
	spec.origin = Point(left + 32, top + 287);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 3;
	_languageButtons[1].init(&spec, target);

	label = _sidneyFile->getString("French", "");
	label.toUppercase();
	spec.origin = Point(left + 32, top + 303);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 4;
	_languageButtons[2].init(&spec, target);

	label = _sidneyFile->getString("Italian", "");
	label.toUppercase();
	spec.origin = Point(left + 32, top + 319);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 5;
	_languageButtons[3].init(&spec, target);

	label = _sidneyFile->getString("English", "");
	label.toUppercase();
	spec.origin = Point(left + 147, top + 271);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 6;
	_languageButtons[4].init(&spec, target);

	label = _sidneyFile->getString("Latin", "");
	label.toUppercase();
	spec.origin = Point(left + 147, top + 287);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 7;
	_languageButtons[5].init(&spec, target);
	_languageButtons[5].enable();
	_languageButtons[5].invalidate();
	_toLanguage = 7;

	label = _sidneyFile->getString("French", "");
	label.toUppercase();
	spec.origin = Point(left + 147, top + 303);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 8;
	_languageButtons[6].init(&spec, target);

	label = _sidneyFile->getString("Italian", "");
	label.toUppercase();
	spec.origin = Point(left + 147, top + 319);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 9;
	_languageButtons[7].init(&spec, target);

	label = _sidneyFile->getString("TranslateNow", "");
	spec.origin = Point(left + 306, top + 291);
	spec.text = label;
	spec.width = -1;
	spec.commandId = 10;
	_translateButton.init(&spec, target);
	_messageTimer.setParent(this);
}

void TranslateWindow::onKeywordAccepted() {
	addTextLine(kSingleSpace);
	addTextBlock(kTranslateTextNameSumUpdate);
	g_engine->getApp()->getFlagMgr()->setFlagTrue(118);
	showTranslation();
	_sidneyFile->setSection("Translate Screen");
	addTextLine(kSingleSpace);
	addTextLine(_sidneyFile->getString("Updating", "").c_str());

	SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

	sidneyMgr->queueMsg("02OFS2ZPF5", nullptr, 1, true, true);
	g_engine->getApp()->getScoreMgr()->increaseScore(333);
}

void TranslateWindow::openFile(SidneyFile *file) {
	_didTranslation = false;
	_textHeight = 0;
	_file = file;

	Common::String fileName = file->getFileName();

	SidneyWindow::setTitle(fileName.c_str());
	_translateArea->clear(238);
	_sidneyFile->setSection("Translate Screen");

	Common::String line = Common::String::format(_sidneyFile->getString("OpenFile", "").c_str(), fileName.c_str());

	addTextLine(line.c_str());
	addTextLine(kSingleSpace);

	int32 blockIndex = _file->getFileType() - 27;

	if (_file->getFileType() == 30) {
		g_engine->getApp()->getFlagMgr()->setFlagTrue(119);

		if (g_engine->getApp()->getFlagMgr()->isFlagSet(118))
			++blockIndex;
	}

	addTextBlock(kTranslateTextNames[blockIndex]);
	invalidate();

	if (!_visible)
		setVisible(true);
}

void TranslateWindow::translateNow() {
	int fileType = _file->getFileType();
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	_sidneyFile->setSection("Translate Screen");

	if ((fileType == 28 && _fromLanguage != 4) || (fileType == 29 && _fromLanguage != 5) || ((fileType == 27 || fileType == 30) && _fromLanguage != 3)) {
		Point position(-1, -1);

		_sidneyMgr->showMessageBox(_sidneyFile->getString("WrongFrom", ""), 1, true, &position);
		return;
	}

	if (_toLanguage == 6) {
		if (fileType != 30 || flagMgr->isFlagSet(118)) {
			if (_didTranslation) {
				Point position(-1, -1);

				_sidneyMgr->showMessageBox(_sidneyFile->getString("NoFurther", ""), 1, true, &position);
				return;
			}
		} else {
			openFile(_file);
		}

		showTranslation();
	} else {
		SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

		if (g_engine->getApp()->getStageMgr()->getEgo() == 529)
			sidneyMgr->queueMsg("02oc02zq91", nullptr, 1, true, true);
		else
			sidneyMgr->queueMsg("02OC02ZFH1", nullptr, 1, true, true);
	}
}

void TranslateWindow::showTranslation() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	int32 textHeight = _textHeight;

	if (textHeight >= 202)
		_translateArea->setScrollPosition(textHeight);

	addTextLine(kSingleSpace);
	_sidneyFile->setSection("Translate Screen");

	Common::String language;

	if (_file->getFileType() == 28)
		language = _sidneyFile->getString("French", "");
	else if (_file->getFileType() == 29)
		language = _sidneyFile->getString("Italian", "");
	else
		language = _sidneyFile->getString("Latin", "");

	Common::String line = Common::String::format(_sidneyFile->getString("Translating", "").c_str(), language.c_str());

	addTextLine(line.c_str());
	addTextLine(kSingleSpace);

	int32 blockIndex;

	if (_file->getFileType() == 30 && flagMgr->isFlagSet(118))
		blockIndex = _file->getFileType() - 26;
	else
		blockIndex = _file->getFileType() - 27;

	Common::String block = Common::String(kTranslateTextNames[blockIndex]) + "T";

	addTextBlock(block.c_str());

	if (_file->getFileType() == 30 && !flagMgr->isFlagSet(118))
		_parent->showTranslatePrompt();

	if ((_file->getFileType() == 28 && !flagMgr->isFlagSet(148)) || (_file->getFileType() == 29 && !flagMgr->isFlagSet(149))) {
		if (!_parent) {
			warning("TranslateWindow::showTranslation(): there is no parent screen");
			return;
		}

		_messageTimer.setPeriod(2000);
		_messageTimer.getNotify()->setTarget(static_cast<GNotifyTarget *>(_parent)->getHandle());
		_messageTimer.getNotify()->setCode(13);
		_messageTimer.start();
	}

	if ((_file->getFileType() == 28 && !flagMgr->isFlagSet(148)) || (_file->getFileType() == 29 && !flagMgr->isFlagSet(149))) {
		_messageTimer.setPeriod(2000);
		_messageTimer.getNotify()->setTarget(static_cast<GNotifyTarget *>(_parent)->getHandle());
		_messageTimer.getNotify()->setCode(13);
		_messageTimer.start();
	}

	int scoreIndex = _file->getFileType() - 27;

	if (scoreIndex == 0)
		g_engine->getApp()->getScoreMgr()->increaseScore(332);
	else if (scoreIndex == 1)
		g_engine->getApp()->getScoreMgr()->increaseScore(150);
	else if (scoreIndex == 2)
		g_engine->getApp()->getScoreMgr()->increaseScore(194);

	_didTranslation = true;
}

void TranslateWindow::addTextLine(const char *text) {
	TextBox *box = new TextBox();

	box->_center = false;

	Rect rect(0, 0, 488, g_engine->getScreenSize()->y);

	box->setup(text, &rect, g_engine->getFontMgr()->getFont(_fontStr.c_str()));

	Point size(488, box->_yOffset);

	box->setSize(&size);
	_textHeight += box->_yOffset;
	_translateArea->addControlItem(box, nullptr);
}

void TranslateWindow::addTextBlock(const char *keyPrefix) {
	_sidneyFile->setSection("Translate Screen");

	int32 index = 1;
	Common::String line = _sidneyFile->getString(Common::String::format("%s%d", keyPrefix, index).c_str(), "");

	while (!line.empty()) {
		if (line == "<space>")
			line = kSingleSpace;

		addTextLine(line.c_str());
		++index;
		line = _sidneyFile->getString(Common::String::format("%s%d", keyPrefix, index).c_str(), "");
	}
}

void TranslateWindow::selectLanguage(int languageId) {
	switch (languageId) {
	case 2:
		_languageButtons[1].clearActive();
		_languageButtons[2].clearActive();
		_languageButtons[3].clearActive();

		break;
	case 3:
		_languageButtons[0].clearActive();
		_languageButtons[2].clearActive();
		_languageButtons[3].clearActive();

		break;
	case 4:
		_languageButtons[1].clearActive();
		_languageButtons[0].clearActive();
		_languageButtons[3].clearActive();

		break;
	case 5:
		_languageButtons[1].clearActive();
		_languageButtons[2].clearActive();
		_languageButtons[0].clearActive();

		break;
	case 6:
		_languageButtons[5].clearActive();
		_languageButtons[6].clearActive();
		_languageButtons[7].clearActive();

		break;
	case 7:
		_languageButtons[4].clearActive();
		_languageButtons[6].clearActive();
		_languageButtons[7].clearActive();

		break;
	case 8:
		_languageButtons[5].clearActive();
		_languageButtons[4].clearActive();
		_languageButtons[7].clearActive();

		break;
	case 9:
		_languageButtons[5].clearActive();
		_languageButtons[6].clearActive();
		_languageButtons[4].clearActive();

		break;
	default:
		break;
	}

	if (languageId >= 6)
		_toLanguage = languageId;
	else
		_fromLanguage = languageId;
}

void TranslateWindow::setParent(SidneyTranslateScreen *parent) {
	_parent = parent;
}

void TranslateWindow::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

} // End of namespace Gk3
