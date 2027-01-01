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

#ifndef VIDEO_QUICKTIME_VR_HOTSPOTS_H
#define VIDEO_QUICKTIME_VR_HOTSPOTS_H

#include "common/array.h"
#include "common/str.h"

#include "video/quicktime/vr/cursors.h"
#include "video/quicktime/vr/player.h"
#include "video/quicktime/vr/world.h"

/**
 * @file
 * What the pointer does to the hot spots of a node: which of them answer, which
 * one the pointer is over, and what the pointer pressing and releasing it does.
 */

namespace QuickTimeVr {

/**
 * Which hot spots of a node answer the pointer.
 *
 * A hot spot can be switched by its id, by its type, or all at once. The id
 * wins over the type and the type over the general state, so a host can switch
 * every link off and one link on. Entering a node starts again with all of them
 * on.
 */
class HotSpotEnables {
public:
	HotSpotEnables() : _disabledByDefault(false) {}

	/** Every hot spot answers again, and what was switched is forgotten. */
	void reset();

	/**
	 * Switch hot spots.
	 *
	 * @param kind    0 one hot spot, 1 every hot spot of a type, 2 all of them.
	 * @param value   The id of the hot spot, or its type.
	 * @param type    The type of the hot spot with that id, for kind 0.
	 * @param enable  Whether they answer.
	 */
	void set(uint32 kind, uint32 value, QuickTime::OSType type, bool enable);

	bool isEnabled(uint32 id, QuickTime::OSType type) const;

private:
	struct IdEntry {
		uint32 id;
		QuickTime::OSType type;
		bool enabled;
	};

	struct TypeEntry {
		QuickTime::OSType type;
		bool enabled;
	};

	void setById(uint32 id, QuickTime::OSType type, bool enable);
	void setByType(QuickTime::OSType type, bool enable);

	bool _disabledByDefault;
	Common::Array<IdEntry> _ids;
	Common::Array<TypeEntry> _types;
};

/**
 * What the hot spot code needs of the player that owns it.
 */
class HotSpotHost {
public:
	virtual ~HotSpotHost() {}

	/** The hot spot of the node with an id, 0 when it has none. */
	virtual const HotSpot *findHotSpot(uint32 id) const = 0;

	/**
	 * The host is told that the pointer entered, moved within or left a hot
	 * spot.
	 */
	virtual void tellMouseOver(uint32 id, HotSpotEvent event) = 0;

	/**
	 * The movie may have a script for the pointer entering or leaving a hot spot: the host is told 'entr' or
	 * 'exit' with the id.
	 */
	virtual void tellNodeEvent(QuickTime::OSType type, uint32 id) {}

	/** The text that the bar shows: the name of the hot spot, or empty. */
	virtual void showStatus(const Common::String &text) = 0;

	/** Show a cursor, if the pointer may change it now. */
	virtual void showCursor(const CursorRef &cursor) = 0;

	virtual int32 activate(const HotSpot &hotSpot) = 0;
};

/**
 * Follows the hot spot under the pointer and what is done to it.
 *
 * It owns the switches of the hot spots and the memory of which one the pointer
 * was over, so that the host hears of an enter, then of moves within the hot
 * spot, then of a leave. The cursor and the text of the bar follow the hot spot
 * that is entered.
 */
class HotSpotTracker {
public:
	/**
	 * @param host  The player; it must outlive the tracker.
	 */
	explicit HotSpotTracker(HotSpotHost &host);

	HotSpotEnables &enables() { return _enables; }
	const HotSpotEnables &enables() const { return _enables; }

	/** The id of the hot spot that the pointer is over now, 0 for none. */
	uint32 current() const { return _current; }

	/**
	 * The pointer is over a place of the picture where a hot spot may be.
	 *
	 * Tells the host about entering, moving within and leaving, shows the cursor
	 * and the name of the hot spot, and leaves the cursor to the caller when no
	 * hot spot answers.
	 *
	 * @param id  The hot spot under the pointer, 0 for none.
	 * @return whether a hot spot that answers is under the pointer
	 */
	bool pointerOver(uint32 id);

	/**
	 * The pointer is pressed on a hot spot: its cursor for that.
	 *
	 * @param id  The hot spot under the pointer.
	 * @return whether the hot spot answers
	 */
	bool pointerPressed(uint32 id);

	/**
	 * The pointer is released on the hot spot that it was pressed on: do what the
	 * hot spot does.
	 *
	 * @return whether the hot spot answers
	 */
	bool pointerReleased(uint32 id);

	/**
	 * The type of a hot spot of the node.
	 *
	 * @return 'undf' for an id that the node does not know
	 */
	QuickTime::OSType typeOf(uint32 id) const;

private:
	bool answers(uint32 id, QuickTime::OSType &type) const;
	int32 customCursor(uint32 id, int phase) const;

	HotSpotHost &_host;
	HotSpotEnables _enables;
	uint32 _current;
};

} // End of namespace QuickTimeVr

#endif
