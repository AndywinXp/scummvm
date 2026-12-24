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
#include "gk3/events/events.h"
#include "gk3/game/game_state.h"
#include "gk3/game/stage.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/movie_control.h"
#include "gk3/interface/movie_layer.h"
#include "gk3/interface/text_controls.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/video/movie.h"

namespace Gk3 {

MovieControl::MovieControl(const Point *position) : Control(pointerTo(Rect(position->x, position->y, position->x, position->y))), GNotifyTarget(), _movie(nullptr), _sizeToMovie(true), _hasTransparency(false), _transparentColor(0xF800F8), _deleteMovieOnStop(true) {
	ClassInfo::registerObject("MovieControl", this);

	_extNotify.setAutoSend(false);
}

MovieControl::MovieControl(int dynamicCtor) : Control(dynamicCtor), GNotifyTarget(dynamicCtor), _movie(nullptr), _sizeToMovie(false), _hasTransparency(false), _transparentColor(0), _deleteMovieOnStop(false) {
	ClassInfo::registerObject("MovieControl", this);
}

MovieControl::~MovieControl() {
	ClassInfo::unregisterObject("MovieControl", this);

	releaseMovie();
	_extNotify.postAndAssign(nullptr);
}

ClassInfo *MovieControl::initClassInfo() {
	static const char *const parents[] = {"Control", "GNotifyTarget"};

	return new ClassInfo("MovieControl", 2, 100, 500, reinterpret_cast<CreateInstanceFunction>(&MovieControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&MovieControl::serializeFieldsCallback), nullptr, 2, parents);
}

void *MovieControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MovieControl", kInstanceKindHeap);
}

void MovieControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

MovieControl *MovieControl::createInstance() {
	return new MovieControl(0);
}

void MovieControl::serializeFieldsCallback(MovieControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MovieControl::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const uint32 defaultZero = 0;

	GMovie::persistMovie(persist, "mMovie", &_movie);
	Persist::persistString(persist, "mMovieName", &_movieName);
	Persist::persistBool(persist, "mSizeToMovie", &_sizeToMovie, &defaultFalse);
	Persist::persistBool(persist, "mHasTransparency", &_hasTransparency, &defaultFalse);
	Persist::persistHexValue(persist, "mTransparentColor", &_transparentColor, &defaultZero);
	Persist::persistBool(persist, "mDeleteMovieOnStop", &_deleteMovieOnStop, &defaultFalse);
	_extNotify.persist(persist, "mExtNotify");
}

void MovieControl::setMovie(const char *name, bool sizeToMovie) {
	if (!name)
		name = "";

	if (!Gk3Engine::stringsEqualIgnoreCase(_movieName.c_str(), name) || _sizeToMovie != sizeToMovie) {
		_movieName = name;
		_sizeToMovie = sizeToMovie;
		releaseMovie();
		openMovie();
	}
}

void MovieControl::setDeleteMovieOnStop(bool value) {
	_deleteMovieOnStop = value;

	if (value) {
		if (isStopped())
			releaseMovie();
	}
}

bool MovieControl::isStarted() {
	return _movie && (_movie->getFlags() & GMovie::kFlagStarted) != 0;
}

bool MovieControl::isStopped() {
	return !_movie || ((_movie->getFlags() & GMovie::kFlagStarted) == 0 && !isPaused());
}

bool MovieControl::isPaused() {
	if (!_movie) {
		warning("MovieControl::isPaused(): no movie is open");
		return false;
	}

	return (_movie->getFlags() & GMovie::kFlagPaused) != 0;
}

void MovieControl::pause() {
	if (!_movie) {
		warning("MovieControl::pause(): no movie is open");
		return;
	}

	_movie->pause();
}

void MovieControl::play(bool flag, Notify notify) {
	openMovie();

	if (_movie) {
		Notify moved(&notify);

		_extNotify.postAndAssign(&moved);

		Notify started(this, 1);

		_movie->play(flag, &started);
	}

	notify.postAndAssign(nullptr);
}

void MovieControl::resume() {
	if (!_movie) {
		warning("MovieControl::resume(): no movie is open");
		return;
	}

	_movie->resume();
}

