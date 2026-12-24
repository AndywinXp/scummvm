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
#include "gk3/base/notify.h"
#include "gk3/config/config_file.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/list_item.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/anagram_window.h"
#include "gk3/sidney/auto_input_dialog.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_circle.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_grid.h"
#include "gk3/sidney/sidney_hexagram.h"
#include "gk3/sidney/sidney_line.h"
#include "gk3/sidney/sidney_list_box.h"
#include "gk3/sidney/sidney_list_box_data.h"
#include "gk3/sidney/sidney_main_screen.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_primitive.h"
#include "gk3/sidney/sidney_serpent.h"
#include "gk3/sidney/sidney_square.h"
#include "gk3/sidney/sidney_the_site.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const Rect kSidneyScreenRect(0, 0, SidneyMgr::kAreaWidth, SidneyMgr::kAreaHeight);

SidneyMapScreen::SidneyMapScreen() : ParentControl(&kSidneyScreenRect), GNotifyTarget(), _curFile(nullptr), _anagramParser(nullptr), _sidneyText(nullptr), _fileList(nullptr), _shapeList(nullptr), _gridDialog(nullptr), _gridSize(nullptr), _newGrid(nullptr), _selectModeOn(false), _mapState(0), _inputDialog(nullptr), _textTimer(nullptr) {
	ClassInfo::registerObject("SidneyMapScreen", this);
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
	ClassInfo::registerObject("SidneyMapScreen", this);
}

SidneyMapScreen::~SidneyMapScreen() {
	ClassInfo::unregisterObject("SidneyMapScreen", this);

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

ClassInfo *SidneyMapScreen::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SidneyMapScreen", 3, 7884, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyMapScreen::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyMapScreen::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyMapScreen::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyMapScreen", kInstanceKindHeap);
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

