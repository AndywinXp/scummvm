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

#ifndef ZEROCOMICO_SAVEGAME_H
#define ZEROCOMICO_SAVEGAME_H

#include "common/memstream.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Graphics {
struct Surface;
}

namespace ZeroComico {

class Layer;
class ScriptInstruction;
class TextStream;
class TextStreamContext;
class ZeroComicoEngine;

class SaveHeader {
public:
	int _valid;
	char _mainPlace[32];
	char _image[32];
	char _date[64];

	SaveHeader();
};

class SaveGame {
public:
	enum {
		kSlotCount = 10
	};

	Common::MemoryWriteStreamDynamic *_saveStream;

	SaveGame(ZeroComicoEngine *owner);
	~SaveGame();

	static Common::String makeFileName(const Common::String &target, const Common::String &name);
	static Common::String slotName(int slot);
	static Common::String snapshotName(int slot);
	static Graphics::Surface *loadSnapshotThumbnail(const Common::String &fileName);

	int openForWrite();
	int writeToken(const char *token);
	int writeNewline();
	int writeSpace();
	int writeInts(const int32 *values, int count);
	int writeFloats(const float *values, int count);
	int writeThreads(ScriptInstruction **table, int tableFlag);
	void clearThreadTable(ScriptInstruction **table);
	int compressFile(const char *fileName);
	int restoreThread(ScriptInstruction **table, int scriptId, int index, const char *commandName);
	int save(const char *fileName);
	int readHeader(const char *fileName, SaveHeader *header, int fromMemory);
	int load(const char *fileName, int fromMemory);
	int writeCompressed(uint32 size, const void *buffer, const char *fileName);
	bool saveSnapshot(Layer *layer, int slot);
	bool saveScreenSnapshot(int slot);
	bool loadSnapshot(Layer *layer, int slot);

private:
	TextStreamContext *_ownContext;
	ZeroComicoEngine *_engine;

	TextStreamContext *getTextContext();
	bool readToken(TextStream *stream, char *destination);
};

class SaveManager {
public:
	SaveManager(ZeroComicoEngine *owner);
	void update();
	int writeMainplaceIndex(const char *fileName, const char *mainplaceText);
	const char *readMainplaceIndex(const char *fileName, int *index);
	bool isStateStable() const;
	bool isResizeSafe() const;
	bool requestLoad(int slot);

private:
	ZeroComicoEngine *_engine;

	void loadAndEnterRoom(const char *fileName);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_SAVEGAME_H
