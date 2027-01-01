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

#include "video/quicktime/modern/sprite_atoms.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The bytes before the root atom of a container image, and the size of the header of an atom
const uint32 kContainerHeaderSize = 12;
const uint32 kAtomHeaderSize = 20;

// Containers are shallow; a deeper one is damaged
const uint kMaxDepth = 12;

} // End of anonymous namespace

SpriteAtomContainer::SpriteAtomContainer() {
}

void SpriteAtomContainer::clear() {
	_bytes.clear();
	_atoms.clear();
}

bool SpriteAtomContainer::load(const byte *data, uint32 size) {
	clear();

	if (!data || size < kContainerHeaderSize + kAtomHeaderSize)
		return false;

	_bytes.resize(size);
	memcpy(_bytes.data(), data, size);

	Atom root = 0;
	if (!readAtom(kContainerHeaderSize, size, 0, 0, root)) {
		clear();
		return false;
	}

	return true;
}

bool SpriteAtomContainer::readAtom(uint32 offset, uint32 limit, Atom parent, uint depth, Atom &made) {
	if (depth > kMaxDepth || offset > limit || limit - offset < kAtomHeaderSize)
		return false;

	const byte *header = _bytes.data() + offset;
	const uint32 size = READ_BE_UINT32(header);
	if (size < kAtomHeaderSize || size > limit - offset)
		return false;

	const uint16 children = READ_BE_UINT16(header + 14);
	if ((uint32)children * kAtomHeaderSize > size - kAtomHeaderSize)
		return false;

	Node node;
	node.type = READ_BE_UINT32(header + 4);
	node.id = (int32)READ_BE_UINT32(header + 8);
	node.dataOffset = offset + kAtomHeaderSize;
	node.dataSize = children ? 0 : size - kAtomHeaderSize;
	node.parent = parent;
	node.firstChild = 0;
	node.nextSibling = 0;
	node.childCount = children;
	_atoms.push_back(node);
	made = (Atom)_atoms.size();

	uint32 at = offset + kAtomHeaderSize;
	const uint32 end = offset + size;
	Atom previous = 0;
	for (uint i = 0; i < children; i++) {
		Atom child = 0;
		if (!readAtom(at, end, made, depth + 1, child))
			return false;

		if (previous)
			_atoms[previous - 1].nextSibling = child;
		else
			_atoms[made - 1].firstChild = child;

		previous = child;
		at += READ_BE_UINT32(_bytes.data() + at);
	}

	return true;
}

const SpriteAtomContainer::Node *SpriteAtomContainer::node(Atom atom) const {
	return atom >= 1 && atom <= _atoms.size() ? &_atoms[atom - 1] : nullptr;
}

SpriteAtomContainer::Atom SpriteAtomContainer::findChild(Atom parent, OSType type, uint index, int32 *id) const {
	if (!index)
		return 0;

	const Node *owner = node(parent ? parent : kRoot);
	if (!owner)
		return 0;

	uint seen = 0;
	for (Atom child = owner->firstChild; child; child = _atoms[child - 1].nextSibling) {
		if (type && _atoms[child - 1].type != type)
			continue;

		if (++seen == index) {
			if (id)
				*id = _atoms[child - 1].id;

			return child;
		}
	}

	return 0;
}

SpriteAtomContainer::Atom SpriteAtomContainer::findChildById(Atom parent, OSType type, int32 id) const {
	const Node *owner = node(parent ? parent : kRoot);
	if (!owner)
		return 0;

	for (Atom child = owner->firstChild; child; child = _atoms[child - 1].nextSibling) {
		if ((!type || _atoms[child - 1].type == type) && _atoms[child - 1].id == id)
			return child;
	}

	return 0;
}

uint SpriteAtomContainer::countChildren(Atom parent, OSType type) const {
	const Node *owner = node(parent ? parent : kRoot);
	if (!owner)
		return 0;

	if (!type)
		return owner->childCount;

	uint count = 0;
	for (Atom child = owner->firstChild; child; child = _atoms[child - 1].nextSibling) {
		if (_atoms[child - 1].type == type)
			count++;
	}

	return count;
}

SpriteAtomContainer::Atom SpriteAtomContainer::firstChild(Atom parent) const {
	const Node *owner = node(parent ? parent : kRoot);
	return owner ? owner->firstChild : 0;
}

SpriteAtomContainer::Atom SpriteAtomContainer::nextSibling(Atom atom) const {
	const Node *found = node(atom);
	return found ? found->nextSibling : 0;
}

OSType SpriteAtomContainer::typeOf(Atom atom) const {
	const Node *found = node(atom);
	return found ? found->type : 0;
}

int32 SpriteAtomContainer::idOf(Atom atom) const {
	const Node *found = node(atom);
	return found ? found->id : 0;
}

const byte *SpriteAtomContainer::dataOf(Atom atom, uint32 &size) const {
	size = 0;
	const Node *found = node(atom);
	if (!found || found->childCount)
		return nullptr;

	size = found->dataSize;
	return _bytes.data() + found->dataOffset;
}

int SpriteAtomContainer::copyData(Atom atom, void *buffer, uint32 size, bool mayBeShorter) const {
	uint32 held = 0;
	const byte *data = dataOf(atom, held);
	if (!data || held > size || (held < size && !mayBeShorter))
		return -1;

	memcpy(buffer, data, held);
	return (int)held;
}

} // End of namespace QuickTimeModern