void SidneyMapScreen::analyzeMap() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	DialogueMgr *dialogueMgr = g_engine->getApp()->getDialogueMgr();
	Generics *generics = g_engine->getApp()->getGenerics();
	Point messagePosition(-1, -1);

	_mapState = 3;
	_sidneyText->setSection("Analyze Screen");

	if (!_mainMap.getPrimitiveCount()) {
		_sidneyMgr->showMessageBox(_sidneyText->getString("MapNoPrimitiveNote", ""), 1, true, &messagePosition);
		return;
	}

	_mainMap.setSelectedPrimitive(nullptr);

	Point firstPoint(267, 415);
	Point secondPoint(652, 307);
	SidneyPrimitive *first = _mainMap.findPointNear(7, 0, &firstPoint);

	if (first) {
		SidneyPrimitive *second = _mainMap.findPointNear(7, 0, &secondPoint);

		if (second) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("MapLine1Note", ""), 1, true, &messagePosition);

			SidneyLine *line = new SidneyLine();
			Point lineEnd(1336, 120);

			line->setEndPoints(&firstPoint, &lineEnd);
			line->setLocked(1);
			first->setPosition(&firstPoint);
			first->setLocked(1);
			second->setPosition(&secondPoint);
			second->setLocked(1);
			_mainMap.addPrimitive(line);

			if (!flagMgr->isFlagSet(106) && !dialogueMgr->findLine("02O3H2Z7F3"))
				_sidneyMgr->queueMsg("02O3H2Z7F3", nullptr, 1, true, true);

			SidneyMgr::setZodiacFlag(92);
			flagMgr->setFlag(106, true);
			g_engine->getApp()->getScoreMgr()->increaseScore(235);
			return;
		}
	}

	if (_mainMap.findAnyPointNear(7, &firstPoint)) {
		Point thirdPoint(403, 273);

		if (_mainMap.findPointNear(7, 0, &thirdPoint)) {
			Point fourthPoint(300, 982);

			if (_mainMap.findPointNear(7, 0, &fourthPoint)) {
				Point fifthPoint(990, 1042);

				if (_mainMap.findPointNear(7, 0, &fifthPoint)) {
					_sidneyMgr->showMessageBox(_sidneyText->getString("MapSeveralPossNote", ""), 1, true, &messagePosition);
					return;
				}
			}
		}
	}

	firstPoint = Point(808, 200);
	secondPoint = Point(896, 238);
	first = _mainMap.findPointNear(7, 0, &firstPoint);

	if (first) {
		SidneyPrimitive *second = _mainMap.findPointNear(7, 0, &secondPoint);

		if (second) {
			if (flagMgr->isFlagSet(106) && flagMgr->isFlagSet(107)) {
				_sidneyMgr->showMessageBox(_sidneyText->getString("MapLine2Note", ""), 1, true, &messagePosition);

				SidneyLine *line = new SidneyLine();

				line->setEndPoints(&firstPoint, &secondPoint);
				line->setLocked(1);
				first->setPosition(&firstPoint);
				first->setLocked(1);
				second->setPosition(&secondPoint);
				second->setLocked(1);
				_mainMap.addPrimitive(line);

				if (!flagMgr->isFlagSet(109) && !dialogueMgr->findLine("02O3H2ZQB2"))
					_sidneyMgr->queueMsg("02O3H2ZQB2", nullptr, 1, true, true);

				flagMgr->setFlag(109, true);
				g_engine->getApp()->getScoreMgr()->increaseScore(246);
				return;
			}

			_sidneyMgr->showMessageBox(_sidneyText->getString("MapLineDisallow", ""), 1, true, &messagePosition);
			return;
		}
	}

	firstPoint = Point(676, 672);
	secondPoint = Point(936, 160);
	first = _mainMap.findPointNear(7, 0, &firstPoint);

	if (first) {
		SidneyPrimitive *second = _mainMap.findPointNear(7, 0, &secondPoint);

		if (second) {
			if (flagMgr->isFlagSet(106) && flagMgr->isFlagSet(107)) {
				_sidneyMgr->showMessageBox(_sidneyText->getString("MapLine3Note", ""), 1, true, &messagePosition);

				SidneyLine *line = new SidneyLine();

				line->setEndPoints(&firstPoint, &secondPoint);
				line->setLocked(1);
				first->setPosition(&firstPoint);
				first->setLocked(1);
				second->setPosition(&secondPoint);
				second->setLocked(1);
				_mainMap.addPrimitive(line);

				if (!flagMgr->isFlagSet(112) && !dialogueMgr->findLine("02O3H2ZBY2")) {
					Notify notify(getHandle(), 51);

					if (flagMgr->isFlagSet(59))
						_sidneyMgr->queueMsg("02O3H2ZBY2", &notify, 1, true, true);
					else
						_sidneyMgr->queueMsg("02O3H2ZBY2", nullptr, 1, true, true);
				}

				SidneyMgr::setZodiacFlag(98);
				flagMgr->setFlag(112, true);
				g_engine->getApp()->getScoreMgr()->increaseScore(279);
				return;
			}

			_sidneyMgr->showMessageBox(_sidneyText->getString("MapLineDisallow", ""), 1, true, &messagePosition);
			return;
		}
	}

	if (flagMgr->isFlagSet(111) && !flagMgr->isFlagSet(115)) {
		if (flagMgr->isFlagSet(113) && (g_engine->isChineseBuild() || flagMgr->isFlagSet(146))) {
			bool gridPointFound = false;

			for (int row = 0; row < 9 && !gridPointFound; row++) {
				for (int column = 0; column < 9; column++) {
					if (_mainMap.findPointNear(7, 0, &_gridPoints[row][column])) {
						gridPointFound = true;
						break;
					}
				}
			}

			if (gridPointFound) {
				if (!flagMgr->isFlagSet(114)) {
					_sidneyMgr->queueMsg("0213H2ZR81", nullptr, 1, true, true);
					_mapState = 0;
					removeUnlockedPoints();
					_mainMap.setSelectedPrimitive(nullptr);
					return;
				}

				Point cornerA(654, 399);
				Point cornerB(880, 491);
				Point cornerC(470, 852);
				Point cornerD(696, 944);
				SidneyPrimitive *pointA = _mainMap.findPointNear(7, 0, &cornerA);

				if (pointA) {
					SidneyPrimitive *pointB = _mainMap.findPointNear(7, 0, &cornerB);

					if (pointB) {
						SidneyPrimitive *pointC = _mainMap.findPointNear(7, 0, &cornerC);

						if (pointC) {
							SidneyPrimitive *pointD = _mainMap.findPointNear(7, 0, &cornerD);

							if (pointD) {
								if (flagMgr->isFlagSet(113)) {
									SidneyLine *firstLine = new SidneyLine();

									firstLine->setEndPoints(&cornerA, &cornerB);
									firstLine->setLocked(1);
									_mainMap.addPrimitive(firstLine);

									SidneyLine *secondLine = new SidneyLine();

									secondLine->setEndPoints(&cornerC, &cornerD);
									secondLine->setLocked(1);
									_mainMap.addPrimitive(secondLine);
									pointA->setPosition(&cornerA);
									pointA->setLocked(1);
									pointB->setPosition(&cornerB);
									pointB->setLocked(1);
									pointC->setPosition(&cornerC);
									pointC->setLocked(1);
									pointD->setPosition(&cornerD);
									pointD->setLocked(1);
									removeUnlockedPoints();
									removeUnlockedLines();
									_mainMap.invalidate();
									_scrollMap.invalidate();
									g_engine->getApp()->getScoreMgr()->increaseScore(312);

									if (!flagMgr->isFlagSet(115) && !dialogueMgr->findLine("02O3H2ZR82")) {
										flagMgr->setFlag(115, true);
										_sidneyMgr->queueMsg("02O3H2ZR82", nullptr, 1, true, true);

										Point sitePoint(812, 332);
										SidneyPrimitive *site = _mainMap.findPointNear(7, 0, &sitePoint);

										if (site) {
											Notify notify(getHandle(), 52);

											_sidneyMgr->queueMsg("02O3H2ZR84", &notify, 1, true, true);
											site->setLocked(1);
											site->setPosition(&sitePoint);
											generics->setInvItemStatus("Grace_Coordinate_Paper_1", "NotPlaced");
											generics->setInvItemStatus("Grace_Coordinate_Paper_2", "NotPlaced");
											generics->setInvItemStatus("Grace_Coordinate_Paper_3", "GraceHas");
											flagMgr->setFlag(116, true);
											g_engine->getApp()->getScoreMgr()->increaseScore(313);
											SidneyMgr::setZodiacFlag(101);
										}
									}

									return;
								}
							}
						}
					}
				}
			}
		} else if (!flagMgr->isFlagSet(113)) {
			Point cornerA(745, 174);
			Point cornerB(970, 266);
			Point cornerC(381, 1077);
			Point cornerD(606, 1168);
			SidneyPrimitive *pointA = _mainMap.findPointNear(7, 0, &cornerA);

			if (pointA) {
				SidneyPrimitive *pointB = _mainMap.findPointNear(7, 0, &cornerB);

				if (pointB) {
					SidneyPrimitive *pointC = _mainMap.findPointNear(7, 0, &cornerC);

					if (pointC) {
						SidneyPrimitive *pointD = _mainMap.findPointNear(7, 0, &cornerD);

						if (pointD) {
							_sidneyMgr->showMessageBox(_sidneyText->getString("MapRectNote", ""), 1, true, &messagePosition);

							SidneyLine *firstLine = new SidneyLine();

							firstLine->setEndPoints(&cornerA, &cornerB);
							firstLine->setLocked(1);
							_mainMap.addPrimitive(firstLine);

							SidneyLine *secondLine = new SidneyLine();

							secondLine->setEndPoints(&cornerB, &cornerD);
							secondLine->setLocked(1);
							_mainMap.addPrimitive(secondLine);

							SidneyLine *thirdLine = new SidneyLine();

							thirdLine->setEndPoints(&cornerD, &cornerC);
							thirdLine->setLocked(1);
							_mainMap.addPrimitive(thirdLine);

							SidneyLine *fourthLine = new SidneyLine();

							fourthLine->setEndPoints(&cornerC, &cornerA);
							fourthLine->setLocked(1);
							_mainMap.addPrimitive(fourthLine);
							pointA->setPosition(&cornerA);
							pointA->setLocked(1);
							pointB->setPosition(&cornerB);
							pointB->setLocked(1);
							pointC->setPosition(&cornerC);
							pointC->setLocked(1);
							pointD->setPosition(&cornerD);
							pointD->setLocked(1);
							removeUnlockedPoints();
							removeUnlockedLines();
							_mainMap.invalidate();
							_scrollMap.invalidate();

							if (!flagMgr->isFlagSet(113) && !dialogueMgr->findLine("02O3H2ZKI2"))
								_sidneyMgr->queueMsg("02O3H2ZKI2", nullptr, 1, true, true);

							SidneyMgr::setZodiacFlag(99);
							flagMgr->setFlag(113, true);
							g_engine->getApp()->getScoreMgr()->increaseScore(283);
							return;
						}
					}
				}
			}
		}

		removeUnlockedLines();

		bool linesAdded = false;

		for (int row = 0; row < 9; row++) {
			for (int column = 0; column < 9; column++) {
				Point gridPoint = _gridPoints[row][column];
				SidneyPrimitive *snapped = _mainMap.findPointNear(7, 0, &gridPoint);

				if (!snapped)
					continue;

				snapped->setPosition(&gridPoint);

				for (int nextRow = row + 1; nextRow < 9; nextRow++) {
					Point nextPoint = _gridPoints[nextRow][column];
					SidneyPrimitive *nextSnapped = _mainMap.findPointNear(7, 0, &nextPoint);

					if (nextSnapped) {
						nextSnapped->setPosition(&nextPoint);

						SidneyLine *line = new SidneyLine();

						line->setEndPoints(&gridPoint, &nextPoint);
						_mainMap.addPrimitive(line);
						linesAdded = true;
						break;
					}
				}

				for (int nextColumn = column + 1; nextColumn < 9; nextColumn++) {
					Point nextPoint = _gridPoints[row][nextColumn];
					SidneyPrimitive *nextSnapped = _mainMap.findPointNear(7, 0, &nextPoint);

					if (nextSnapped) {
						nextSnapped->setPosition(&nextPoint);

						SidneyLine *line = new SidneyLine();

						line->setEndPoints(&gridPoint, &nextPoint);
						_mainMap.addPrimitive(line);
						linesAdded = true;
						break;
					}
				}
			}
		}

		if (linesAdded) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("MapGridPointsNote", ""), 1, true, &messagePosition);
			return;
		}
	}

	SidneyPrimitive *found[5];

	for (int index = 0; index < 5; index++)
		found[index] = nullptr;

	SidneyPrimitive *firstSerpent = _mainMap.findPointNear(7, 0, &SidneyMainMap::kFirstLockedPoint);
	SidneyPrimitive *secondSerpent = firstSerpent ? _mainMap.findPointNear(7, 0, &SidneyMainMap::kSecondLockedPoint) : nullptr;
	int32 foundCount = 0;

	if (firstSerpent && secondSerpent)
		foundCount = _mainMap.findPointsNear(7, 0, 5, SidneyMainMap::kSerpentBodyPoints, found, true);

	if (!firstSerpent || !secondSerpent || foundCount <= 0) {
		if (_mainMap.findPrimitive(2, 0))
			_sidneyMgr->showMessageBox(_sidneyText->getString("CirclePointsNote", ""), 1, true, &messagePosition);
		else
			_sidneyMgr->showMessageBox(_sidneyText->getString("MapIndeterminateNote", ""), 1, true, &messagePosition);

		return;
	}

	if (flagMgr->getGlobalIntVar(8) >= 11) {
		_sidneyMgr->showMessageBox(_sidneyText->getString("MapLine4Note", ""), 1, true, &messagePosition);

		SidneySerpent *serpent = new SidneySerpent();

		serpent->setPosition(&SidneyMainMap::kSerpentPoint);
		_mainMap.addPrimitive(serpent);
		serpent->setLocked(1);
		firstSerpent->setPosition(&SidneyMainMap::kFirstLockedPoint);
		firstSerpent->setLocked(1);
		secondSerpent->setPosition(&SidneyMainMap::kSecondLockedPoint);
		secondSerpent->setLocked(1);

		for (int32 index = 0; index < foundCount; index++)
			found[index]->setLocked(1);

		removeUnlockedPoints();
		_mainMap.invalidate();
		_scrollMap.invalidate();

		if (!flagMgr->isFlagSet(117) && !dialogueMgr->findLine("0273H2ZRS2"))
			_sidneyMgr->queueMsg("0273H2ZRS2", nullptr, 1, true, true);

		SidneyMgr::setZodiacFlag(103);
		flagMgr->setFlag(117, true);
		g_engine->getApp()->getScoreMgr()->increaseScore(335);
		return;
	}

	_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
	_mapState = 0;
	removeUnlockedPoints();
	_mainMap.setSelectedPrimitive(nullptr);
}

