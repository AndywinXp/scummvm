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
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/search_windows.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/widgets.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

static const Point kOriginPoint(0, 0);

AnalyseWindow::AnalyseWindow() : ParentControl(), GNotifyTarget(), _mapScreen(nullptr), _movie(&kOriginPoint), _analysisType(0) {
	ClassInfo::registerObject("AnalyseWindow", this);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	_sidneyFile = nullptr;
	addChildFirst(&_subjectSprite, true);
	addChildFirst(&_movie, true);
	addChildFirst(&_overlaySprite, true);
	_sidneyMgr->addChildFirst(&_zoomWindow, true);
	_timer.setParent(this);

	Rect windowRect(10, 50, 640, 480);

	setRect(&windowRect);
}

AnalyseWindow::AnalyseWindow(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _mapScreen(nullptr), _sidneyMgr(nullptr), _sidneyFile(nullptr), _subjectSprite(dynamicCtor), _movie(dynamicCtor), _overlaySprite(dynamicCtor), _zoomWindow(dynamicCtor), _timer(dynamicCtor), _analysisType(0) {
	ClassInfo::registerObject("AnalyseWindow", this);
}

AnalyseWindow::~AnalyseWindow() {
	ClassInfo::unregisterObject("AnalyseWindow", this);
}

ClassInfo *AnalyseWindow::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("AnalyseWindow", 1, 1732, 500, reinterpret_cast<CreateInstanceFunction>(&AnalyseWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&AnalyseWindow::serializeFieldsCallback), nullptr, 2, parents);
}

void *AnalyseWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AnalyseWindow", kInstanceKindHeap);
}

void AnalyseWindow::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

AnalyseWindow *AnalyseWindow::createInstance() {
	return new AnalyseWindow(0);
}

void AnalyseWindow::serializeFieldsCallback(AnalyseWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnalyseWindow::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;

	persist->persistInstanceReference("pMapScreen", (void **)&_mapScreen, ClassInfo::findByName("SidneyMapScreen"));
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "AnalyseWindow");
	persist->comment("member: type=%s, owner type=%s", "MovieControl", "AnalyseWindow");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "AnalyseWindow");
	persist->comment("member: type=%s, owner type=%s", "ZoomWindow", "AnalyseWindow");
	persist->comment("member: type=%s, owner type=%s", "Timer", "AnalyseWindow");
	Persist::persistValue(persist, "analysisType", &_analysisType, &defaultZero);
}

void AnalyseWindow::setMapScreen(SidneyMapScreen *mapScreen) {
	_mapScreen = mapScreen;
}

void AnalyseWindow::setSidneyText(ConfigFile *sidneyText) {
	_sidneyFile = sidneyText;
}

void AnalyseWindow::initZoomWindow() {
	_zoomWindow.setSidneyFile(_sidneyFile);
	_zoomWindow.setup(this, _sidneyMgr);
}

void AnalyseWindow::startGeometryAnalysis(int analysisType) {
	_analysisType = analysisType;
	_sidneyMgr->pushSidneyLock();

	Notify notify(static_cast<GNotifyTarget *>(this), 32);

	switch (analysisType) {
	case 0:
	case 1: {
		_movie.setMovie(analysisType ? "Parch2Geo.avi" : "Parch1Geo.avi", true);
		_movie.setTransparency(true, 0xFF00);

		Point position(_subjectSprite.getRect().left, _subjectSprite.getRect().top);

		_movie.moveTo(&position);

		if (!_movie.isVisible())
			_movie.setVisible(true);

		_movie.play(false, notify);
		return;
	}
	case 2: {
		_movie.setMovie("PoussinGeo.avi", true);
		_movie.setTransparency(true, 0xFF00);

		Point position(_subjectSprite.getRect().left - 10, _subjectSprite.getRect().top - 68);

		_movie.moveTo(&position);

		if (!_movie.isVisible())
			_movie.setVisible(true);

		_movie.play(false, notify);
		return;
	}
	default:
		break;
	}

	if (analysisType != 3)
		return;

	Point messagePosition(390, 360);

	_sidneyMgr->showMessageBox(_sidneyFile->getString("GeometryTenier1", ""), 1, false, &messagePosition);
	_movie.setMovie("TenierGeoA.avi", true);
	_movie.setTransparency(true, 0xFF00);

	Point position(_subjectSprite.getRect().left, _subjectSprite.getRect().top - 20);

	_movie.moveTo(&position);

	if (!_movie.isVisible())
		_movie.setVisible(true);

	Notify teniersNotify(static_cast<GNotifyTarget *>(this), 33);

	_movie.play(false, teniersNotify);
}

