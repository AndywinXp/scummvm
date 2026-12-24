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
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/search_windows.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/window.h"

namespace Gk3 {

const char *const MatchWindow::kPrintSpriteNames[30] = {
	nullptr, "s_abe_fprint", "s_vit_fprint", "s_mad_fprint", "s_est_fprint", "s_lho_fprint", "s_mon_fprint", "s_wil_fprint", "s_mos_fprint", "s_lar_fprint",
	"s_vit_fprint", "s_wil_fprint", "buch_bld_print", "buth_bld_print", "mos_bld_print", nullptr, nullptr, nullptr, nullptr, "est_lsr_print",
	nullptr, nullptr, "buch_red_bld_print", "buth_red_bld_print", "mos_red_bld_print", nullptr, nullptr, nullptr, nullptr, "est_red_lsr_print"
};

static const Point kOriginPoint(0, 0);

MatchWindow::MatchWindow() : SidneyWindow(), _matchMovie(&kOriginPoint), _parent(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("MatchWindow", this);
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
	ClassInfo::registerObject("MatchWindow", this);
}

MatchWindow::~MatchWindow() {
	ClassInfo::unregisterObject("MatchWindow", this);
}

ClassInfo *MatchWindow::initClassInfo() {
	static const char *const parents[] = {"SidneyWindow"};

	return new ClassInfo("MatchWindow", 3, 1932, 500, reinterpret_cast<CreateInstanceFunction>(&MatchWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&MatchWindow::serializeFieldsCallback), nullptr, 1, parents);
}

void *MatchWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MatchWindow", kInstanceKindHeap);
}

void MatchWindow::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

const char *const LinkWindow::kFileTypeNames[38] = {
	nullptr, "Abbeprnt", "Buchprnt", "madprnt", "estprnt", "lhoprnt", "Montprnt", "wilkesprnt", "MoselyPrint_", "larprnt",
	"VitprntWilkesname", "wilkwbuchprnt", "Manu1Print_", "Manu2Print_", "Manu3Print_", "Manu4Print", "Manu5Print", "Manu6Print", "lsrprintgrace_", "lsrprintestelle_",
	"map", "Parch1_", "Parch2_", "poutomb", "tempstant", "Stastp", "Symbolnote", "Sumnote", "abbetape", "buchtape",
	"sidfile_", "sidfile_", "sidfile_", "BucLicPlate", "EmlLicPlate", "LahoEstLic", "MosLicPlate", "WilLicPlate"
};

LinkWindow::LinkWindow() : ParentControl(), GNotifyTarget(), _profile(0), _curFile(-1), _lastFile(-1), _curFileType(0), _sidneyMgr(nullptr), _parent(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("LinkWindow", this);

	for (int i = 0; i < 6; i++)
		_files[i] = nullptr;

	addChildFirst(&_headerPanel, true);
	addChildFirst(&_bodyPanel, true);
	addChildFirst(&_footerPanel, true);
	addChildFirst(&_printPanel, true);
	addChildFirst(&_printSprite, true);
	addChildFirst(&_nameLabel, true);
	addChildFirst(&_nationalityLabel, true);
	addChildFirst(&_vehicleLabel, true);
	addChildFirst(&_nameText, true);
	addChildFirst(&_nationalityText, true);
	addChildFirst(&_vehicleText, true);
	addChildFirst(&_vehicleIdText, true);
	addChildFirst(&_notesLabel, true);
	addChildFirst(&_notesEditBox, true);
}

LinkWindow::LinkWindow(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _profile(0), _curFile(0), _lastFile(0), _curFileType(0), _printSprite(dynamicCtor), _headerPanel(dynamicCtor), _bodyPanel(dynamicCtor), _footerPanel(dynamicCtor), _printPanel(dynamicCtor), _nameLabel(dynamicCtor), _nationalityLabel(dynamicCtor), _vehicleLabel(dynamicCtor), _nameText(dynamicCtor), _nationalityText(dynamicCtor), _vehicleText(dynamicCtor), _vehicleIdText(dynamicCtor), _notesLabel(dynamicCtor), _notesEditBox(dynamicCtor), _sidneyMgr(nullptr), _parent(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("LinkWindow", this);

	for (int i = 0; i < 6; i++)
		_files[i] = nullptr;
}

LinkWindow::~LinkWindow() {
	ClassInfo::unregisterObject("LinkWindow", this);

	for (int i = 0; i < 6; i++) {
		if (_files[i]) {
			removeChild(_files[i]);
			delete _files[i];
		}
	}
}

ClassInfo *LinkWindow::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("LinkWindow", 2, 1824, 500, reinterpret_cast<CreateInstanceFunction>(&LinkWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&LinkWindow::serializeFieldsCallback), nullptr, 2, parents);
}

