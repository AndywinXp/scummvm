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
#include "gk3/interface/movie_control.h"
#include "gk3/persist/persist.h"
#include "gk3/video/g_movie.h"

namespace Gk3 {

MovieControl::MovieControl(const Point *position) : Control(pointerTo(Rect(position->x, position->y, position->x, position->y))), GNotifyTarget(), _movie(nullptr), _sizeToMovie(true), _hasTransparency(false), _transparentColor(0xF800F8), _deleteMovieOnStop(true) {
	_extNotify.setAutoSend(false);
}

MovieControl::MovieControl(int dynamicCtor) : Control(dynamicCtor), GNotifyTarget(dynamicCtor), _movie(nullptr), _sizeToMovie(false), _hasTransparency(false), _transparentColor(0), _deleteMovieOnStop(false) {
}

MovieControl::~MovieControl() {
	releaseMovie();
	_extNotify.postAndAssign(nullptr);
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
			g_engine->errorBox(Common::String::format("Cannot play movie %s, perhaps the game has not been installed correctly.", _movieName.c_str()));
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

} // End of namespace Gk3