void MovieControl::setTransparency(bool enabled, uint32 color) {
	_hasTransparency = enabled;
	_transparentColor = color;
	applyTransparency();
}

void MovieControl::setTransparent(bool enabled) {
	setTransparency(enabled, 0xF800F8);
}

void MovieControl::stopMovie() {
	if (_movie)
		_movie->stop(true);
}

void MovieControl::update(uint32 now) {
	if (_visible) {
		if (_movie) {
			if (_movie->update())
				invalidate();
		}
	}
}

void MovieControl::draw(int surface, const RectList *clip) {
	if (_visible) {
		if (_movie)
			_movie->draw(surface, clip);
	}
}

void MovieControl::releaseResources() {
	if (_movie) {
		if (_movie->getLockCount() <= 0)
			_movie->unload();
	}
}

void MovieControl::onNotifyTarget(int code) {
	if (code == 1) {
		_extNotify.postAndClear();

		if (_deleteMovieOnStop)
			releaseMovie();
	}
}

void MovieControl::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	if (_movie) {
		Control::onRectChanged(oldRect, newRect);
		_movie->setDestRect(newRect);
	}
}

void MovieControl::openMovie() {
	if (!_movie && !_movieName.empty()) {
		_movie = GMovie::createMovie(_movieName.c_str());
		if (_movie) {
			if (_sizeToMovie) {
				Point size;

				_movie->getMovieSize(&size);
				setSize(&size);
			}

			Rect rect = _rect;

			_movie->setDestRect(&rect);
			applyTransparency();
		} else if (!g_engine->getMovieControlWarnedMissing()) {
			g_engine->errorBox(Common::String::format(Gk3Engine::toUtf8(Gk3Engine::getExeString(0x138C)).c_str(), _movieName.c_str()));
			g_engine->setMovieControlWarnedMissing(true);
		}
	}
}

void MovieControl::applyTransparency() {
	if (_movie)
		_movie->setTransparency(_hasTransparency, _transparentColor);
}

void MovieControl::releaseMovie() {
	if (_movie) {
		_movie->stop(true);
		delete _movie;
		_movie = nullptr;
	}
}

MovieLayer::MovieLayer() : Layer(g_engine->getScreenRect()), GNotifyTarget(), _movie(nullptr), _fullScreen(false), _movieLock(nullptr), _hideCursor(nullptr), _closeWhenDone(true), _addedControls(false), _subtitles(0) {
	ClassInfo::registerObject("MovieLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("MovieLayer");

	setVisible(true);
}

MovieLayer::MovieLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _movie(nullptr), _fullScreen(false), _movieLock(nullptr), _hideCursor(nullptr), _closeWhenDone(false), _addedControls(false), _subtitles(0) {
	ClassInfo::registerObject("MovieLayer", this);
}

MovieLayer::~MovieLayer() {
	ClassInfo::unregisterObject("MovieLayer", this);

	closeMovie();
	delete _hideCursor;
	delete _movieLock;
}

ClassInfo *MovieLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("MovieLayer", 3, 380, 500, reinterpret_cast<CreateInstanceFunction>(&MovieLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&MovieLayer::serializeFieldsCallback), nullptr, 2, parents);
}

void *MovieLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MovieLayer", kInstanceKindHeap);
}

void MovieLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

MovieLayer *MovieLayer::createInstance() {
	return new MovieLayer(0);
}

void MovieLayer::serializeFieldsCallback(MovieLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MovieLayer::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int defaultAnimRef = 0;

	GMovie::persistMovie(persist, "mpMovie", &_movie);
	Persist::persistBool(persist, "mbFullScreen", &_fullScreen, &defaultFalse);
	_externalNotify.persistWithoutAutoSend(persist, "mExternalNotify");
	Persist::persistOwnedPtr(persist, "pMovieLock", &_movieLock);
	persist->persistInstanceReference("pHideCursor", (void **)&_hideCursor, ClassInfo::findByName("HideCursor"));
	Persist::persistBool(persist, "mCloseWhenDone", &_closeWhenDone, &defaultFalse);
	Persist::persistBool(persist, "mAddedControls", &_addedControls, &defaultFalse);
	persist->persistAnimHandle("mSubtitles", &_subtitles, &defaultAnimRef);
	persist->persistPointerVector("mpBackgrounds", &_backgrounds, false);
}