void *LinkWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LinkWindow", kInstanceKindHeap);
}

void LinkWindow::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

LinkWindow *LinkWindow::createInstance() {
	return new LinkWindow(0);
}

void LinkWindow::serializeFieldsCallback(LinkWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LinkWindow::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistSidneyWindowArray("mpFiles", _files, _files + 6, false);
	Persist::persistValue(persist, "mProfile", &_profile, &defaultZero);
	Persist::persistValue(persist, "mCurFile", &_curFile, &defaultZero);
	Persist::persistValue(persist, "mLastFile", &_lastFile, &defaultZero);
	Persist::persistValue(persist, "mCurFileType", &_curFileType, &defaultZero);
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "LinkWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "LinkWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "LinkWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "LinkWindow");
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_printPanel, ClassInfo::findByName("SidneyControl"));
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_nameLabel, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_nationalityLabel, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_vehicleLabel, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_nameText, ClassInfo::findByName("SidneyTextControl"));
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_nationalityText, ClassInfo::findByName("SidneyTextControl"));
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_vehicleText, ClassInfo::findByName("SidneyTextControl"));
	persist->comment("member: type=%s, owner type=%s", "TextControl", "LinkWindow");
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_notesLabel, ClassInfo::findByName("SidneyTextControl"));
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneySuspectsScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->logMember(this, ClassInfo::findByName("LinkWindow"), &_notesEditBox, ClassInfo::findByName("MultiLineEditBox"));
}

void LinkWindow::setupProfile(int profile) {
	_profile = profile;

	Rect windowRect(0, 0, 432, 325);

	setRect(&windowRect);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	_sidneyFile = _parent->getConfigFile();

	Rect headerRect(0, 0, 432, 77);

	_headerPanel.setRect(&headerRect);
	_headerPanel.setVisible(true);

	Rect printRect(0, 0, 70, 77);

	_printPanel.setRect(&printRect);
	_printPanel.setVisible(true);

	Point position(14, 13);

	_printSprite.moveTo(&position);
	_nameLabel.setFontByName("sid_text_14");
	_nameLabel.setText(_sidneyFile->getString("Name", "").c_str());
	position = Point(78, 12);
	_nameLabel.moveTo(&position);
	_nameLabel.setVisible(true);
	_nationalityLabel.setFontByName("sid_text_14");
	_nationalityLabel.setText(_sidneyFile->getString("Nationality", "").c_str());
	position = Point(78, 32);
	_nationalityLabel.moveTo(&position);
	_nationalityLabel.setVisible(true);
	_vehicleLabel.setFontByName("sid_text_14");
	_vehicleLabel.setText(_sidneyFile->getString("Vehicle", "").c_str());
	position = Point(78, 52);
	_vehicleLabel.moveTo(&position);
	_vehicleLabel.setVisible(true);

	Rect textRect(0, 0, 245, 18);
	Common::String number = Common::String::format("%d", profile + 1);

	_nameText.setFontByName("sid_text_14");
	_nameText.setBorderWidth(8);
	_nameText.setCentering(1, 0, 1, 2);
	_nameText.setRect(&textRect);
	_nameText.setText(_sidneyFile->getString(("Name" + number).c_str(), "").c_str());
	position = Point(178, 10);
	_nameText.moveTo(&position);
	_nameText.setVisible(true);
	_nationalityText.setFontByName("sid_text_14");
	_nationalityText.setBorderWidth(8);
	_nationalityText.setCentering(1, 0, 1, 2);
	_nationalityText.setRect(&textRect);
	_nationalityText.setText(_sidneyFile->getString(("Nationality" + number).c_str(), "").c_str());
	position = Point(178, 30);
	_nationalityText.moveTo(&position);
	_nationalityText.setVisible(true);
	_vehicleText.setFontByName("sid_text_14");
	_vehicleText.setBorderWidth(8);
	_vehicleText.setCentering(1, 0, 1, 2);
	_vehicleText.setRect(&textRect);
	position = Point(178, 50);
	_vehicleText.moveTo(&position);
	_vehicleText.setVisible(true);
	_vehicleIdText.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));

	if (!profile || profile == 7 || profile == 8) {
		_vehicleIdText.setText(_sidneyFile->getString(("VehicleID" + number).c_str(), "").c_str());
		_vehicleIdText.setVisible(true);
	} else {
		_vehicleIdText.setText("");
	}

	position = Point(185, 52);
	_vehicleIdText.moveTo(&position);

	Rect bodyRect(0, 76, 432, 252);

	_bodyPanel.setRect(&bodyRect);
	_bodyPanel.setVisible(true);

	Rect notesRect(0, 0, 57, 18);

	_notesLabel.setRect(&notesRect);
	_notesLabel.setFontByName("sid_text_14");
	_notesLabel.setBorderWidth(8);
	_notesLabel.setCentering(1, 0, 1, 2);
	_notesLabel.setText(_sidneyFile->getString("Notes", "").c_str());
	position = Point(0, 76);
	_notesLabel.moveTo(&position);
	_notesLabel.setVisible(true);

	int32 notesHeight = _notesLabel.getRect().bottom - _notesLabel.getRect().top;
	Rect editRect(8, notesHeight + 84, 416, 236);

	_notesEditBox.setRect(&editRect);
	_notesEditBox.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_notesEditBox.setCaretColor(0x2FABC1);
	_notesEditBox.limitToBox();
	_notesEditBox.setVisible(true);

	Rect footerRect(0, 251, 432, 325);

	_footerPanel.setRect(&footerRect);
	_footerPanel.setVisible(true);
}

