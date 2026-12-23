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
#include "common/textconsole.h"
#include "common/util.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"
#include "video/avi_decoder.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/video/g_avi_movie.h"

namespace Gk3 {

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

} // End of namespace Gk3
