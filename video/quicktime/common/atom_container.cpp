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

#include "video/quicktime/common/atom_container.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTime {

namespace {

// The bytes before the root atom of a container image, and the size of the header of an atom
const uint32 kContainerHeaderSize = 12;
const uint32 kAtomHeaderSize = 20;

// The levels that a container may have: it only keeps a damaged file from nesting the reader
// without end. The lists of actions of a sprite nest the expressions of their parameters and
// go well beyond a dozen levels.
const uint kMaxDepth = 64;

// What dataOf() answers for a leaf without data, which is not the answer for an atom that has children
const byte kNoData[1] = {0};

} // End of anonymous namespace

AtomContainer::AtomContainer() {
}

void AtomContainer::clear() {
	_bytes.clear();
	_atoms.clear();
}

bool AtomContainer::load(const byte *data, uint32 size) {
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

bool AtomContainer::readAtom(uint32 offset, uint32 limit, Atom parent, uint depth, Atom &made) {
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
	node.removed = false;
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

const AtomContainer::Node *AtomContainer::node(Atom atom) const {
	return atom >= 1 && atom <= _atoms.size() && !_atoms[atom - 1].removed ? &_atoms[atom - 1] : nullptr;
}

AtomContainer::Node *AtomContainer::node(Atom atom) {
	return atom >= 1 && atom <= _atoms.size() && !_atoms[atom - 1].removed ? &_atoms[atom - 1] : nullptr;
}

AtomContainer::Atom AtomContainer::findChild(Atom parent, OSType type, uint index, int32 *id) const {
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

AtomContainer::Atom AtomContainer::findChildById(Atom parent, OSType type, int32 id) const {
	const Node *owner = node(parent ? parent : kRoot);
	if (!owner)
		return 0;

	for (Atom child = owner->firstChild; child; child = _atoms[child - 1].nextSibling) {
		if ((!type || _atoms[child - 1].type == type) && _atoms[child - 1].id == id)
			return child;
	}

	return 0;
}

uint AtomContainer::countChildren(Atom parent, OSType type) const {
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

AtomContainer::Atom AtomContainer::firstChild(Atom parent) const {
	const Node *owner = node(parent ? parent : kRoot);
	return owner ? owner->firstChild : 0;
}

AtomContainer::Atom AtomContainer::nextSibling(Atom atom) const {
	const Node *found = node(atom);
	return found ? found->nextSibling : 0;
}

OSType AtomContainer::typeOf(Atom atom) const {
	const Node *found = node(atom);
	return found ? found->type : 0;
}

int32 AtomContainer::idOf(Atom atom) const {
	const Node *found = node(atom);
	return found ? found->id : 0;
}

const byte *AtomContainer::dataOf(Atom atom, uint32 &size) const {
	size = 0;
	const Node *found = node(atom);
	if (!found || found->childCount)
		return nullptr;

	size = found->dataSize;
	return size ? _bytes.data() + found->dataOffset : kNoData;
}

int AtomContainer::copyData(Atom atom, void *buffer, uint32 size, bool mayBeShorter) const {
	uint32 held = 0;
	const byte *data = dataOf(atom, held);
	if (!data || held > size || (held < size && !mayBeShorter))
		return -1;

	memcpy(buffer, data, held);
	return (int)held;
}

void AtomContainer::create() {
	clear();
	makeNode(MKTAG('s', 'e', 'a', 'n'), 1, nullptr, 0, 0);
}

uint AtomContainer::depthOf(Atom atom) const {
	uint depth = 0;
	for (const Node *found = node(atom); found && found->parent; found = node(found->parent))
		depth++;

	return depth;
}

AtomContainer::Atom AtomContainer::makeNode(OSType type, int32 id, const byte *data, uint32 size, Atom parent) {
	Node made;
	made.type = type;
	made.id = id;
	made.dataOffset = _bytes.size();
	made.dataSize = size;
	made.parent = parent;
	made.firstChild = 0;
	made.nextSibling = 0;
	made.childCount = 0;
	made.removed = false;

	if (size) {
		Common::Array<byte> copy(data, size);
		_bytes.push_back(copy);
	}

	_atoms.push_back(made);
	return (Atom)_atoms.size();
}

void AtomContainer::linkAfter(Atom parent, Atom previous, Atom child) {
	Node *owner = node(parent);
	if (previous) {
		_atoms[child - 1].nextSibling = _atoms[previous - 1].nextSibling;
		_atoms[previous - 1].nextSibling = child;
	} else {
		_atoms[child - 1].nextSibling = owner->firstChild;
		owner->firstChild = child;
	}

	owner->childCount++;
	owner->dataSize = 0;
}

void AtomContainer::detach(Atom atom) {
	Node *found = node(atom);
	Node *owner = node(found->parent);

	if (owner->firstChild == atom) {
		owner->firstChild = found->nextSibling;
	} else {
		Atom previous = owner->firstChild;
		while (_atoms[previous - 1].nextSibling != atom)
			previous = _atoms[previous - 1].nextSibling;

		_atoms[previous - 1].nextSibling = found->nextSibling;
	}

	owner->childCount--;
}

void AtomContainer::discard(Atom atom) {
	Atom child = _atoms[atom - 1].firstChild;
	while (child) {
		Atom next = _atoms[child - 1].nextSibling;
		discard(child);
		child = next;
	}

	_atoms[atom - 1].removed = true;
}

ComponentResult AtomContainer::insertChild(Atom parent, OSType type, int32 id, int index, const void *data, uint32 size, Atom *newAtom) {
	if (newAtom)
		*newAtom = 0;

	if (_atoms.empty())
		return kAtomErrInvalidContainer;

	if (!type)
		return kAtomErrInvalidType;

	if (!parent)
		parent = kRoot;

	Node *owner = node(parent);
	if (!owner)
		return kAtomErrInvalidAtom;

	if (id) {
		if (findChildById(parent, type, id))
			return kAtomErrDuplicate;
	} else {
		// The lowest id from 1 up that no child of the type has, counted in 16 bits
		int16 candidate = 1;
		if (findChildById(parent, type, candidate)) {
			while (candidate) {
				candidate = (int16)(candidate + 1);
				if (!findChildById(parent, type, candidate))
					break;
			}
		}

		if (!candidate)
			return kAtomErrMemFull;

		id = candidate;
	}

	if (owner->dataSize && !owner->childCount)
		return kAtomErrCannotBeLeaf;

	if (!index)
		index = (int16)(countChildren(parent, type) + 1);

	if (index <= 0 || index > 0x7FFF || (size && !data))
		return kAtomErrParam;

	if (owner->childCount == 0xFFFF || depthOf(parent) >= kMaxDepth)
		return kAtomErrMemFull;

	// The new atom goes before the child that has its place, or after the child of the type before it
	Atom previous = 0;
	Atom beforeThis = findChild(parent, type, index);
	if (beforeThis) {
		if (owner->firstChild != beforeThis) {
			previous = owner->firstChild;
			while (_atoms[previous - 1].nextSibling != beforeThis)
				previous = _atoms[previous - 1].nextSibling;
		}
	} else if (index == 1) {
		previous = owner->firstChild;
		while (previous && _atoms[previous - 1].nextSibling)
			previous = _atoms[previous - 1].nextSibling;
	} else {
		previous = findChild(parent, type, index - 1);
		if (!previous)
			return kAtomErrIndexInvalid;
	}

	Atom made = makeNode(type, id, (const byte *)data, size, parent);
	linkAfter(parent, previous, made);

	if (newAtom)
		*newAtom = made;

	return kNoErr;
}

ComponentResult AtomContainer::setData(Atom atom, const void *data, uint32 size) {
	if (_atoms.empty())
		return kAtomErrInvalidContainer;

	Node *found = node(atom ? atom : kRoot);
	if (!found)
		return kAtomErrInvalidAtom;

	if (found->childCount)
		return kAtomErrNotLeaf;

	if (size && !data)
		return kAtomErrParam;

	if (!size) {
		found->dataSize = 0;
	} else if (size <= found->dataSize) {
		memmove(_bytes.data() + found->dataOffset, data, size);
		found->dataSize = size;
	} else {
		// The data can be a part of this container, which the array may move
		Common::Array<byte> copy((const byte *)data, size);
		found->dataOffset = _bytes.size();
		found->dataSize = size;
		_bytes.push_back(copy);
	}

	return kNoErr;
}

ComponentResult AtomContainer::removeAtom(Atom atom) {
	if (_atoms.empty())
		return kAtomErrInvalidContainer;

	if (!atom || atom == kRoot)
		return kAtomErrParam;

	if (!node(atom))
		return kAtomErrInvalidAtom;

	detach(atom);
	discard(atom);
	return kNoErr;
}

AtomContainer::Atom AtomContainer::copySubtree(const AtomContainer &from, Atom atom, Atom parent) {
	const Node &source = from._atoms[atom - 1];
	Atom made = makeNode(source.type, source.id, from._bytes.data() + source.dataOffset, source.childCount ? 0 : source.dataSize, parent);

	Atom previous = 0;
	for (Atom child = source.firstChild; child; child = from._atoms[child - 1].nextSibling) {
		Atom copy = copySubtree(from, child, made);
		linkAfter(made, previous, copy);
		previous = copy;
	}

	return made;
}

ComponentResult AtomContainer::copyAtom(Atom atom, AtomContainer &target) const {
	if (_atoms.empty())
		return kAtomErrInvalidContainer;

	if (!atom || atom == kRoot) {
		clone(target);
		return kNoErr;
	}

	if (!node(atom))
		return kAtomErrInvalidAtom;

	// The target may be this container: build the copy aside
	AtomContainer built;
	built.create();
	Atom made = built.copySubtree(*this, atom, kRoot);
	built.linkAfter(kRoot, 0, made);
	target = built;
	return kNoErr;
}

void AtomContainer::clone(AtomContainer &target) const {
	AtomContainer built;
	if (!_atoms.empty())
		built.copySubtree(*this, kRoot, 0);

	target = built;
}

uint32 AtomContainer::sizeOfAtom(Atom atom) const {
	const Node &found = _atoms[atom - 1];
	uint32 size = kAtomHeaderSize + found.dataSize;
	for (Atom child = found.firstChild; child; child = _atoms[child - 1].nextSibling)
		size += sizeOfAtom(child);

	return size;
}

void AtomContainer::writeAtom(Atom atom, Common::Array<byte> &image) const {
	const Node &found = _atoms[atom - 1];

	byte header[kAtomHeaderSize];
	memset(header, 0, sizeof(header));
	WRITE_BE_UINT32(header, sizeOfAtom(atom));
	WRITE_BE_UINT32(header + 4, found.type);
	WRITE_BE_UINT32(header + 8, (uint32)found.id);
	WRITE_BE_UINT16(header + 14, found.childCount);
	image.push_back(Common::Array<byte>(header, kAtomHeaderSize));

	if (found.childCount) {
		for (Atom child = found.firstChild; child; child = _atoms[child - 1].nextSibling)
			writeAtom(child, image);
	} else if (found.dataSize) {
		image.push_back(Common::Array<byte>(_bytes.data() + found.dataOffset, found.dataSize));
	}
}

void AtomContainer::write(Common::Array<byte> &image) const {
	image.clear();
	if (_atoms.empty())
		return;

	image.resize(kContainerHeaderSize);
	memset(image.data(), 0, kContainerHeaderSize);
	writeAtom(kRoot, image);
}

} // End of namespace QuickTime