void LinkWindow::addLink(SidneyFile *file) {
	int fileType = file->getFileType();
	Point noPosition(-1, -1);

	if (fileType >= 0 && fileType < 38 && _parent->isFileTypeLinked(fileType)) {
		if (!isSharedLicenseLinkedElsewhere(fileType)) {
			if (!isSharedParchmentLinkedElsewhere(fileType)) {
				_sidneyMgr->showMessageBox(_sidneyFile->getString("AlreadyLinked", ""), 1, true, &noPosition);
				return;
			}
		}
	}

	if (fileType > 0 && fileType < 12 && _printSprite.isVisible()) {
		_sidneyMgr->showMessageBox(_sidneyFile->getString("ExistingFP", ""), 1, true, &noPosition);
		return;
	}

	if (fileType >= 33 && fileType <= 37 && _vehicleIdText.isVisible()) {
		if (!_profile || _profile == 7 || _profile == 8)
			_sidneyMgr->showMessageBox(_sidneyFile->getString("ExistingInfo", ""), 1, true, &noPosition);
		else
			_sidneyMgr->showMessageBox(_sidneyFile->getString("ExistingID", ""), 1, true, &noPosition);

		return;
	}

	int nextFile = _lastFile + 1;

	if (nextFile >= 6) {
		_sidneyMgr->showMessageBox(_sidneyFile->getString("MaxLinks", ""), 1, true, &noPosition);
		return;
	}

	_lastFile = nextFile;

	if (!_files[nextFile]) {
		_files[_lastFile] = new SidneyWindow();

		int32 left = _rect.left + 70 * _lastFile;
		int32 top = _rect.top + 251;

		_files[_lastFile]->setCommandId(file->getFileType());
		_files[_lastFile]->init(left, top, left + 70, top + 57, static_cast<GNotifyTarget *>(this));
		_files[_lastFile]->setTitleAlignment(24);
		_files[_lastFile]->setHighlightable(true);
		addChildFirst(_files[_lastFile], true);
	}

	Common::String spriteName = Common::String(kFileTypeNames[file->getFileType()]) + "3";

	_files[_lastFile]->setTitle(file->getFileName().c_str());
	_files[_lastFile]->setBitmap(g_engine->getSprite(spriteName.c_str(), 0, 0));

	if (!_files[_lastFile]->isVisible())
		_files[_lastFile]->setVisible(true);

	if (file->getFileType() > 0 && file->getFileType() < 12) {
		int sprite = g_engine->getSprite(MatchWindow::kPrintSpriteNames[file->getFileType()], 0, 0);
		Point position(_printSprite.getRect().left, _printSprite.getRect().top);

		_printSprite.setSprite(&position, sprite);
		_printSprite.setVisible(true);
	}

	if (file->getFileType() >= 33 && file->getFileType() <= 37) {
		Common::String key = Common::String::format("VehicleID%d", getLicenseProfileNumber(file->getFileType()));

		_vehicleIdText.setText(_sidneyFile->getString(key.c_str(), "").c_str());
		_vehicleIdText.setVisible(true);
		setVehicleIdentifiedFlag(_profile, file->getFileType());
	}

	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();

	if (stageMgr->getCurrentTime() <= 11 && stageMgr->getEgo() == 507) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

		switch (file->getFileType()) {
		case 20:
			if (!flagMgr->isFlagSet(151)) {
				flagMgr->setFlag(151, true);
				_sidneyMgr->queueMsg("02tx54dpf1", nullptr, 1, true, true);
			}

			break;
		case 21:
			if (!flagMgr->isFlagSet(152)) {
				flagMgr->setFlag(152, true);
				_sidneyMgr->queueMsg("02tx54dpf1", nullptr, 1, true, true);
			}

			break;
		case 22:
			if (!flagMgr->isFlagSet(153)) {
				flagMgr->setFlag(153, true);
				_sidneyMgr->queueMsg("02tx54dpf1", nullptr, 1, true, true);
			}

			break;
		default:
			break;
		}
	}

	if (file->getFileType() >= 0 && file->getFileType() < 38)
		_parent->setFileTypeLinked(file->getFileType(), true);

	selectLinkOfType(file->getFileType());

	if (isCorrectLink())
		awardLinkScore(file->getFileType());
}

