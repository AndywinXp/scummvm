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

#include "common/fs.h"
#include "common/path.h"
#include "common/rational.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"
#include "video/avi_decoder.h"
#include "video/bink_decoder.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/hw_renderer/hw_types.h"
#include "gk3/graphics/sprite.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/sound/sound.h"
#include "gk3/video/movie.h"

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

GAviMovie::GAviMovie(const char *name) : GMovie(name), _decoder(nullptr), _surface(nullptr) {
	_type = kTypeAvi;
}

GAviMovie::~GAviMovie() {
	closeMovie();
}

bool GAviMovie::openMovie(const char *name) {
	char path[300];

	if (!g_engine->getFileMgr()->findResourcePath(name, path, 300))
		return false;

	_surface = nullptr;

	Common::String pathString(path);
	Common::SeekableReadStream *stream = Common::FSNode(Common::Path(pathString)).createReadStream();
	if (stream) {
		_decoder = new Video::AVIDecoder();
		if (!_decoder->loadStream(stream)) {
			delete _decoder;
			_decoder = nullptr;
		}
	}

	if (_decoder) {
		GSoundMgr *soundMgr = g_engine->getSoundMgr();

		_decoder->setOutputPixelFormat(Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0));

		if (!soundMgr || !soundMgr->isEnabled())
			_decoder->setVolume(0);

		_surface = new GSurface(false);
		_surface->create(_decoder->getWidth(), _decoder->getHeight(), 0, 0, 2);
	}

	if (_surface)
		return true;

	closeMovie();
	return false;
}

void GAviMovie::closeMovie() {
	if (_decoder) {
		delete _decoder;
		_decoder = nullptr;
	}

	if (_surface) {
		delete _surface;
		_surface = nullptr;
	}
}

void GAviMovie::applyTransparency(bool enabled, const uint32 *colorKey) {
	if (_surface) {
		_surface->setTransparent(enabled);

		if (enabled)
			_surface->setColorKey(*colorKey);
	}
}

void GAviMovie::getMovieSize(Point *size) {
	if (_surface) {
		size->x = _surface->getWidth();
		size->y = _surface->getHeight();
	} else {
		size->x = 0;
		size->y = 0;
	}
}

void GAviMovie::startPlayback() {
	if (_decoder)
		_decoder->start();
}

void GAviMovie::stopPlayback() {
	if (_decoder)
		_decoder->stop();
}

void GAviMovie::pausePlayback() {
	if (_decoder)
		_decoder->pauseVideo(true);
}

void GAviMovie::resumePlayback() {
	if (_decoder)
		_decoder->pauseVideo(false);
}

void GAviMovie::getPlaybackTimesMs(int32 *playedMs, int32 *totalMs) {
	*playedMs = 0;
	*totalMs = 0;

	if (_decoder && (_flags & kFlagStarted) != 0) {
		// The original stores the media-time values (100 ns units) truncated to 32 bits
		*playedMs = (int32)((int64)_decoder->getTime() * 10000);
		*totalMs = (int32)((int64)_decoder->getDuration().msecs() * 10000);
	}
}

bool GAviMovie::advanceFrame() {
	if (!_decoder) {
		warning("GAviMovie::advanceFrame(): the movie is not open");
		stop(true);
		return false;
	}

	if (_decoder->endOfVideo()) {
		stop(true);
		return false;
	}

	if (_decoder->needsUpdate()) {
		const Graphics::Surface *frame = _decoder->decodeNextFrame();
		if (frame)
			copyFrameToSurface(frame);
	}

	return true;
}

void GAviMovie::drawFrame(int surface, const RectList *clip) {
	if (_surface) {
		GSurface *destination = g_engine->getSpriteObject(surface)->getSurface();
		Rect source(0, 0, _surface->getWidth(), _surface->getHeight());

		destination->stretchBlit(_surface, &_destRect, &source);
	}
}

