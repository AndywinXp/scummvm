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

#include "audio/mixer.h"
#include "common/textconsole.h"
#include "graphics/blit.h"
#include "graphics/surface.h"
#include "video/avi_decoder.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/interface.h"
#include "zerocomico/sound/audio_manager.h"
#include "zerocomico/sound/sfx.h"
#include "zerocomico/video.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

static const int kKeyEscape = 1;
static const int kFilmUnitsPerMillisecond = 10000;

Film::Film() : _decoder(nullptr), _frameImage(nullptr), _escapeWasDown(0) {
}

Film::~Film() {
	delete _decoder;
	_decoder = nullptr;
	delete _frameImage;
	_frameImage = nullptr;
}

Film *Film::open(char *fileName) {
	ZeroComicoEngine *game = g_engine;
	E3d::DisplayBase *displayObject = game->_lucifer->_displayObject;
	if (!displayObject) {
		return nullptr;
	}

	Common::SeekableReadStream *file = Sound::openGameStream(fileName);
	if (!file) {
		if (game->_audioManager->_missingFilmName != fileName) {
			warning("Film::open(): the movie '%s' cannot be found", fileName);
			game->_audioManager->_missingFilmName = fileName;
		}

		return nullptr;
	}

	Film *film = new Film();

	film->_decoder = new Video::AVIDecoder();
	film->_decoder->setSoundType(Audio::Mixer::kPlainSoundType);
	if (!film->_decoder->loadStream(file)) {
		warning("Film::open(): the movie '%s' cannot be opened", fileName);
		delete film;

		return nullptr;
	}

	Graphics::PixelFormat format = E3d::DisplayBase::toGraphicsFormat(displayObject->_format);

	film->_decoder->setOutputPixelFormat(format);
	film->_frameImage = new GameImage(game);
	film->_frameImage->_surface = new Graphics::Surface();
	film->_frameImage->_surface->create(film->_decoder->getWidth(), film->_decoder->getHeight(), format);
	film->_frameImage->_width = film->_decoder->getWidth();
	film->_frameImage->_height = film->_decoder->getHeight();
	film->_frameImage->setRect(0, 0, film->_frameImage->_width, film->_frameImage->_height, 1);
	film->_escapeWasDown = game->_keyInput->_keyState[kKeyEscape] & kKeyDownMask;
	film->run();
	return film;
}

int Film::update(Film *film, int loop) {
	ZeroComicoEngine *game = g_engine;
	if (!film || !game->_lucifer->_displayObject) {
		return 0;
	}

	int escapeState = game->_keyInput->_keyState[kKeyEscape] & kKeyDownMask;
	bool escapePressed = escapeState && !film->_escapeWasDown;

	film->_escapeWasDown = escapeState;

	if (escapePressed) {
		return 0;
	}

	if (film->updateSample()) {
		if (!loop) {
			return 0;
		}

		film->seek(0);
		film->run();
	}

	film->_frameImage->setRect(0, 0, game->_lucifer->_displayWidth, game->_lucifer->_displayHeight, 0);
	film->_frameImage->blit(0);
	return 1;
}

void Film::close(Film *film) {
	if (film && g_engine->_lucifer->_displayObject) {
		film->stop();
		delete film;
	}
}

int Film::run() {
	_decoder->start();
	return 0;
}

int Film::updateSample() {
	if (_decoder->endOfVideo()) {
		return 1;
	}

	if (_decoder->needsUpdate()) {
		const Graphics::Surface *frame = _decoder->decodeNextFrame();
		Graphics::Surface *target = _frameImage->_surface;
		if (frame && frame->w == target->w && frame->h == target->h) {
			Graphics::crossBlit(static_cast<byte *>(target->getBasePtr(0, 0)), static_cast<const byte *>(frame->getBasePtr(0, 0)), target->pitch, frame->pitch, frame->w, frame->h, target->format, frame->format);
		}
	}

	return 0;
}

int Film::stop() {
	_decoder->stop();
	return 0;
}

int Film::seek(int64 position) {
	if (position == 0) {
		return _decoder->rewind() ? 0 : 1;
	}

	return _decoder->seek(Audio::Timestamp((uint32)(position / kFilmUnitsPerMillisecond), 1000)) ? 0 : 1;
}

int EntityFilm::filmCallback(E3d::SensorSet *sensor, void *other, void *userPointer) {
	AudioManager *audio = g_engine->_audioManager;
	EntityFilm *film = static_cast<EntityFilm *>(userPointer);
	EntityFilm *otherFilm = nullptr;

	if (!film) {
		warning("EntityFilm::filmCallback(): the sensor has no film");

		return 0;
	}

	if (other) {
		otherFilm = static_cast<EntityFilm *>(static_cast<E3d::SensorSet *>(other)->_userPointer);
	}

	if (film->_callback) {
		if (otherFilm) {
			film->_callback(film->_entity, film->_userData, otherFilm->_entity, otherFilm->_userData, sensor->_state);
		} else {
			film->_callback(film->_entity, film->_userData, nullptr, nullptr, sensor->_state);
		}
	}

	int result = audio->_filmCallbackToggle ^ 1;

	audio->_filmCallbackToggle ^= 1;
	return result;
}

void EntityFilm::setEnable(int mode, int enable) {
	if (!mode) {
		if (enable) {
			_sensor->_flags |= 1;
		} else {
			_sensor->_flags &= 0xFFFFFFFE;
		}
	}
}

void EntityFilm::getVector(Vec3 *out) {
	out->_x = _sensor->_hitPoint._x;
	out->_y = _sensor->_hitPoint._y;
	out->_z = _sensor->_hitPoint._z;
}

} // End of namespace ZeroComico
