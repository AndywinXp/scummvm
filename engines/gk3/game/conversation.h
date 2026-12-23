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

#ifndef GK3_GAME_CONVERSATION_H
#define GK3_GAME_CONVERSATION_H

#include "common/scummsys.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"

namespace Gk3 {

class ClassInfo;
class ConversationData;
class Persist;

class Conversation : public GNotifyTarget {
public:
	explicit Conversation(ConversationData *data);
	explicit Conversation(int dynamicCtor);
	~Conversation() override;

	void onNotifyTarget(int code) override;

	void begin(const Notify *notify);
	void end(const Notify *notify);
	void finishBegin();
	void finishEnd();

	ConversationData *getData() const { return _data; }
	int getNotifyCount() const { return _notifyCount; }
	bool isEntering() const { return _entering; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Conversation *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static Conversation *createInstance();
	static ClassInfo *initClassInfo();

private:
	ConversationData *_data;
	int _notifyCount;
	bool _entering;
	bool _pending;
	Notify _beginNotify;
	Notify _endNotify;
};

} // End of namespace Gk3

#endif // GK3_GAME_CONVERSATION_H
