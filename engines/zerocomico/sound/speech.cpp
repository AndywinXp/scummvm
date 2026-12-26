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

#include "common/textconsole.h"
#include "common/util.h"

#include "zerocomico/character.h"
#include "zerocomico/interface.h"
#include "zerocomico/sound/audio_manager.h"
#include "zerocomico/sound/sfx.h"
#include "zerocomico/sound/speech.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

static const int kKeyUp = 200;
static const int kKeyLeft = 203;
static const int kKeyRight = 205;
static const int kKeyDown = 208;
static const int kSpeechIndexDigits = 4;
static const int kSpeechPrefixLength = 5;

SpeechSpeaker::SpeechSpeaker() : _entryCount(0), _entries(new SpeechEntry[kMaxEntries]), _engine(g_engine) {
	_name[0] = 0;
	memset((void *)_entries, 0, kMaxEntries * sizeof(SpeechEntry));
}

SpeechSpeaker::~SpeechSpeaker() {
	for (int i = 0; i < _entryCount; ++i) {
		delete[] _entries[i].text;
		delete _entries[i].sample;
	}

	delete[] _entries;
	_entries = nullptr;
}

void SpeechSpeaker::clear() {
	for (int i = 0; i < _entryCount; ++i) {
		delete[] _entries[i].text;

		if (_entries[i].sample) {
			_entries[i].sample->unload();
			delete _entries[i].sample;
		}

		_entries[i].text = nullptr;
		_entries[i].sample = nullptr;
	}

	_name[0] = 0;
	_entryCount = 0;
}

void SpeechSpeaker::unloadSample(int index) {
	if (index < 0 || index >= kMaxEntries) {
		warning("SpeechSpeaker::unloadSample(): line %d is out of range", index);

		return;
	}

	Sound *found = _entries[index].sample;
	if (found) {
		found->unload();
		delete found;
		_entries[index].sample = nullptr;
	}
}

