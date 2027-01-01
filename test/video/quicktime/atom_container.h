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

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/common/atom_container.h"

// The reader of the atom containers that the samples of the sprite and tween tracks and the
// property atoms of a media are made of.

class QuickTimeAtomContainerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSpriteTest::Bytes Bytes;
	typedef QuickTime::AtomContainer Container;

	static Bytes sampleContainer() {
		using namespace QuickTimeModernSpriteTest;

		Common::Array<Bytes> shared;
		shared.push_back(leaf(MKTAG('n', 'a', 'm', 'e'), 5, bytes16(7)));
		shared.push_back(leaf(MKTAG('n', 'a', 'm', 'e'), 6, bytes16(8)));
		shared.push_back(leaf(MKTAG('x', 'x', 'x', 'x'), 9, Bytes()));

		Common::Array<Bytes> root;
		root.push_back(node(MKTAG('d', 'f', 'l', 't'), 1, shared));
		root.push_back(leaf(MKTAG('s', 'p', 'r', 't'), 3, bytes32(0xDEADBEEF)));
		root.push_back(leaf(MKTAG('s', 'p', 'r', 't'), 4, bytes32(0x01020304)));
		return container(node(MKTAG('s', 'e', 'a', 'n'), 1, root));
	}

public:
	void test_the_children_are_found_by_type_and_position() {
		const Bytes bytes = sampleContainer();
		Container atoms;
		TS_ASSERT(atoms.load(bytes.data(), bytes.size()));

		TS_ASSERT_EQUALS(atoms.countChildren(0, MKTAG('s', 'p', 'r', 't')), 2u);
		TS_ASSERT_EQUALS(atoms.countChildren(0, 0), 3u);

		int32 id = 0;
		const Container::Atom second = atoms.findChild(0, MKTAG('s', 'p', 'r', 't'), 2, &id);
		TS_ASSERT(second != 0);
		TS_ASSERT_EQUALS(id, 4);
		TS_ASSERT_EQUALS(atoms.findChild(0, MKTAG('s', 'p', 'r', 't'), 3), (Container::Atom)0);
		TS_ASSERT_EQUALS(atoms.findChild(0, MKTAG('s', 'p', 'r', 't'), 0), (Container::Atom)0);
		TS_ASSERT_EQUALS(atoms.findChild(0, MKTAG('n', 'o', 'n', 'e'), 1), (Container::Atom)0);
	}

	void test_the_children_of_an_atom_are_searched_inside_it() {
		const Bytes bytes = sampleContainer();
		Container atoms;
		TS_ASSERT(atoms.load(bytes.data(), bytes.size()));

		const Container::Atom shared = atoms.findChild(0, MKTAG('d', 'f', 'l', 't'), 1);
		TS_ASSERT(shared != 0);
		TS_ASSERT_EQUALS(atoms.countChildren(shared, MKTAG('n', 'a', 'm', 'e')), 2u);

		const Container::Atom named = atoms.findChildById(shared, MKTAG('n', 'a', 'm', 'e'), 6);
		TS_ASSERT(named != 0);
		TS_ASSERT_EQUALS(atoms.idOf(named), 6);
		TS_ASSERT_EQUALS(atoms.typeOf(named), (uint32)MKTAG('n', 'a', 'm', 'e'));
		TS_ASSERT_EQUALS(atoms.findChildById(shared, MKTAG('n', 'a', 'm', 'e'), 7), (Container::Atom)0);
	}

	void test_the_data_of_a_leaf_is_read_and_a_parent_has_none() {
		const Bytes bytes = sampleContainer();
		Container atoms;
		TS_ASSERT(atoms.load(bytes.data(), bytes.size()));

		const Container::Atom sprite = atoms.findChildById(0, MKTAG('s', 'p', 'r', 't'), 3);
		uint32 size = 99;
		const byte *data = atoms.dataOf(sprite, size);
		TS_ASSERT(data != nullptr);
		TS_ASSERT_EQUALS(size, 4u);
		TS_ASSERT_EQUALS(READ_BE_UINT32(data), 0xDEADBEEFu);

		const Container::Atom shared = atoms.findChild(0, MKTAG('d', 'f', 'l', 't'), 1);
		TS_ASSERT(atoms.dataOf(shared, size) == nullptr);
		TS_ASSERT_EQUALS(size, 0u);

		uint32 value = 0;
		TS_ASSERT_EQUALS(atoms.copyData(sprite, &value, 4), 4);
		TS_ASSERT_EQUALS(atoms.copyData(sprite, &value, 2), -1);
		TS_ASSERT_EQUALS(atoms.copyData(sprite, &value, 8), -1);
		TS_ASSERT_EQUALS(atoms.copyData(sprite, &value, 8, true), 4);
	}

	void test_a_damaged_container_is_not_read() {
		Bytes bytes = sampleContainer();

		// a size that runs past the end
		Bytes tooBig = bytes;
		tooBig[12 + 3] = 0xFF;
		Container atoms;
		TS_ASSERT(!atoms.load(tooBig.data(), tooBig.size()));
		TS_ASSERT(atoms.isEmpty());

		// a count of children that the size cannot hold
		Bytes tooMany = bytes;
		tooMany[12 + 14] = 0x7F;
		TS_ASSERT(!atoms.load(tooMany.data(), tooMany.size()));

		// a container that stops inside an atom
		Bytes cut(bytes.data(), bytes.size() - 5);
		TS_ASSERT(!atoms.load(cut.data(), cut.size()));

		// nothing at all
		TS_ASSERT(!atoms.load(nullptr, 0));
		TS_ASSERT(!atoms.load(bytes.data(), 20));
		TS_ASSERT(atoms.findChild(0, MKTAG('s', 'p', 'r', 't'), 1) == 0);
	}

	void test_an_empty_root_is_a_container_with_no_atoms() {
		using namespace QuickTimeModernSpriteTest;

		const Bytes bytes = container(leaf(MKTAG('s', 'e', 'a', 'n'), 1, Bytes()));
		Container atoms;
		TS_ASSERT(atoms.load(bytes.data(), bytes.size()));
		TS_ASSERT_EQUALS(atoms.countChildren(0, 0), 0u);
	}

	// The container that is written and read back has the same atoms with the same types, ids, data and order
	static bool sameAtoms(const Container &a, Container::Atom parentA, const Container &b, Container::Atom parentB) {
		if (a.countChildren(parentA, 0) != b.countChildren(parentB, 0))
			return false;

		Container::Atom childA = a.firstChild(parentA);
		Container::Atom childB = b.firstChild(parentB);
		while (childA && childB) {
			if (a.typeOf(childA) != b.typeOf(childB) || a.idOf(childA) != b.idOf(childB))
				return false;

			uint32 sizeA = 0, sizeB = 0;
			const byte *dataA = a.dataOf(childA, sizeA);
			const byte *dataB = b.dataOf(childB, sizeB);
			if (sizeA != sizeB || (dataA == nullptr) != (dataB == nullptr) || (dataA && memcmp(dataA, dataB, sizeA)))
				return false;

			if (!sameAtoms(a, childA, b, childB))
				return false;

			childA = a.nextSibling(childA);
			childB = b.nextSibling(childB);
		}

		return !childA && !childB;
	}

	static void roundTrip(const Container &atoms, Container &back) {
		Common::Array<byte> image;
		atoms.write(image);
		TS_ASSERT(back.load(image.data(), image.size()));
		TS_ASSERT(sameAtoms(atoms, 0, back, 0));

		// and a second image is the same bytes
		Common::Array<byte> again;
		back.write(again);
		TS_ASSERT_EQUALS(image.size(), again.size());
		TS_ASSERT(image.size() == again.size() && !memcmp(image.data(), again.data(), image.size()));
	}

	static Container::Atom add(Container &atoms, Container::Atom parent, uint32 type, int32 id, int index, uint32 value) {
		Container::Atom made = 0;
		byte data[4];
		WRITE_BE_UINT32(data, value);
		TS_ASSERT_EQUALS(atoms.insertChild(parent, type, id, index, data, 4, &made), 0);
		TS_ASSERT(made != 0);
		return made;
	}

	// An atom without data, which can take children
	static Container::Atom addParent(Container &atoms, Container::Atom parent, uint32 type, int32 id) {
		Container::Atom made = 0;
		TS_ASSERT_EQUALS(atoms.insertChild(parent, type, id, 0, nullptr, 0, &made), 0);
		TS_ASSERT(made != 0);
		return made;
	}

	static uint32 valueOf(const Container &atoms, Container::Atom atom) {
		uint32 size = 0;
		const byte *data = atoms.dataOf(atom, size);
		TS_ASSERT(data != nullptr);
		TS_ASSERT_EQUALS(size, 4u);
		return data && size == 4 ? READ_BE_UINT32(data) : 0xFFFFFFFFu;
	}

	// The ids of the children of a type in the order they have
	static Common::String idsOf(const Container &atoms, Container::Atom parent, uint32 type) {
		Common::String ids;
		int32 id = 0;
		for (uint i = 1; atoms.findChild(parent, type, i, &id); i++)
			ids += Common::String::format("%d ", id);

		return ids;
	}

