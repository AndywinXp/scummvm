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
 * The results of the functions that change a container: the numbers of the
 * original headers (Errors.h of the SDK), which callers compare against.
 */
enum AtomError {
	kAtomErrParam = -50,
	kAtomErrMemFull = -108,
	kAtomErrCannotFind = -2101,
	kAtomErrNotLeaf = -2102,
	kAtomErrIndexInvalid = -2104,
	kAtomErrDuplicate = -2105,         // The parent has a child of that type and id already.
	kAtomErrInvalidAtom = -2106,
	kAtomErrInvalidContainer = -2107,
	kAtomErrInvalidType = -2108,
	kAtomErrCannotBeLeaf = -2109       // The parent holds data, so it cannot hold atoms.
};

/**
 * A QT atom container: the nested atoms that the samples of the sprite and
 * tween tracks and the property atoms of a media are made of.
 *
 * The container is the image that a sample holds: twelve bytes of header, then
 * the root atom. An atom has a 20 byte header (size, type, id, a count of
 * children, reserved fields) and either data or children. The root has no type
 * or id of interest; the atoms of the container are its children and theirs.
 *
 * An atom is named by the number that findChild() and findChildById()
 * answer, 0 meaning none. A container that is damaged (an atom that overruns
 * its parent, a count of children that does not fit) is not read at all.
 *
 * The container can be changed: insertChild(), setData(), removeAtom() and
 * copyAtom() do what QTInsertChild, QTSetAtomData, QTRemoveAtom and QTCopyAtom
 * do, and write() makes the image that load() reads back. The number of an atom
 * does not change when other atoms are added or taken away, and a number that
 * was given to an atom that has been removed is not given again; the pointer
 * that dataOf() answers is valid until the container is changed.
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

	/**
	 * Make the image of the container: twelve bytes, then the root atom with its
	 * children, which load() reads back to the same atoms in the same order.
	 */
	void write(Common::Array<byte> &image) const;

	void clear();

	/** Make an empty container: a root atom of type 'sean' and id 1 without children (QTNewAtomContainer). */
	void create();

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

	/**
	 * Add an atom among the children of a parent (QTInsertChild).
	 *
	 * The index counts the children of the same type. An atom that takes the place
	 * of a child of its type goes before that child; one that follows the last
	 * child of its type goes right after it, and the first child of a type goes
	 * after all the children of the parent. 0 puts it after the last child of
	 * its type.
	 *
	 * @param parent   An atom without data, 0 for the root.
	 * @param type     The type of the new atom, not 0.
	 * @param id       The id, which no child of the parent of that type has; 0 for
	 *                 the lowest id from 1 up that is free.
	 * @param index    The place among the children of the type, counted from 1.
	 * @param data     The data of the atom, may be 0 when size is 0.
	 * @param newAtom  Receives the atom that was made, when not 0.
	 * @return 0 or an AtomError; the container is not changed on an error
	 */
	ComponentResult insertChild(Atom parent, QuickTime::OSType type, int32 id, int index, const void *data, uint32 size, Atom *newAtom = nullptr);

	/**
	 * Replace the data of an atom that has no children (QTSetAtomData).
	 *
	 * @param atom  The atom, 0 for the root.
	 * @return 0 or an AtomError
	 */
	ComponentResult setData(Atom atom, const void *data, uint32 size);

	/**
	 * Take an atom and the atoms inside it out of the container (QTRemoveAtom).
	 * The root cannot be removed.
	 *
	 * @return 0 or an AtomError
	 */
	ComponentResult removeAtom(Atom atom);

	/**
	 * Copy an atom with everything inside it into a container of its own as the
	 * only child of the root (QTCopyAtom). The root, named by 0 or by kRoot, is
	 * copied as a whole, which makes the target the same container as this one.
	 * Anything that the target held is lost.
	 *
	 * @return 0 or an AtomError
	 */
	ComponentResult copyAtom(Atom atom, AtomContainer &target) const;

	/**
	 * Make @p target a copy of this container that holds only the atoms that
	 * are in it (the atoms are numbered again).
	 */
	void clone(AtomContainer &target) const;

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
		bool removed;
	};

	Common::Array<byte> _bytes;
	Common::Array<Node> _atoms;   // The atom n is _atoms[n - 1].

	bool readAtom(uint32 offset, uint32 limit, Atom parent, uint depth, Atom &made);
	const Node *node(Atom atom) const;
	Node *node(Atom atom);
	uint depthOf(Atom atom) const;
	Atom makeNode(QuickTime::OSType type, int32 id, const byte *data, uint32 size, Atom parent);
	void linkAfter(Atom parent, Atom previous, Atom child);
	void detach(Atom atom);
	void discard(Atom atom);
	Atom copySubtree(const AtomContainer &from, Atom atom, Atom parent);
	uint32 sizeOfAtom(Atom atom) const;
	void writeAtom(Atom atom, Common::Array<byte> &image) const;
};

} // End of namespace QuickTime

#endif