static const char *const kFilePreviewSpriteNames[38] = {
	nullptr,
	"Abbeprnt",
	"Buchprnt",
	"madprnt",
	"estprnt",
	"lhoprnt",
	"Montprnt",
	"wilkesprnt",
	"MoselyPrint_",
	"larprnt",
	"VitprntWilkesname",
	"wilkwbuchprnt",
	"Manu1Print_",
	"Manu2Print_",
	"Manu3Print_",
	"Manu4Print",
	"Manu5Print",
	"Manu6Print",
	"lsrprintgrace_",
	"lsrprintestelle_",
	"map",
	"Parch1_",
	"Parch2_",
	"poutomb",
	"tempstant",
	"Stastp",
	"Symbolnote",
	"Sumnote",
	"abbetape",
	"buchtape",
	"sidfile_",
	"sidfile_",
	"sidfile_",
	"BucLicPlate",
	"EmlLicPlate",
	"LahoEstLic",
	"MosLicPlate",
	"WilLicPlate"
};

void SidneyMapScreen::showFile(SidneyFile *file) {
	_curFile = file;

	int fileType = file->getFileType();

	_sidneyMgr->hideMessageBox();

	if (fileType != 20)
		hideMaps();

	if (_anagramParser) {
		removeChild(_anagramParser);
		delete _anagramParser;
		_anagramParser = nullptr;
	}

	_analyseWindow.hideIfVisible();

	if (_previewWindow.isVisible())
		_previewWindow.hide();

	if (_markerWindow.isVisible())
		_markerWindow.hide();

	_analyzeButton.setActive(true);
	_menuName2.showDisabled();
	_menuName3.showDisabled();
	_menuName4.showDisabled();

	if (fileType < 1 || fileType > 37) {
		warning("SidneyMapScreen::showFile(): file type %d has no preview sprite", fileType);
		return;
	}

	if (!SidneyMgr::isFileAnalyzed(fileType)) {
		Common::String spriteName = Common::String(kFilePreviewSpriteNames[fileType]) + "9";

		_previewWindow.setTitle(file->getFileName().c_str());
		_previewWindow.setTitleAlignment(8);
		_previewWindow.setBitmap(g_engine->getSprite(spriteName.c_str(), 0, 0));

		if (!_previewWindow.isVisible())
			_previewWindow.setVisible(true);

		return;
	}

	bool showPreview = false;

	if (fileType <= 23) {
		if (fileType != 23) {
			if (fileType == 20) {
				_menuName2.showDisabled();
				_menuName4.showEnabled();
				_menuName3.showEnabled();
				_menu3.disableButton(1);
				_menu3.disableButton(2);
				_menu3.disableButton(3);

				if (_sidneyMgr->getShapeDir()->getChildCount()) {
					_menu3.enableButton(4);
					_menu3.enableButton(5);
				} else {
					_menu3.disableButton(4);
					_menu3.disableButton(5);
				}

				showMaps();
				return;
			}

			if (fileType == 21) {
				_analyseWindow.setSubjectSprite("Parchment1_Base");

				if (!_analyseWindow.isVisible())
					_analyseWindow.setVisible(true);

				_menuName2.showEnabled();
				_menu2.enableButton(1);
				_menu2.disableButton(2);
				_menu2.disableButton(3);
				_menu2.disableButton(4);
				_menuName3.showEnabled();
				_menu3.enableButton(1);
				_menu3.disableButton(2);
				_menu3.disableButton(3);
				_menu3.disableButton(4);
				_menu3.disableButton(5);
				return;
			}

			if (fileType == 22) {
				_analyseWindow.setSubjectSprite("Parchment2_Base");
				_analyseWindow.setVisible(true);
				_menuName2.showEnabled();
				_menu2.disableButton(1);
				_menu2.disableButton(2);
				_menu2.disableButton(3);
				_menu2.enableButton(4);
				_menuName3.showEnabled();
				_menu3.enableButton(1);
				_menu3.enableButton(2);
				_menu3.disableButton(3);
				_menu3.disableButton(4);
				_menu3.disableButton(5);
				return;
			}

			showPreview = true;
		} else {
			_analyseWindow.setSubjectSprite("Poussin");

			if (!_analyseWindow.isVisible())
				_analyseWindow.setVisible(true);

			_menuName3.showEnabled();
			_menu3.enableButton(1);
			_menu3.disableButton(2);
			_menu3.enableButton(3);
			_menu3.disableButton(4);
			_menu3.disableButton(5);
			return;
		}
	} else if (fileType == 25) {
		_analyseWindow.setSubjectSprite("Teniers");

		if (!_analyseWindow.isVisible())
			_analyseWindow.setVisible(true);

		_menuName3.showEnabled();
		_menu3.enableButton(1);
		_menu3.disableButton(2);
		_menu3.enableButton(3);
		_menu3.disableButton(4);
		_menu3.disableButton(5);
		return;
	} else if (fileType <= 26) {
		showPreview = true;
	} else if (fileType > 29) {
		if (fileType == 30) {
			_menuName2.showEnabled();
			_menu2.disableButton(1);
			_menu2.enableButton(2);
			_menu2.enableButton(3);
			_menu2.disableButton(4);
			_menuName3.showDisabled();
			_menuName4.showDisabled();
			_markerWindow.setBodySize(300, 70);
			_markerWindow.setTitle(file->getFileName().c_str());

			if (g_engine->getApp()->getFlagMgr()->isFlagSet(118))
				_markerWindow.setText(_sidneyText->getString("ArcadiaText", "").c_str());
			else
				_markerWindow.setText(_sidneyText->getString("ArcadiaText2", "").c_str());

			int32 markerWidth = _markerWindow.getRect().right - _markerWindow.getRect().left;
			int32 markerHeight = _markerWindow.getRect().bottom - _markerWindow.getRect().top;
			Point markerPosition(_sidneyMgr->getOrigin().x + (SidneyMgr::kAreaWidth - markerWidth) / 2, (SidneyMgr::kAreaHeight - markerHeight) / 2 + _sidneyMgr->getOrigin().y - 15);

			_markerWindow.moveTo(&markerPosition);

			if (!_markerWindow.isVisible())
				_markerWindow.setVisible(true);

			return;
		}

		showPreview = true;
	} else {
		_menuName2.showEnabled();
		_menu2.disableButton(1);
		_menu2.enableButton(2);
		_menu2.disableButton(3);
		_menu2.disableButton(4);
		_menuName3.showDisabled();
		_menuName4.showDisabled();
		showPreview = true;
	}

	if (showPreview) {
		Common::String spriteName = Common::String(kFilePreviewSpriteNames[fileType]) + "9";

		_previewWindow.setTitle(file->getFileName().c_str());
		_previewWindow.setTitleAlignment(8);
		_previewWindow.setBitmap(g_engine->getSprite(spriteName.c_str(), 0, 0));

		if (!_previewWindow.isVisible())
			_previewWindow.setVisible(true);
	}
}

