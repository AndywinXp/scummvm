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

#include "video/quicktime/modern/sound_qdm2_internal.h"

#include "common/util.h"

namespace QuickTimeModern {

void qdm2HuffInsertSorted(Qdm2HuffmanBuildNode *nodes, int32 node, int32 count, int32 *head) {
	int32 headValue;
	int32 previous;
	int32 steps;
	int32 *next;

	headValue = *head;
	previous = headValue;
	steps = 0;

	if (count > 0) {
		while (nodes[node].weight < nodes[previous].weight) {
			previous = nodes[previous].prev;
			++steps;
			if (steps >= count)
				goto append;
		}

		next = &nodes[previous].next;
		nodes[node].next = *next;
		nodes[node].prev = previous;
		nodes[*next].prev = node;
		*next = node;

		if (previous == *head)
			*head = node;

		return;
	}

append:
	if (headValue < 0) {
		*head = node;
		nodes[node].prev = node;
		nodes[*head].next = nodes[*head].prev;
	} else {
		nodes[nodes[headValue].next].prev = node;
		nodes[node].next = nodes[*head].next;
		nodes[*head].next = node;
		nodes[node].prev = *head;
	}
}

// parent 0x4000 means none. Returns the root (the list head when there are fewer than two symbols).
int32 qdm2HuffBuildTree(Qdm2HuffmanBuildNode *nodes, int32 count) {
	int32 head;
	int32 inserted;
	int32 index;
	int32 insertCount;
	int32 remaining;
	int32 first;
	int32 second;
	int32 last;
	int32 chain;

	head = -1;
	inserted = 0;

	for (index = 0; index < count; ++index) {
		nodes[index].depth = 0;
		nodes[index].code = 0;
		nodes[index].parent = 0x4000;

		if (nodes[index].weight) {
			qdm2HuffInsertSorted(nodes, index, inserted, &head);
			++inserted;
		}
	}

	second = head;
	if (inserted - 1 > 0) {
		insertCount = inserted - 2;
		remaining = inserted - 1;

		do {
			first = nodes[head].next;
			second = nodes[first].next;
			nodes[head].next = nodes[second].next;
			nodes[nodes[second].next].prev = head;

			nodes[first].code = (2 * nodes[first].code) | 1;
			++nodes[first].depth;
			for (chain = nodes[first].parent; chain != 0x4000; chain = nodes[chain].parent) {
				nodes[chain].code = (2 * nodes[chain].code) | 1;
				++nodes[chain].depth;
			}

			nodes[second].code *= 2;
			++nodes[second].depth;
			last = second;
			for (chain = nodes[second].parent; chain != 0x4000; chain = nodes[chain].parent) {
				last = chain;
				nodes[chain].code *= 2;
				++nodes[chain].depth;
			}

			nodes[last].parent = first;
			nodes[second].weight += nodes[first].weight;
			qdm2HuffInsertSorted(nodes, second, insertCount, &head);
			--insertCount;
			--remaining;
		} while (remaining);

		return second;
	}

	return head;
}

void qdm2HuffAppendBlockValue(int32 value, int32 *block, int32 *count) {
	block[*count] = value;
	++*count;
}

int32 qdm2HuffReadBlockValue(const int32 *block, int32 *index) {
	int32 value;

	value = block[*index];
	++*index;

	return value;
}

// The traversal stack holds 509 entries at most.
void qdm2TraverseHuffmanTree(Qdm2HuffmanBuildNode *nodes, int32 root, int32 *block, int32 *count) {
	int32 stack[512];
	int32 stackSize;
	int32 depth;

	stack[0] = 0;
	stackSize = 1;

	for (;;) {
		if (stackSize > 509) {
			return;
		}

		depth = stack[stackSize - 1];
		--stackSize;

		if (depth >= nodes[root].depth) {
			qdm2HuffAppendBlockValue(1, block, count);
			qdm2HuffAppendBlockValue(root, block, count);
			root = nodes[root].parent;
		} else {
			qdm2HuffAppendBlockValue(0, block, count);
			stack[stackSize] = depth + 1;
			stack[stackSize + 1] = depth + 1;
			stackSize += 2;
		}

		if (!stackSize)
			break;

		if (stackSize < 1) {
			return;
		}
	}
}

void qdm2HuffBuildAndSerialize(Qdm2HuffmanBuildNode *nodes, int32 *block, int32 *count) {
	int32 root;
	int32 top;
	int32 lengthTest;
	int32 bits;

	root = qdm2HuffBuildTree(nodes, 256);
	top = 255;

	do {
		if (nodes[top].weight)
			break;

		--top;
	} while (top >= 0);

	lengthTest = top + 1;
	bits = 0;

	do {
		if (!lengthTest)
			break;

		lengthTest >>= 1;
		++bits;
	} while (bits < 15);

	qdm2HuffAppendBlockValue(bits, block, count);
	if (bits)
		qdm2TraverseHuffmanTree(nodes, root, block, count);
}

void qdm2BuildHuffmanDecodeTable(Qdm2VlcNode *table, const int32 *block, int32 *readIndex) {
	int32 stack[512];
	int32 stackSize;
	int32 created;
	int32 kind;
	int32 slot;
	Qdm2VlcNode *cursor;

	if (qdm2HuffReadBlockValue(block, readIndex)) {
		stackSize = 0;
		created = 0;
		cursor = table;

		for (;;) {
			kind = qdm2HuffReadBlockValue(block, readIndex);
			if (kind == 1) {
				cursor->value = (int16)qdm2HuffReadBlockValue(block, readIndex);
			} else {
				stack[stackSize] = 2 * created + 1;
				stack[stackSize + 1] = 2 * created;
				stackSize += 2;
				cursor->value = -1;
			}

			++cursor;
			++created;
			if (!stackSize)
				break;

			--stackSize;
			slot = stack[stackSize];
			table[slot / 2].child[slot & 1] = (uint8)created;
		}
	}
}

// Always returns 0, also when an allocation failed (nothing is built then).
int32 qdm2BuildHuffmanTables(Qdm2HuffmanBuildNode **trees, Qdm2VlcNode *decodeTables, const int32 *weights) {
	int32 block[2048];
	int32 failed;
	int32 tree;
	int32 node;
	int32 blockCount;
	int32 readIndex;

	failed = 0;
	for (tree = 0; tree < kQdm2HuffmanTreeCount; ++tree) {
		trees[tree] = static_cast<Qdm2HuffmanBuildNode *>(malloc(sizeof(Qdm2HuffmanBuildNode) * kQdm2HuffmanNodeCount));
		if (!trees[tree])
			failed = -1;
	}

	if (failed)
		return 0;

	for (tree = 0; tree < kQdm2HuffmanTreeCount; ++tree) {
		trees[tree][0].weight = 1;

		for (node = 1; node < 49; ++node)
			trees[tree][node].weight = *weights++;

		for (node = 49; node < kQdm2HuffmanNodeCount; ++node)
			trees[tree][node].weight = 0;
	}

	for (tree = 0; tree < kQdm2HuffmanTreeCount; ++tree) {
		readIndex = 0;
		blockCount = 0;
		qdm2HuffBuildAndSerialize(trees[tree], block, &blockCount);

		if (decodeTables)
			qdm2BuildHuffmanDecodeTable(decodeTables + tree * kQdm2VlcNodeCount, block, &readIndex);
	}

	return 0;
}

void qdm2FreeHuffmanTables(Qdm2HuffmanBuildNode **trees) {
	int32 tree;

	for (tree = 0; tree < kQdm2HuffmanTreeCount; ++tree) {
		if (trees[tree])
			free(trees[tree]);
	}
}

} // End of namespace QuickTimeModern