void GAviMovie::copyFrameToSurface(const Graphics::Surface *frame) {
	byte *bits = (byte *)_surface->lock(0xFFFF);
	if (!bits) {
		_surface->unlock();
		return;
	}

	int32 pitch = _surface->getPitch();
	int32 columns = MIN<int32>(frame->w, _surface->getWidth());
	int32 rows = MIN<int32>(frame->h, _surface->getHeight());
	int bytesPerPixel = frame->format.bytesPerPixel;
	if (bytesPerPixel == 1) {
		const byte *palette = _decoder->getPalette();
		uint16 colors[256];

		for (int32 i = 0; i < 256; i++) {
			if (palette)
				colors[i] = (uint16)_surface->packColor(palette[3 * i] | (palette[3 * i + 1] << 8) | (palette[3 * i + 2] << 16));
			else
				colors[i] = 0;
		}

		for (int32 y = 0; y < rows; y++) {
			const byte *in = (const byte *)frame->getBasePtr(0, y);
			uint16 *out = (uint16 *)(bits + y * pitch);

			for (int32 x = 0; x < columns; x++)
				out[x] = colors[in[x]];
		}
	} else if (frame->format == Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0)) {
		for (int32 y = 0; y < rows; y++)
			memcpy(bits + y * pitch, frame->getBasePtr(0, y), 2 * columns);
	} else if (bytesPerPixel == 2 || bytesPerPixel == 3 || bytesPerPixel == 4) {
		for (int32 y = 0; y < rows; y++) {
			const byte *in = (const byte *)frame->getBasePtr(0, y);
			uint16 *out = (uint16 *)(bits + y * pitch);

			for (int32 x = 0; x < columns; x++) {
				uint32 pixel;
				byte red;
				byte green;
				byte blue;

				if (bytesPerPixel == 2)
					pixel = *(const uint16 *)(in + 2 * x);
				else if (bytesPerPixel == 3)
					pixel = in[3 * x] | (in[3 * x + 1] << 8) | (in[3 * x + 2] << 16);
				else
					pixel = *(const uint32 *)(in + 4 * x);

				frame->format.colorToRGB(pixel, red, green, blue);
				out[x] = (uint16)_surface->packColor(red | (green << 8) | (blue << 16));
			}
		}
	} else {
		warning("GAviMovie::copyFrameToSurface(): unexpected frame format with %d bytes per pixel", bytesPerPixel);
	}

	_surface->unlock();
}

GBinkMovie::GBinkMovie(const char *name) : GMovie(name), _decoder(nullptr), _frameSurface(nullptr), _scaleMode(0), _frameReady(false), _playedFrames(0) {
	_type = kTypeBink;
}

GBinkMovie::~GBinkMovie() {
	closeMovie();
}

bool GBinkMovie::openMovie(const char *name) {
	char path[260];

	_frameReady = false;
	_playedFrames = 0;

	if (g_engine->getFileMgr()->findResourcePath(name, path, 260)) {
		Common::String pathString(path);
		Common::SeekableReadStream *stream = Common::FSNode(Common::Path(pathString)).createReadStream();
		if (stream) {
			_decoder = new Video::BinkDecoder();
			if (!_decoder->loadStream(stream)) {
				delete _decoder;
				_decoder = nullptr;
			}
		}
	}

	if (_decoder) {
		_decoder->setOutputPixelFormat(Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0));
		_decoder->start();
		pausePlayback();
		createStretchSurface();

		_frameSurface = new GSurface(false);
		_frameSurface->create(_decoder->getWidth(), _decoder->getHeight(), 0, 0, 2);
		return true;
	}

	closeMovie();
	return false;
}

void GBinkMovie::setScaleMode(int mode) {
	_scaleMode = mode;

	if (mode == 0 || mode == 2) {
		createStretchSurface();

		if (!_frameSurface && _decoder) {
			_frameSurface = new GSurface(false);
			_frameSurface->create(_decoder->getWidth(), _decoder->getHeight(), 0, 0, 2);
		}

		return;
	}

	if (mode == 1)
		_stretchAllowed = false;
}