void SidneyMapScreen::analyzeFile() {
	int fileType = _curFile->getFileType();
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	uint32 analyzedBit = 1u << (fileType & 31);
	bool alreadyAnalyzed = (analyzedBit & (uint32)flagMgr->getGlobalIntVar(11)) != 0;
	Point messagePosition(-1, -1);

	flagMgr->setGlobalIntVar(11, (int)(analyzedBit | (uint32)flagMgr->getGlobalIntVar(11)));

	if (fileType <= 24) {
		if (fileType == 24) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeTemp", ""), 1, true, &messagePosition);
			return;
		}

		if (fileType > 21) {
			if (fileType != 22) {
				if (_previewWindow.isVisible())
					_previewWindow.hide();

				_analyseWindow.setSubjectSprite("Poussin");

				if (!_analyseWindow.isVisible())
					_analyseWindow.setVisible(true);

				_analyseWindow.hideOverlay();
				_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzePous", ""), 0, true, &messagePosition);
				_menuName3.showEnabled();
				_menu3.enableButton(1);
				_menu3.disableButton(2);
				_menu3.enableButton(3);
				_menu3.disableButton(4);
				_menu3.disableButton(5);
				return;
			}

			if (_previewWindow.isVisible())
				_previewWindow.hide();

			_analyseWindow.setSubjectSprite("Parchment2_Base");

			if (!_analyseWindow.isVisible())
				_analyseWindow.setVisible(true);

			_analyseWindow.hideOverlay();
			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeParch2", ""), 0, true, &messagePosition);
			_menuName4.showDisabled();
			_menuName2.showEnabled();
			_menu2.disableButton(1);
			_menu2.disableButton(2);
			_menu2.disableButton(3);
			_menu2.enableButton(4);
			_menuName3.showEnabled();
			_menu3.enableButton(1);
			_menu3.enableButton(2);
			_menu3.disableButton(3);
			_menu3.disableButton(4);
			_menu3.disableButton(5);
			return;
		}

		if (fileType != 21) {
			if (fileType <= 0)
				return;

			if (fileType <= 11) {
				_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeKPrint", ""), 1, true, &messagePosition);
				return;
			}

			if (fileType > 19) {
				_menuName2.showDisabled();
				_menuName4.showEnabled();
				_menuName3.showEnabled();
				_menu3.disableButton(1);
				_menu3.disableButton(2);
				_menu3.disableButton(3);

				if (_sidneyMgr->getShapeDir()->getChildCount()) {
					_menu3.enableButton(4);
					_menu3.enableButton(5);
				} else {
					_menu3.disableButton(4);
					_menu3.disableButton(5);
				}

				if (_previewWindow.isVisible())
					_previewWindow.hide();

				showMaps();
				analyzeMap();
				return;
			}

			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeUPrint", ""), 1, true, &messagePosition);
			return;
		}

		if (_previewWindow.isVisible())
			_previewWindow.hide();

		_analyseWindow.setSubjectSprite("Parchment1_Base");

		if (!_analyseWindow.isVisible())
			_analyseWindow.setVisible(true);

		_analyseWindow.hideOverlay();
		_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeParch1", ""), 0, true, &messagePosition);
		_menuName4.showDisabled();
		_menuName2.showEnabled();
		_menu2.enableButton(1);
		_menu2.disableButton(2);
		_menu2.disableButton(3);
		_menu2.disableButton(4);
		_menuName3.showEnabled();
		_menu3.enableButton(1);
		_menu3.disableButton(2);
		_menu3.disableButton(3);
		_menu3.disableButton(4);
		_menu3.disableButton(5);
		return;
	}

	if (fileType > 29) {
		if (fileType != 30) {
			if (fileType <= 32 || fileType > 37)
				return;

			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeLicense", ""), 1, true, &messagePosition);
			return;
		}

		_sidneyMgr->showMessageBox(_sidneyText->getString("ArcadiaAnalysis", ""), 0, true, &messagePosition);

		if (_previewWindow.isVisible())
			_previewWindow.hide();

		_markerWindow.setBodySize(300, 70);
		_markerWindow.setTitle(_curFile->getFileName().c_str());

		if (flagMgr->isFlagSet(118))
			_markerWindow.setText(_sidneyText->getString("ArcadiaText", "").c_str());
		else
			_markerWindow.setText(_sidneyText->getString("ArcadiaText2", "").c_str());

		int32 markerWidth = _markerWindow.getRect().right - _markerWindow.getRect().left;
		int32 markerHeight = _markerWindow.getRect().bottom - _markerWindow.getRect().top;
		Point markerPosition(_sidneyMgr->getOrigin().x + (SidneyMgr::kAreaWidth - markerWidth) / 2, (SidneyMgr::kAreaHeight - markerHeight) / 2 + _sidneyMgr->getOrigin().y - 15);

		_markerWindow.moveTo(&markerPosition);

		if (!_markerWindow.isVisible())
			_markerWindow.setVisible(true);

		_menuName2.showEnabled();
		_menu2.disableButton(1);
		_menu2.enableButton(2);
		_menu2.enableButton(3);
		_menu2.disableButton(4);
		return;
	}

	if (fileType >= 28) {
		_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeTape", ""), 1, true, &messagePosition);
		_menuName2.showEnabled();
		_menu2.disableButton(1);
		_menu2.enableButton(2);
		_menu2.disableButton(3);
		_menu2.disableButton(4);
		return;
	}

	if (fileType != 25) {
		if (fileType == 26) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeHermNote", ""), 1, true, &messagePosition);
			g_engine->getApp()->getScoreMgr()->increaseScore(234);
			return;
		}

		_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeSUM", ""), 1, true, &messagePosition);
		_menuName2.showEnabled();
		_menu2.disableButton(1);
		_menu2.enableButton(2);
		_menu2.disableButton(3);
		_menu2.disableButton(4);
		return;
	}

	if (_previewWindow.isVisible())
		_previewWindow.hide();

	_analyseWindow.setSubjectSprite("Teniers");

	if (!_analyseWindow.isVisible())
		_analyseWindow.setVisible(true);

	_analyseWindow.hideOverlay();
	_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzePous", ""), 0, true, &messagePosition);
	_menuName3.showEnabled();
	_menu3.enableButton(1);
	_menu3.disableButton(2);
	_menu3.enableButton(3);
	_menu3.disableButton(4);
	_menu3.disableButton(5);

	if (!alreadyAnalyzed) {
		_sidneyMgr->queueMsg("02o3h2zq32", nullptr, 1, true, true);
		flagMgr->setFlagTrue(125);
	}
}

