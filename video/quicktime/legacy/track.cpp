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

#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/sound.h"
#include "video/quicktime/legacy/video.h"

namespace QuickTimeLegacy {

LegacyTrack::LegacyTrack(LegacyMovie &movie, MediaPlayer *player, uint32 trackId, bool enabled, int16 layer, const QuickTime::Matrix &matrix)
		: _movie(movie), _player(player), _trackId(trackId), _info(nullptr), _enabled(enabled), _layer(layer), _matrix(matrix), _width(0), _height(0),
		_video(nullptr), _sound(nullptr) {
}

LegacyTrack::~LegacyTrack() {
}

void LegacyTrack::dimensions(Fixed &width, Fixed &height) const {
	// Both dimensions are set to 0, as the call does
	width = 0;
	height = 0;
}

TimeScale LegacyTrack::mediaTimeScale() const {
	return _movie.version() >= QuickTime::kVersion2_01 && _info ? (TimeScale)_info->media.timeScale : 0;
}

int16 LegacyTrack::mediaLanguage() const {
	return _movie.version() >= QuickTime::kVersion2_01 && _info ? (int16)_info->media.language : 0;
}

TimeValue LegacyTrack::trackTimeToMediaTime(TimeValue movieTime) const {
	if (_movie.version() < QuickTime::kVersion2_01 || !_info)
		return -1;

	return _movie.math().mulDiv(movieTime, (int32)_info->media.timeScale, _movie.timeScale());
}

ComponentResult LegacyTrack::mediaSample(TimeValue mediaTime, bool withData, QuickTime::MediaSample &sample) {
	// The releases from 2.01 have the calls
	if (_movie.version() < QuickTime::kVersion2_01 || !_info)
		return QuickTime::kBadComponentSelector;

	// The time is one of the movie, at least of its first tick and before its end
	const TimeValue movieTime = _movie.math().mulDiv(mediaTime, _movie.timeScale(), (int32)_info->media.timeScale);
	const bool inside = _movie.version() < QuickTime::kVersion2_12 ? (uint32)movieTime < (uint32)_movie.duration() : movieTime < _movie.duration();
	if (movieTime < 0 || !inside) {
		_movie.setError(kInvalidTime);
		return kInvalidTime;
	}

	// The samples of a track of music are not given by this library
	if (_video)
		return _video->mediaSample(mediaTime, withData, sample);

	if (_sound)
		return _sound->mediaSample(mediaTime, withData, sample);

	_movie.setError(kFeatureUnsupported);
	return kFeatureUnsupported;
}

const QuickTime::SampleDescription *LegacyTrack::sampleDescription(int32 index) const {
	if (_movie.version() < QuickTime::kVersion2_01 || !_info)
		return nullptr;

	// A track of sound and one of music have the one description
	const bool single = kind() == kPlayerSound || kind() == kPlayerMusic;
	if (index < 1 || (single && index != 1))
		return nullptr;

	return _info->media.samples.description((uint32)index);
}

Graphics::Surface *LegacyTrack::pictureAt(TimeValue movieTime, int32 &error) {
	// The picture of a track is made for the tracks of video, text and MPEG; the others are no track for it
	if (kind() != kPlayerVideo) {
		error = kInvalidTrack;
		_movie.setError(error);
		return nullptr;
	}

	return _movie.pictureAt(movieTime, error);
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
