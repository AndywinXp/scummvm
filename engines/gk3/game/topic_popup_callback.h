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

#ifndef GK3_GAME_TOPIC_POPUP_CALLBACK_H
#define GK3_GAME_TOPIC_POPUP_CALLBACK_H

#include "common/scummsys.h"

#include "gk3/base/timers.h"

namespace Gk3 {

class ClassInfo;
class NounObject;
class Persist;

class TopicPopupCallback : public Callback {
public:
	explicit TopicPopupCallback(NounObject *object);
	explicit TopicPopupCallback(int dynamicCtor);
	~TopicPopupCallback() override;

	void execute() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TopicPopupCallback *object, Persist *persist, int version);
	static TopicPopupCallback *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	NounObject *_object;
};

} // End of namespace Gk3

#endif // GK3_GAME_TOPIC_POPUP_CALLBACK_H