void SidneyMapScreen::openAnagramWindow() {
	if (g_engine->getApp()->getStageMgr()->getCurrentTime() >= 14) {
		if (!_anagramParser) {
			if (_markerWindow.isVisible())
				_markerWindow.hide();

			_anagramParser = new AnagramWindow();
			_anagramParser->setParent(this);
			_anagramParser->setSidneyMgr(_sidneyMgr);
			_anagramParser->setConfigFile(_sidneyText);

			Point position(_sidneyMgr->getOrigin().x + (SidneyMgr::kAreaWidth - 600) / 2, (SidneyMgr::kAreaHeight - 319) / 2 + _sidneyMgr->getOrigin().y + 15);

			_anagramParser->setup();
			_anagramParser->moveTo(&position);
			_anagramParser->setVisible(true);
			addChildBefore(&_previewWindow, _anagramParser, true);
		}
	} else {
		_sidneyMgr->queueMsg("02o3h2z951", nullptr, 1, true, true);
	}
}

void SidneyMapScreen::addShapeFiles() {
	SidneyFile *shapeDir = _sidneyMgr->getShapeDir();
	int fileType = _curFile->getFileType();

	if (fileType == 21) {
		if (shapeDir->findFileById(48))
			return;

		SidneyFile *file = new SidneyFile(48);

		file->setFileName(_sidneyText->getString("ShapeTriangle", ""));
		shapeDir->addChild(file);
	} else if (fileType == 22) {
		if (!shapeDir->findFileById(45)) {
			SidneyFile *file = new SidneyFile(45);

			file->setFileName(_sidneyText->getString("ShapeCircle", ""));
			shapeDir->addChild(file);
		}

		if (!shapeDir->findFileById(46)) {
			SidneyFile *file = new SidneyFile(46);

			file->setFileName(_sidneyText->getString("ShapeSquare", ""));
			shapeDir->addChild(file);
		}
	} else if (fileType == 23) {
		g_engine->getApp()->getFlagMgr()->setFlagTrue(128);

		if (!shapeDir->findFileById(47)) {
			SidneyFile *file = new SidneyFile(47);

			file->setFileName(_sidneyText->getString("ShapeHexagram", ""));
			shapeDir->addChild(file);
		}
	}
}