public:
	void test_a_new_container_is_a_root_without_children() {
		Container atoms;
		TS_ASSERT(atoms.isEmpty());
		atoms.create();
		TS_ASSERT(!atoms.isEmpty());
		TS_ASSERT_EQUALS(atoms.countChildren(0, 0), 0u);
		TS_ASSERT_EQUALS(atoms.typeOf(Container::kRoot), (uint32)MKTAG('s', 'e', 'a', 'n'));
		TS_ASSERT_EQUALS(atoms.idOf(Container::kRoot), 1);

		// the image of QTNewAtomContainer: twelve zeros, size 20, 'sean', id 1, no children
		Common::Array<byte> image;
		atoms.write(image);
		TS_ASSERT_EQUALS(image.size(), 32u);

		byte expected[32] = {0};
		WRITE_BE_UINT32(expected + 12, 20);
		WRITE_BE_UINT32(expected + 16, MKTAG('s', 'e', 'a', 'n'));
		WRITE_BE_UINT32(expected + 20, 1);
		TS_ASSERT(image.size() == 32 && !memcmp(image.data(), expected, 32));

		Container back;
		roundTrip(atoms, back);
	}

	void test_a_container_that_was_read_is_written_back_byte_for_byte() {
		const Bytes bytes = sampleContainer();
		Container atoms;
		TS_ASSERT(atoms.load(bytes.data(), bytes.size()));

		Common::Array<byte> image;
		atoms.write(image);
		TS_ASSERT_EQUALS(image.size(), bytes.size());
		TS_ASSERT(image.size() == bytes.size() && !memcmp(image.data(), bytes.data(), bytes.size()));
	}

	void test_children_are_inserted_in_the_order_and_with_the_ids_asked() {
		Container atoms;
		atoms.create();

		const uint32 actn = MKTAG('a', 'c', 't', 'n');
		const uint32 whic = MKTAG('w', 'h', 'i', 'c');

		Container::Atom first = add(atoms, 0, actn, 0, 0, 0xA0);
		Container::Atom second = add(atoms, 0, actn, 0, 0, 0xA1);
		Container::Atom third = add(atoms, 0, actn, 7, 0, 0xA2);
		TS_ASSERT_EQUALS(atoms.idOf(first), 1);
		TS_ASSERT_EQUALS(atoms.idOf(second), 2);
		TS_ASSERT_EQUALS(atoms.idOf(third), 7);
		TS_ASSERT_EQUALS(idsOf(atoms, 0, actn), "1 2 7 ");

		// an index puts the atom before the child that has that place
		Container::Atom before = add(atoms, 0, actn, 0, 2, 0xA3);
		TS_ASSERT_EQUALS(atoms.idOf(before), 3);
		TS_ASSERT_EQUALS(idsOf(atoms, 0, actn), "1 3 2 7 ");

		Container::Atom atFront = add(atoms, 0, actn, 20, 1, 0xA4);
		TS_ASSERT_EQUALS(idsOf(atoms, 0, actn), "20 1 3 2 7 ");

		// the first child of a type goes after every child of the parent and the others of its type group together
		Container::Atom other = add(atoms, 0, whic, 5, 1, 0xB0);
		Container::Atom last = add(atoms, 0, actn, 0, 0, 0xA5);
		TS_ASSERT_EQUALS(atoms.idOf(last), 4);
		TS_ASSERT_EQUALS(idsOf(atoms, 0, actn), "20 1 3 2 7 4 ");
		TS_ASSERT_EQUALS(atoms.nextSibling(last), other);
		TS_ASSERT_EQUALS(atoms.nextSibling(other), (Container::Atom)0);
		TS_ASSERT_EQUALS(atoms.countChildren(0, 0), 7u);

		// the atoms keep their numbers and their data while others come
		TS_ASSERT_EQUALS(valueOf(atoms, first), 0xA0u);
		TS_ASSERT_EQUALS(valueOf(atoms, second), 0xA1u);
		TS_ASSERT_EQUALS(valueOf(atoms, third), 0xA2u);
		TS_ASSERT_EQUALS(valueOf(atoms, before), 0xA3u);
		TS_ASSERT_EQUALS(valueOf(atoms, atFront), 0xA4u);
		TS_ASSERT_EQUALS(atoms.firstChild(0), atFront);

		Container back;
		roundTrip(atoms, back);
	}

	void test_the_lowest_free_id_is_given() {
		Container atoms;
		atoms.create();

		const uint32 type = MKTAG('s', 'p', 'r', 't');
		add(atoms, 0, type, 1, 0, 1);
		add(atoms, 0, type, 3, 0, 3);
		Container::Atom made = add(atoms, 0, type, 0, 0, 2);
		TS_ASSERT_EQUALS(atoms.idOf(made), 2);
		made = add(atoms, 0, type, 0, 0, 4);
		TS_ASSERT_EQUALS(atoms.idOf(made), 4);

		// ids are counted among the children of the same type only
		made = add(atoms, 0, MKTAG('n', 'a', 'm', 'e'), 0, 0, 5);
		TS_ASSERT_EQUALS(atoms.idOf(made), 1);

		// ... and among the children of the atom that is the parent
		Container::Atom parent = addParent(atoms, 0, MKTAG('e', 'v', 'n', 't'), 1);
		TS_ASSERT_EQUALS(atoms.idOf(add(atoms, parent, type, 0, 0, 6)), 1);
		TS_ASSERT_EQUALS(atoms.idOf(add(atoms, parent, type, 0, 0, 7)), 2);
	}

	void test_insertion_errors_leave_the_container_as_it_was() {
		Container atoms;
		atoms.create();

		const uint32 type = MKTAG('t', 'y', 'p', 'e');
		Container::Atom held = add(atoms, 0, type, 1, 0, 1);
		Common::Array<byte> before;
		atoms.write(before);

		byte data[4] = {1, 2, 3, 4};
		Container::Atom made = 99;

		TS_ASSERT_EQUALS(atoms.insertChild(0, 0, 1, 0, data, 4, &made), (int32)QuickTime::kAtomErrInvalidType);
		TS_ASSERT_EQUALS(made, (Container::Atom)0);
		TS_ASSERT_EQUALS(atoms.insertChild(0, type, 1, 0, data, 4, &made), (int32)QuickTime::kAtomErrDuplicate);
		TS_ASSERT_EQUALS(atoms.insertChild(held, type, 1, 0, data, 4, &made), (int32)QuickTime::kAtomErrCannotBeLeaf);
		TS_ASSERT_EQUALS(atoms.insertChild(0, type, 2, -1, data, 4, &made), (int32)QuickTime::kAtomErrParam);
		TS_ASSERT_EQUALS(atoms.insertChild(0, type, 2, 0, nullptr, 4, &made), (int32)QuickTime::kAtomErrParam);

		// the second of its type when there is one: the place after the last one that exists is index 2
		TS_ASSERT_EQUALS(atoms.insertChild(0, type, 2, 3, data, 4, &made), (int32)QuickTime::kAtomErrIndexInvalid);
		TS_ASSERT_EQUALS(atoms.insertChild(0, type, 2, 5, data, 4, &made), (int32)QuickTime::kAtomErrIndexInvalid);
		TS_ASSERT_EQUALS(atoms.insertChild(77, type, 2, 0, data, 4, &made), (int32)QuickTime::kAtomErrInvalidAtom);
		TS_ASSERT_EQUALS(made, (Container::Atom)0);

		Container empty;
		TS_ASSERT_EQUALS(empty.insertChild(0, type, 1, 0, data, 4), (int32)QuickTime::kAtomErrInvalidContainer);

		Common::Array<byte> after;
		atoms.write(after);
		TS_ASSERT(before.size() == after.size() && !memcmp(before.data(), after.data(), before.size()));

		// an atom with no data and no children takes children; an empty data call turns one into a plain leaf
		Container::Atom empty2 = 0;
		TS_ASSERT_EQUALS(atoms.insertChild(0, MKTAG('e', 'm', 'p', 't'), 1, 0, nullptr, 0, &empty2), 0);
		TS_ASSERT_EQUALS(atoms.insertChild(empty2, type, 1, 0, data, 4, &made), 0);
		TS_ASSERT_EQUALS(atoms.countChildren(empty2, 0), 1u);
	}

	void test_the_data_of_a_leaf_is_replaced() {
		Container atoms;
		atoms.create();

		const uint32 type = MKTAG('d', 'a', 't', 'a');
		Container::Atom atom = add(atoms, 0, type, 1, 0, 0x01020304);
		Container::Atom next = add(atoms, 0, type, 2, 0, 0x05060708);

		// longer data, shorter data, none, and again
		byte longer[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
		TS_ASSERT_EQUALS(atoms.setData(atom, longer, 10), 0);
		uint32 size = 0;
		const byte *data = atoms.dataOf(atom, size);
		TS_ASSERT_EQUALS(size, 10u);
		TS_ASSERT(data && !memcmp(data, longer, 10));
		TS_ASSERT_EQUALS(valueOf(atoms, next), 0x05060708u);

		// data that lies in the container itself
		TS_ASSERT_EQUALS(atoms.setData(next, data, 10), 0);
		data = atoms.dataOf(next, size);
		TS_ASSERT_EQUALS(size, 10u);
		TS_ASSERT(data && !memcmp(data, longer, 10));

		byte shorter[2] = {0xAA, 0xBB};
		TS_ASSERT_EQUALS(atoms.setData(atom, shorter, 2), 0);
		data = atoms.dataOf(atom, size);
		TS_ASSERT_EQUALS(size, 2u);
		TS_ASSERT(data && !memcmp(data, shorter, 2));

		TS_ASSERT_EQUALS(atoms.setData(atom, nullptr, 0), 0);
		TS_ASSERT(atoms.dataOf(atom, size) != nullptr || size == 0);
		TS_ASSERT_EQUALS(size, 0u);

		TS_ASSERT_EQUALS(atoms.setData(atom, nullptr, 3), (int32)QuickTime::kAtomErrParam);
		TS_ASSERT_EQUALS(atoms.setData(55, shorter, 2), (int32)QuickTime::kAtomErrInvalidAtom);

		// the root takes data as long as it has no children: here it has
		TS_ASSERT_EQUALS(atoms.setData(0, shorter, 2), (int32)QuickTime::kAtomErrNotLeaf);

		Container back;
		roundTrip(atoms, back);
		TS_ASSERT(sameAtoms(atoms, 0, back, 0));
		uint32 backSize = 0;
		const byte *backData = back.dataOf(back.findChildById(0, type, 2), backSize);
		TS_ASSERT_EQUALS(backSize, 10u);
		TS_ASSERT(backData && !memcmp(backData, longer, 10));
	}

	void test_an_atom_with_children_has_no_data_to_replace() {
		Container atoms;
		atoms.create();

		Container::Atom parent = addParent(atoms, 0, MKTAG('p', 'a', 'r', 'm'), 1);
		add(atoms, parent, MKTAG('e', 'x', 'p', 'r'), 1, 0, 9);

		byte data[4] = {1, 2, 3, 4};
		TS_ASSERT_EQUALS(atoms.setData(parent, data, 4), (int32)QuickTime::kAtomErrNotLeaf);
		TS_ASSERT_EQUALS(atoms.countChildren(parent, 0), 1u);

		// an atom that has children is not given data again when they go
		TS_ASSERT_EQUALS(atoms.removeAtom(atoms.firstChild(parent)), 0);
		TS_ASSERT_EQUALS(atoms.countChildren(parent, 0), 0u);
		TS_ASSERT_EQUALS(atoms.setData(parent, data, 4), 0);
		TS_ASSERT_EQUALS(valueOf(atoms, parent), 0x01020304u);
	}

	void test_removing_an_atom_takes_what_is_inside_it_and_keeps_the_others() {
		Container atoms;
		atoms.create();

		const uint32 actn = MKTAG('a', 'c', 't', 'n');
		const uint32 parm = MKTAG('p', 'a', 'r', 'm');
		Container::Atom a = add(atoms, 0, actn, 1, 0, 0x11);
		Container::Atom b = addParent(atoms, 0, actn, 2);
		Container::Atom c = add(atoms, 0, actn, 3, 0, 0x33);
		Container::Atom inner = addParent(atoms, b, parm, 1);
		add(atoms, inner, MKTAG('d', 'e', 'e', 'p'), 1, 0, 0x44);

		TS_ASSERT_EQUALS(atoms.removeAtom(b), 0);
		TS_ASSERT_EQUALS(atoms.countChildren(0, 0), 2u);
		TS_ASSERT_EQUALS(idsOf(atoms, 0, actn), "1 3 ");
		TS_ASSERT_EQUALS(atoms.nextSibling(a), c);
		TS_ASSERT_EQUALS(valueOf(atoms, a), 0x11u);
		TS_ASSERT_EQUALS(valueOf(atoms, c), 0x33u);

		// the atom that went is not there any more, and its number is not given to another atom
		TS_ASSERT_EQUALS(atoms.typeOf(b), 0u);
		TS_ASSERT_EQUALS(atoms.countChildren(b, 0), 0u);
		TS_ASSERT_EQUALS(atoms.removeAtom(b), (int32)QuickTime::kAtomErrInvalidAtom);
		Container::Atom after = add(atoms, 0, actn, 0, 0, 0x55);
		TS_ASSERT(after != b && after != inner);
		TS_ASSERT_EQUALS(atoms.idOf(after), 2);

		// the first child and the last
		TS_ASSERT_EQUALS(atoms.removeAtom(a), 0);
		TS_ASSERT_EQUALS(atoms.firstChild(0), c);
		TS_ASSERT_EQUALS(atoms.removeAtom(after), 0);
		TS_ASSERT_EQUALS(atoms.nextSibling(c), (Container::Atom)0);

		// the root and nothing cannot go
		TS_ASSERT_EQUALS(atoms.removeAtom(0), (int32)QuickTime::kAtomErrParam);
		TS_ASSERT_EQUALS(atoms.removeAtom(Container::kRoot), (int32)QuickTime::kAtomErrParam);

		Container back;
		roundTrip(atoms, back);
		TS_ASSERT_EQUALS(back.countChildren(0, 0), 1u);
	}

	void test_an_atom_is_copied_with_everything_inside_it_into_a_container_of_its_own() {
		Container atoms;
		atoms.create();

		const uint32 actn = MKTAG('a', 'c', 't', 'n');
		Container::Atom first = add(atoms, 0, actn, 1, 0, 0x11);
		Container::Atom second = addParent(atoms, 0, actn, 2);
		add(atoms, second, MKTAG('p', 'a', 'r', 'm'), 9, 0, 0x22);
		add(atoms, second, MKTAG('f', 'l', 'a', 'g'), 4, 0, 0x33);

		Container copy;
		TS_ASSERT_EQUALS(atoms.copyAtom(second, copy), 0);

		// the copy has one child of the root, which is the atom with its children in order
		TS_ASSERT_EQUALS(copy.countChildren(0, 0), 1u);
		Container::Atom made = copy.firstChild(0);
		TS_ASSERT_EQUALS(copy.typeOf(made), actn);
		TS_ASSERT_EQUALS(copy.idOf(made), 2);
		TS_ASSERT_EQUALS(copy.countChildren(made, 0), 2u);
		TS_ASSERT_EQUALS(valueOf(copy, copy.findChildById(made, MKTAG('p', 'a', 'r', 'm'), 9)), 0x22u);
		TS_ASSERT_EQUALS(valueOf(copy, copy.findChildById(made, MKTAG('f', 'l', 'a', 'g'), 4)), 0x33u);
		TS_ASSERT(sameAtoms(atoms, second, copy, made));

		// the original is as it was and the copy does not change it
		TS_ASSERT_EQUALS(atoms.countChildren(0, 0), 2u);
		TS_ASSERT_EQUALS(copy.setData(copy.findChildById(made, MKTAG('p', 'a', 'r', 'm'), 9), "abcd", 4), 0);
		TS_ASSERT_EQUALS(valueOf(atoms, atoms.findChildById(second, MKTAG('p', 'a', 'r', 'm'), 9)), 0x22u);

		Container back;
		roundTrip(copy, back);

		// a leaf is copied as well, and an atom that is not there is not
		TS_ASSERT_EQUALS(atoms.copyAtom(first, copy), 0);
		TS_ASSERT_EQUALS(copy.countChildren(0, 0), 1u);
		TS_ASSERT_EQUALS(valueOf(copy, copy.firstChild(0)), 0x11u);
		TS_ASSERT_EQUALS(atoms.copyAtom(500, copy), (int32)QuickTime::kAtomErrInvalidAtom);
	}

	void test_the_root_is_copied_as_a_whole_and_a_clone_is_independent() {
		Container atoms;
		atoms.create();

		const uint32 actn = MKTAG('a', 'c', 't', 'n');
		add(atoms, 0, actn, 1, 0, 0x11);
		Container::Atom gone = add(atoms, 0, actn, 2, 0, 0x22);
		add(atoms, 0, actn, 3, 0, 0x33);
		TS_ASSERT_EQUALS(atoms.removeAtom(gone), 0);

		Container copy;
		TS_ASSERT_EQUALS(atoms.copyAtom(0, copy), 0);
		TS_ASSERT(sameAtoms(atoms, 0, copy, 0));

		Container clone;
		atoms.clone(clone);
		TS_ASSERT(sameAtoms(atoms, 0, clone, 0));

		// the clone has the atoms that are there, numbered from the root
		TS_ASSERT_EQUALS(clone.countChildren(0, actn), 2u);
		TS_ASSERT_EQUALS(idsOf(clone, 0, actn), "1 3 ");

		add(clone, 0, actn, 8, 0, 0x88);
		TS_ASSERT_EQUALS(atoms.countChildren(0, actn), 2u);
		TS_ASSERT_EQUALS(clone.countChildren(0, actn), 3u);

		// the target may be the container itself
		TS_ASSERT_EQUALS(atoms.copyAtom(atoms.findChildById(0, actn, 3), atoms), 0);
		TS_ASSERT_EQUALS(atoms.countChildren(0, 0), 1u);
		TS_ASSERT_EQUALS(valueOf(atoms, atoms.firstChild(0)), 0x33u);

		Container empty;
		TS_ASSERT_EQUALS(empty.copyAtom(0, copy), (int32)QuickTime::kAtomErrInvalidContainer);
	}

	void test_a_container_that_was_read_can_be_changed_and_written() {
		const Bytes bytes = sampleContainer();
		Container atoms;
		TS_ASSERT(atoms.load(bytes.data(), bytes.size()));

		const Container::Atom sprite3 = atoms.findChildById(0, MKTAG('s', 'p', 'r', 't'), 3);
		const Container::Atom shared = atoms.findChild(0, MKTAG('d', 'f', 'l', 't'), 1);
		TS_ASSERT(sprite3 != 0 && shared != 0);

		// a new sprite between the two (the lowest id that no sprite has), a new atom in the shared one, new data for the first sprite
		Container::Atom made = add(atoms, 0, MKTAG('s', 'p', 'r', 't'), 0, 2, 0xCAFE);
		TS_ASSERT_EQUALS(atoms.idOf(made), 1);
		add(atoms, shared, MKTAG('n', 'a', 'm', 'e'), 0, 0, 0x99);
		TS_ASSERT_EQUALS(atoms.setData(sprite3, "wxyz", 4), 0);

		TS_ASSERT_EQUALS(idsOf(atoms, 0, MKTAG('s', 'p', 'r', 't')), "3 1 4 ");
		TS_ASSERT_EQUALS(idsOf(atoms, shared, MKTAG('n', 'a', 'm', 'e')), "5 6 1 ");
		TS_ASSERT_EQUALS(atoms.findChildById(0, MKTAG('s', 'p', 'r', 't'), 3), sprite3);

		Container back;
		roundTrip(atoms, back);
		TS_ASSERT_EQUALS(back.countChildren(0, MKTAG('s', 'p', 'r', 't')), 3u);
		TS_ASSERT_EQUALS(valueOf(back, back.findChildById(0, MKTAG('s', 'p', 'r', 't'), 1)), 0xCAFEu);
	}

	void test_containers_nest_as_deep_as_they_can_be_read() {
		Container atoms;
		atoms.create();

		Container::Atom parent = 0;
		uint32 depth = 0;
		for (;;) {
			Container::Atom made = 0;
			int32 result = atoms.insertChild(parent, MKTAG('d', 'e', 'e', 'p'), 1, 0, nullptr, 0, &made);
			if (result) {
				TS_ASSERT_EQUALS(result, (int32)QuickTime::kAtomErrMemFull);
				break;
			}

			parent = made;
			depth++;
			if (depth > 200)
				break;
		}

		TS_ASSERT(depth > 40 && depth <= 200);

		Container back;
		roundTrip(atoms, back);
	}
};