void MovieLayer::play(const char *name, const Notify *notify, bool fullScreen, bool closeWhenDone, bool warnIfMissing) {
	if (isTop())
		popIfTopMode1();

	if (g_engine->getApp()->getGameState()->isStateTwo()) {
		if (notify) {
			Notify pending(notify->getTarget(), notify->getCode());

			g_engine->postNotify(&pending);
		}

		return;
	}

	if (notify) {
		_externalNotify.setTarget(notify->getTarget());
		_externalNotify.setCode(notify->getCode());
	} else {
		_externalNotify.setTarget(0);
		_externalNotify.setCode(0);
	}

	_fullScreen = fullScreen;
	_closeWhenDone = closeWhenDone;

	if (g_engine->getCurrentScene()) {
		Common::String baseName(name);
		uint32 dot = baseName.find('.');
		if (dot != Common::String::npos)
			baseName.erase(dot);

		Common::String subtitleFile = baseName + ".yak";
		char path[260];
		if (g_engine->getFileMgr()->findResourcePath(subtitleFile.c_str(), path, 260))
			_subtitles = g_engine->loadAnimHandle(baseName.c_str(), 2, 1);
	}

	_movie = GMovie::createMovie(name);
	if (_movie) {
		if (_movie->getType() == GMovie::kTypeBink)
			static_cast<GBinkMovie *>(_movie)->setScaleMode(g_engine->getRegistry()->getStretchState());
	} else {
		if (warnIfMissing && !g_engine->getMovieLayerWarnedMissing()) {
			g_engine->errorBox(Common::String::format(Gk3Engine::toUtf8(Gk3Engine::getExeString(0x138C)).c_str(), name));
			g_engine->setMovieLayerWarnedMissing(true);
		}

		Notify missing(this, 1);

		g_engine->postNotify(&missing);
	}

	layoutMovie();
	push(0);
}

void MovieLayer::closeMovie() {
	if (_movie) {
		_movie->stop(false);
		delete _movie;
		_movie = nullptr;

		delete _movieLock;
		_movieLock = nullptr;

		g_engine->postNotify(&_externalNotify);
		_externalNotify.setTarget(0);
		_externalNotify.setCode(0);

		for (uint32 i = 0; i < _backgrounds.size(); i++) {
			removeChild(_backgrounds[i]);
			delete _backgrounds[i];
		}

		_backgrounds.clear();
	}
}

void MovieLayer::pauseMovie() {
	if (_movie)
		_movie->pause();
}

void MovieLayer::resumeMovie() {
	if (_movie)
		_movie->resume();
}

bool MovieLayer::isPaused() {
	return _movie && (_movie->getFlags() & GMovie::kFlagPaused) != 0;
}

void MovieLayer::onLayerOpening(Layer *layer, Layer *other) {
	if (!_movie && Gk3Engine::isDeveloperMode())
		warning("No movie specified for movie layer.");
}

void MovieLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);

	WaitCursor waitCursor;

	g_engine->flushInputMessages();

	if (!_movie) {
		if (Gk3Engine::isDeveloperMode())
			warning("No movie specified for movie layer.");

		return;
	}

	if (!_movieLock)
		_movieLock = new StateLock(3);

	if ((_movie->getFlags() & GMovie::kFlagPaused) != 0) {
		_movie->resume();
		return;
	}

	if (g_engine->getCurrentScene()) {
		CaptionMgr *captionMgr = g_engine->getApp()->getLayerMgr()->getCaptionMgr();

		_addedControls = true;
		addChildFirst(captionMgr, true);
		captionMgr->removeAllCaptions();

		if (_subtitles)
			g_engine->playAnim(_subtitles, 0, nullptr);
	} else {
		_addedControls = false;
	}

	Notify started(this, 1);

	_movie->play(false, &started);
}

void MovieLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (other == *layerMgr->getLayerSlot(3, true) || other == *layerMgr->getLayerSlot(13, true)) {
		if (_movie)
			_movie->pause();

		return;
	}

	if (_addedControls) {
		CaptionMgr *captionMgr = layerMgr->getCaptionMgr();

		removeChild(captionMgr);
		captionMgr->disable();

		if (_subtitles) {
			g_engine->stopAnim(_subtitles, 0xFFFF, 0);
			_subtitles = 0;
		}

		captionMgr->removeAllCaptions();
		_addedControls = false;
	}

	closeMovie();
}

void MovieLayer::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	Layer::dispatchEvent(event);

	InterfaceEvent *action = event.get();
	if (action && action->getId() == 1128 && isTop()) {
		if (_movie) {
			Notify started(this, 1);

			_movie->play(false, &started);
		}
	}
}

void MovieLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);
	layoutMovie();
}

void MovieLayer::onEnable(int now) {
	_isActive = true;

	if (_movie) {
		HideCursor *created = new HideCursor(true);
		if (_hideCursor != created) {
			delete _hideCursor;
			_hideCursor = created;
		}
	}
}

void MovieLayer::onDisable(int now) {
	_isActive = false;
	delete _hideCursor;
	_hideCursor = nullptr;
}

void MovieLayer::update(uint32 now) {
	if (_movie) {
		if (_movie->update())
			invalidate();
	}
}

void MovieLayer::getPlaybackTimes(int32 *playedMs, int32 *totalMs) {
	if (!_movie) {
		warning("MovieLayer::getPlaybackTimes(): no movie is open");
		*playedMs = 0;
		*totalMs = 0;
		return;
	}

	_movie->getPlaybackTimes(playedMs, totalMs);
}

void MovieLayer::draw(int surface, const RectList *clip) {
	if (_movie)
		_movie->draw(surface, clip);

	ParentControl::draw(surface, clip);
}

int MovieLayer::onChar(int key, int modifiers) {
	if (key != g_engine->getApp()->getInterfaceMgr()->getUITranslator()->getKeyBinding(16))
		return 0;

	g_engine->redrawWithWaitCursor(0, 0);
	popIfTopMode1();
	return 1;
}

void MovieLayer::onNotifyTarget(int code) {
	if (code == 1) {
		if (_closeWhenDone) {
			popIfTopMode1();
		} else {
			delete _movieLock;
			_movieLock = nullptr;

			g_engine->postNotify(&_externalNotify);
			_externalNotify.setTarget(0);
			_externalNotify.setCode(0);
		}
	}
}

void MovieLayer::addBackgroundBar(const Rect *rect) {
	ColorControl *bar = new ColorControl(rect, 0, 1.0f);

	addChildLast(bar, true);
	bar->setVisible(true);
	_backgrounds.push_back(bar);
}

void MovieLayer::layoutMovie() {
	if (!_movie)
		return;

	if (_fullScreen) {
		if (_movie->isStretchAllowed()) {
			setRect(g_engine->getScreenRect());
		} else {
			setRect(&_movie->getDestRect());
			centerIn(g_engine->getScreenRect());

			for (uint32 i = 0; i < _backgrounds.size(); i++) {
				removeChild(_backgrounds[i]);
				delete _backgrounds[i];
			}

			_backgrounds.clear();

			if (_rect.right - _rect.left < g_engine->getScreenWidth()) {
				Rect layer = _rect;
				Rect bar(0, 0, layer.right, layer.top);

				addBackgroundBar(&bar);

				bar = Rect(layer.right, 0, g_engine->getScreenWidth(), layer.bottom);
				addBackgroundBar(&bar);

				bar = Rect(layer.left, layer.bottom, g_engine->getScreenWidth(), g_engine->getScreenHeight());
				addBackgroundBar(&bar);

				bar = Rect(0, layer.top, layer.left, g_engine->getScreenHeight());
				addBackgroundBar(&bar);
			}
		}
	} else {
		Point size;

		_movie->getMovieSize(&size);
		setSize(&size);
		centerIn(g_engine->getScreenRect());
	}

	Rect destination = _rect;

	_movie->setDestRect(&destination);
}

MovieLayer *Gk3Engine::getMovieLayer() {
	return static_cast<MovieLayer *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(12, true));
}

} // End of namespace Gk3