void AnalyseWindow::onTeniersMovieAEnded() {
	int sprite = g_engine->getSprite("TenierGeoA", 0, 0);
	GSprite *spriteObject = g_engine->getSpriteObject(sprite);

	spriteObject->getSurface()->setColorKey(0xFF00);
	spriteObject->getSurface()->setTransparent(1);

	Point position(_subjectSprite.getRect().left, _subjectSprite.getRect().top - 20);

	_overlaySprite.setSprite(&position, sprite);

	if (!_overlaySprite.isVisible())
		_overlaySprite.setVisible(true);

	Point messagePosition(390, 360);

	_sidneyMgr->showMessageBox(_sidneyFile->getString("GeometryTenier2", ""), 1, false, &messagePosition);
	_timer.setPeriod(4000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(34);
	_timer.start();
}

void AnalyseWindow::playTeniersMovieB() {
	_overlaySprite.hide();
	_movie.setMovie("TenierGeoB.avi", true);
	_movie.setTransparency(true, 0xFF00);

	if (!_movie.isVisible())
		_movie.setVisible(true);

	Notify notify(static_cast<GNotifyTarget *>(this), 35);

	_movie.play(false, notify);
}

void AnalyseWindow::onTeniersMovieBEnded() {
	int sprite = g_engine->getSprite("TenierGeoB", 0, 0);
	GSprite *spriteObject = g_engine->getSpriteObject(sprite);

	spriteObject->getSurface()->setColorKey(0xFF00);
	spriteObject->getSurface()->setTransparent(1);

	Point position(_subjectSprite.getRect().left, _subjectSprite.getRect().top - 20);

	_overlaySprite.setSprite(&position, sprite);

	if (!_overlaySprite.isVisible())
		_overlaySprite.setVisible(true);

	Point messagePosition(390, 360);

	_sidneyMgr->showMessageBox(_sidneyFile->getString("GeometryTenier3", ""), 1, false, &messagePosition);
	_timer.setPeriod(4000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(36);
	_timer.start();
}

void AnalyseWindow::showTeniersStageC() {
	int sprite = g_engine->getSprite("TenierGeoC", 0, 0);
	GSprite *spriteObject = g_engine->getSpriteObject(sprite);

	spriteObject->getSurface()->setColorKey(0xFF00);
	spriteObject->getSurface()->setTransparent(1);

	Point position(_subjectSprite.getRect().left, _subjectSprite.getRect().top - 20);

	_overlaySprite.setSprite(&position, sprite);

	if (!_overlaySprite.isVisible())
		_overlaySprite.setVisible(true);

	g_engine->getSoundMgr()->playSound2D(1, "SidButton2", 100.0f, false, 10, nullptr);

	Point messagePosition(390, 360);

	_sidneyMgr->showMessageBox(_sidneyFile->getString("GeometryTenier4", ""), 1, false, &messagePosition);
	_timer.setPeriod(4000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(37);
	_timer.start();
}

void AnalyseWindow::playTeniersMovieD() {
	_overlaySprite.hide();
	_movie.setMovie("TenierGeoD.avi", true);
	_movie.setTransparency(true, 0xFF00);

	if (!_movie.isVisible())
		_movie.setVisible(true);

	Notify notify(static_cast<GNotifyTarget *>(this), 38);

	_movie.play(false, notify);
}

void AnalyseWindow::finishGeometryAnalysis(int analysisType) {
	_sidneyMgr->popSidneyLock();

	int sprite;
	int flag;
	Point position;
	Point messagePosition(375, -1);

	switch (analysisType) {
	case 0:
		sprite = g_engine->getSprite("GeomParch1Final", 0, 0);
		g_engine->getSpriteObject(sprite)->getSurface()->setTransparent(1);
		position = Point(_subjectSprite.getRect().left, _subjectSprite.getRect().top);
		_overlaySprite.setSprite(&position, sprite);

		if (!_overlaySprite.isVisible())
			_overlaySprite.setVisible(true);

		if (_movie.isVisible())
			_movie.hide();

		_sidneyMgr->showMessageBox(_sidneyFile->getString("GeometryParch1", ""), 1, true, &messagePosition);
		_mapScreen->getMenu3()->disableButton(1);
		_mapScreen->addShapeFiles();
		g_engine->getApp()->getScoreMgr()->increaseScore(239);
		flag = 121;
		break;
	case 1:
		sprite = g_engine->getSprite("GeomParch2Final", 0, 0);
		g_engine->getSpriteObject(sprite)->getSurface()->setTransparent(1);
		position = Point(_subjectSprite.getRect().left, _subjectSprite.getRect().top);
		_overlaySprite.setSprite(&position, sprite);

		if (!_overlaySprite.isVisible())
			_overlaySprite.setVisible(true);

		if (_movie.isVisible())
			_movie.hide();

		_sidneyMgr->showMessageBox(_sidneyFile->getString("GeometryParch2", ""), 0, true, &messagePosition);
		_mapScreen->getMenu3()->disableButton(1);
		_mapScreen->addShapeFiles();
		g_engine->getApp()->getScoreMgr()->increaseScore(238);
		flag = 122;
		break;
	case 2:
		sprite = g_engine->getSprite("GeomPoussinFinal", 0, 0);
		g_engine->getSpriteObject(sprite)->getSurface()->setTransparent(1);
		position = Point(_subjectSprite.getRect().left - 10, _subjectSprite.getRect().top - 68);
		_overlaySprite.setSprite(&position, sprite);

		if (!_overlaySprite.isVisible())
			_overlaySprite.setVisible(true);

		if (_movie.isVisible())
			_movie.hide();

		_sidneyMgr->showMessageBox(_sidneyFile->getString("GeometryPous", ""), 1, true, &messagePosition);
		_mapScreen->getMenu3()->disableButton(1);
		_mapScreen->addShapeFiles();
		g_engine->getApp()->getScoreMgr()->increaseScore(278);
		flag = 123;
		break;
	case 3:
		sprite = g_engine->getSprite("GeomTenniersFinal", 0, 0);
		g_engine->getSpriteObject(sprite)->getSurface()->setTransparent(1);
		position = Point(_subjectSprite.getRect().left, _subjectSprite.getRect().top - 20);
		_overlaySprite.setSprite(&position, sprite);

		if (!_overlaySprite.isVisible())
			_overlaySprite.setVisible(true);

		if (_movie.isVisible())
			_movie.hide();

		messagePosition = Point(390, 360);
		_sidneyMgr->showMessageBox(_sidneyFile->getString("GeometryTenier5", ""), 1, true, &messagePosition);
		_sidneyMgr->queueMsg("02o2f2zq37", nullptr, 2, true, true);
		_mapScreen->getMenu3()->disableButton(1);
		flag = 124;
		break;
	default:
		return;
	}

	g_engine->getApp()->getFlagMgr()->setFlagTrue(flag);
}

void AnalyseWindow::startZoomAnalysis(int analysisType) {
	_sidneyMgr->pushSidneyLock();
	_analysisType = analysisType;

	Notify notify(static_cast<GNotifyTarget *>(this), 39);

	if (analysisType == 2) {
		_movie.setMovie("PoussinZoom.avi", true);
		_movie.setTransparency(true, 0xFF00);

		Point position(_subjectSprite.getRect().left - 10, _subjectSprite.getRect().top - 68);

		_movie.moveTo(&position);
	} else if (analysisType == 3) {
		_movie.setMovie("TenierZoom.avi", true);
		_movie.setTransparency(true, 0xFF00);

		Point position(_subjectSprite.getRect().left, _subjectSprite.getRect().top - 20);

		_movie.moveTo(&position);
	} else {
		return;
	}

	if (!_movie.isVisible())
		_movie.setVisible(true);

	_movie.play(false, notify);
}

void AnalyseWindow::finishZoomAnalysis() {
	if (_movie.isVisible())
		_movie.hide();

	_sidneyMgr->popSidneyLock();

	int32 subjectHeight = _subjectSprite.getRect().bottom - _subjectSprite.getRect().top;
	int32 subjectWidth = _subjectSprite.getRect().right - _subjectSprite.getRect().left;
	int32 subjectLeft = _subjectSprite.getRect().left;
	int32 subjectTop = _subjectSprite.getRect().top;
	int score;

	if (_analysisType == 2) {
		_zoomWindow.setContent(g_engine->getSprite("Poussin_Zoom", 0, 0), _sidneyFile->getString("SaveArcadia", ""));
		score = 276;
	} else if (_analysisType == 3) {
		_zoomWindow.setContent(g_engine->getSprite("Teniers_Zoom", 0, 0), _sidneyFile->getString("GetVerse", ""));
		score = 277;
	} else {
		return;
	}

	int32 zoomWidth = _zoomWindow.getRect().right - _zoomWindow.getRect().left;
	int32 zoomHeight = _zoomWindow.getRect().bottom - _zoomWindow.getRect().top;
	Point position(subjectLeft + (subjectWidth - zoomWidth) / 2, subjectTop + (subjectHeight - zoomHeight) / 2);

	_zoomWindow.moveTo(&position);

	if (!_zoomWindow.isVisible())
		_zoomWindow.setVisible(true);

	g_engine->getApp()->getScoreMgr()->increaseScore(score);
}

void AnalyseWindow::startParchment2Zoom() {
	_sidneyMgr->pushSidneyLock();
	_movie.setMovie("Parch2Zoom.avi", true);
	_movie.setTransparency(true, 0xFF00);

	Point position(_subjectSprite.getRect().left, _subjectSprite.getRect().top);

	_movie.moveTo(&position);

	if (!_movie.isVisible())
		_movie.setVisible(true);

	Notify notify(static_cast<GNotifyTarget *>(this), 40);

	_movie.play(false, notify);
}

void AnalyseWindow::finishParchment2Zoom() {
	if (_movie.isVisible())
		_movie.hide();

	_sidneyMgr->popSidneyLock();
	g_engine->getApp()->getScoreMgr()->increaseScore(240);
	_sidneyMgr->queueMsg("02oev2z4L1", nullptr, 1, true, true);
	_zoomWindow.setUseOkButton(true);
	_zoomWindow.setContent(g_engine->getSprite("Zion_Rot", 0, 0), _sidneyFile->getString("RotateParch2", ""));

	int32 subjectWidth = _subjectSprite.getRect().right - _subjectSprite.getRect().left;
	int32 subjectHeight = _subjectSprite.getRect().bottom - _subjectSprite.getRect().top;
	int32 zoomWidth = _zoomWindow.getRect().right - _zoomWindow.getRect().left;
	int32 zoomHeight = _zoomWindow.getRect().bottom - _zoomWindow.getRect().top;
	Point position(_subjectSprite.getRect().left + (subjectWidth - zoomWidth) / 2, _subjectSprite.getRect().top + (subjectHeight - zoomHeight) / 2);

	_zoomWindow.moveTo(&position);

	if (!_zoomWindow.isVisible())
		_zoomWindow.setVisible(true);

	_zoomWindow.setUseOkButton(false);
}

void AnalyseWindow::onNotifyTarget(int code) {
	if (code > 35) {
		switch (code) {
		case 36:
			showTeniersStageC();
			return;
		case 37:
			playTeniersMovieD();
			return;
		case 38:
			finishGeometryAnalysis(_analysisType);
			return;
		case 39:
			finishZoomAnalysis();
			break;
		case 40:
			finishParchment2Zoom();
			break;
		default:
			break;
		}
	} else {
		if (code == 35) {
			onTeniersMovieBEnded();
			return;
		}

		if (code == 3) {
			if (_zoomWindow.isVisible())
				_zoomWindow.hide();

			if (_analysisType == 2)
				_mapScreen->saveArcadiaFile();
			else if (_analysisType == 3)
				_mapScreen->retrieveVerse();
		} else {
			if (code <= 3)
				return;

			if (code > 5) {
				if (code != 32) {
					if (code == 33)
						onTeniersMovieAEnded();
					else if (code == 34)
						playTeniersMovieB();

					return;
				}

				finishGeometryAnalysis(_analysisType);
				return;
			}

			if (_zoomWindow.isVisible())
				_zoomWindow.hide();
		}
	}
}

void AnalyseWindow::setSubjectSprite(const char *name) {
	const Point &origin = _sidneyMgr->getOrigin();
	Point position(origin.x + 10, origin.y + 50);

	if (!strcmp(name, "Poussin"))
		position.y = origin.y + 106;

	_subjectSprite.setSprite(&position, g_engine->getSprite(name, 0, 0));

	if (!_subjectSprite.isVisible())
		_subjectSprite.setVisible(true);
}

void AnalyseWindow::hideOverlay() {
	if (_overlaySprite.isVisible())
		_overlaySprite.hide();
}

void AnalyseWindow::hide() {
	if (_movie.isVisible())
		_movie.hide();

	if (_overlaySprite.isVisible())
		_overlaySprite.hide();

	setVisible(false);
}

void AnalyseWindow::hideIfVisible() {
	if (_movie.isVisible())
		_movie.hide();

	if (_overlaySprite.isVisible())
		_overlaySprite.hide();

	if (_visible)
		hide();
}

AnagramWindow::AnagramWindow() : ParentControl(), GNotifyTarget(), _numCharacters(0), _totalNumCharacters(0), _curAddWord(1), _scramble(false), _curSelectWord(-1), _curFinalChar(0), _solutionInProgress(false), _withSUM(false), _numSelect(0), _selectArea(nullptr), _anagramCode(0), _file(nullptr), _parent(nullptr), _sidneyMgr(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("AnagramWindow", this);

	for (int i = 0; i < 161; i++)
		_selectWordsStatus[i] = false;

	for (int i = 0; i < 4; i++) {
		_finalPosns[i] = 0;
		_finalScramble[i] = false;
	}

	for (int i = 0; i < 21; i++)
		_charsStatus[i] = false;

	for (int i = 0; i < 21; i++) {
		_characters.push_back(new TextControl());
		_charTimer.push_back(new Timer());
	}

	for (int i = 0; i < 10; i++) {
		_lines.push_back(new SpriteControl());
		_selectedWords.push_back(new TextControl());
	}

	for (int i = 0; i < 8; i++)
		_instructions.push_back(new TextControl());

	addChildFirst(&_titleBar, true);
	addChildFirst(&_selectPanel, true);
	addChildFirst(&_phrasePanel, true);
	addChildFirst(&_bottomPanel, true);
	addChildFirst(&_phraseLabel, true);
	addChildFirst(&_eraseButton, true);
	addChildFirst(&_exitButton, true);
	addChildFirst(&_titleText, true);
	addChildFirst(&_parsingText, true);
	_timer.setParent(this);

	for (int i = 0; i < 21; i++)
		_charTimer[i]->setParent(this);
}

AnagramWindow::AnagramWindow(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _numCharacters(0), _totalNumCharacters(0), _curAddWord(0), _scramble(false), _curSelectWord(0), _curFinalChar(0), _solutionInProgress(false), _withSUM(false), _numSelect(0), _titleBar(dynamicCtor), _selectArea(nullptr), _selectPanel(dynamicCtor), _phrasePanel(dynamicCtor), _bottomPanel(dynamicCtor), _selectLabel(dynamicCtor), _phraseLabel(dynamicCtor), _eraseButton(dynamicCtor), _exitButton(dynamicCtor), _titleText(dynamicCtor), _parsingText(dynamicCtor), _builtStringText(dynamicCtor), _anagramCode(0), _timer(dynamicCtor), _file(nullptr), _parent(nullptr), _sidneyMgr(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("AnagramWindow", this);

	for (int i = 0; i < 161; i++)
		_selectWordsStatus[i] = false;

	for (int i = 0; i < 4; i++) {
		_finalPosns[i] = 0;
		_finalScramble[i] = false;
	}

	for (int i = 0; i < 21; i++)
		_charsStatus[i] = false;
}

AnagramWindow::~AnagramWindow() {
	ClassInfo::unregisterObject("AnagramWindow", this);

	for (uint32 i = 0; i < _characters.size(); i++)
		delete _characters[i];

	_characters.clear();

	for (uint32 i = 0; i < _lines.size(); i++)
		delete _lines[i];

	_lines.clear();

	for (uint32 i = 0; i < _instructions.size(); i++)
		delete _instructions[i];

	_instructions.clear();

	for (uint32 i = 0; i < _selectedWords.size(); i++)
		delete _selectedWords[i];

	_selectedWords.clear();

	for (uint32 i = 0; i < _charTimer.size(); i++)
		delete _charTimer[i];

	_charTimer.clear();
	delete _selectArea;
}

ClassInfo *AnagramWindow::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("AnagramWindow", 1, 5076, 500, reinterpret_cast<CreateInstanceFunction>(&AnagramWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&AnagramWindow::serializeFieldsCallback), nullptr, 2, parents);
}

void *AnagramWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AnagramWindow", kInstanceKindHeap);
}

void AnagramWindow::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

AnagramWindow *AnagramWindow::createInstance() {
	return new AnagramWindow(0);
}

void AnagramWindow::serializeFieldsCallback(AnagramWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnagramWindow::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistString(persist, "mParseString", &_parseString);
	Persist::persistValue(persist, "mNumCharacters", &_numCharacters, &defaultZero);
	Persist::persistValue(persist, "mTotalNumCharacters", &_totalNumCharacters);
	Persist::persistValue(persist, "mCurAddWord", &_curAddWord);
	Persist::persistBool(persist, "mScramble", &_scramble);
	Persist::persistString(persist, "mBuiltString", &_builtString);
	Persist::persistValue(persist, "mCurSelectWord", &_curSelectWord);
	persist->persistStringRange("mWords", _words, _words + 10, 1);
	persist->persistStringRange("mTranslation", _translation, _translation + 10, 1);
	persist->persistStringRange("mSelectWords", _selectWords, _selectWords + 161, 1);
	persist->persistBoolRange("mSelectWordsStatus", _selectWordsStatus, _selectWordsStatus + 161, 1);
	persist->serializeIntVectorRange("mFinalPosns", _finalPosns, _finalPosns + 4, 1);
	Persist::persistValue(persist, "mCurFinalChar", &_curFinalChar);
	persist->persistBoolRange("mFinalScramble", _finalScramble, _finalScramble + 4, 1);
	Persist::persistBool(persist, "mSolutionInProgress", &_solutionInProgress);
	Persist::persistBool(persist, "mWithSUM", &_withSUM);
	Persist::persistValue(persist, "mNumSelect", &_numSelect);
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "AnagramWindow");
	persist->persistInstanceReference("mpSelectArea", (void **)&_selectArea, ClassInfo::findByName("SidneyListBox"));
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "AnagramWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "AnagramWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "AnagramWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "AnagramWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "AnagramWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "AnagramWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "AnagramWindow");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "AnagramWindow");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "AnagramWindow");
	persist->persistPointerDeque("mCharacters", &_characters, false, "TextControl");
	persist->persistBoolRange("mCharsStatus", _charsStatus, _charsStatus + 21, 1);
	persist->persistPointerDeque("mLines", &_lines, false, "SpriteControl");
	persist->persistPointerDeque("mInstructions", &_instructions, false, "TextControl");
	persist->persistPointerDeque("mSelectedWords", &_selectedWords, false, "TextControl");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "AnagramWindow");
	Persist::persistValue(persist, "mAnagramCode", &_anagramCode);
	persist->comment("member: type=%s, owner type=%s", "Timer", "AnagramWindow");
	persist->persistPointerDeque("mCharTimer", &_charTimer, false, "Timer");
	persist->persistInstanceReference("mpFile", (void **)&_file, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyMapScreen"));
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
}

