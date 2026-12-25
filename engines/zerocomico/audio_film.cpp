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

void Sound::playPositioned(int, int, Entity *) {
}

int Sound::getLength() {
	return 0;
}

int Sound::isPlaying() {
	return 0;
}

int Speech::freeEntryList(SpeechEntry *) {
	return 0;
}

uint8 *Speech::playTextSample(char *, uint8 *text, SpeechEntry **, int) {
	return text;
}

int EntityFilm::setEnable(int, int) {
	return 0;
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

AudioManager::AudioManager() : musicChangePending(0), sampleNearDistance(0.0f), sampleFarDistance(0.0f), sampleMinVolume(0.0f),
	sampleMaxVolume(0.0f), unkC14(0), unkC18(0), volumeDirtyToken(0.0f), masterVolume(0.0f), musicRampStep(0.0f), musicTargetVolume(0.0f),
	combatSavedVolume(0.0f), engine(nullptr), driver(nullptr), systemOpen(0), loadedSampleCount(0), combatCounter(0),
	currentEnvSoundSet(nullptr), pushedMusicVolume(0.0f), pushedMasterVolume(0.0f), pushedMusicSet(nullptr), combatFadeStep(0.0f) {
	nextMusicPath[0] = 0;
	currentMusicPath[0] = 0;
	lastMusicPath[0] = 0;
	pushedMusicPath[0] = 0;
	combatRestoreMusic[0] = 0;
	memset(classSlotCounter, 0, sizeof(classSlotCounter));
	memset(requestedVolume, 0, sizeof(requestedVolume));
	memset(classVolume, 0, sizeof(classVolume));
	memset(classVolumeStack, 0, sizeof(classVolumeStack));
	memset(classVolumeDefault, 0, sizeof(classVolumeDefault));
	memset(slots, 0, sizeof(slots));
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

void Sound::play(int, int) {
}

EnvSoundSet::EnvSoundSet() {
}

void EnvSoundSet::clear() {
}

int EnvSoundSet::parseKeyword(Room *, World *, TextStream *, const char *) {
	return 0;
}

int AudioManager::parseKeyword(TextStream *, const char *) {
	return 0;
}

int Speech::trace(const char *, ...) {
	return 0;
}

Sound *Speech::getTextSample(char *, uint8 *, SpeechEntry **entries, int) {
	*entries = nullptr;

	return nullptr;
}

void Speech::updateTestMode() {
}

void AudioManager::update(int) {
}

void AudioManager::setCombatMusic(int) {
}

} // End of namespace ZeroComico