void LinkWindow::removeCurrentLink() {
	if (_lastFile < 0) {
		Point noPosition(-1, -1);

		_sidneyMgr->showMessageBox(_sidneyFile->getString("NoLinks", ""), 1, true, &noPosition);
		return;
	}

	if (isCorrectLink()) {
		if (g_engine->getApp()->getStageMgr()->getEgo() == 507)
			_sidneyMgr->queueMsg("2fl8s27as1", nullptr, 1, true, true);
		else
			_sidneyMgr->queueMsg("02o9h7z411", nullptr, 1, true, true);

		return;
	}

	if (_curFile < 0 || _curFile >= 6 || !_files[_curFile]) {
		warning("LinkWindow::removeCurrentLink(): there is no selected link");
		return;
	}

	if (_curFileType >= 0 && _curFileType < 38)
		_parent->setFileTypeLinked(_curFileType, false);

	removeChild(_files[_curFile]);
	delete _files[_curFile];
	_files[_curFile] = nullptr;

	if (_curFileType > 0 && _curFileType < 12) {
		_printSprite.hide();

		if (!_parent->hasLinkedFingerprint())
			_parent->disableMenu3Item(3);
	}

	if (_curFileType >= 33 && _curFileType <= 37)
		_vehicleIdText.hide();

	int next = _curFile + 1;

	if (next < 6) {
		int32 offset = 70 * next;

		for (int i = next; offset < 420; i++) {
			if (_files[i]) {
				_files[i - 1] = _files[i];

				Point position(_rect.left + offset - 70, _rect.top + 251);

				_files[i]->moveTo(&position);
				_files[i] = nullptr;
			}

			offset += 70;
		}
	}

	if (!_files[0]) {
		_curFile = -1;
		_lastFile = -1;
		_curFileType = 0;
		return;
	}

	int last = 0;

	while (last < 5 && _files[last + 1])
		last++;

	_lastFile = last;
	selectLinkOfType(_files[last]->getCommandId());
}

bool LinkWindow::isSharedLicenseLinkedElsewhere(int fileType) {
	return fileType == 35 && _profile >= 4 && _profile <= 5 && (_profile != 4 || _parent->profileHasLinkOfType(5, 35)) && (_profile != 5 || _parent->profileHasLinkOfType(4, 35));
}

bool LinkWindow::isSharedParchmentLinkedElsewhere(int fileType) {
	if (fileType == 21 || fileType == 22) {
		if (_profile >= 4 && _profile <= 5 && (_profile != 4 || _parent->profileHasLinkOfType(5, fileType)) && (_profile != 5 || _parent->profileHasLinkOfType(4, fileType)))
			return true;
	}

	return false;
}

