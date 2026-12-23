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

#ifndef GK3_GAME_DIALOGUE_LINE_H
#define GK3_GAME_DIALOGUE_LINE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"

namespace Gk3 {

class Actor;
class ClassInfo;
class Persist;

class DialogueLine : public GNotifyTarget {
public:
	DialogueLine(const Common::String &lineId, const Notify *externalNotify, bool doFidgets);
	explicit DialogueLine(int dynamicCtor);
	~DialogueLine() override;

	void onNotifyTarget(int code) override;

	bool start();
	void stop();
	void sendExternalNotify();
	void setSpeaker(int noun, Actor *actor);
	void setCaption(const char *text);
	bool isSameLine(const DialogueLine *other) const;

	const Common::String &getLine() const { return _line; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DialogueLine *object, Persist *persist, int version);
	static DialogueLine *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::String _line;
	Actor *_actor;
	int _noun;
	bool _doFidgets;
	Notify _externalNotify;
	uint32 _captionHandle;
};

} // End of namespace Gk3

#endif // GK3_GAME_DIALOGUE_LINE_H