Sound *SpeechSpeaker::loadSample(int index) {
	Sound *created = AudioManager::createDefaultSound(_engine, _engine->_audioManager);
	char buffer[AudioManager::kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s/speech/%s/%s%04d.mp3", _engine->_gamePath, _engine->_mainplaceName, _name, index);

	if (created->load(buffer, 0, 1)) {
		return created;
	}

	_engine->_debugLog->logError("error reading speech sample: %s", buffer);
	delete created;
	return nullptr;
}

Speech::Speech(ZeroComicoEngine *owner) : _testSpeaker(0), _testLine(0), _testModeEnabled(1), _engine(owner) {
	_traceBuffer[0] = 0;
	_filePath[0] = 0;
	memset(_testPreviousKey, 0, sizeof(_testPreviousKey));
}

void Speech::freeEntryList(SpeechEntry *entry) {
	if (!entry) {
		warning("Speech::freeEntryList(): no entry");

		return;
	}

	if (!entry->keep && entry->sample) {
		entry->sample->unload();
		delete entry->sample;
		entry->sample = nullptr;
	}
}

void Speech::updateTestMode() {
	uint8 *keys = _engine->_keyInput->_keyState;
	bool changed = false;

	if (!_testPreviousKey[0]) {
		changed = (keys[kKeyRight] & kKeyDownMask) != 0;
	}

	_testPreviousKey[0] = keys[kKeyRight] & kKeyDownMask;

	if (!_testPreviousKey[1] && (keys[kKeyLeft] & kKeyDownMask) != 0) {
		_testLine -= 2;
		if (_testLine < 0) {
			_testLine = 0;
		}

		changed = true;
	}

	_testPreviousKey[1] = keys[kKeyLeft] & kKeyDownMask;

	if (!_testPreviousKey[2] && (keys[kKeyUp] & kKeyDownMask) != 0) {
		changed = true;
		_testLine = 0;
		++_testSpeaker;

		if (_testSpeaker >= kMaxSpeakers || !_speakers[_testSpeaker]._name[0]) {
			--_testSpeaker;
		}
	}

	_testPreviousKey[2] = keys[kKeyUp] & kKeyDownMask;

	if (!_testPreviousKey[3] && (keys[kKeyDown] & kKeyDownMask) != 0) {
		changed = true;
		_testLine = 0;
		--_testSpeaker;

		if (_testSpeaker < 0 || !_speakers[_testSpeaker]._name[0]) {
			++_testSpeaker;
		}
	}

	_testPreviousKey[3] = keys[kKeyDown] & kKeyDownMask;

	if (!changed || !_testModeEnabled) {
		return;
	}

	SpeechSpeaker *speaker = &_speakers[_testSpeaker];

	if (_testLine) {
		const char *previousText = speaker->_entries[_testLine - 1].text;
		if (previousText) {
			char digits[kSpeechIndexDigits + 1];

			memcpy(digits, previousText + 1, kSpeechIndexDigits);
			digits[kSpeechIndexDigits] = 0;
			speaker->unloadSample(atoi(digits));
		}
	}

	bool proceed = _testLine < speaker->_entryCount;
	if (!proceed) {
		_testLine = 0;
		++_testSpeaker;
		proceed = _testSpeaker < kMaxSpeakers && _speakers[_testSpeaker]._name[0];
	}

	if (proceed) {
		speaker = &_speakers[_testSpeaker];

		Character *character = static_cast<Character *>(_engine->_world._characters.find(speaker->_name));
		if (!character) {
			warning("Speech::updateTestMode(): no character named '%s'", speaker->_name);

			return;
		}

		char *text = speaker->_entries[_testLine].text;
		if (!text) {
			warning("Speech::updateTestMode(): line %d of '%s' has no text", _testLine, speaker->_name);

			return;
		}

		character->stopSay();
		character->say(text, 0, 0);
		Layer::printfColored(_engine->_characterCombat->_sayOverlay, 5.0f, 60.0f, (int)character->_speechColor, "%s: \"%s\"", character->_name, text);
		++_testLine;
	} else {
		_testModeEnabled = 0;
	}
}

int Speech::resetSpeakers() {
	for (int i = 0; i < kMaxSpeakers && _speakers[i]._name[0]; ++i) {
		_speakers[i].clear();
	}

	if (_engine->_speechTracing) {
		snprintf(_filePath, sizeof(_filePath), "%s/%s/gameplay/%s%s", _engine->_gamePath, _engine->_mainplaceName, "speech", _engine->_scriptExtension);
		trace("//SpeechTracer File Map!MainPlace: %s ... %s // %s \n//------------------------\n\n", _engine->_mainplaceName, "Sep 28 2001", "11:20:54");
	}

	return 1;
}

void Speech::clearSpeakers() {
	for (int i = 0; i < kMaxSpeakers && _speakers[i]._name[0]; ++i) {
		_speakers[i].clear();
	}
}

int Speech::trace(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	if (_engine->_speechTracing) {
		vsnprintf(_traceBuffer, sizeof(_traceBuffer), format, arguments);
	}

	va_end(arguments);
	return 1;
}

int Speech::findTextIndex(SpeechSpeaker *speaker, const char *text) {
	int skip = 0;

	if (!_engine->_speechTracing) {
		skip = kSpeechPrefixLength;
	}

	for (int i = 0; i < speaker->_entryCount; ++i) {
		const char *entryText = speaker->_entries[i].text;
		if (entryText && scumm_stricmp(entryText + skip, text) == 0) {
			return i;
		}
	}

	return -1;
}

int Speech::registerText(const char *speakerName, char *text) {
	if (!text || !*text || !TextStream::firstToken(_engine->_textContext, text)) {
		return 0;
	}

	SpeechSpeaker *speaker = findSpeaker(speakerName);
	if (!speaker) {
		return 0;
	}

	int index = findTextIndex(speaker, text);
	if (index >= 0) {
		if (!_engine->_speechTracing) {
			snprintf(_traceBuffer, sizeof(_traceBuffer), "_%04d%s", index, text);
			memcpy(text, _traceBuffer, strlen(_traceBuffer) + 1);
		}
	} else {
		index = speaker->_entryCount;
		if (index >= SpeechSpeaker::kMaxEntries) {
			warning("Speech::registerText(): the speaker '%s' has more than %d lines", speaker->_name, (int)SpeechSpeaker::kMaxEntries);

			return 0;
		}

		if (!_engine->_speechTracing) {
			snprintf(_traceBuffer, sizeof(_traceBuffer), "_%04d%s", index, text);
			memcpy(text, _traceBuffer, strlen(_traceBuffer) + 1);
		}

		uint32 length = strlen(text);
		char *copy = new char[length + 1];

		memcpy(copy, text, length + 1);
		speaker->_entries[index].text = copy;
		speaker->_entries[index].sample = nullptr;

		if (_engine->_speechTracing) {
			Sound *probe = AudioManager::createDefaultSound(_engine, _engine->_audioManager);
			char path[AudioManager::kPathBufferSize];

			snprintf(path, sizeof(path), "%s/speech/%s/%s%04d.mp3", _engine->_gamePath, _engine->_mainplaceName, speaker->_name, speaker->_entryCount);

			if (probe->load(path, 0, 1)) {
				probe->unload();
			}

			delete probe;
			snprintf(_traceBuffer, sizeof(_traceBuffer), "%s: \"%s\"\n", speaker->_name, text);
			_engine->_debugLog->appendToFile(_filePath, _traceBuffer);
		}

		++speaker->_entryCount;
	}

	return 1;
}

SpeechSpeaker *Speech::findSpeaker(const char *speakerName) {
	int i = 0;
	while (i < kMaxSpeakers && _speakers[i]._name[0]) {
		if (scumm_stricmp(speakerName, _speakers[i]._name) == 0) {
			return &_speakers[i];
		}

		++i;
	}

	if (i >= kMaxSpeakers) {
		warning("Speech::findSpeaker(): no free slot for the speaker '%s'", speakerName);

		return nullptr;
	}

	if (strlen(speakerName) >= sizeof(_speakers[i]._name)) {
		warning("Speech::findSpeaker(): the speaker name '%s' is longer than %d characters", speakerName, (int)sizeof(_speakers[i]._name) - 1);
	}

	Common::strlcpy(_speakers[i]._name, speakerName, sizeof(_speakers[i]._name));
	_speakers[i]._entryCount = 0;
	return &_speakers[i];
}

Sound *Speech::getTextSample(const char *speakerName, const uint8 *text, SpeechEntry **entries, int keep) {
	if (*text != '_') {
		return nullptr;
	}

	SpeechSpeaker *speaker = findSpeaker(speakerName);
	if (!speaker) {
		return nullptr;
	}

	char digits[kSpeechIndexDigits + 1];
	int length = 0;
	while (length < kSpeechIndexDigits && text[1 + length]) {
		digits[length] = (char)text[1 + length];
		++length;
	}

	digits[length] = 0;

	int index = atoi(digits);
	if (index < 0 || index >= SpeechSpeaker::kMaxEntries) {
		warning("Speech::getTextSample(): line %d of '%s' is out of range", index, speakerName);

		return nullptr;
	}

	SpeechEntry *entry = &speaker->_entries[index];
	Sound *found = entry->sample;
	if (!found) {
		found = speaker->loadSample(index);
	}

	entry->sample = found;
	entry->keep = keep;

	if (entries) {
		*entries = entry;
	}

	return found;
}

uint8 *Speech::playTextSample(const char *speakerName, uint8 *text, SpeechEntry **entries, int play) {
	if (*text != '_') {
		return text;
	}

	if (play) {
		if (!entries) {
			warning("Speech::playTextSample(): no entry slot");

			return text;
		}

		if (!*entries) {
			getTextSample(speakerName, text, entries, 0);
		}

		if (!*entries) {
			return text;
		}

		if (!_engine->_audioManager->_systemOpen) {
			(*entries)->sample = nullptr;
		}

		if ((*entries)->sample) {
			(*entries)->sample->playPositioned(0, AudioManager::kClassSpeech, nullptr);
		}
	}

	if (_engine->_speechEnumeration) {
		return text;
	}

	return text + kSpeechPrefixLength;
}

} // End of namespace ZeroComico