void AnagramWindow::setup() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	if (flagMgr->isFlagSet(118)) {
		_withSUM = true;
		_numSelect = 161;
		_parseString = _sidneyFile->getString("ArcadiaText", "");
	} else {
		_withSUM = false;
		_numSelect = 36;
		_parseString = _sidneyFile->getString("ArcadiaText2", "");
	}

	flagMgr->setFlagTrue(120);

	for (int i = 0; i < 21; i++)
		_charsStatus[i] = true;

	for (int i = 0; i < _numSelect; i++)
		_selectWordsStatus[i] = true;

	Rect windowRect(0, 0, 600, 319);

	setRect(&windowRect);

	Rect titleBarRect(0, 0, 600, 62);

	_titleBar.setRect(&titleBarRect);
	_titleBar.setVisible(true);
	_titleText.setFontByName("sid_text_14");
	_titleText.setText(_sidneyFile->getString("AnagramTitle", "").c_str());

	Point position(15, 9);

	_titleText.moveTo(&position);
	_titleText.setVisible(true);

	Common::String parsingString = _sidneyFile->getString("Parsing", "") + " " + _parseString;

	_parsingText.setFontByName("sid_text_14");
	_parsingText.setText(parsingString.c_str());
	position = Point(162, 9);
	_parsingText.moveTo(&position);
	_parsingText.setVisible(true);

	int32 parseIndex = 0;
	int32 characterIndex = 0;
	int32 characterX = 88;
	int32 parseLength = _parseString.size();

	while (parseIndex < parseLength) {
		Common::String letter(_parseString.c_str() + parseIndex, 1);

		if (letter[0] == ' ') {
			parseIndex++;
			continue;
		}

		letter.toUppercase();
		_characters[characterIndex]->setFontByName("sid_text_14");
		_characters[characterIndex]->setText(letter.c_str());
		position = Point(characterX, 34);
		_characters[characterIndex]->moveTo(&position);
		_characters[characterIndex]->setVisible(true);
		addChildFirst(_characters[characterIndex], true);
		parseIndex++;
		characterIndex++;
		characterX += 20;
	}

	_numCharacters = characterIndex;
	_totalNumCharacters = parseLength;

	Rect selectAreaRect(0, 61, 184, 232);

	_selectArea = new SidneyListBox(&selectAreaRect);

	GNotifyTarget *target = static_cast<GNotifyTarget *>(this);

	_selectArea->init(target, false, nullptr, 0, nullptr);
	_selectArea->setLeftMargin(15);
	_selectArea->setTopMargin(24);
	_selectArea->setListBoxId(500);
	_selectArea->setVisible(true);
	addChildFirst(_selectArea, true);
	_selectLabel.setFontByName("sid_pdn_10_ul");
	_selectLabel.setBorderWidth(8);
	_selectLabel.setCentering(1, 0, 1, 0);

	Rect selectLabelRect(0, 61, 60, 75);

	_selectLabel.setRect(&selectLabelRect);
	_selectLabel.setText(_sidneyFile->getString("SelectText", "").c_str());
	_selectLabel.setVisible(true);
	addChildBefore(_selectArea, &_selectLabel, true);

	Rect selectPanelRect(184, 61, 600, 232);

	_selectPanel.setRect(&selectPanelRect);
	_selectPanel.setVisible(true);

	int32 instructionY = 69;

	for (int i = 0; i < 8; i++) {
		_instructions[i]->setFontByName("sid_text_14");
		position = Point(194, instructionY);
		_instructions[i]->moveTo(&position);
		addChildFirst(_instructions[i], true);

		if (i)
			instructionY += 20;
		else
			instructionY += 12;
	}

	Rect phrasePanelRect(0, 231, 600, 292);

	_phrasePanel.setRect(&phrasePanelRect);
	_phrasePanel.setVisible(true);
	_phraseLabel.setFontByName("sid_pdn_10_ul");
	_phraseLabel.setBorderWidth(8);
	_phraseLabel.setCentering(1, 0, 1, 0);

	Rect phraseLabelRect(0, 231, 160, 245);

	_phraseLabel.setRect(&phraseLabelRect);
	_phraseLabel.setText(_sidneyFile->getString("PhraseText", "").c_str());
	_phraseLabel.setVisible(true);

	for (int i = 0; i < 10; i++) {
		_selectedWords[i]->setFontByName("sid_text_14");
		addChildFirst(_selectedWords[i], true);
	}

	_builtStringText.setFontByName("sid_text_14");
	position = Point(28, 273);
	_builtStringText.moveTo(&position);
	_builtStringText.setVisible(true);
	addChildFirst(&_builtStringText, true);

	int32 lineX = 28;
	int lineSprite = g_engine->getSprite("s_box_top", 0, 0);
	Point lineSize(40, 1);

	g_engine->resizeSprite(lineSprite, &lineSize, false);

	for (int i = 0; i < 10; i++) {
		position = Point(lineX, 264);
		_lines[i]->setSprite(&position, lineSprite);
		_lines[i]->setVisible(true);
		addChildFirst(_lines[i], true);
		lineX += 50;
	}

	Rect bottomPanelRect(0, 291, 600, 319);

	_bottomPanel.setRect(&bottomPanelRect);
	_bottomPanel.setVisible(true);

	SidneyButtonSpec spec;

	spec.origin = Point(10, 299);
	spec.text = _sidneyFile->getString("EraseButton", "");
	spec.width = 60;
	spec.commandId = 1;
	_eraseButton.init(&spec, target);
	_eraseButton.setActive(false);
	spec.origin = Point(83, 299);
	spec.text = _sidneyFile->getString("ExitButton", "");
	spec.width = 60;
	spec.commandId = 50;
	_exitButton.init(&spec, static_cast<GNotifyTarget *>(_parent));
	_sidneyMgr->pushSidneyLock();
	_timer.setPeriod(2000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(6);
	_timer.start();
}

