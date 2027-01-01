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
};
