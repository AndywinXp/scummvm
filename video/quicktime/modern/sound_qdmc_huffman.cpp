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

#include "common/util.h"

#include "video/quicktime/modern/sound_qdmc_bits.h"
#include "video/quicktime/modern/sound_qdmc_tables.h"

namespace QuickTimeModern {

namespace {

/**
 * The symbols that are still to be joined are kept in a ring that goes up in
 * weight, the heaviest at the head. A joined symbol stands for all the symbols
 * that were joined into it; they are chained to find the ones whose code
 * grows with every join.
 */
struct Leaf {
	int weight;
	int next;
	int prev;
	int member;     // The next symbol of the group, or -1
	int depth;
	uint32 code;
};

class CodeBuilder {
public:
	explicit CodeBuilder(Common::Array<Leaf> &leaves) : _leaves(leaves), _head(-1) {}

	void build();

private:
	Common::Array<Leaf> &_leaves;
	int _head;

	void insert(int leaf, int searchLimit);
	void addBit(int group, uint32 bit);
};

// Put a leaf in the ring behind the ones that are not heavier. The ones that weigh the same stay in
// the order that they came.
void CodeBuilder::insert(int leaf, int searchLimit) {
	int cursor = _head;
	if (searchLimit > 0) {
		int steps = 0;
		bool placed = true;
		while (_leaves[leaf].weight < _leaves[cursor].weight) {
			cursor = _leaves[cursor].prev;
			if (++steps >= searchLimit) {
				placed = false;
				break;
			}
		}

		if (placed) {
			const int following = _leaves[cursor].next;
			_leaves[leaf].next = following;
			_leaves[leaf].prev = cursor;
			_leaves[following].prev = leaf;
			_leaves[cursor].next = leaf;
			if (cursor == _head)
				_head = leaf;

			return;
		}

		cursor = _head;
	}

	// The lightest leaf goes behind the head, which is in front of the heaviest ones again
	if (cursor >= 0) {
		_leaves[_leaves[cursor].next].prev = leaf;
		_leaves[leaf].next = _leaves[_head].next;
		_leaves[_head].next = leaf;
		_leaves[leaf].prev = _head;
	} else {
		_head = leaf;
		_leaves[leaf].prev = leaf;
		_leaves[leaf].next = leaf;
	}
}

// Every symbol of a group gets one more bit below the ones that it has, and is a level deeper
void CodeBuilder::addBit(int group, uint32 bit) {
	for (int leaf = group; leaf >= 0; leaf = _leaves[leaf].member) {
		_leaves[leaf].code = _leaves[leaf].code * 2 + bit;
		_leaves[leaf].depth++;
	}
}

void CodeBuilder::build() {
	int remaining = 0;
	for (uint i = 0; i < _leaves.size(); i++) {
		_leaves[i].depth = 0;
		_leaves[i].code = 0;
		_leaves[i].member = -1;
		if (_leaves[i].weight) {
			insert(i, remaining);
			remaining++;
		}
	}

	// Join the two lightest until one group is left
	while (remaining > 1) {
		const int lighter = _leaves[_head].next;
		const int heavier = _leaves[lighter].next;
		if (remaining > 2) {
			_leaves[_head].next = _leaves[heavier].next;
			_leaves[_leaves[heavier].next].prev = _head;
		}

		addBit(lighter, 1);
		addBit(heavier, 0);

		int last = heavier;
		while (_leaves[last].member >= 0)
			last = _leaves[last].member;

		_leaves[last].member = lighter;
		_leaves[heavier].weight += _leaves[lighter].weight;
		if (remaining > 2)
			insert(heavier, remaining - 2);

		remaining--;
	}
}

} // End of anonymous namespace

void QdmcHuffman::build(const uint16 *weights, uint count) {
	Common::Array<Leaf> leaves;
	leaves.resize(count + 1);
	leaves[0].weight = 1;
	for (uint i = 0; i < count; i++)
		leaves[i + 1].weight = weights[i];

	CodeBuilder builder(leaves);
	builder.build();

	Node root;
	root.child[0] = root.child[1] = -1;
	root.symbol = -1;
	_nodes.clear();
	_nodes.push_back(root);

	for (uint symbol = 0; symbol < leaves.size(); symbol++) {
		if (!leaves[symbol].depth)
			continue;

		int node = 0;
		for (int bit = 0; bit < leaves[symbol].depth; bit++) {
			const int branch = (leaves[symbol].code >> bit) & 1;
			if (_nodes[node].child[branch] < 0) {
				Node inner;
				inner.child[0] = inner.child[1] = -1;
				inner.symbol = -1;
				_nodes.push_back(inner);
				_nodes[node].child[branch] = (int16)(_nodes.size() - 1);
			}

			node = _nodes[node].child[branch];
		}

		_nodes[node].symbol = symbol;
	}
}

uint QdmcHuffman::readSymbol(QdmcBitReader &bits) const {
	int node = 0;
	while (_nodes[node].symbol < 0) {
		node = _nodes[node].child[bits.read(1)];
		if (node < 0)
			return 0;
	}

	return _nodes[node].symbol;
}

int QdmcHuffman::readValue(QdmcBitReader &bits) const {
	const uint symbol = readSymbol(bits);
	if (symbol)
		return symbol - 1;

	const int length = bits.read(3) + 1;
	return bits.read(length);
}

int QdmcHuffman::readExtended(QdmcBitReader &bits) const {
	const int value = MIN(readValue(bits), 64);
	const int extra = value >> 2;
	return bits.read(extra) + kQdmcExtendedBase[value];
}

} // End of namespace QuickTimeModern