void SidneyMapScreen::onNotifyTarget(int code) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	Point messagePosition(-1, -1);

	_sidneyText->setSection("Analyze Screen");

	if (code >= 5000 && code < 5999) {
		if (!_gridDialog) {
			warning("SidneyMapScreen::onNotifyTarget(): no grid dialog");
			return;
		}

		_gridDialog->hide();
		removeChild(_gridDialog);
		delete _gridDialog;
		_gridDialog = nullptr;

		if (code - 5000 < 2) {
			if (code == 5000) {
				_newGrid = new SidneyGrid();
				_newGrid->setCenter(684, 684);
				_newGrid->setSize(1368);
			} else if (code == 5001) {
				if (flagMgr->isFlagSet(110)) {
					_newGrid = new SidneyGrid();
					_newGrid->setCenter(676, 672);
					_newGrid->setSize(972);
					_newGrid->setRotation(22);
					_newGrid->setLocked(1);
				} else {
					_sidneyMgr->queueMsg("02OD32ZNF1", nullptr, 1, true, true);
				}
			}

			if (_newGrid) {
				if (!_gridSize) {
					const Point &origin = _sidneyMgr->getOrigin();
					Rect rect(origin.x + 50, origin.y + 50, origin.x + 250, origin.y + 350);

					_gridSize = new SidneyListBox(&rect);
					_gridSize->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("GridList", "").c_str(), 0, this);
					_gridSize->setListBoxId(6000);
					_gridSize->addTextItem(_sidneyText->getString("Grid2", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("Grid4", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("Grid8", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("Grid12", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("Grid16", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("GridCancel", "").c_str(), nullptr, 0);
					addChildFirst(_gridSize, true);
				}

				_gridSize->setVisible(true);
			}
		}
	}

	if (code >= 6000 && code < 6999) {
		if (!_gridSize || !_newGrid) {
			warning("SidneyMapScreen::onNotifyTarget(): no grid size dialog or no new grid");
			return;
		}

		_gridSize->hide();
		removeChild(_gridSize);
		delete _gridSize;
		_gridSize = nullptr;

		switch (code) {
		case 6000:
			_newGrid->setDivisions(2);
			break;

		case 6001:
			_newGrid->setDivisions(4);
			break;

		case 6002:
			_newGrid->setDivisions(8);

			if (_newGrid->isLocked()) {
				ParentControl *screen = _sidneyMgr->getScreen(0);
				Notify notify(static_cast<GNotifyTarget *>(static_cast<SidneyMainScreen *>(screen))->getHandle(), 9999);

				if (!g_engine->getApp()->getDialogueMgr()->findLine("02OCL2ZJL1"))
					_sidneyMgr->queueMsg("02OCL2ZJL1", &notify, 1, true, true);

				SidneyMgr::setZodiacFlag(96);
				SidneyMgr::setZodiacFlag(97);
				flagMgr->setFlag(111, true);
				g_engine->getApp()->getScoreMgr()->increaseScore(251);
			}

			break;

		case 6003:
			_newGrid->setDivisions(12);
			break;

		case 6004:
			_newGrid->setDivisions(16);
			break;

		case 6005:
			delete _newGrid;
			_newGrid = nullptr;
			break;

		default:
			break;
		}

		if (_newGrid) {
			_mainMap.addPrimitive(_newGrid);

			if (_newGrid->isLocked()) {
				if (code != 6002) {
					_newGrid->setLocked(0);
					_sidneyMgr->queueMsg("02OD32ZGW1", nullptr, 1, true, true);
				}
			} else {
				_sidneyMgr->queueMsg("02O0I27GT1", nullptr, 1, true, true);
			}

			_newGrid = nullptr;
		}
	}

	if (code >= 3000 && code < 3999) {
		ListItem *selected = _fileList ? _fileList->getSelectedItem() : nullptr;

		if (!selected) {
			warning("SidneyMapScreen::onNotifyTarget(): no selected file list item");
			return;
		}

		SidneyFile *file = static_cast<SidneyListBoxData *>(selected->getExtraData())->getFile();

		if (file->getFileType()) {
			_fileList->hide();
			showFile(file);
		}
	}

	if (code >= 4000 && code < 4999) {
		ListItem *selected = _shapeList ? _shapeList->getSelectedItem() : nullptr;

		if (!selected) {
			warning("SidneyMapScreen::onNotifyTarget(): no selected shape list item");
			return;
		}

		int shapeId = selected->getId();

		if (shapeId == 45) {
			if (flagMgr->isFlagSet(106)) {
				if (!flagMgr->isFlagSet(107)) {
					SidneyCircle *circle = new SidneyCircle();

					circle->setCircle(600, 600, 200);
					_mainMap.addPrimitive(circle);

					if (!_mainMap.findPrimitive(7, 0))
						_sidneyMgr->showMessageBox(_sidneyText->getString("CirclePointsNote", ""), 1, true, &messagePosition);
				} else {
					_sidneyMgr->queueMsg("02O0I27731", nullptr, 1, true, true);
				}
			} else {
				_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
			}
		} else if (shapeId == 46) {
			if (flagMgr->isFlagSet(107)) {
				if (!flagMgr->isFlagSet(108)) {
					SidneySquare *square = new SidneySquare();

					square->setSquare(600, 600, 400, 400);
					_mainMap.addPrimitive(square);
				} else {
					_sidneyMgr->queueMsg("02O0I27731", nullptr, 1, true, true);
				}
			} else {
				_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
			}
		} else if (shapeId == 47) {
			if (flagMgr->getGlobalIntVar(8) >= 8) {
				if (!flagMgr->isFlagSet(113)) {
					_sidneyMgr->queueMsg("02O1K2ZIM1", nullptr, 1, true, true);
				} else if (!flagMgr->isFlagSet(114)) {
					SidneyHexagram *hexagram = new SidneyHexagram();

					hexagram->setHexagram(600, 600, 100);
					_mainMap.addPrimitive(hexagram);
				} else {
					_sidneyMgr->queueMsg("02O0I27731", nullptr, 1, true, true);
				}
			} else {
				_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
			}
		} else if (shapeId == 48) {
			_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
		}

		_shapeList->hide();
	}

	if (code <= 14) {
		if (code != 14) {
			switch (code) {
			case 1:
				if (_fileList) {
					if (_fileList->isVisible())
						break;

					_fileList->clear(300);
					_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);

					if (!_fileList->isVisible())
						_fileList->setVisible(true);
				} else {
					const Point &origin = _sidneyMgr->getOrigin();
					Rect rect(origin.x + 50, origin.y + 50, origin.x + 250, origin.y + 350);

					_fileList = new SidneyListBox(&rect);
					_fileList->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("FileList", "").c_str(), 0, nullptr);
					_fileList->setListBoxId(3000);
					_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);
					_fileList->setVisible(true);
					addChildFirst(_fileList, true);
					_sidneyMgr->playEmptyFilelistDialog();
				}

				_mapState = 1;
				break;

			case 2:
				analyzeFile();
				break;

			case 3:
				extractParch1();
				break;

			case 4:
				translateFile();
				break;

			case 5:
				openAnagramWindow();
				break;

			case 6:
				extractParch2Step1();
				break;

			case 7:
				startGeometryAnalysis();
				break;

			case 8:
				startParchment2Zoom();
				break;

			case 9:
				startZoomAnalysis();
				break;

			case 10: {
				if (_shapeList) {
					if (_shapeList->isVisible())
						break;

					_shapeList->clear(300);
				} else {
					const Point &origin = _sidneyMgr->getOrigin();
					Rect rect(origin.x + 50, origin.y + 50, origin.x + 250, origin.y + 350);

					_shapeList = new SidneyListBox(&rect);
					_shapeList->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("ShapeList", "").c_str(), 0, nullptr);
					_shapeList->setListBoxId(4000);
					addChildFirst(_shapeList, true);
				}

				SidneyFile *shapeDir = _sidneyMgr->getShapeDir();

				for (uint32 index = 0; index < shapeDir->getChildCount(); index++) {
					int fileType = shapeDir->getChild(index)->getFileType();

					if (fileType == 45)
						_shapeList->addSpriteItem("Circle", 45);
					else if (fileType == 46)
						_shapeList->addSpriteItem("Rectangle", 46);
					else if (fileType == 47)
						_shapeList->addSpriteItem("Hexagram", 47);
					else if (fileType == 48)
						_shapeList->addSpriteItem("Triangle", 48);
				}

				_shapeList->setVisible(true);
				_mapState = 2;
				_mainMap.setSelectedPrimitive(nullptr);
				break;
			}

			case 11: {
				SidneyPrimitive *selected = _mainMap.getSelectedPrimitive();

				if (!selected) {
					_sidneyMgr->showMessageBox(_sidneyText->getString("NoShapeNote", ""), 1, true, &messagePosition);
					break;
				}

				if (selected->isSquare() && flagMgr->isFlagSet(108)) {
					_sidneyMgr->queueMsg("02O0I27LN1", nullptr, 1, true, true);
					break;
				}

				_mainMap.removePrimitive(selected);
				delete selected;
				_mainMap.setSelectedPrimitive(nullptr);
				_sidneyMgr->showMessageBox(_sidneyText->getString("ShapeErasedNote", ""), 1, true, &messagePosition);
				_mainMap.clearCollisionSprite();
				_scrollMap.clearCollisionSprite();
				_mainMap.invalidate();
				_scrollMap.invalidate();
				break;
			}

			case 12:
				if (flagMgr->egoHasItem(72) && flagMgr->egoHasItem(18)) {
					_mapState = 4;
					setStatusText(_sidneyText->getString("EnterPointsNote", ""), 5000);
					_mainMap.setSelectedPrimitive(nullptr);
					return;
				}

				_sidneyMgr->queueMsg("02O8O2ZPI1", nullptr, 1, true, true);
				break;

			case 13:
				_mapState = 0;
				removeUnlockedPoints();
				removeUnlockedLines();
				_mainMap.setSelectedPrimitive(nullptr);
				break;

			default:
				break;
			}
		} else if (flagMgr->isFlagSet(111)) {
			_sidneyMgr->queueMsg("02O0I27731", nullptr, 1, true, true);
			_mainMap.setSelectedPrimitive(nullptr);
		} else if (!_mainMap.findPrimitiveByType(0)) {
			if (!_gridDialog) {
				const Point &origin = _sidneyMgr->getOrigin();
				Rect rect(origin.x + 50, origin.y + 50, origin.x + 250, origin.y + 350);

				_gridDialog = new SidneyListBox(&rect);
				_gridDialog->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("GridList", "").c_str(), 0, this);
				_gridDialog->setListBoxId(5000);
				_gridDialog->addTextItem(_sidneyText->getString("GridFillScreen", "").c_str(), nullptr, 0);
				_gridDialog->addTextItem(_sidneyText->getString("GridFillShape", "").c_str(), nullptr, 0);
				_gridDialog->addTextItem(_sidneyText->getString("GridCancel", "").c_str(), nullptr, 0);
				addChildFirst(_gridDialog, true);
			}

			_gridDialog->setVisible(true);
			_mainMap.setSelectedPrimitive(nullptr);
		} else {
			_sidneyMgr->showMessageBox(_sidneyText->getString("GridDispNote", ""), 1, true, &messagePosition);
		}
	} else if (code > 30) {
		if (code == 31) {
			showParchmentLanguage(2);
		} else if (code == 50) {
			if (_anagramParser) {
				removeChild(_anagramParser);
				delete _anagramParser;
				_anagramParser = nullptr;
			} else {
				warning("SidneyMapScreen::onNotifyTarget(): no anagram window");
			}
		} else if (code == 51) {
			g_engine->getApp()->getGenerics()->playSoundTrack("MidTimeBlockChange");
		} else if (code == 52) {
			_sidneyMgr->pushSidneyLock();
			_inputDialog = new AutoInputDialog();

			Common::String okButton = _sidneyText->getString("OKButton", "");
			Common::String prompt = _sidneyText->getString("SiteTextPrompt", "");
			Common::String title = _sidneyText->getString("SiteTextTitle", "");

			_inputDialog->setTexts(title.c_str(), prompt.c_str(), okButton.c_str());
			_inputDialog->layout();
			_inputDialog->setSidneyMgr(_sidneyMgr);
			_sidneyMgr->addChildFirst(_inputDialog, true);
			_inputDialog->setInputFullText(_sidneyText->getString("SiteText", "").c_str());

			Notify notify(getHandle(), 53);

			_inputDialog->setNotify(&notify);
			_inputDialog->setVisible(true);
			_inputDialog->startAutoType();
		} else if (code == 53) {
			if (!_mainMap.findPrimitiveByType(6)) {
				SidneyTheSite *site = new SidneyTheSite();

				site->setPosition(812, 332);
				site->setLocked(1);
				_mainMap.addPrimitive(site);
			}

			_sidneyMgr->removeChild(_inputDialog);
			delete _inputDialog;
			_inputDialog = nullptr;
		}
	} else if (code == 30) {
		showParchmentLanguage(1);
	} else if (code == 15) {
		if (flagMgr->isFlagSet(111)) {
			_sidneyMgr->queueMsg("02OD32Z931", nullptr, 1, true, true);
		} else {
			_newGrid = static_cast<SidneyGrid *>(_mainMap.findPrimitiveByType(0));

			if (_newGrid) {
				_mainMap.removePrimitive(_newGrid);
				delete _newGrid;
				_newGrid = nullptr;
				_mainMap.clearCollisionSprite();
				_scrollMap.clearCollisionSprite();
				_mainMap.invalidate();
				_scrollMap.invalidate();
			} else {
				_sidneyMgr->showMessageBox(_sidneyText->getString("NoGridEraseNote", ""), 1, true, &messagePosition);
			}
		}
	} else if (code == 25) {
		showVerse();
	} else if (code == 26) {
		extractParch2Step2();
	} else if (code == 27) {
		extractParch2Step3();
	} else if (code == 28) {
		extractParch2Step4();
	} else if (code == 29) {
		showParchmentLanguage(0);
	}

	_mapText.setText("");
	_mapText.invalidate();
}

} // End of namespace Gk3
