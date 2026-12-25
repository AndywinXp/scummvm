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

#include "common/scummsys.h"
#include "common/stream.h"

namespace ZeroComico {

class ZeroComicoEngine;

class SaveHeader {
public:
	int valid;
	char mainPlace[32];
	char image[32];
	char date[64];

	SaveHeader();
};

class SaveGame {
public:
	ZeroComicoEngine *engine;
	Common::WriteStream *saveStream;

	SaveGame(ZeroComicoEngine *engine);
	int openForWrite(char *);
	int closeFile();
	int writeToken(char *);
	int writeNewline();
	int writeSpace();
	int writeInts(int *, int);
	int writeFloats(float *, int);
	int writeThreads(void *, int);
	void *clearThreadTable(void *);
	int compressFile(char *);
	int restoreThread(void *, int, int, char *);
	int save(char *);
	int readHeader(const char *, SaveHeader *, int);
	int load(const char *, int);
	int writeCompressed(uint32, void *, char *);
};

class SaveManager {
public:
	ZeroComicoEngine *engine;

	SaveManager(ZeroComicoEngine *engine);
	void update();
	int writeMainplaceIndex(const char *, const char *);
	const char *readMainplaceIndex(const char *, int *);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_SAVEGAME_H
