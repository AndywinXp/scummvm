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
#include "common/textconsole.h"
#include "common/util.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"
#include "video/bink_decoder.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/video/g_bink_movie.h"

namespace Gk3 {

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
	_stretchAllowed = true;

	if (_scaleMode != 2) {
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
