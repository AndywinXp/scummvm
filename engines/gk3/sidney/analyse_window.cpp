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

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/config/config_file.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/score_mgr.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/analyse_window.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const Point kOriginPoint(0, 0);

AnalyseWindow::AnalyseWindow() : ParentControl(), GNotifyTarget(), _mapScreen(nullptr), _movie(&kOriginPoint), _analysisType(0) {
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
}

AnalyseWindow::~AnalyseWindow() {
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

} // End of namespace Gk3
