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

#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/video/g_avi_movie.h"
#include "gk3/video/g_bink_movie.h"
#include "gk3/video/g_movie.h"

namespace Gk3 {

GMovie::GMovie(const char *name) : GResource(name), _type(kTypeNone), _flags(0), _destRect(0, 0, 0, 0), _stretchAllowed(true) {
}

GMovie::~GMovie() {
}

const char *GMovie::getTypeName() {
	return "movie";
}

int GMovie::load() {
	if (_loaded)
		return 1;

	GResource::load();

	Common::String fileName = _name;
	if (fileName.find('.') == Common::String::npos)
		fileName += ".avi";

	bool opened = openMovie(fileName.c_str());
	if (opened) {
		Point size;

		getMovieSize(&size);

		Rect rect(0, 0, size.x, size.y);

		setDestRect(&rect);
	}

	return opened ? 1 : 0;
}

int GMovie::unload() {
	int result = GResource::unload();

	closeMovie();
	return result;
}

int GMovie::unlock() {
	int result = GResource::unlock();

	if (_lockCount <= 0)
		unload();

	return result;
}

void GMovie::setNotify(const Notify *notify) {
	g_engine->postNotify(&_notify);
	_notify.setTarget(0);
	_notify.setCode(0);

	if (notify) {
		_notify.setTarget(notify->getTarget());
		_notify.setCode(notify->getCode());
	}
}

void GMovie::setDestRect(const Rect *rect) {
	Point size;

	_destRect = *rect;
	getMovieSize(&size);
	if (size.x == _destRect.right - _destRect.left && size.y == _destRect.bottom - _destRect.top)
		_flags &= ~(uint32)kFlagStretched;
	else
		_flags |= kFlagStretched;
}

void GMovie::setTransparency(bool enabled, uint32 color) {
	if (enabled)
		_flags |= kFlagTransparent;
	else
		_flags &= ~(uint32)kFlagTransparent;

	applyTransparency(enabled, &color);
}

void GMovie::play(bool flag, const Notify *notify) {
	lock();
	setNotify(notify);
	_flags = (_flags & ~3u) | kFlagStarted;

	if (flag)
		_flags |= kFlagPlayFlag;
	else
		_flags &= ~(uint32)kFlagPlayFlag;

	startPlayback();
}

void GMovie::stop(bool sendNotify) {
	if (!_loaded)
		return;

	stopPlayback();

	if (!sendNotify) {
		_notify.setTarget(0);
		_notify.setCode(0);
	}

	setNotify(nullptr);

	if ((_flags & 3) != 0)
		_flags &= ~3u;

	unlock();
}

void GMovie::pause() {
	if ((_flags & kFlagStarted) != 0 && (_flags & kFlagPaused) == 0) {
		if (!_loaded)
			load();

		_lastUseFrame = g_engine->getFrameCounter();
		pausePlayback();
		_flags |= kFlagPaused;
	}
}

void GMovie::resume() {
	if ((_flags & kFlagPaused) != 0) {
		if (!_loaded)
			load();

		_lastUseFrame = g_engine->getFrameCounter();
		resumePlayback();
		_flags &= ~(uint32)kFlagPaused;
	}
}

void GMovie::getPlaybackTimes(int32 *playedMs, int32 *totalMs) {
	*playedMs = 0;
	*totalMs = 0;
	getPlaybackTimesMs(playedMs, totalMs);
}

bool GMovie::update() {
	if ((_flags & kFlagStarted) == 0)
		return false;

	if (!_loaded)
		load();

	_lastUseFrame = g_engine->getFrameCounter();
	return advanceFrame();
}

void GMovie::draw(int surface, const RectList *clip) {
	if ((_flags & kFlagStarted) != 0) {
		if (!_loaded)
			load();

		_lastUseFrame = g_engine->getFrameCounter();
		drawFrame(surface, clip);
	}
}

GMovie *GMovie::createMovie(const char *name) {
	Common::String baseName;
	Common::String extension;

	Gk3Engine::splitFileExtension(name, &baseName, &extension);
	if (extension.empty()) {
		Common::String candidate = baseName + ".bik";
		if (g_engine->getFileMgr()->fileExists(candidate.c_str()))
			return createMovie(candidate.c_str());

		candidate = baseName + ".avi";
		if (g_engine->getFileMgr()->fileExists(candidate.c_str()))
			return createMovie(candidate.c_str());

		return nullptr;
	}

	if (extension.equalsIgnoreCase(".avi")) {
		GMovie *movie = new GAviMovie(name);
		if (movie->load())
			return movie;

		delete movie;
		return nullptr;
	}

	if (extension.equalsIgnoreCase(".bik")) {
		GMovie *movie = new GBinkMovie(name);
		if (movie->load())
			return movie;

		delete movie;
		return nullptr;
	}

	return nullptr;
}

bool GMovie::persistMovie(Persist *persist, const char *name, GMovie **movie) {
	bool result = true;
	Common::String movieName;
	Rect destRect(0, 0, 0, 0);
	const Common::String defaultName;

	persist->beginObject(name);

	if (persist->isSaving() && *movie) {
		movieName = (*movie)->getName();
		destRect = (*movie)->getDestRect();
	}

	if (!Persist::persistString(persist, "movieName", &movieName, &defaultName))
		result = false;

	if (!Persist::persistRectWithDefault(persist, "destRect", &destRect.left))
		result = false;

	if (!persist->isSaving()) {
		*movie = nullptr;

		if (!movieName.empty()) {
			*movie = createMovie(movieName.c_str());
			if (*movie)
				(*movie)->setDestRect(&destRect);
		}
	}

	persist->endObject();
	return result;
}

} // End of namespace Gk3
