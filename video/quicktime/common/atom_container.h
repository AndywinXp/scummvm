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

#ifndef VIDEO_QUICKTIME_COMMON_ATOM_CONTAINER_H
#define VIDEO_QUICKTIME_COMMON_ATOM_CONTAINER_H

#include "common/array.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * A QT atom container, read-only: the nested atoms that the samples of the
 * sprite and tween tracks and the property atoms of a media are made of.
 *
 * The container is the image that a sample holds: twelve bytes of header, then
 * the root atom. An atom has a 20 byte header (size, type, id, a count of
 * children, reserved fields) and either data or children. The root has no type
 * or id of interest; the atoms of the container are its children and theirs.
 *
 * An atom is named by the number that findChild() and findChildById()
 * answer, 0 meaning none. A container that is damaged (an atom that overruns
 * its parent, a count of children that does not fit) is not read at all.
 */
class AtomContainer {
public:
	typedef uint32 Atom;

	static const Atom kRoot = 1;

	AtomContainer();

	/**
	 * Read a container image. The bytes are copied.
	 *
	 * @return false when the image is damaged; the container is then empty
	 */
	bool load(const byte *data, uint32 size);

	void clear();

	bool isEmpty() const { return _atoms.empty(); }

	/**
	 * The atom of a given type and position among the children of a parent
	 * (QTFindChildByIndex).
	 *
	 * @param parent  An atom, 0 for the root.
	 * @param type    The type of the children that count.
	 * @param index   The position among them, counted from 1.
	 * @param id      Receives the id of the atom when not 0.
	 * @return the atom, 0 when there is none
	 */
	Atom findChild(Atom parent, QuickTime::OSType type, uint index, int32 *id = nullptr) const;

	/**
	 * The first child of a parent with a given type and id (QTFindChildByID).
	 */
	Atom findChildById(Atom parent, QuickTime::OSType type, int32 id) const;

	/**
	 * How many children of a parent have a type, or all of them when the type is
	 * 0 (QTCountChildrenOfType).
	 */
	uint countChildren(Atom parent, QuickTime::OSType type) const;

	/** The first child of a parent of any type, 0 for none. */
	Atom firstChild(Atom parent) const;

	/** The atom after another one among the children of the same parent. */
	Atom nextSibling(Atom atom) const;

	QuickTime::OSType typeOf(Atom atom) const;
	int32 idOf(Atom atom) const;

	/**
	 * The data of an atom that has no children.
	 *
	 * @param size  Receives the number of bytes.
	 * @return the data, 0 for an atom that has children or that does not exist
	 */
	const byte *dataOf(Atom atom, uint32 &size) const;

	/**
	 * Copy the data of an atom whose data has at least the given size
	 * (QTCopyAtomDataToPtr with the size or less allowed): fewer bytes than asked
	 * for are accepted when @p mayBeShorter is set, and the rest of the buffer is
	 * not touched.
	 *
	 * @return the number of bytes copied, -1 when the atom holds more than the
	 *         buffer or less when that is not allowed
	 */
	int copyData(Atom atom, void *buffer, uint32 size, bool mayBeShorter = false) const;

private:
	struct Node {
		QuickTime::OSType type;
		int32 id;
		uint32 dataOffset;
		uint32 dataSize;
		Atom parent;
		Atom firstChild;
		Atom nextSibling;
		uint16 childCount;
	};

	Common::Array<byte> _bytes;
	Common::Array<Node> _atoms;   // The atom n is _atoms[n - 1].

	bool readAtom(uint32 offset, uint32 limit, Atom parent, uint depth, Atom &made);
	const Node *node(Atom atom) const;
};

} // End of namespace QuickTime

#endif