void GBinkMovie::createStretchSurface() {
	bool hardwareStretchBlitSystem = g_engine->getHardwareStretchBlitSystem();

	if (g_engine->isSoftwareRenderer()) {
		HwDeviceCaps caps;

		HwDeviceInfo::applyHardwareOverrides(&caps, false);
		hardwareStretchBlitSystem = caps.hardwareStretchBlitSystem;
	}

	_stretchAllowed = true;

	if (!hardwareStretchBlitSystem && _scaleMode != 2) {
		_stretchAllowed = false;

		if (_scaleMode != 1 && _decoder) {
			Rect doubled(0, 0, 2 * _decoder->getWidth(), 2 * _decoder->getHeight());
			if (g_engine->getScreenWidth() >= doubled.right && g_engine->getScreenHeight() >= doubled.bottom)
				setDestRect(&doubled);
		}
	}
}

void GBinkMovie::closeMovie() {
	if (_decoder) {
		delete _decoder;
		_decoder = nullptr;
	}

	if (_frameSurface) {
		delete _frameSurface;
		_frameSurface = nullptr;
	}
}

void GBinkMovie::applyTransparency(bool enabled, const uint32 *colorKey) {
}

void GBinkMovie::getMovieSize(Point *size) {
	if (_decoder) {
		size->x = _decoder->getWidth();
		size->y = _decoder->getHeight();
	} else {
		size->x = 0;
		size->y = 0;
	}
}

void GBinkMovie::pausePlayback() {
	if (_decoder)
		_decoder->pauseVideo(true);
}

void GBinkMovie::resumePlayback() {
	if (_decoder)
		_decoder->pauseVideo(false);
}

void GBinkMovie::startPlayback() {
	_frameReady = false;
	resumePlayback();
}

void GBinkMovie::stopPlayback() {
	closeMovie();
}

void GBinkMovie::getPlaybackTimesMs(int32 *playedMs, int32 *totalMs) {
	*playedMs = 0;
	*totalMs = 0;

	if ((_flags & kFlagStarted) != 0) {
		if (!_decoder) {
			warning("GBinkMovie::getPlaybackTimesMs(): the movie is not open");
			return;
		}

		Common::Rational rate = _decoder->getFrameRate();
		double framesPerSecond = (double)rate.getNumerator() / (double)rate.getDenominator();

		*playedMs = (int32)((double)_playedFrames / framesPerSecond * 1000.0 + 0.5);
		*totalMs = (int32)((double)_decoder->getFrameCount() / framesPerSecond * 1000.0 + 0.5);
	}
}

bool GBinkMovie::advanceFrame() {
	if (!_decoder) {
		warning("GBinkMovie::advanceFrame(): the movie is not open");
		stop(true);
		return false;
	}

	if (!_decoder->needsUpdate())
		return true;

	Point origin(0, 0);

	_frameReady = true;

	const Graphics::Surface *frame = _decoder->decodeNextFrame();

	_playedFrames++;
	copyFrameToSurface(_frameSurface, &origin, frame);

	if (_decoder->getCurFrame() != (int32)_decoder->getFrameCount() - 1)
		return true;

	stop(true);
	return false;
}

void GBinkMovie::drawFrame(int surface, const RectList *clip) {
	if (_frameReady) {
		GSurface *destination = g_engine->getSpriteObject(surface)->getSurface();
		Rect source(0, 0, _frameSurface->getWidth(), _frameSurface->getHeight());

		destination->stretchBlit(_frameSurface, &_destRect, &source);
	}
}

void GBinkMovie::copyFrameToSurface(GSurface *surface, const Point *origin, const Graphics::Surface *frame) {
	byte *bits = (byte *)surface->lock(0xFFFF);
	if (bits && frame) {
		if (frame->format.bytesPerPixel != 2) {
			warning("GBinkMovie::copyFrameToSurface(): unexpected frame format with %d bytes per pixel", frame->format.bytesPerPixel);
		} else {
			int32 pitch = surface->getPitch();
			int32 rows = MIN<int32>(frame->h, surface->getHeight() - origin->y);
			int32 columns = MIN<int32>(frame->w, surface->getWidth() - origin->x);
			if (columns > 0) {
				for (int32 y = 0; y < rows; y++)
					memcpy(bits + (origin->y + y) * pitch + 2 * origin->x, frame->getBasePtr(0, y), 2 * columns);
			}
		}
	}

	surface->unlock();
}

} // End of namespace Gk3
