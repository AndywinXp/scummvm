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

#include "zerocomico/audio_film.h"

namespace ZeroComico {

Sound::Sound() {
}

void Sound::playPositioned(int, int, int) {
}

void Sound::stop() {
}

int Sound::setVolume(float) {
	return 0;
}

void EnvSound::setEnabled(int) {
}

EnvSound *EnvSoundSet::findEnvSound(const char *) {
	return nullptr;
}

int EnvSoundSet::activate() {
	return 0;
}

AudioManager::AudioManager() {
}

int AudioManager::findClassId(char *) {
	return 0;
}

void AudioManager::setMusic(char *, float, int) {
}

void AudioManager::stopClassSounds(int) {
}

Sound *AudioManager::loadSample(const char *, const char *, int) {
	return nullptr;
}

Sound *AudioManager::findSample(char *, int) {
	return nullptr;
}

int AudioManager::unloadSample(char *, int) {
	return 0;
}

void AudioManager::pushClassVolume(int, int) {
}

void AudioManager::popClassVolume(int) {
}

void AudioManager::refreshClassVolumes(int) {
}

void AudioManager::closeSystem() {
}

int AudioManager::initSystem(int, int, void *) {
	return 0;
}

int AudioManager::destroyMusic() {
	return 0;
}

SpeechSpeaker::SpeechSpeaker() {
}

SpeechSpeaker::~SpeechSpeaker() {
}

Speech::Speech(ZeroComicoEngine *) {
}

int Speech::resetSpeakers() {
	return 0;
}

int Speech::clearSpeakers() {
	return 0;
}

int Speech::registerText(char *, char *) {
	return 0;
}

Film *Film::open(char *, void *) {
	return nullptr;
}

int Film::update(Film *, int) {
	return 0;
}

void Film::close(Film *) {
}

int EntityFilm::getVector(Vec3 *) {
	return 0;
}

int EntityFilm::filmCallback(E3d::SensorSet *, void *, void *) {
	return 0;
}

} // End of namespace ZeroComico