bool LinkWindow::isCorrectLink() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	switch (_curFileType) {
	case 1:
		return _profile == 3;
	case 2:
		return _profile == 1;
	case 3:
		return _profile == 0;
	case 4:
		return _profile == 5;
	case 5:
		return _profile == 4;
	case 6:
		return _profile == 8;
	case 7:
		return _profile == 6;
	case 8:
		return _profile == 9;
	case 9:
		return _profile == 7;
	case 12:
		return _profile == 1 && flagMgr->isFlagSet(137);
	case 13:
		return _profile == 0 && flagMgr->isFlagSet(136);
	case 14:
		return _profile == 9 && flagMgr->isFlagSet(135);
	case 18:
		return _profile == 5 && flagMgr->isFlagSet(138);
	case 33:
		return _profile == 1;
	case 34:
		return _profile == 2;
	case 35:
		return _profile == 5 || _profile == 4;
	case 36:
		return _profile == 9;
	case 37:
		return _profile == 6;
	default:
		return false;
	}
}

void LinkWindow::awardLinkScore(int fileType) {
	ScoreMgr *scoreMgr = g_engine->getApp()->getScoreMgr();

	switch (fileType) {
	case 1:
		scoreMgr->increaseScore(153);
		break;
	case 2:
		scoreMgr->increaseScore(154);
		break;
	case 3:
		scoreMgr->increaseScore(152);
		break;
	case 4:
		scoreMgr->increaseScore(358);
		break;
	case 5:
		scoreMgr->increaseScore(151);
		break;
	case 6:
		scoreMgr->increaseScore(233);
		break;
	case 7:
		scoreMgr->increaseScore(195);
		break;
	case 9:
		scoreMgr->increaseScore(302);
		break;
	case 12:
		scoreMgr->increaseScore(341);
		break;
	case 13:
		scoreMgr->increaseScore(339);
		break;
	case 14:
		scoreMgr->increaseScore(340);
		break;
	case 19:
		scoreMgr->increaseScore(363);
		break;
	case 33:
		scoreMgr->increaseScore(158);
		break;
	case 34:
		scoreMgr->increaseScore(156);
		break;
	case 35:
		scoreMgr->increaseScore(159);
		break;
	case 36:
		scoreMgr->increaseScore(157);
		break;
	case 37:
		scoreMgr->increaseScore(155);
		break;
	default:
		break;
	}
}

bool LinkWindow::hasLinkOfType(int fileType) {
	for (int i = 0; i < 6; i++) {
		if (!_files[i])
			return false;

		if (_files[i]->getCommandId() == fileType)
			return true;
	}

	return false;
}

bool LinkWindow::hasFingerprintLink() {
	for (int i = 0; i < 6; i++) {
		if (!_files[i])
			return false;

		int commandId = _files[i]->getCommandId();

		if (commandId > 0 && commandId < 12)
			return true;
	}

	return false;
}

int LinkWindow::getLicenseProfileNumber(int fileType) {
	switch (fileType) {
	case 33:
		return 2;
	case 34:
		return 3;
	case 35:
		return 5;
	case 36:
		return 10;
	case 37:
		return 7;
	default:
		return -1;
	}
}

void LinkWindow::setVehicleIdentifiedFlag(int profile, int fileType) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	switch (fileType) {
	case 33:
		if (profile == 1)
			flagMgr->setFlag(139, true);

		break;
	case 34:
		if (profile == 2)
			flagMgr->setFlag(140, true);

		break;
	case 35:
		if (profile == 4 || profile == 5) {
			flagMgr->setFlag(142, true);
			flagMgr->setFlag(143, true);
		}

		break;
	case 36:
		if (profile == 9)
			flagMgr->setFlag(145, true);

		break;
	case 37:
		if (profile == 6)
			flagMgr->setFlag(144, true);

		break;
	default:
		break;
	}
}

int LinkWindow::getFingerprintLinkType() {
	for (int i = 0; i < 6; i++) {
		if (!_files[i])
			return 0;

		int commandId = _files[i]->getCommandId();

		if (commandId > 0 && commandId < 12)
			return commandId;
	}

	return 0;
}

void LinkWindow::selectLinkOfType(int fileType) {
	for (int i = 0; i < 6; i++) {
		SidneyWindow *window = _files[i];

		if (window) {
			if (window->getCommandId() == fileType) {
				if (!window->isSelected())
					window->setSelected(true);

				_curFile = i;
				_curFileType = fileType;
			} else if (window->isSelected()) {
				window->setSelected(false);
			}
		}
	}
}

void LinkWindow::onNotifyTarget(int code) {
	if (code > 0 && code < 38)
		selectLinkOfType(code);
}

void LinkWindow::setParent(SidneySuspectsScreen *parent) {
	_parent = parent;
}

void LinkWindow::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

} // End of namespace Gk3
