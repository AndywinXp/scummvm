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

#ifndef GK3_GAME_CONVERSATION_DATA_H
#define GK3_GAME_CONVERSATION_DATA_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/dialogue_cam_spec.h"
#include "gk3/game/listener_spec.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class ConversationData {
public:
	explicit ConversationData(const Common::String &label);
	explicit ConversationData(int dynamicCtor);
	~ConversationData();

	void addCamera(const DialogueCamSpec &spec);
	void addListener(const ListenerSpec &spec);
	uint32 getCameraNames(StdDeque<Common::String> *names);

	const Common::String &getLabel() const { return _label; }
	const Common::String &getFinalCam() const { return _finalCam; }
	const Common::String &getInitialCam() const { return _initialCam; }
	StdDeque<DialogueCamSpec> *getCameras() { return &_cameras; }
	StdDeque<ListenerSpec> *getListeners() { return &_listeners; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConversationData *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static ConversationData *createInstance();
	static ClassInfo *initClassInfo();

private:
	Common::String _label;
	Common::String _finalCam;
	Common::String _initialCam;
	StdDeque<DialogueCamSpec> _cameras;
	StdDeque<ListenerSpec> _listeners;
};

} // End of namespace Gk3

#endif // GK3_GAME_CONVERSATION_DATA_H
