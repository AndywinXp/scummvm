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

#ifndef GK3_GAME_DIALOGUE_SEQ_H
#define GK3_GAME_DIALOGUE_SEQ_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class DialogueSeq : public GNotifyTarget {
public:
	DialogueSeq(const Common::String &lineId, const Notify *externalNotify, int linesLeft, bool doFidgets);
	explicit DialogueSeq(int dynamicCtor);
	~DialogueSeq() override;

	void onNotifyTarget(int code) override;

	bool start();
	void stop();
	bool isSameSequence(const DialogueSeq *other) const;

	int getLinesLeft() const { return _linesLeft; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DialogueSeq *object, Persist *persist, int version);
	static DialogueSeq *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::String _line;
	int _linesLeft;
	bool _doFidgets;
	Notify _externalNotify;
};

} // End of namespace Gk3

#endif // GK3_GAME_DIALOGUE_SEQ_H
