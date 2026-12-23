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
#include "gk3/config/g_config_file.h"
#include "gk3/game/snd_track_sound.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

SndTrackSound::SndTrackSound() : SndTrackNode(kNodeSound) {
}

SndTrackSound::SndTrackSound(const SoundSpec &spec, const char *name) : SndTrackNode(kNodeSound), _spec(name) {
	setSpec(spec);
}

SndTrackSound::~SndTrackSound() {
}

void SndTrackSound::preload(int channelType) {
	g_engine->getSoundMgr()->preloadSound(channelType, _spec.getName().c_str(), _spec.is3D() ? 1 : 0, false);
}

void SndTrackSound::setSpec(const SoundSpec &spec) {
	_spec = spec;
}

bool SndTrackSound::passesRandomCheck() {
	return _spec.getRandom() == 100 || g_engine->getRandomValue() % 100 <= _spec.getRandom();
}

void SndTrackSound::save(GConfigFile *file) {
	saveAs("Sound", file);
}

void SndTrackSound::saveAs(const char *section, GConfigFile *file) {
	SndTrackSound defaults;

	file->addSection(section);
	file->setString("Name", _spec.getName().c_str());

	if (defaults._deleteWhenDone != _deleteWhenDone)
		file->setInt("DeleteWhenDone", _deleteWhenDone);

	if (defaults._spec.getVolume() != _spec.getVolume())
		file->setFloat("Volume", _spec.getVolume());

	if (defaults._spec.getRepeat() != _spec.getRepeat())
		file->setInt("Repeat", _spec.getRepeat());

	if (defaults._spec.getRandom() != _spec.getRandom())
		file->setInt("Random", _spec.getRandom());

	if (defaults._spec.isLoop() != _spec.isLoop())
		file->setInt("Loop", _spec.isLoop());

	if (defaults._spec.getStopMethod() != _spec.getStopMethod())
		file->setInt("StopMethod", _spec.getStopMethod());

	if (defaults._spec.getFadeInMs() != _spec.getFadeInMs())
		file->setInt("FadeInMS", _spec.getFadeInMs());

	if (defaults._spec.getFadeOutMs() != _spec.getFadeOutMs())
		file->setInt("FadeOutMS", _spec.getFadeOutMs());

	if (defaults._spec.is3D() != _spec.is3D())
		file->setInt("3D", _spec.is3D());

	if (_spec.is3D()) {
		const Vec3 *defaultPosition = defaults._spec.getFixedPosition();
		const Vec3 *position = _spec.getFixedPosition();

		if (defaults._spec.getMinDist() != _spec.getMinDist())
			file->setFloat("MinDist", _spec.getMinDist());

		if (defaults._spec.getMaxDist() != _spec.getMaxDist())
			file->setFloat("MaxDist", _spec.getMaxDist());

		if (defaultPosition->x != position->x)
			file->setFloat("X", position->x);

		if (defaultPosition->y != position->y)
			file->setFloat("Y", position->y);

		if (defaultPosition->z != position->z)
			file->setFloat("Z", position->z);

		if (_spec.getFollowModel()) {
			char modelName[32];

			g_engine->getModelName(_spec.getFollowModel(), modelName, 32);
			file->setString("Follow", modelName);
		}
	}
}

} // End of namespace Gk3
