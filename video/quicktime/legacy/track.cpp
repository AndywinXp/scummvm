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

#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/movie.h"

namespace QuickTimeLegacy {

LegacyTrack::LegacyTrack(LegacyMovie &movie, MediaPlayer *player, uint32 trackId, bool enabled, int16 layer, const QuickTime::Matrix &matrix)
		: _movie(movie), _player(player), _trackId(trackId), _enabled(enabled), _layer(layer), _matrix(matrix), _width(0), _height(0),
		_video(nullptr), _sound(nullptr) {
}

LegacyTrack::~LegacyTrack() {
}

OSType LegacyTrack::mediaType() const {
	return _player->mediaType();
}

void LegacyTrack::setEnabled(bool enabled) {
	_enabled = enabled;
	_movie.trackEnabledChanged(this, enabled);
}

void LegacyTrack::setLayer(int16 layer) {
	_movie.setError(kFeatureUnsupported);
}

void LegacyTrack::setMatrix(const QuickTime::Matrix &matrix) {
	_movie.setError(kFeatureUnsupported);
}

int16 LegacyTrack::volume() const {
	PlayerKind kind = _player->kind();
	return (kind == kPlayerSound || kind == kPlayerMusic || kind == kPlayerMpeg) ? _movie.volume() : 0;
}

void LegacyTrack::setVolume(int16 volume) {
	_movie.setError(kFeatureUnsupported);
}

} // End of namespace QuickTimeLegacy
