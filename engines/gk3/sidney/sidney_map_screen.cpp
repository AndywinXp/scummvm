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
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/anagram_window.h"
#include "gk3/sidney/auto_input_dialog.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_grid.h"
#include "gk3/sidney/sidney_list_box.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_primitive.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const Rect kSidneyScreenRect(0, 0, SidneyMgr::kAreaWidth, SidneyMgr::kAreaHeight);

SidneyMapScreen::SidneyMapScreen() : ParentControl(&kSidneyScreenRect), GNotifyTarget(), _curFile(nullptr), _anagramParser(nullptr), _sidneyText(nullptr), _fileList(nullptr), _shapeList(nullptr), _gridDialog(nullptr), _gridSize(nullptr), _newGrid(nullptr), _selectModeOn(false), _mapState(0), _inputDialog(nullptr), _textTimer(nullptr) {
	initMapGrid();
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	_sidneyText = _sidneyMgr->getSidneyText();
	_sidneyText->setSection("Analyze Screen");

	GNotifyTarget *target = static_cast<GNotifyTarget *>(this);
	SidneyButtonSpec firstSpecs[1];
	SidneyButtonSpec source;

	source.center = false;
	source.commandId = 1;
	source.text = _sidneyText->getString("MenuItem1", "");
	source.shortcutKey = (signed char)_sidneyText->getString("MenuItem1Key", "").firstChar();
	firstSpecs[0] = source;
	_menu1.init(firstSpecs, 1, target);

	SidneyButtonSpec secondSpecs[4];

	source.commandId = 3;
	source.text = _sidneyText->getString("Menu2Item1", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu2Item1Key", "").firstChar();
	secondSpecs[0] = source;
	source.commandId = 4;
	source.text = _sidneyText->getString("Menu2Item2", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu2Item2Key", "").firstChar();
	secondSpecs[1] = source;
	source.enabled = false;
	source.commandId = 5;
	source.text = _sidneyText->getString("Menu2Item3", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu2Item3Key", "").firstChar();
	secondSpecs[2] = source;
	source.commandId = 6;
	source.text = _sidneyText->getString("Menu2Item4", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu2Item4Key", "").firstChar();
	secondSpecs[3] = source;
	_menu2.init(secondSpecs, 4, target);

	SidneyButtonSpec thirdSpecs[6];

	source.enabled = true;
	source.commandId = 7;
	source.text = _sidneyText->getString("Menu3Item1", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu3Item1Key", "").firstChar();
	thirdSpecs[0] = source;
	source.commandId = 8;
	source.text = _sidneyText->getString("Menu3Item2", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu3Item2Key", "").firstChar();
	thirdSpecs[1] = source;
	source.commandId = 9;
	source.text = _sidneyText->getString("Menu3Item3", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu3Item3Key", "").firstChar();
	thirdSpecs[2] = source;

	SidneyButtonSpec separatorSpec;

	separatorSpec.font = "";
	separatorSpec.fontOn = "";
	separatorSpec.sideSprite = "";
	separatorSpec.middleSprite = "";
	separatorSpec.sideSpriteOn = "";
	separatorSpec.middleSpriteOn = "";
	separatorSpec.text = _sidneyText->getString("Menu3Item4", "");
	thirdSpecs[3] = separatorSpec;
	source.commandId = 10;
	source.text = _sidneyText->getString("Menu3Item5", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu3Item5Key", "").firstChar();
	thirdSpecs[4] = source;
	source.commandId = 11;
	source.text = _sidneyText->getString("Menu3Item7", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu3Item7Key", "").firstChar();
	thirdSpecs[5] = source;
	_menu3.init(thirdSpecs, 6, target);

	SidneyButtonSpec fourthSpecs[5];

	source.commandId = 12;
	source.text = _sidneyText->getString("Menu4Item1", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu4Item1Key", "").firstChar();
	fourthSpecs[0] = source;
	source.commandId = 13;
	source.text = _sidneyText->getString("Menu4Item2", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu4Item2Key", "").firstChar();
	fourthSpecs[1] = source;
	separatorSpec.text = _sidneyText->getString("Menu4Item3", "");
	fourthSpecs[2] = separatorSpec;
	source.commandId = 14;
	source.text = _sidneyText->getString("Menu4Item4", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu4Item4Key", "").firstChar();
	fourthSpecs[3] = source;
	source.commandId = 15;
	source.text = _sidneyText->getString("Menu4Item5", "");
	source.shortcutKey = (signed char)_sidneyText->getString("Menu4Item5Key", "").firstChar();
	fourthSpecs[4] = source;
	_menu4.init(fourthSpecs, 5, target);

	_menuName1.setText(_sidneyText->getString("Menu1Name", "").c_str());
	_menuName1.setMenu(&_menu1);
	_menuName1.setVisible(true);
	_menuName2.setText(_sidneyText->getString("Menu2Name", "").c_str());
	_menuName2.setMenu(&_menu2);
	_menuName2.showDisabled();
	_menuName2.setVisible(true);
	_menuName3.setText(_sidneyText->getString("Menu3Name", "").c_str());
	_menuName3.setMenu(&_menu3);
	_menuName3.showDisabled();
	_menuName3.setVisible(true);
	_menuName4.setText(_sidneyText->getString("Menu4Name", "").c_str());
	_menuName4.setMenu(&_menu4);
	_menuName4.showDisabled();
	_menuName4.setVisible(true);

	SidneyMenuName *menuNames[4];

	menuNames[0] = &_menuName1;
	menuNames[1] = &_menuName2;
	menuNames[2] = &_menuName3;
	menuNames[3] = &_menuName4;

	Common::String title = _sidneyText->getString("ScreenName", "");

	_sidneyMgr->setupScreenHeader(this, &_menuBar, &_titleText, title.c_str(), &_topAngle, &_topStrip, &_menuBarSprite, &_topMenuBarSprite, menuNames, 4, 16);
	_sidneyMgr->buildHeaderSprites(&_titleText, &_menuBarSprite, &_topMenuBarSprite);
	_menu1.setMenuName(&_menuName1);
	_menu2.setMenuName(&_menuName2);
	_menu3.setMenuName(&_menuName3);
	_menu4.setMenuName(&_menuName4);
	addChildFirst(&_menu1, true);
	addChildFirst(&_menuName1, true);
	addChildFirst(&_menu2, true);
	addChildFirst(&_menuName2, true);
	addChildFirst(&_menu3, true);
	addChildFirst(&_menuName3, true);
	addChildFirst(&_menu4, true);
	addChildFirst(&_menuName4, true);

	SidneyButtonSpec analyzeSpec;

	analyzeSpec.font = "sid_text_18_ul";
	analyzeSpec.fontOn = "sid_text_18";
	analyzeSpec.sideSprite = "s_but18_side";
	analyzeSpec.middleSprite = "s_but18_stretch";
	analyzeSpec.sideSpriteOn = "s_but18_side_l";
	analyzeSpec.middleSpriteOn = "s_but18_stretch_l";
	analyzeSpec.enabled = false;
	analyzeSpec.text = _sidneyText->getString("MenuItem2", "");
	analyzeSpec.shortcutKey = (signed char)_sidneyText->getString("MenuItem2Key", "").firstChar();
	analyzeSpec.commandId = 2;
	_analyzeButton.init(&analyzeSpec, target);
	addChildFirst(&_analyzeButton, true);

	const Rect &homeRect = _sidneyMgr->getHomeButton()->getRect();
	Point analyzePosition(homeRect.left - (_analyzeButton.getRect().right - _analyzeButton.getRect().left) - _sidneyMgr->getOrigin().x - 10, homeRect.top - _sidneyMgr->getOrigin().y);

	_analyzeButton.moveTo(&analyzePosition);
	_timer.setParent(this);
	_languageChooser.setConfigFile(_sidneyText);
	_languageChooser.setup(target, _sidneyMgr);
	_sidneyMgr->addChildLast(&_languageChooser, true);
	_mainMap.setScrollMap(&_scrollMap);
	_mainMap.setMapScreen(this);
	addChildLast(&_mainMap, true);
	_scrollMap.setMapScreen(this);
	_scrollMap.setMainMap(&_mainMap);
	addChildLast(&_scrollMap, true);

	int32 previewTop = (SidneyMgr::kAreaHeight - 150) / 3;

	_previewWindow.init(39, previewTop, 192, previewTop + 150, nullptr);
	addChildLast(&_previewWindow, true);
	_markerWindow.init(10, 50, 20, 60, nullptr);
	addChildLast(&_markerWindow, true);
	_analyseWindow.setMapScreen(this);
	_analyseWindow.setSidneyText(_sidneyText);
	_analyseWindow.initZoomWindow();
	addChildLast(&_analyseWindow, true);

	Point mapTextPosition(4, 453);

	_mapText.moveTo(&mapTextPosition);
	_mapText.setFontByName("sid_text_14_grn");
	_mapText.setVisible(true);
	addChildFirst(&_mapText, true);

	Point backgroundPosition(0, 0);

	_background.setSprite(&backgroundPosition, g_engine->getSprite("s_bkgnd", 0, 0));
	_background.setVisible(true);
	addChildLast(&_background, true);
	_selectModeOn = false;
	_mapState = 0;

	Point origin = _sidneyMgr->getOrigin();

	moveTo(&origin);
	_textTimer = nullptr;
}

SidneyMapScreen::SidneyMapScreen(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _curFile(nullptr), _previewWindow(dynamicCtor), _markerWindow(dynamicCtor), _anagramParser(nullptr), _analyseWindow(dynamicCtor), _languageChooser(dynamicCtor), _menu1(dynamicCtor), _menuName1(dynamicCtor), _menu2(dynamicCtor), _menuName2(dynamicCtor), _menuName3(dynamicCtor), _menu4(dynamicCtor), _menuName4(dynamicCtor), _analyzeButton(dynamicCtor), _menuBar(dynamicCtor), _background(dynamicCtor), _titleText(dynamicCtor), _topAngle(dynamicCtor), _topStrip(dynamicCtor), _sidneyMgr(nullptr), _sidneyText(nullptr), _timer(dynamicCtor), _mainMap(dynamicCtor), _scrollMap(dynamicCtor), _fileList(nullptr), _shapeList(nullptr), _gridDialog(nullptr), _gridSize(nullptr), _newGrid(nullptr), _selectModeOn(false), _mapState(0), _inputDialog(nullptr), _mapText(dynamicCtor), _textTimer(nullptr), _menu3(dynamicCtor) {
}

SidneyMapScreen::~SidneyMapScreen() {
	delete _fileList;
	delete _shapeList;
	delete _gridDialog;
	delete _gridSize;
	delete _anagramParser;

	if (_textTimer)
		_textTimer->destroy();

	_topMenuBarSprite.release();
	_menuBarSprite.release();
}

SidneyMapScreen *SidneyMapScreen::createInstance() {
	return new SidneyMapScreen(0);
}

void SidneyMapScreen::serializeFieldsCallback(SidneyMapScreen *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMapScreen::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int32 defaultZero = 0;
	ClassInfo *ownerClass = ClassInfo::findByName("SidneyMapScreen");
	ClassInfo *menuClass = ClassInfo::findByName("SidneyMenu");
	ClassInfo *menuNameClass = ClassInfo::findByName("SidneyMenuName");
	ClassInfo *spriteControlClass = ClassInfo::findByName("SpriteControl");
	ClassInfo *textControlClass = ClassInfo::findByName("TextControl");

	persist->persistInstanceReference("mpCurFile", (void **)&_curFile, ClassInfo::findByName("SidneyFile"));
	persist->logMember(this, ownerClass, &_previewWindow, ClassInfo::findByName("SidneyWindow"));
	persist->logMember(this, ownerClass, &_markerWindow, ClassInfo::findByName("SidneyWindow"));
	persist->persistInstanceReference("mpAnagramParser", (void **)&_anagramParser, ClassInfo::findByName("AnagramWindow"));
	persist->logMember(this, ownerClass, &_analyseWindow, ClassInfo::findByName("AnalyseWindow"));
	persist->logMember(this, ownerClass, &_languageChooser, ClassInfo::findByName("LanguageChooser"));
	persist->logMember(this, ownerClass, &_menu1, menuClass);
	persist->logMember(this, ownerClass, &_menuName1, menuNameClass);
	persist->logMember(this, ownerClass, &_menu2, menuClass);
	persist->logMember(this, ownerClass, &_menuName2, menuNameClass);
	persist->logMember(this, ownerClass, &_menuName3, menuNameClass);
	persist->logMember(this, ownerClass, &_menu4, menuClass);
	persist->logMember(this, ownerClass, &_menuName4, menuNameClass);
	persist->logMember(this, ownerClass, &_analyzeButton, ClassInfo::findByName("SidneyButton"));
	persist->logMember(this, ownerClass, &_menuBar, spriteControlClass);
	persist->logMember(this, ownerClass, &_background, spriteControlClass);
	persist->logMember(this, ownerClass, &_titleText, textControlClass);
	persist->logMember(this, ownerClass, &_topAngle, spriteControlClass);
	persist->logMember(this, ownerClass, &_topStrip, spriteControlClass);
	_menuBarSprite.persist(persist, "mMenuBarSprite");
	_topMenuBarSprite.persist(persist, "mTopMenuBarSprite");
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));
	persist->logMember(this, ownerClass, &_timer, ClassInfo::findByName("Timer"));
	persist->logMember(this, ownerClass, &_mainMap, ClassInfo::findByName("SidneyMainMap"));
	persist->logMember(this, ownerClass, &_scrollMap, ClassInfo::findByName("SidneyScrollMap"));
	persist->persistInstanceReference("mFileList", (void **)&_fileList, ClassInfo::findByName("SidneyListBox"));
	persist->persistInstanceReference("mShapeList", (void **)&_shapeList, ClassInfo::findByName("SidneyListBox"));
	persist->persistInstanceReference("mGridDialog", (void **)&_gridDialog, ClassInfo::findByName("SidneyListBox"));
	persist->persistInstanceReference("mGridSize", (void **)&_gridSize, ClassInfo::findByName("SidneyListBox"));
	persist->persistInstanceReference("newGrid", (void **)&_newGrid, ClassInfo::findByName("SidneyGrid"));
	Persist::persistBool(persist, "fSelectModeOn", &_selectModeOn, &defaultFalse);
	Persist::persistValue(persist, "mapState", &_mapState, &defaultZero);
	persist->persistInstanceReference("mpInputDialog", (void **)&_inputDialog, ClassInfo::findByName("AutoInputDialog"));
	persist->logMember(this, ownerClass, &_mapText, textControlClass);
	persist->persistInstanceReference("mpTextTimer", (void **)&_textTimer, ClassInfo::findByName("Timer"));
	persist->logMember(this, ownerClass, &_menu3, menuClass);

	if (!persist->isSaving()) {
		_sidneyMgr->buildHeaderSprites(&_titleText, &_menuBarSprite, &_topMenuBarSprite);
		initMapGrid();
	}
}

void SidneyMapScreen::initMapGrid() {
	const Point corner00(407, 39);
	const Point corner80(1308, 403);
	const Point corner08(43, 940);
	double columnStepX = (double)(corner80.x - corner00.x) * 0.125;
	double columnStepY = (double)(corner80.y - corner00.y) * 0.125;
	double rowStepX = (double)(corner08.x - corner00.x) * 0.125;
	double rowStepY = 0.125 * (double)(corner08.y - corner00.y);

	for (int32 row = 0; row < 9; row++) {
		double rowOffsetX = (double)row * rowStepX;
		double rowOffsetY = (double)row * rowStepY;

		for (int32 column = 0; column < 9; column++) {
			_gridPoints[row][column].x = corner00.x + (int32)(int64)((double)column * columnStepX + rowOffsetX);
			_gridPoints[row][column].y = corner00.y + (int32)(int64)((double)column * columnStepY + rowOffsetY);
		}
	}
}

void SidneyMapScreen::update(uint32 now) {
}

void SidneyMapScreen::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

int SidneyMapScreen::onLeftClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	return 0;
}

int SidneyMapScreen::onDrag(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);
	return 0;
}

int SidneyMapScreen::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons);
	return 0;
}

void SidneyMapScreen::setVisible(bool visible) {
	Control::setVisible(visible);

	if (_menuName4.getMode() == 1)
		showMaps();
}

void SidneyMapScreen::hide() {
	setVisible(false);
	hideMaps();
	_mapText.setText("");
	_mapText.invalidate();

	if (_textTimer) {
		_textTimer->destroy();
		_textTimer = nullptr;
	}
}

void SidneyMapScreen::onLayerDeactivated(Layer *layer, Layer *other) {
	if (_markerWindow.isVisible())
		_markerWindow.hide();
}

void SidneyMapScreen::hideMarkerWindow() {
	if (_markerWindow.isVisible())
		_markerWindow.hide();
}

void SidneyMapScreen::onScreenShown() {
	_sidneyText->setSection("Analyze Screen");

	if (_fileList && _fileList->isVisible())
		_fileList->hide();

	_mainMap.restorePrimitives(g_engine->getApp()->getStageMgr()->getCurrentTime());
}

void SidneyMapScreen::showMaps() {
	const Point &origin = _sidneyMgr->getOrigin();
	Point littleMapPosition(origin.x + 289, origin.y + 84);

	_mainMap.setSprite(&littleMapPosition, g_engine->getSprite("SidneyLittleMap", 0, 0));

	if (!_mainMap.isVisible())
		_mainMap.setVisible(true);

	Point bigMapPosition(origin.x + 9, origin.y + 84);

	_scrollMap.setSprite(&bigMapPosition, g_engine->getSprite("SidneyBigMap", 0, 0));

	if (!_scrollMap.isVisible())
		_scrollMap.setVisible(true);
}

void SidneyMapScreen::hideMaps() {
	if (_mainMap.isVisible())
		_mainMap.hide();

	_mainMap.clearSprite();

	if (_scrollMap.isVisible())
		_scrollMap.hide();

	_scrollMap.clearSprite();
}

void SidneyMapScreen::setStatusText(const Common::String &text, int durationMs) {
	_mapText.setText(text.c_str());
	_mapText.invalidate();

	if (_textTimer) {
		_textTimer->destroy();
		_textTimer = nullptr;
	}

	if (durationMs) {
		_textTimer = new Timer();
		_textTimer->setUseTime(1);
		_textTimer->setParent(this);
		_textTimer->setPeriod(durationMs);
		_textTimer->getNotify()->setTarget(getHandle());
		_textTimer->getNotify()->setCode(65534);
		_textTimer->start();
	}
}

void SidneyMapScreen::removeUnlockedPoints() {
	while (true) {
		SidneyPrimitive *primitive = _mainMap.findPrimitive(7, 0);

		if (!primitive)
			break;

		_mainMap.removePrimitive(primitive);
		delete primitive;
	}
}

void SidneyMapScreen::removeUnlockedLines() {
	while (true) {
		SidneyPrimitive *primitive = _mainMap.findPrimitive(4, 0);

		if (!primitive)
			break;

		_mainMap.removePrimitive(primitive);
		delete primitive;
	}
}

int SidneyMapScreen::onPrimitivePicked(SidneyPrimitive *primitive) {
	return primitive->isSquare();
}

void SidneyMapScreen::showLanguageChooser(const Common::String &text, bool centered) {
	_languageChooser.setMessageCentered(centered);
	_languageChooser.setMessage(Gk3Engine::unescapeString(text));

	int32 height = _languageChooser.getRect().bottom - _languageChooser.getRect().top;
	int32 width = _languageChooser.getRect().right - _languageChooser.getRect().left;
	Point position(_sidneyMgr->getOrigin().x + (SidneyMgr::kAreaWidth - width) / 2, _sidneyMgr->getOrigin().y + (SidneyMgr::kAreaHeight - height) / 2);

	_languageChooser.moveTo(&position);

	if (!_languageChooser.isVisible())
		_languageChooser.setVisible(true);
}

void SidneyMapScreen::startZoomAnalysis() {
	int fileType = _curFile->getFileType();

	if (fileType == 23)
		_analyseWindow.startZoomAnalysis(2);
	else if (fileType == 25)
		_analyseWindow.startZoomAnalysis(3);
}

void SidneyMapScreen::saveArcadiaFile() {
	SidneyFile *root = _sidneyMgr->getRootFile();

	g_engine->getApp()->getFlagMgr()->setFlagTrue(129);

	if (!root->findFileById(30)) {
		_sidneyText->setSection("AddData Screen");

		SidneyFile *file = _sidneyMgr->getOrCreateFile(30);

		file->setFileName(_sidneyText->getString("ScanItem30", ""));
		_sidneyText->setSection("Analyze Screen");
	}

	Point messagePosition(-1, -1);

	_sidneyMgr->showMessageBox(_sidneyText->getString("SavingArcadia", ""), 1, true, &messagePosition);
}

void SidneyMapScreen::retrieveVerse() {
	_sidneyMgr->pushSidneyLock();

	Point messagePosition(-1, -1);

	_sidneyMgr->showMessageBox(_sidneyText->getString("RetrieveVerse", ""), 1, false, &messagePosition);

	Notify notify(getHandle(), 25);

	g_engine->getSoundMgr()->playSound2D(1, "SidModem", 100.0f, false, 10, &notify);
}

void SidneyMapScreen::showVerse() {
	_sidneyMgr->popSidneyLock();

	Point messagePosition(-1, -1);

	_sidneyMgr->showMessageBox(_sidneyText->getString("Verse", ""), 0, true, &messagePosition);
	_sidneyMgr->queueMsg("02ocb2zq35", nullptr, 1, true, true);
}

void SidneyMapScreen::startGeometryAnalysis() {
	int fileType = _curFile->getFileType();

	if (fileType == 21)
		_analyseWindow.startGeometryAnalysis(0);
	else if (fileType == 22)
		_analyseWindow.startGeometryAnalysis(1);
	else if (fileType == 23)
		_analyseWindow.startGeometryAnalysis(2);
	else if (fileType == 25)
		_analyseWindow.startGeometryAnalysis(3);
}

void SidneyMapScreen::translateFile() {
	if (_markerWindow.isVisible())
		_markerWindow.hide();

	_sidneyMgr->translateFile(_curFile);
}

void SidneyMapScreen::extractParch2Step1() {
	_sidneyMgr->pushSidneyLock();

	Point messagePosition(-1, -1);

	_sidneyMgr->showMessageBox(_sidneyText->getString("Text1Parch2", ""), 1, false, &messagePosition);
	_timer.setPeriod(3000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(26);
	_timer.start();

	Notify notify(getHandle(), 27);

	g_engine->getSoundMgr()->playSound2D(1, "SidModem", 100.0f, false, 10, &notify);
}

void SidneyMapScreen::extractParch2Step2() {
	Point messagePosition(-1, -1);

	_sidneyMgr->showMessageBox(_sidneyText->getString("Text2Parch2", ""), 1, false, &messagePosition);
}

void SidneyMapScreen::extractParch2Step3() {
	Point messagePosition(-1, -1);

	_sidneyMgr->showMessageBox(_sidneyText->getString("Text3Parch2", ""), 1, false, &messagePosition);
	_timer.setPeriod(3000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(28);
	_timer.start();
}

void SidneyMapScreen::extractParch2Step4() {
	_sidneyMgr->popSidneyLock();
	_sidneyMgr->hideMessageBox();
	showLanguageChooser(_sidneyText->getString("Text4Parch2", ""), false);
}

void SidneyMapScreen::extractParch1() {
	showLanguageChooser(_sidneyText->getString("ExtractParch1", ""), false);
}

void SidneyMapScreen::showParchmentLanguage(int language) {
	if (_languageChooser.isVisible())
		_languageChooser.hide();

	int parchment = _curFile->getFileType() - 21;
	Point messagePosition(-1, -1);

	if (parchment != 0) {
		if (parchment != 1)
			return;

		if (language == 0) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("Parch2French", ""), 1, true, &messagePosition);

			if (!g_engine->getApp()->getFlagMgr()->isFlagSet(126)) {
				g_engine->getApp()->getFlagMgr()->setFlagTrue(126);
				g_engine->getApp()->getScoreMgr()->increaseScore(237);
				_sidneyMgr->queueMsg("02ocr2z4l3", nullptr, 2, true, true);
				g_engine->getApp()->getGenerics()->egoTakeInvItem("BLUE_APPLES_RIDDLE");
			}

			return;
		}
	} else if (language == 0) {
		_sidneyMgr->showMessageBox(_sidneyText->getString("Parch1French", ""), 0, true, &messagePosition);

		if (!g_engine->getApp()->getFlagMgr()->isFlagSet(127)) {
			g_engine->getApp()->getFlagMgr()->setFlagTrue(127);
			g_engine->getApp()->getScoreMgr()->increaseScore(236);
			_sidneyMgr->queueMsg("02ocr2zmx3", nullptr, 1, true, true);
		}

		return;
	}

	if (language == 1)
		_sidneyMgr->showMessageBox(_sidneyText->getString("ParchEnglish", ""), 1, true, &messagePosition);
	else if (language == 2)
		_sidneyMgr->showMessageBox(_sidneyText->getString("ParchLatin", ""), 1, true, &messagePosition);
	else
		return;

	if (!_languageChooser.isVisible())
		_languageChooser.setVisible(true);
}

void SidneyMapScreen::startParchment2Zoom() {
	_analyseWindow.startParchment2Zoom();
}

} // End of namespace Gk3
