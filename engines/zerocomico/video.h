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

#ifndef ZEROCOMICO_VIDEO_H
#define ZEROCOMICO_VIDEO_H

#include "common/scummsys.h"

#include "zerocomico/lucifer.h"

namespace Video {
class AVIDecoder;
}

namespace ZeroComico {

class GameImage;

class Film {
public:
	Video::AVIDecoder *_decoder;
	GameImage *_frameImage;
	int _escapeWasDown;

	Film();
	~Film();
	static Film *open(char *fileName);
	static int update(Film *film, int loop);
	static void close(Film *film);
	int run();
	int updateSample();
	int stop();
	int seek(int64 position);
};

class EntityFilm {
public:
	Entity *_entity = nullptr;
	void *_userData = nullptr;
	E3d::SensorSet *_sensor = nullptr;
	EntityFilmCallback _callback = nullptr;

	static int filmCallback(E3d::SensorSet *sensor, void *other, void *userPointer);
	void setEnable(int mode, int enable);
	void getVector(Vec3 *out);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_VIDEO_H
