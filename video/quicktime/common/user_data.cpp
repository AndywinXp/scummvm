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

#include "video/quicktime/common/user_data.h"

#include "common/algorithm.h"
#include "common/endian.h"

namespace QuickTime {

namespace {

// The order of the earlier releases: the type as a little endian word, signed, then the place in the file
struct LegacyKey {
	int32 type;
	uint index;
};

int32 legacyTypeKey(OSType type) {
	return (int32)SWAP_BYTES_32(type);
}

bool legacyKeyLess(const LegacyKey &a, const LegacyKey &b) {
	if (a.type != b.type)
		return a.type < b.type;

	return a.index < b.index;
}

void sortedItems(const Common::Array<UserDataItem> &items, Common::Array<LegacyKey> &keys) {
	for (uint i = 0; i < items.size(); i++) {
		LegacyKey key;
		key.type = legacyTypeKey(items[i].type);
		key.index = i;
		keys.push_back(key);
	}

	Common::sort(keys.begin(), keys.end(), legacyKeyLess);
}

int32 setError(ComponentResult *error, ComponentResult value) {
	if (error)
		*error = value;

	return value;
}

}

const UserDataItem *UserDataView::find(OSType type, int32 index) const {
	if (!_items || _items->empty())
		return nullptr;

	if (modern()) {
		for (uint i = 0; i < _items->size(); i++) {
			if ((*_items)[i].type == type && --index == 0)
				return &(*_items)[i];
		}

		return nullptr;
	}

	Common::Array<LegacyKey> keys;
	sortedItems(*_items, keys);

	uint first = 0;
	while (first < keys.size() && keys[first].type != legacyTypeKey(type))
		first++;

	if (first == keys.size() || index < 1)
		return nullptr;

	// The earlier releases count the items of the type first and want the index within that count
	uint count = 0;
	while (first + count < keys.size() && keys[first + count].type == legacyTypeKey(type))
		count++;

	if ((uint)index > count)
		return nullptr;

	return &(*_items)[keys[first + index - 1].index];
}

int16 UserDataView::countType(OSType type, ComponentResult *error) const {
	setError(error, kNoErr);
	if (!_items)
		return 0;

	int16 count = 0;
	for (uint i = 0; i < _items->size(); i++) {
		if ((*_items)[i].type == type)
			count++;
	}

	if (!modern() && !count)
		setError(error, kUserDataItemNotFound);

	return count;
}

OSType UserDataView::nextType(OSType type, ComponentResult *error) const {
	setError(error, kNoErr);
	if (!_items || _items->empty()) {
		if (!modern())
			setError(error, kUserDataItemNotFound);

		return 0;
	}

	if (modern()) {
		if (!type)
			return (*_items)[0].type;

		// The first item of the type, then the next item that is the first of its own type
		uint at = 0;
		while (at < _items->size() && (*_items)[at].type != type)
			at++;

		for (at++; at < _items->size(); at++) {
			const OSType candidate = (*_items)[at].type;
			uint firstOfType = 0;
			while ((*_items)[firstOfType].type != candidate)
				firstOfType++;

			if (firstOfType == at)
				return candidate;
		}

		return 0;
	}

	Common::Array<LegacyKey> keys;
	sortedItems(*_items, keys);

	if (!type)
		return (*_items)[keys[0].index].type;

	uint at = 0;
	while (at < keys.size() && keys[at].type != legacyTypeKey(type))
		at++;

	if (at == keys.size()) {
		setError(error, kUserDataItemNotFound);
		return 0;
	}

	while (at < keys.size() && keys[at].type == legacyTypeKey(type))
		at++;

	if (at == keys.size()) {
		setError(error, kUserDataItemNotFound);
		return 0;
	}

	return (*_items)[keys[at].index].type;
}

ComponentResult UserDataView::item(OSType type, int32 index, Common::Array<byte> &data) const {
	data.clear();

	const UserDataItem *found = find(type, index);
	if (!found)
		return kUserDataItemNotFound;

	data = found->data;
	return kNoErr;
}

ComponentResult UserDataView::itemValue(OSType type, int32 index, void *destination, uint32 size) const {
	if (!modern())
		return kUserDataParamErr;

	const UserDataItem *found = find(type, index ? index : 1);
	if (!found)
		return kUserDataItemNotFound;

	if (!destination)
		return kNoErr;

	if (!size || found->data.size() != size)
		return kUserDataParamErr;

	memcpy(destination, found->data.data(), size);
	return kNoErr;
}

ComponentResult UserDataView::text(OSType type, int32 index, int16 regionTag, Common::String &text) const {
	text.clear();

	const UserDataItem *found = find(type, index);
	if (!found)
		return kUserDataItemNotFound;

	const byte *bytes = found->data.data();
	const int32 total = (int32)found->data.size();

	if (modern()) {
		// The records are walked while four bytes of a header remain; a length that leaves the item is no record
		int32 offset = 0;
		while (total - offset >= 4 && (int16)READ_BE_UINT16(bytes + offset + 2) != regionTag) {
			const int16 length = (int16)READ_BE_UINT16(bytes + offset);
			if (length < 0 || offset + length + 4 > total)
				return kUserDataItemNotFound;

			offset += length + 4;
		}

		if (total - offset < 4)
			return kUserDataItemNotFound;

		const int16 length = (int16)READ_BE_UINT16(bytes + offset);
		if (length < 0 || offset + 4 + length > total)
			return kUserDataItemNotFound;

		text = Common::String((const char *)bytes + offset + 4, length);
		return kNoErr;
	}

	if (total <= 0)
		return kNoErr;

	int32 offset = 0;
	for (;;) {
		if (offset + 4 > total)
			return kUserDataBadMovie;

		const uint32 textSize = READ_BE_UINT16(bytes + offset);
		const uint32 tag = READ_BE_UINT16(bytes + offset + 2);
		if (textSize == 0 || offset + (int32)textSize + 4 > total)
			return kUserDataBadMovie;

		if ((int32)tag == regionTag) {
			text = Common::String((const char *)bytes + offset + 4, textSize);
			return kNoErr;
		}

		offset += (int32)textSize + 4;
		if (total <= offset)
			return kUserDataItemNotFound;
	}
}

} // End of namespace QuickTime