void AnagramWindow::beginWordReveal() {
	startScramble();
	_timer.setPeriod(4000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(7);
	_timer.start();
}

void AnagramWindow::addNextWord() {
	Common::String key;

	if (_withSUM)
		key = Common::String::format("Word%d", _curAddWord);
	else
		key = Common::String::format("WordB%d", _curAddWord);

	_selectArea->addTextItem(_sidneyFile->getString(key.c_str(), "").c_str(), nullptr, 0);
	_selectWords[_curAddWord - 1] = _sidneyFile->getString(key.c_str(), "");

	if (_curAddWord >= _numSelect) {
		endWordReveal();
	} else {
		_timer.setPeriod(_numSelect >= 161 ? 125 : 250);
		_timer.getNotify()->setTarget(getHandle());
		_timer.getNotify()->setCode(7);
		_timer.start();
		_curAddWord++;
	}
}

void AnagramWindow::endWordReveal() {
	_scramble = false;

	for (int32 i = 0; i < _numCharacters; i++) {
		Timer *timer = _charTimer[i];

		timer->getNotify()->setTarget(0);
		timer->getNotify()->setCode(0);
		timer->setPeriod(0);
		timer->stop();
	}

	int32 parseIndex = 0;
	int32 characterIndex = 0;

	while (parseIndex < (int32)_parseString.size()) {
		Common::String letter(_parseString.c_str() + parseIndex, 1);

		if (letter[0] == ' ') {
			parseIndex++;
			continue;
		}

		letter.toUppercase();
		_characters[characterIndex]->setText(letter.c_str());
		_characters[characterIndex]->invalidate();
		parseIndex++;
		characterIndex++;
	}

	g_engine->getApp()->getGenerics()->stopSound("SidAnagramScramble");
	_instructions[2]->setText(_sidneyFile->getString("SelectMsg", "").c_str());
	_instructions[2]->setVisible(true);
	_sidneyMgr->popSidneyLock();
}

void AnagramWindow::startScramble() {
	_scramble = true;

	for (int32 i = 0; i < _numCharacters; i++) {
		Timer *timer = _charTimer[i];

		timer->setPeriod(100 - (int64)((double)g_engine->getRandomValue() * 0.000030518509 * -301.0));
		timer->getNotify()->setTarget(getHandle());
		timer->getNotify()->setCode(i + 100);
		timer->start();
	}

	g_engine->getSoundMgr()->playSound2D(1, "SidAnagramScramble", 100.0f, true, 10, nullptr);
}

void AnagramWindow::scrambleCharacter(int charIndex) {
	char letter = ' ';

	while (letter == ' ') {
		uint32 index = (uint32)(int64)((double)g_engine->getRandomValue() * 0.000030518509 * (double)_totalNumCharacters);

		if (index > _parseString.size()) {
			warning("AnagramWindow::scrambleCharacter(): letter index %u is out of range", index);
			letter = '\0';
		} else {
			letter = toupper(_parseString.c_str()[index]);
		}
	}

	Common::String text;

	if (letter)
		text = Common::String(&letter, 1);

	_characters[charIndex]->setText(text.c_str());
	_characters[charIndex]->invalidate();

	Timer *timer = _charTimer[charIndex];

	timer->setPeriod(100 - (int64)((double)g_engine->getRandomValue() * 0.000030518509 * -301.0));
	timer->getNotify()->setTarget(getHandle());
	timer->getNotify()->setCode(charIndex + 100);
	timer->start();
}

void AnagramWindow::scrambleFinalCharacter(int charIndex) {
	const char *letters = "IESU";
	char letter = letters[(int64)((double)g_engine->getRandomValue() * 0.000030518509 * 4.0)];
	Common::String text;

	if (letter)
		text = Common::String(&letter, 1);

	_characters[charIndex]->setText(text.c_str());
	_characters[charIndex]->invalidate();

	Timer *timer = _charTimer[charIndex];

	timer->setPeriod(100 - (int64)((double)g_engine->getRandomValue() * 0.000030518509 * -301.0));
	timer->getNotify()->setTarget(getHandle());
	timer->getNotify()->setCode(charIndex + 200);
	timer->start();
}

void AnagramWindow::pickWord(const Common::String &text) {
	if (text.empty()) {
		warning("AnagramWindow::pickWord(): the word is empty");
		return;
	}

	if (_curSelectWord + 1 >= 10) {
		warning("AnagramWindow::pickWord(): there is no room for another word");
		return;
	}

	if (_curSelectWord < 0)
		_eraseButton.setActive(true);

	_curSelectWord++;

	Common::String word;
	Common::String translation;
	bool inWord = true;
	uint32 length = text.size();

	if (length != 1) {
		uint32 index = 0;

		do {
			if (inWord) {
				if (text[index] == '(') {
					if (index > 0)
						word.erase(index - 1, Common::String::npos);

					inWord = false;
				} else {
					word += text[index];
				}
			} else {
				translation += text[index];
			}

			index++;
		} while (index < length - 1);
	}

	_words[_curSelectWord] = word;
	_translation[_curSelectWord] = translation;

	TextControl *selected = _selectedWords[_curSelectWord];

	selected->setText(word.c_str());

	Point size;

	selected->getRect().getSize(&size);

	Point position(_rect.left + 50 * _curSelectWord + (40 - size.x) / 2 + 28, _rect.top + 251);

	selected->moveTo(&position);
	selected->setVisible(true);
	_builtString += translation + " ";
	_builtStringText.setText(_builtString.c_str());
	_builtStringText.invalidate();
	consumeWordLetters();

	if (_withSUM && hasSolutionWords() && !_solutionInProgress) {
		_sidneyMgr->pushSidneyLock();
		_solutionInProgress = true;
		_eraseButton.setActive(false);
		_instructions[3]->setText(_sidneyFile->getString("CheckingMsg", "").c_str());
		_instructions[3]->setVisible(true);
		startFinalScramble();
	} else if (!areAllCharactersUsed() || _solutionInProgress) {
		if (isDeadEnd() && !_solutionInProgress) {
			_sidneyMgr->pushSidneyLock();
			_solutionInProgress = true;
			_instructions[3]->setText(_sidneyFile->getString("CheckingMsg", "").c_str());
			_instructions[3]->setVisible(true);
			scheduleNoMatchMessage();
		}
	} else {
		_sidneyMgr->queueMsg("02oft2zbc1", nullptr, 1, true, true);
	}
}

void AnagramWindow::eraseLastWord() {
	if (_curSelectWord < 0) {
		warning("AnagramWindow::eraseLastWord(): there is no word to erase");
		return;
	}

	_instructions[3]->stopBlinkAndHide();
	_instructions[4]->stopBlinkAndHide();
	_instructions[5]->stopBlinkAndHide();
	_selectedWords[_curSelectWord]->hide();

	if (_curSelectWord)
		_builtString.erase(_builtString.size() - 1 - _translation[_curSelectWord].size(), _builtString.size() - 1);
	else
		_builtString.erase(0, Common::String::npos);

	_builtStringText.setText(_builtString.c_str());
	_builtStringText.invalidate();
	restoreWordLetters();
	_words[_curSelectWord].clear();
	_curSelectWord--;

	if (_curSelectWord < 0)
		_eraseButton.setActive(false);
}

bool AnagramWindow::hasSolutionWords() {
	Common::String solutions[3];

	solutions[0] = stripTranslation(_selectWords[40]);
	solutions[1] = stripTranslation(_selectWords[12]);
	solutions[2] = stripTranslation(_selectWords[146]);

	for (int i = 0; i < 3; i++) {
		bool found = false;

		for (int j = 0; j < 3; j++) {
			if (Gk3Engine::stringsEqual(_words[i].c_str(), solutions[j].c_str(), Gk3Engine::kNoStringLimit)) {
				found = true;
				break;
			}
		}

		if (!found)
			return false;
	}

	return true;
}

bool AnagramWindow::areAllCharactersUsed() {
	int remaining = 0;

	for (int32 i = 0; i < _numCharacters; i++) {
		if (_charsStatus[i])
			remaining++;
	}

	return remaining <= 0;
}

bool AnagramWindow::isDeadEnd() {
	int remainingCharacters = 0;
	int remainingWords = 0;

	for (int32 i = 0; i < _numCharacters; i++) {
		if (_charsStatus[i])
			remainingCharacters++;
	}

	for (int32 i = 0; i < _numSelect; i++) {
		if (_selectWordsStatus[i])
			remainingWords++;
	}

	return remainingCharacters <= 2 || !remainingWords;
}

void AnagramWindow::startFinalScramble() {
	int32 found = 0;

	for (int32 i = 0; i < _numCharacters; i++) {
		if (_charsStatus[i]) {
			if (found < 4)
				_finalPosns[found] = i;
			else
				warning("AnagramWindow::startFinalScramble(): there are more than four unused letters");

			found++;
		}
	}

	for (int i = 0; i < 4; i++) {
		_finalScramble[i] = true;

		int32 position = _finalPosns[i];

		if (position < 0 || position >= 21) {
			warning("AnagramWindow::startFinalScramble(): letter position %d is out of range", position);
			continue;
		}

		Timer *timer = _charTimer[position];

		timer->setPeriod(100 - (int64)((double)g_engine->getRandomValue() * 0.000030518509 * -301.0));
		timer->getNotify()->setTarget(getHandle());
		timer->getNotify()->setCode(position + 200);
		timer->start();
	}

	g_engine->getSoundMgr()->playSound2D(1, "SidAnagramScramble", 100.0f, true, 10, nullptr);
	_timer.setPeriod(5000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(8);
	_timer.start();
	SidneyMgr::setZodiacFlag(102);
}

void AnagramWindow::scheduleNoMatchMessage() {
	_timer.setPeriod(3000);
	_timer.getNotify()->setTarget(getHandle());
	_timer.getNotify()->setCode(14);
	_timer.start();
}

void AnagramWindow::settleFinalCharacter() {
	int current = _curFinalChar;
	int32 position = _finalPosns[current];

	_finalScramble[current] = false;

	Timer *timer = _charTimer[position];

	timer->getNotify()->setTarget(0);
	timer->getNotify()->setCode(0);
	timer->setPeriod(0);
	timer->stop();

	char letter = "IESU"[_curFinalChar];
	Common::String text;

	if (letter)
		text = Common::String(&letter, 1);

	_characters[position]->setText(text.c_str());
	_characters[position]->invalidate();

	if (_curFinalChar >= 3) {
		g_engine->getApp()->getGenerics()->stopSound("SidAnagramScramble");
		_instructions[4]->setText(_sidneyFile->getString("MatchMsg", "").c_str());
		_instructions[4]->setVisible(true);
		_timer.setPeriod(2000);
		_timer.getNotify()->setTarget(getHandle());
		_timer.getNotify()->setCode(9);
		_timer.start();
	} else {
		Notify notify(static_cast<GNotifyTarget *>(this), 8);

		_timer.setPeriod(1500);
		_timer.getNotify()->assignFrom(&notify);
		_timer.start();
		_curFinalChar++;
	}
}

void AnagramWindow::consumeWordLetters() {
	Common::String word = _words[_curSelectWord];

	word.toUppercase();

	for (uint32 i = 0; i < word.size(); i++) {
		for (int32 k = 0; k < _numCharacters; k++) {
			const Common::String &text = _characters[k]->getText();
			char letter = text.empty() ? '\0' : text[0];

			if (word[i] == letter && _charsStatus[k]) {
				_characters[k]->setFontByName("sid_text_14_ul");
				_characters[k]->invalidate();
				_charsStatus[k] = false;
				break;
			}
		}
	}

	for (int32 w = 0; w < _numSelect; w++) {
		if (!_selectWordsStatus[w])
			continue;

		Common::String stripped = stripTranslation(_selectWords[w]);

		stripped.toUppercase();

		uint32 position = 0;

		while (position < stripped.size()) {
			if (stripped[position] == ' ') {
				position++;
				continue;
			}

			int32 needed = 1;

			for (uint32 j = position + 1; j < stripped.size(); j++) {
				if (stripped[j] == stripped[position])
					needed++;
			}

			int32 available = 0;

			for (int32 k = 0; k < _numCharacters; k++) {
				const Common::String &text = _characters[k]->getText();
				char letter = text.empty() ? '\0' : text[0];

				if (stripped[position] == letter && _charsStatus[k])
					available++;
			}

			if (available < needed) {
				removeSelectWord(_selectWords[w]);
				_selectWordsStatus[w] = false;
				break;
			}

			position++;
		}
	}
}

void AnagramWindow::restoreWordLetters() {
	Common::String word = _words[_curSelectWord];

	word.toUppercase();

	for (uint32 i = 0; i < word.size(); i++) {
		for (int32 k = 0; k < _numCharacters; k++) {
			const Common::String &text = _characters[k]->getText();
			char letter = text.empty() ? '\0' : text[0];

			if (word[i] == letter && !_charsStatus[k]) {
				_characters[k]->setFontByName("sid_text_14");
				_characters[k]->invalidate();
				_charsStatus[k] = true;
				break;
			}
		}
	}

	_selectArea->clear(171);

	for (int32 w = 0; w < _numSelect; w++) {
		Common::String stripped = stripTranslation(_selectWords[w]);

		stripped.toUppercase();

		uint32 position = 0;
		bool fits = true;

		while (position < stripped.size()) {
			if (stripped[position] == ' ') {
				position++;
				continue;
			}

			int32 needed = 1;

			for (uint32 j = position + 1; j < stripped.size(); j++) {
				if (stripped[j] == stripped[position])
					needed++;
			}

			int32 available = 0;

			for (int32 k = 0; k < _numCharacters; k++) {
				const Common::String &text = _characters[k]->getText();
				char letter = text.empty() ? '\0' : text[0];

				if (stripped[position] == letter && _charsStatus[k])
					available++;
			}

			if (available < needed) {
				fits = false;
				break;
			}

			position++;
		}

		if (fits) {
			_selectArea->addTextItem(_selectWords[w].c_str(), nullptr, 0);
			_selectWordsStatus[w] = true;
		}
	}
}

Common::String AnagramWindow::stripTranslation(const Common::String &text) {
	Common::String result;
	uint32 index = 0;

	while (index < text.size() && text[index] != '(') {
		result += text[index];
		index++;
	}

	if (index >= text.size()) {
		warning("AnagramWindow::stripTranslation(): there is no parenthesis in '%s'", text.c_str());
		return text;
	}

	if (index == 0) {
		warning("AnagramWindow::stripTranslation(): the parenthesis is the first character of '%s'", text.c_str());
		return result;
	}

	result.erase(index - 1, Common::String::npos);
	return result;
}

void AnagramWindow::removeSelectWord(const Common::String &text) {
	_selectArea->removeItemByText(text.c_str());
	_selectArea->setScrollPosition(0);
}

void AnagramWindow::onNotifyTarget(int code) {
	if (code >= 100 && code < _numCharacters + 100 && _scramble)
		scrambleCharacter(code - 100);

	if (code >= 200 && code < _numCharacters + 200) {
		int index = 0;

		do {
			if (code - 200 == _finalPosns[index])
				break;

			index++;
		} while (index < 4);

		bool finalScramble = (index < 4) ? _finalScramble[index] : _solutionInProgress;

		if (finalScramble)
			scrambleFinalCharacter(code - 200);
	}

	if (code >= 500 && code < 699) {
		TextControl *selected = static_cast<TextControl *>(_selectArea->getSelectedControl());

		if (!selected) {
			warning("AnagramWindow::onNotifyTarget(): there is no selected word");
		} else {
			Common::String text = selected->getText();

			pickWord(text);
		}
	}

	if (code > 10) {
		if (code == 11) {
			_instructions[6]->setText(_sidneyFile->getString("RebusMsg", "").c_str());
			_instructions[6]->setVisible(true);
			_timer.setPeriod(2000);
			_timer.getNotify()->setTarget(getHandle());
			_timer.getNotify()->setCode(12);
		} else if (code == 12) {
			_instructions[7]->setText(_sidneyFile->getString("TransMsg", "").c_str());
			_instructions[7]->setVisible(true);
			_timer.setPeriod(2000);
			_timer.getNotify()->setTarget(getHandle());
			_timer.getNotify()->setCode(13);
		} else {
			if (code == 13) {
				_sidneyMgr->popSidneyLock();
				g_engine->getApp()->getScoreMgr()->increaseScore(334);
				_sidneyMgr->queueMsg("02OFT2ZRNA", nullptr, 1, true, true);
				return;
			}

			if (code != 14) {
				if (code == 15) {
					_solutionInProgress = false;
					_sidneyMgr->popSidneyLock();

					if (_withSUM) {
						_instructions[5]->setText(_sidneyFile->getString("TryAgain", "").c_str());
						_instructions[5]->setVisible(true);
					} else {
						_sidneyMgr->queueMsg("02OFT2ZRO4", nullptr, 1, true, true);
					}
				}

				return;
			}

			_instructions[4]->setText(_sidneyFile->getString("NoMatchMsg", "").c_str());
			_instructions[4]->setVisible(true);
			_timer.setPeriod(2000);
			_timer.getNotify()->setTarget(getHandle());
			_timer.getNotify()->setCode(15);
		}

		_timer.start();
		return;
	}

	if (code == 10) {
		if (!Gk3Engine::stringsEqualIgnoreCase(_words[1].c_str(), stripTranslation(_selectWords[1]).c_str()))
			_words[1].toLowercase();

		if (!Gk3Engine::stringsEqualIgnoreCase(_words[2].c_str(), stripTranslation(_selectWords[1]).c_str()))
			_words[2].toLowercase();

		Common::String message = Common::String::format(_sidneyFile->getString("CorrectMsg", "").c_str(), _words[0].c_str(), _words[1].c_str(), _words[2].c_str());

		_instructions[5]->setText(message.c_str());
		_instructions[5]->setVisible(true);
		_timer.setPeriod(2000);
		_timer.getNotify()->setTarget(getHandle());
		_timer.getNotify()->setCode(11);
		_timer.start();
		return;
	}

	if (code == 1) {
		eraseLastWord();
		return;
	}

	if (code != 6) {
		if (code == 7) {
			addNextWord();
			return;
		}

		if (code == 8) {
			settleFinalCharacter();
			return;
		}

		if (code != 9)
			return;

		pickWord(_sidneyFile->getString("FinalWord", ""));
		_timer.setPeriod(2000);
		_timer.getNotify()->setTarget(getHandle());
		_timer.getNotify()->setCode(10);
		_timer.start();
		return;
	}

	_instructions[0]->setText(_sidneyFile->getString("LatinMsg", "").c_str());
	_instructions[0]->setVisible(true);
	_instructions[1]->setText(_sidneyFile->getString("Latin2Msg", "").c_str());
	_instructions[1]->setVisible(true);
	beginWordReveal();
}

void AnagramWindow::setParent(SidneyMapScreen *mapScreen) {
	_parent = mapScreen;
}

void AnagramWindow::setSidneyMgr(SidneyMgr *sidneyMgr) {
	_sidneyMgr = sidneyMgr;
}

void AnagramWindow::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

} // End of namespace Gk3
