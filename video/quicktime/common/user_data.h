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

#ifndef VIDEO_QUICKTIME_COMMON_USER_DATA_H
#define VIDEO_QUICKTIME_COMMON_USER_DATA_H

#include "common/array.h"
#include "common/str.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

namespace QuickTime {

/** The answers of the user data calls that a host compares against. */
enum UserDataError {
	kUserDataParamErr = -50,
	kUserDataItemNotFound = -2026,
	kUserDataBadMovie = -2010 // A text item whose records do not fit the item.
};

/**
 * The items of the user data ('udta') of a movie or a track, read as the original does.
 *
 * The releases from 3.0 walk the items in the order of the file and count an item of a type from 1.
 * The earlier releases keep the items sorted by type, compared as signed numbers of the type read
 * as a little endian word (the letters in reverse), and by their place in the file within a type.
 * The view does not own the items: the movie does, and outlives it.
 */
class UserDataView {
public:
	UserDataView() : _items(nullptr), _version(kVersion3_0) {}
	UserDataView(const Common::Array<UserDataItem> *items, Version version) : _items(items), _version(version) {}

	/** Whether the view is of a movie or a track: a default view is the user data that is not there. */
	bool valid() const { return _items != nullptr; }

	/**
	 * The number of items of a type (CountUserDataType).
	 *
	 * @param error  Receives what the original records: kNoErr, or kUserDataItemNotFound when
	 *               an earlier release finds none.
	 */
	int16 countType(OSType type, ComponentResult *error = nullptr) const;

	/**
	 * The type that follows a type in the list (GetNextUserDataType); a type of 0 gives the first.
	 *
	 * @return the type, 0 when there is none
	 */
	OSType nextType(OSType type, ComponentResult *error = nullptr) const;

	/**
	 * The contents of an item (GetUserData); the index counts from 1.
	 *
	 * @param data  Receives the bytes of the item without its header.
	 * @return kNoErr or kUserDataItemNotFound
	 */
	ComponentResult item(OSType type, int32 index, Common::Array<byte> &data) const;

	/**
	 * The contents of an item into a buffer of exactly its size (GetUserDataItem of the releases
	 * from 3.0; the earlier releases have no such call and answer kUserDataParamErr).
	 *
	 * @param destination  The buffer, or 0 to only ask whether the item is there.
	 * @param size         The size of the contents: the call wants it to be the size of the item.
	 * @param index        Counted from 1; 0 is the first item.
	 * @return kNoErr, kUserDataItemNotFound, or kUserDataParamErr for a size that does not fit
	 */
	ComponentResult itemValue(OSType type, int32 index, void *destination, uint32 size) const;

	/**
	 * The text of an item for a region tag (GetUserDataText): the item holds records of a 16 bit
	 * length, a 16 bit region tag and the text.
	 *
	 * @return kNoErr, kUserDataItemNotFound when the item or the tag is not there, or
	 *         kUserDataBadMovie for an earlier release that finds a record that does not fit
	 */
	ComponentResult text(OSType type, int32 index, int16 regionTag, Common::String &text) const;

private:
	const UserDataItem *find(OSType type, int32 index) const;
	bool modern() const { return _version >= kVersion3_0; }

	const Common::Array<UserDataItem> *_items;
	Version _version;
};

} // End of namespace QuickTime

#endif
