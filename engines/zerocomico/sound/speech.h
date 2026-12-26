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

#ifndef ZEROCOMICO_SOUND_SPEECH_H
#define ZEROCOMICO_SOUND_SPEECH_H

#include "common/scummsys.h"

namespace ZeroComico {

class Sound;
class ZeroComicoEngine;

struct SpeechEntry {
	int keep = 0;
	char *text = nullptr;
	Sound *sample = nullptr;
};

class SpeechSpeaker {
public:
	enum {
		kMaxEntries = 1024
	};

	char _name[32];
	int32 _entryCount;
	SpeechEntry *_entries;

	SpeechSpeaker();
	~SpeechSpeaker();
	void clear();
	void unloadSample(int index);
	Sound *loadSample(int index);

private:
	ZeroComicoEngine *_engine;
};

class Speech {
public:
	enum {
		kMaxSpeakers = 32,
		kTraceBufferSize = 4096,
		kFilePathSize = 1024
	};

	SpeechSpeaker _speakers[kMaxSpeakers];
	char _traceBuffer[kTraceBufferSize];
	char _filePath[kFilePathSize];
	int _testSpeaker;
	int _testLine;
	int _testPreviousKey[4];
	int _testModeEnabled;

	Speech(ZeroComicoEngine *owner);
	void freeEntryList(SpeechEntry *entry);
	void updateTestMode();
	int resetSpeakers();
	void clearSpeakers();
	int trace(const char *format, ...);
	int findTextIndex(SpeechSpeaker *speaker, const char *text);
	int registerText(const char *speakerName, char *text);
	SpeechSpeaker *findSpeaker(const char *speakerName);
	Sound *getTextSample(const char *speakerName, const uint8 *text, SpeechEntry **entries, int keep);
	uint8 *playTextSample(const char *speakerName, uint8 *text, SpeechEntry **entries, int play);

private:
	ZeroComicoEngine *_engine;
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_SOUND_SPEECH_H
