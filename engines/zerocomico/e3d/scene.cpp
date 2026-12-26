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

#include "common/endian.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/scene.h"

namespace ZeroComico {
namespace E3d {

union ListKeyBits {
	void *pointer;
	int32 integer;
	uint32 unsignedInteger;
	float real;
	ListCompareFn callback;
};

int32 ListNode::keyInt() const {
	ListKeyBits bits;

	bits.pointer = _key;

	return bits.integer;
}

uint32 ListNode::keyUInt() const {
	ListKeyBits bits;

	bits.pointer = _key;

	return bits.unsignedInteger;
}

float ListNode::keyFloat() const {
	ListKeyBits bits;

	bits.pointer = _key;

	return bits.real;
}

const char *ListNode::keyString() const {
	return static_cast<const char *>(_key);
}

ListCompareFn ListNode::keyCallback() const {
	ListKeyBits bits;

	bits.pointer = _key;

	return bits.callback;
}

void ListNode::setKeyInt(int32 number) {
	ListKeyBits bits;

	bits.pointer = nullptr;
	bits.integer = number;
	_key = bits.pointer;
}

void List::sortByInt(void **table, int low, int high) {
	int i = low;
	int j = high;

	if (low >= high)
		return;

	while (low != high - 1) {
		int middle = (low + high) >> 1;
		ListNode *pivot = static_cast<ListNode *>(table[middle]);

		table[middle] = table[high];
		table[high] = pivot;
		i = low;
		j = high;

		int32 pivotKey = pivot->keyInt();

		while (true) {
			if (static_cast<ListNode *>(table[i])->keyInt() <= pivotKey) {
				while (i < j) {
					ListNode *next = static_cast<ListNode *>(table[i + 1]);

					i++;

					if (!(next->keyInt() <= pivotKey))
						break;
				}
			}

			if (pivotKey <= static_cast<ListNode *>(table[j])->keyInt()) {
				bool swapNeeded = false;

				while (i < j) {
					j--;

					if (pivotKey > static_cast<ListNode *>(table[j])->keyInt()) {
						swapNeeded = true;
						break;
					}
				}

				if (!swapNeeded)
					break;
			}

			if (i >= j)
				break;

			void *swap = table[i];

			table[i] = table[j];
			table[j] = swap;
		}

		table[high] = table[j];
		table[j] = pivot;

		sortByInt(table, low, i - 1);

		low = j + 1;
		i = j + 1;
		j = high;

		if (!(low < high))
			return;
	}

	ListNode *second = static_cast<ListNode *>(table[high]);
	ListNode *first = static_cast<ListNode *>(table[low]);

	if (first->keyInt() > second->keyInt()) {
		table[low] = second;
		table[high] = first;
	}
}

void *List::searchByInt(void *key, void **table, int low, int high, int *foundIndex) {
	if (high < low) {
		*foundIndex = -1;

		return nullptr;
	}

	const ListNode *probe = static_cast<const ListNode *>(key);

	while (true) {
		int middle = (low + high) >> 1;

		*foundIndex = middle;

		const ListNode *node = static_cast<const ListNode *>(table[middle]);

		if (probe->keyInt() == node->keyInt())
			return table[middle];

		if (static_cast<int32>(static_cast<uint32>(probe->keyInt()) - static_cast<uint32>(node->keyInt())) >= 0)
			low = middle + 1;
		else
			high = middle - 1;

		if (high < low) {
			*foundIndex = -1;

			return nullptr;
		}
	}
}

void *List::findByInt(void *node, void *key) {
	ListNode *current = static_cast<ListNode *>(node);
	const ListNode *probe = static_cast<const ListNode *>(key);

	if (!current)
		return nullptr;

	while (probe->keyInt() != current->keyInt()) {
		current = current->_next;

		if (!current)
			return nullptr;
	}

	return current;
}

void List::sortByUInt(void **table, int low, int high) {
	int i = low;
	int j = high;

	if (low >= high)
		return;

	while (low != high - 1) {
		int middle = (low + high) >> 1;
		ListNode *pivot = static_cast<ListNode *>(table[middle]);

		table[middle] = table[high];
		table[high] = pivot;
		i = low;
		j = high;

		uint32 pivotKey = pivot->keyUInt();

		while (true) {
			if (static_cast<ListNode *>(table[i])->keyUInt() <= pivotKey) {
				while (i < j) {
					ListNode *next = static_cast<ListNode *>(table[i + 1]);

					i++;

					if (!(next->keyUInt() <= pivotKey))
						break;
				}
			}

			if (pivotKey <= static_cast<ListNode *>(table[j])->keyUInt()) {
				bool swapNeeded = false;

				while (i < j) {
					j--;

					if (pivotKey > static_cast<ListNode *>(table[j])->keyUInt()) {
						swapNeeded = true;
						break;
					}
				}

				if (!swapNeeded)
					break;
			}

			if (i >= j)
				break;

			void *swap = table[i];

			table[i] = table[j];
			table[j] = swap;
		}

		table[high] = table[j];
		table[j] = pivot;

		sortByUInt(table, low, i - 1);

		low = j + 1;
		i = j + 1;
		j = high;

		if (!(low < high))
			return;
	}

	ListNode *second = static_cast<ListNode *>(table[high]);
	ListNode *first = static_cast<ListNode *>(table[low]);

	if (first->keyUInt() > second->keyUInt()) {
		table[low] = second;
		table[high] = first;
	}
}

void *List::searchByUInt(void *key, void **table, int low, int high, int *foundIndex) {
	if (high < low) {
		*foundIndex = -1;

		return nullptr;
	}

	const ListNode *probe = static_cast<const ListNode *>(key);

	while (true) {
		int middle = (low + high) >> 1;

		*foundIndex = middle;

		const ListNode *node = static_cast<const ListNode *>(table[middle]);

		if (probe->keyUInt() == node->keyUInt())
			return table[middle];

		if (static_cast<int32>(probe->keyUInt() - node->keyUInt()) >= 0)
			low = middle + 1;
		else
			high = middle - 1;

		if (high < low) {
			*foundIndex = -1;

			return nullptr;
		}
	}
}

void *List::findByUInt(void *node, void *key) {
	ListNode *current = static_cast<ListNode *>(node);
	const ListNode *probe = static_cast<const ListNode *>(key);

	if (!current)
		return nullptr;

	while (probe->keyUInt() != current->keyUInt()) {
		current = current->_next;

		if (!current)
			return nullptr;
	}

	return current;
}

void List::sortByFloat(void **table, int low, int high) {
	int i = low;
	int j = high;

	if (low >= high)
		return;

	while (low != high - 1) {
		int middle = (low + high) >> 1;
		ListNode *pivot = static_cast<ListNode *>(table[middle]);

		table[middle] = table[high];
		table[high] = pivot;
		i = low;
		j = high;

		while (true) {
			if (static_cast<ListNode *>(table[i])->keyFloat() <= static_cast<double>(pivot->keyFloat())) {
				while (i < j) {
					double next = static_cast<ListNode *>(table[i + 1])->keyFloat();

					i++;

					if (!(next <= pivot->keyFloat()))
						break;
				}
			}

			if (static_cast<ListNode *>(table[j])->keyFloat() >= static_cast<double>(pivot->keyFloat())) {
				bool swapNeeded = false;

				while (i < j) {
					double other = static_cast<ListNode *>(table[j - 1])->keyFloat();

					j--;

					if (other < pivot->keyFloat()) {
						swapNeeded = true;
						break;
					}
				}

				if (!swapNeeded)
					break;
			}

			if (i >= j)
				break;

			void *swap = table[i];

			table[i] = table[j];
			table[j] = swap;
		}

		table[high] = table[j];
		table[j] = pivot;

		sortByFloat(table, low, i - 1);

		low = j + 1;
		i = j + 1;
		j = high;

		if (!(low < high))
			return;
	}

	ListNode *first = static_cast<ListNode *>(table[low]);
	ListNode *second = static_cast<ListNode *>(table[high]);

	if (second->keyFloat() < static_cast<double>(first->keyFloat())) {
		table[low] = second;
		table[high] = first;
	}
}

void *List::searchByFloat(void *key, void **table, int low, int high, int *foundIndex) {
	if (high < low) {
		*foundIndex = -1;

		return nullptr;
	}

	const ListNode *probe = static_cast<const ListNode *>(key);

	while (true) {
		int middle = (low + high) >> 1;

		*foundIndex = middle;

		const ListNode *node = static_cast<const ListNode *>(table[middle]);
		int64 difference = static_cast<int64>(probe->keyFloat() - node->keyFloat());

		if (static_cast<int32>(difference) == 0)
			return table[middle];

		if (static_cast<int32>(difference) >= 0)
			low = middle + 1;
		else
			high = middle - 1;

		if (high < low) {
			*foundIndex = -1;

			return nullptr;
		}
	}
}

void *List::findByFloat(void *node, void *key) {
	ListNode *current = static_cast<ListNode *>(node);
	const ListNode *probe = static_cast<const ListNode *>(key);

	if (!current)
		return nullptr;

	while (static_cast<uint32>(static_cast<int64>(probe->keyFloat() - current->keyFloat())) != 0) {
		current = current->_next;

		if (!current)
			return nullptr;
	}

	return current;
}

void List::sortByCallback(void **table, int low, int high) {
	int i = low;
	int j = high;

	if (low >= high)
		return;

	while (low != high - 1) {
		int middle = (low + high) >> 1;
		ListNode *pivot = static_cast<ListNode *>(table[middle]);

		table[middle] = table[high];
		table[high] = pivot;
		i = low;
		j = high;

		if (low < high) {
			while (true) {
				if (pivot->keyCallback()(table[i], pivot) <= 0) {
					while (i < j) {
						void *next = table[i + 1];

						i++;

						if (pivot->keyCallback()(next, pivot) > 0)
							break;
					}
				}

				ListNode *highNode = static_cast<ListNode *>(table[j]);

				if (highNode->keyCallback()(pivot, highNode) <= 0) {
					bool swapNeeded = false;

					while (i < j) {
						ListNode *other = static_cast<ListNode *>(table[j - 1]);

						j--;

						if (other->keyCallback()(pivot, other) > 0) {
							swapNeeded = true;
							break;
						}
					}

					if (!swapNeeded)
						break;
				}

				if (i >= j)
					break;

				void *swap = table[i];

				table[i] = table[j];
				table[j] = swap;
			}
		}

		table[high] = table[j];
		table[j] = pivot;

		sortByCallback(table, low, i - 1);

		i = j + 1;
		j = high;
		low = i;

		if (low >= high)
			return;
	}

	ListNode *second = static_cast<ListNode *>(table[high]);

	if (second->keyCallback()(table[low], second) > 0) {
		void *swap = table[low];

		table[low] = table[high];
		table[high] = swap;
	}
}

void *List::searchByCallback(void *key, void **table, int low, int high, int *foundIndex) {
	if (high < low) {
		*foundIndex = -1;

		return nullptr;
	}

	while (true) {
		int middle = (low + high) >> 1;

		*foundIndex = middle;

		ListNode *node = static_cast<ListNode *>(table[middle]);
		int comparison = node->keyCallback()(key, node);

		if (comparison == 0)
			return table[*foundIndex];

		if (comparison >= 0)
			low = *foundIndex + 1;
		else
			high = *foundIndex - 1;

		if (high < low) {
			*foundIndex = -1;

			return nullptr;
		}
	}
}

void *List::findByCallback(void *node, void *key) {
	ListNode *current = static_cast<ListNode *>(node);

	if (!current)
		return nullptr;

	while (current->keyCallback()(key, current) != 0) {
		current = current->_next;

		if (!current)
			return nullptr;
	}

	return current;
}

void List::sortByString(void **table, int low, int high) {
	int i = low;
	int j = high;

	if (low >= high)
		return;

	while (low != high - 1) {
		int middle = (low + high) >> 1;
		ListNode *pivot = static_cast<ListNode *>(table[middle]);

		table[middle] = table[high];
		table[high] = pivot;
		i = low;
		j = high;

		if (low < high) {
			const char *pivotKey = pivot->keyString();

			while (true) {
				while (strcmp(static_cast<ListNode *>(table[i])->keyString(), pivotKey) <= 0) {
					if (i >= j)
						break;

					i++;
				}

				if (strcmp(pivotKey, static_cast<ListNode *>(table[j])->keyString()) <= 0) {
					bool swapNeeded = false;

					while (i < j) {
						const char *other = static_cast<ListNode *>(table[j - 1])->keyString();

						j--;

						if (strcmp(pivotKey, other) > 0) {
							swapNeeded = true;
							break;
						}
					}

					if (!swapNeeded)
						break;
				}

				if (i >= j)
					break;

				void *swap = table[i];

				table[i] = table[j];
				table[j] = swap;
			}
		}

		table[high] = table[j];
		table[j] = pivot;

		sortByString(table, low, i - 1);

		low = j + 1;
		i = j + 1;
		j = high;

		if (!(low < high))
			return;
	}

	ListNode *second = static_cast<ListNode *>(table[high]);
	ListNode *first = static_cast<ListNode *>(table[low]);

	if (strcmp(first->keyString(), second->keyString()) > 0) {
		table[low] = second;
		table[high] = first;
	}
}

void *List::searchByString(void *key, void **table, int low, int high, int *foundIndex) {
	if (high < low) {
		*foundIndex = -1;

		return nullptr;
	}

	const ListNode *probe = static_cast<const ListNode *>(key);

	while (true) {
		int middle = (low + high) >> 1;

		*foundIndex = middle;

		int comparison = strcmp(probe->keyString(), static_cast<ListNode *>(table[middle])->keyString());

		if (comparison == 0)
			return table[middle];

		if (comparison >= 0)
			low = middle + 1;
		else
			high = middle - 1;

		if (high < low) {
			*foundIndex = -1;

			return nullptr;
		}
	}
}

void *List::findByString(void *node, void *key) {
	ListNode *current = static_cast<ListNode *>(node);
	const ListNode *probe = static_cast<const ListNode *>(key);

	if (!current)
		return nullptr;

	while (strcmp(probe->keyString(), current->keyString()) != 0) {
		current = current->_next;

		if (!current)
			return nullptr;
	}

	return current;
}

void List::sortByStringNoCase(void **table, int low, int high) {
	int i = low;
	int j = high;

	if (low >= high)
		return;

	while (low != high - 1) {
		int middle = (low + high) >> 1;
		ListNode *pivot = static_cast<ListNode *>(table[middle]);

		table[middle] = table[high];
		table[high] = pivot;
		i = low;
		j = high;

		if (low < high) {
			const char *pivotKey = pivot->keyString();

			while (true) {
				if (scumm_stricmp(static_cast<ListNode *>(table[i])->keyString(), pivotKey) <= 0) {
					while (i < j) {
						const char *next = static_cast<ListNode *>(table[i + 1])->keyString();

						i++;

						if (scumm_stricmp(next, pivotKey) > 0)
							break;
					}
				}

				if (scumm_stricmp(pivotKey, static_cast<ListNode *>(table[j])->keyString()) <= 0) {
					bool swapNeeded = false;

					while (i < j) {
						const char *other = static_cast<ListNode *>(table[j - 1])->keyString();

						j--;

						if (scumm_stricmp(pivotKey, other) > 0) {
							swapNeeded = true;
							break;
						}
					}

					if (!swapNeeded)
						break;
				}

				if (i >= j)
					break;

				void *swap = table[i];

				table[i] = table[j];
				table[j] = swap;
			}
		}

		table[high] = table[j];
		table[j] = pivot;

		sortByStringNoCase(table, low, i - 1);

		i = j + 1;
		j = high;
		low = i;

		if (low >= high)
			return;
	}

	if (scumm_stricmp(static_cast<ListNode *>(table[low])->keyString(), static_cast<ListNode *>(table[high])->keyString()) > 0) {
		void *swap = table[low];

		table[low] = table[high];
		table[high] = swap;
	}
}

void *List::searchByStringNoCase(void *key, void **table, int low, int high, int *foundIndex) {
	if (high < low) {
		*foundIndex = -1;

		return nullptr;
	}

	const ListNode *probe = static_cast<const ListNode *>(key);

	while (true) {
		int middle = (low + high) >> 1;

		*foundIndex = middle;

		int comparison = scumm_stricmp(probe->keyString(), static_cast<ListNode *>(table[middle])->keyString());

		if (comparison == 0)
			return table[*foundIndex];

		if (comparison >= 0)
			low = *foundIndex + 1;
		else
			high = *foundIndex - 1;

		if (high < low) {
			*foundIndex = -1;

			return nullptr;
		}
	}
}

void *List::findByStringNoCase(void *node, void *key) {
	ListNode *current = static_cast<ListNode *>(node);
	const ListNode *probe = static_cast<const ListNode *>(key);

	if (!current)
		return nullptr;

	while (scumm_stricmp(probe->keyString(), current->keyString()) != 0) {
		current = current->_next;

		if (!current)
			return nullptr;
	}

	return current;
}

List::List(bool pooled, ListPoolRegistry *poolRegistry) {
	_count = 0;
	_indexCapacity = 0;
	_searchIndex = 0;
	_tail = nullptr;
	_head = nullptr;
	_indexTable = nullptr;
	_flags = pooled ? 2 : 0;
	_pools = poolRegistry;
}

List::~List() {
	clear(false);
}

void *List::newNode(void *key, void *value) {
	ListNode *result = nullptr;

	if ((_flags & 2) != 0 && _pools) {
		ListPoolRegistry *registry = _pools;
		ListPool *pool = registry->_current;
		ListPool *found = nullptr;

		if (pool && pool->_stack._top) {
			uint8 slot = static_cast<uint8>(pool->_stack.pop());
			int32 nodeIndex = 16 * slot;

			if (nodeIndex < pool->_nodeCapacity) {
				result = pool->_nodeBuffer + nodeIndex;
			} else {
				warning("List::newNode(): pool slot %d out of range", nodeIndex);
			}
		}

		if (!result) {
			ListIterator iterator;

			iterator._list = &registry->_pools;
			iterator._valid = false;
			iterator.init(0, nullptr, false, 1);

			bool valid = iterator._valid;

			while (true) {
				if (!valid)
					iterator.init(0, nullptr, true, 1);

				void **entry = (iterator.*iterator._nextFunc)();

				valid = entry != nullptr;
				iterator._valid = valid;

				if (!entry)
					break;

				found = static_cast<ListPool *>(reinterpret_cast<ListNode *>(entry)->_value);

				if (found->_stack._top) {
					registry->_current = found;
					break;
				}
			}

			if (!found) {
				ListPool *created = new ListPool();

				created->_node.init();
				created->_stack.init();
				created->_nodeCapacity = 256;
				created->_node._value = created;
				created->allocNodes(256);
				created->_stack.reserve(created->_nodeCapacity);
				created->_stack._growStep = 0;

				for (int32 i = created->_nodeCapacity - 1; i >= 0; --i)
					created->_stack.push(static_cast<uint8>(i));

				registry->_current = created;
				registry->_pools.append(created, 0);
			}

			result = static_cast<ListNode *>(registry->_current->takeNode());
		}
	} else {
		result = new ListNode();
		result->_key = nullptr;
		result->_value = nullptr;
		result->_next = nullptr;
		result->_prev = nullptr;
	}

	if (!result)
		return nullptr;

	result->_key = key;
	result->_value = value;

	return result;
}

void List::freeNode(void *block) {
	if ((_flags & 2) != 0 && _pools) {
		ListPoolRegistry *registry = _pools;
		ListPool *pool = nullptr;
		int32 slot = 0;
		ListIterator iterator;

		iterator._list = &registry->_pools;
		iterator._valid = false;
		iterator.init(0, nullptr, false, -1);

		bool valid = iterator._valid;

		do {
			if (!valid)
				iterator.init(0, nullptr, true, 1);

			void **entry = (iterator.*iterator._nextFunc)();

			valid = entry != nullptr;
			iterator._valid = valid;

			if (!entry)
				break;

			pool = static_cast<ListPool *>(reinterpret_cast<ListNode *>(entry)->_value);
			slot = static_cast<int32>(static_cast<ListNode *>(block) - pool->_nodeBuffer);
		} while (slot < 0 || slot >= pool->_nodeCapacity);

		if (pool) {
			pool->_stack.push(static_cast<uint8>(slot));

			if (pool->_stack._top == pool->_stack._limit) {
				registry->_pools.unlinkNode(pool);
				operator delete(pool->_nodeBuffer);
				pool->_stack.free();
				pool->_stack.free();
				delete pool;

				ListIterator again;

				again._list = &registry->_pools;
				again._valid = false;
				again.init(0, nullptr, false, -1);

				bool againValid = again._valid;

				do {
					if (!againValid)
						again.init(0, nullptr, true, 1);

					void **entry = (again.*again._nextFunc)();

					againValid = entry != nullptr;
					again._valid = againValid;

					if (!entry)
						break;

					pool = static_cast<ListPool *>(reinterpret_cast<ListNode *>(entry)->_value);
				} while (!pool->_stack._top);
			}

			registry->_current = pool;
		}
	} else {
		operator delete(block);
	}
}

void *List::append(void *data, int flag) {
	ListNode *node = static_cast<ListNode *>(data);

	if (flag)
		node->setKeyInt(flag);

	if (_head) {
		_tail->_next = node;
		node->_prev = _tail;
		node->_next = nullptr;
		_tail = node;
		++_count;
	} else {
		_head = node;
		_tail = node;
		node->_next = nullptr;
		node->_prev = nullptr;
		_count = 1;
	}

	return data;
}

void *List::getAt(int index) {
	if (!_count || index >= _count || index < 0)
		return nullptr;

	if (_indexTable && (_flags & 1) != 0)
		return _indexTable[index];

	ListNode *node = _head;
	int position = 0;

	if (!node)
		return nullptr;

	while (index != position) {
		node = node->_next;
		++position;

		if (!node)
			return nullptr;
	}

	return node;
}

void List::insertAfter(void *anchor, void *inserted) {
	ListNode *anchorNode = static_cast<ListNode *>(anchor);
	ListNode *insertedNode = static_cast<ListNode *>(inserted);

	if (anchorNode->_next) {
		insertedNode->_prev = anchorNode;
		ListNode *following = anchorNode->_next;

		insertedNode->_next = following;
		following->_prev = insertedNode;
		anchorNode->_next = insertedNode;
		++_count;
	} else {
		anchorNode->_next = insertedNode;
		insertedNode->_prev = anchorNode;
		insertedNode->_next = nullptr;
		_tail = insertedNode;
		++_count;
	}
}

void List::insertBefore(void *anchor, void *inserted) {
	ListNode *anchorNode = static_cast<ListNode *>(anchor);
	ListNode *insertedNode = static_cast<ListNode *>(inserted);
	ListNode *previous = anchorNode->_prev;

	if (previous) {
		insertedNode->_prev = previous;
		previous->_next = insertedNode;
		anchorNode->_prev = insertedNode;
		insertedNode->_next = anchorNode;
	} else {
		_head = insertedNode;
		insertedNode->_prev = nullptr;
		insertedNode->_next = anchorNode;
		anchorNode->_prev = insertedNode;
	}
}

int List::unlinkNode(void *node) {
	ListNode *target = static_cast<ListNode *>(node);
	ListNode *following = target->_next;

	if (following) {
		ListNode *previous = target->_prev;

		if (previous) {
			previous->_next = following;
			target->_next->_prev = target->_prev;
		} else {
			_head = following;
			target->_next->_prev = nullptr;
		}

		--_count;

		return _count;
	}

	ListNode *previous = target->_prev;

	if (previous) {
		previous->_next = nullptr;
		_tail = target->_prev;
		--_count;

		return _count;
	}

	_tail = nullptr;
	_head = nullptr;
	_count = 0;

	return 0;
}

void *List::find(const void *key, int kind) {
	static const ListFindFn findFunctions[8] = {
		nullptr, findByString, findByStringNoCase, findByInt, findByUInt, findByFloat, findByCallback, nullptr
	};
	ListNode probe;

	probe._key = const_cast<void *>(key);
	probe._value = nullptr;
	probe._prev = nullptr;
	probe._next = nullptr;

	if (_count == 0)
		return nullptr;

	_searchIndex = -1;

	if (kind < 0 || kind > 7 || !findFunctions[kind]) {
		warning("List::find(): invalid kind %d", kind);

		return nullptr;
	}

	return findFunctions[kind](_head, &probe);
}

bool List::sort(int kind) {
	static const ListSortFn sortFunctions[8] = {
		nullptr, sortByString, sortByStringNoCase, sortByInt, sortByUInt, sortByFloat, sortByCallback, nullptr
	};

	if (!_indexTable && !buildPointerTable())
		return false;

	if (kind < 0 || kind > 7 || !sortFunctions[kind]) {
		warning("List::sort(): invalid kind %d", kind);

		return false;
	}

	sortFunctions[kind](_indexTable, 0, _count - 1);
	_flags |= 1;

	return true;
}

void List::relinkFromTable() {
	if (!_indexTable)
		return;

	ListNode *previous = nullptr;
	int position = 0;

	_head = static_cast<ListNode *>(_indexTable[0]);

	if (_count - 1 > 0) {
		do {
			ListNode *current = static_cast<ListNode *>(_indexTable[position]);
			ListNode *following = static_cast<ListNode *>(_indexTable[position + 1]);

			current->_prev = previous;
			current->_next = following;
			previous = current;
			++position;
		} while (position < _count - 1);
	}

	static_cast<ListNode *>(_indexTable[_count - 1])->_next = nullptr;
	_tail = static_cast<ListNode *>(_indexTable[_count - 1]);
}

void List::resetHeader() {
	_count = 0;
	_head = nullptr;
	_tail = nullptr;
	_flags = 0;
}

void List::clear(bool freeData) {
	if (_indexTable)
		delete[] _indexTable;

	ListNode *node = _head;

	if ((_flags & 2) != 0 || freeData) {
		while (node) {
			ListNode *current = node;

			node = node->_next;
			freeNode(current);
		}
	}

	_count = 0;
	_flags = 0;
	_indexCapacity = 0;
	_tail = nullptr;
	_head = nullptr;
	_indexTable = nullptr;
}

void *List::appendCopy(List *source, int sortKind, const char *pattern, bool caseSensitive, int direction) {
	ListIterator iterator;

	iterator._list = source;
	iterator._valid = false;
	iterator.init(sortKind, pattern, caseSensitive, direction);

	void **entry = (iterator.*iterator._nextFunc)();

	iterator._valid = entry != nullptr;

	while (entry) {
		ListNode *sourceNode = reinterpret_cast<ListNode *>(entry);
		void *created = newNode(sourceNode->_key, sourceNode->_value);

		append(created, 0);

		entry = (iterator.*iterator._nextFunc)();
		iterator._valid = entry != nullptr;
	}

	return nullptr;
}

bool List::buildPointerTable() {
	if (_indexTable && _count > _indexCapacity) {
		delete[] _indexTable;
		_indexTable = nullptr;
	}

	if (!_indexTable)
		_indexTable = new void *[_count];

	ListNode *node = _head;

	if (node) {
		int position = 0;

		do {
			_indexTable[position] = node;
			node = node->_next;
			++position;
		} while (node);
	}

	_indexCapacity = _count;

	return true;
}

int ListIterator::init(int sortKind, const char *patternText, bool caseSensitive, int direction) {
	if (caseSensitive)
		_compareFunc = compareWildcard;
	else
		_compareFunc = compareWildcardIgnoreCase;

	_pattern = patternText;
	_step = direction > 0 ? 1 : -1;

	if (direction <= 0) {
		_step = -1;
		_node = _list->_tail;
		_index = _list->_count - 1;
	} else {
		_step = 1;
		_node = _list->_head;
		_index = 0;
	}

	if (sortKind) {
		_list->sort(sortKind);
		_valid = true;

		if (_step <= 0)
			_nextFunc = &ListIterator::prevIndexed;
		else
			_nextFunc = &ListIterator::nextIndexed;
	} else {
		_valid = true;

		if (_step <= 0)
			_nextFunc = &ListIterator::prevLinked;
		else
			_nextFunc = &ListIterator::nextLinked;
	}

	return _step;
}

void ListIterator::initFrom(ListNode *start, const char *patternText, bool caseSensitive, int direction) {
	init(0, patternText, caseSensitive, direction);
	_node = start;
}

void **ListIterator::nextLinked() {
	ListNode *current = _node;

	if (!current)
		return nullptr;

	if (_pattern) {
		do {
			if (!_compareFunc(const_cast<char *>(_pattern), const_cast<char *>(current->keyString())))
				break;

			current = current->_next;
		} while (current);

		_node = current;

		if (!current)
			return nullptr;
	}

	_node = current->_next;

	return &current->_key;
}

void **ListIterator::nextIndexed() {
	if (_index >= _list->_count)
		return nullptr;

	ListNode *result = static_cast<ListNode *>(_list->_indexTable[_index]);

	_index++;

	if (_pattern && _index < _list->_count) {
		do {
			if (!_compareFunc(const_cast<char *>(_pattern), const_cast<char *>(result->keyString())))
				break;

			int position = _index;

			result = static_cast<ListNode *>(_list->_indexTable[position++]);
			_index = position;
		} while (_index < _list->_count);
	}

	return &result->_key;
}

void **ListIterator::prevLinked() {
	ListNode *current = _node;

	if (!current)
		return nullptr;

	if (_pattern) {
		do {
			if (!_compareFunc(const_cast<char *>(_pattern), const_cast<char *>(current->keyString())))
				break;

			current = current->_prev;
		} while (current);

		_node = current;

		if (!current)
			return nullptr;
	}

	_node = current->_prev;

	return &current->_key;
}

void **ListIterator::prevIndexed() {
	if (_index < 0)
		return nullptr;

	ListNode *result = static_cast<ListNode *>(_list->_indexTable[_index]);

	_index--;

	if (_pattern && _index >= 0) {
		do {
			if (!_compareFunc(const_cast<char *>(_pattern), const_cast<char *>(result->keyString())))
				break;

			int position = _index;

			result = static_cast<ListNode *>(_list->_indexTable[position--]);
			_index = position;
		} while (_index >= 0);
	}

	return &result->_key;
}

void ListNode::init() {
	_key = nullptr;
	_value = nullptr;
	_next = nullptr;
	_prev = nullptr;
}

void *ListPool::takeNode() {
	if (!_stack._top)
		return nullptr;

	int32 top = _stack._top;
	uint8 slot = _stack._data[top - 1];
	int32 nodeIndex = 16 * slot;

	_stack._top = top - 1;

	if (nodeIndex >= _nodeCapacity) {
		warning("ListPool::takeNode(): slot %d out of range", nodeIndex);

		return nullptr;
	}

	return _nodeBuffer + nodeIndex;
}

char ByteStack::push(uint8 value) {
	if (_top >= _limit) {
		if (!_growStep)
			return 0;

		int32 newLimit = _growStep + _limit;

		if (newLimit > _capacity) {
			uint8 *grown = new uint8[newLimit];

			if (_data) {
				for (int32 i = 0; i < _limit; ++i)
					grown[i] = _data[i];

				delete[] _data;
				_capacity = 0;
				_limit = 0;
				_data = nullptr;
			}

			_data = grown;
			_capacity = newLimit;
		}

		_limit = newLimit;
	}

	_data[_top++] = value;

	return 1;
}

char ByteStack::pop() {
	if (!_top)
		return 0;

	char result = static_cast<char>(_data[_top - 1]);

	_top--;

	return result;
}

bool ListPool::allocNodes(int32 capacityCount) {
	_nodeCapacity = capacityCount;

	ListNode *buffer = static_cast<ListNode *>(operator new(capacityCount * sizeof(ListNode)));

	for (int32 i = 0; i < capacityCount; ++i) {
		buffer[i]._key = nullptr;
		buffer[i]._value = nullptr;
		buffer[i]._next = nullptr;
		buffer[i]._prev = nullptr;
	}

	_nodeBuffer = buffer;

	return buffer != nullptr;
}

char ByteStack::reserve(int32 newLimit) {
	if (newLimit > _capacity) {
		uint8 *grown = new uint8[newLimit];

		if (_data) {
			for (int32 i = 0; i < _limit; ++i)
				grown[i] = _data[i];

			delete[] _data;
			_capacity = 0;
			_limit = 0;
			_data = nullptr;
		}

		_data = grown;
		_capacity = newLimit;
	}

	_limit = newLimit;

	return 1;
}

void ByteStack::init() {
	_capacity = 0;
	_limit = 0;
	_data = nullptr;
	_top = 0;
	_growStep = 64;
}

void ByteStack::free() {
	if (_data)
		delete[] _data;

	_capacity = 0;
	_limit = 0;
	_data = nullptr;
}

void ObjectList::init() {
	count = 0;
	indexCapacity = 0;
	head = nullptr;
	tail = nullptr;
	indexTable = nullptr;
}

void ObjectList::append(ObjectNode *node) {
	if (head) {
		tail->_nextLink = node;
		node->_prevLink = tail;
		node->_nextLink = nullptr;
		tail = node;
		++count;
	} else {
		head = node;
		tail = node;
		node->_nextLink = nullptr;
		node->_prevLink = nullptr;
		count = 1;
	}
}

void ObjectList::unlinkNode(ObjectNode *node) {
	ObjectNode *following = node->_nextLink;

	if (following) {
		ObjectNode *previous = node->_prevLink;

		if (previous) {
			previous->_nextLink = following;
			node->_nextLink->_prevLink = node->_prevLink;
		} else {
			head = following;
			node->_nextLink->_prevLink = nullptr;
		}
	} else {
		ObjectNode *previous = node->_prevLink;

		if (!previous) {
			tail = nullptr;
			head = nullptr;
			count = 0;

			return;
		}

		previous->_nextLink = nullptr;
		tail = node->_prevLink;
	}

	--count;
}

ObjectNode *ObjectList::getAt(int index) {
	if (!count)
		return nullptr;

	int position = index % count;

	if (indexTable) {
		if (position < 0) {
			warning("ObjectList::getAt(): negative index %d", position);

			return nullptr;
		}

		return indexTable[position];
	}

	ObjectNode *node = head;
	int step = 0;

	if (!node)
		return nullptr;

	while (position != step) {
		node = node->_nextLink;
		++step;

		if (!node)
			return nullptr;
	}

	return node;
}

ObjectNode *ObjectList::findByName(const char *objectName) {
	if (!objectName)
		return getAt(0);

	ObjectNode *node = head;

	if (!node)
		return nullptr;

	while (scumm_stricmp(objectName, node->_name) != 0) {
		node = node->_nextLink;

		if (!node)
			return nullptr;
	}

	return node;
}

int ObjectList::buildIndex() {
	if (!count)
		return 0;

	if (indexCapacity < count || !indexTable) {
		if (indexTable)
			free(indexTable);

		indexTable = static_cast<ObjectNode **>(malloc(count * sizeof(ObjectNode *)));

		if (!indexTable) {
			warning("ObjectList::buildIndex(): out of memory");

			return 0;
		}

		indexCapacity = count;
	}

	ObjectNode *node = head;
	ObjectNode **out = indexTable;

	while (node) {
		*out = node;
		++out;
		node = node->_nextLink;
	}

	return indexTable != nullptr;
}

void ObjectList::release() {
	if (indexTable) {
		free(indexTable);
		indexTable = nullptr;
	}

	head = nullptr;
	tail = nullptr;
	count = 0;
	indexCapacity = 0;
}

ScenePath::ScenePath(const char *pathText, int pathIndex) {
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_index = pathIndex;
	_api = nullptr;
	Common::strlcpy(_path, pathText, sizeof(_path));
}

Scene::Scene(E3dApi *owner) {
	_api = owner;
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_meshes.init();
	_cameras.init();
	_lights.init();
	_bodies.init();
	_sensorSets.init();
	_particleSystems.init();
	_paths.init();
	_renderInterfaces.init();
	_fpsEstimate = 0.0f;
	_masterColor._r = 0.0f;
	_masterColor._g = 0.0f;
	_masterColor._b = 0.0f;
	_masterColor._a = 1.0f;
	_masterColorFrom._r = 0.0f;
	_masterColorFrom._g = 0.0f;
	_masterColorFrom._b = 0.0f;
	_masterColorFrom._a = 1.0f;
	_masterColorTo._r = 0.0f;
	_masterColorTo._g = 0.0f;
	_masterColorTo._b = 0.0f;
	_masterColorTo._a = 1.0f;
	initStruct(nullptr);
}

Scene::Scene(E3dApi *owner, RenderInterfaceBase *renderInterface) {
	_api = owner;
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_meshes.init();
	_cameras.init();
	_lights.init();
	_bodies.init();
	_sensorSets.init();
	_particleSystems.init();
	_paths.init();
	_renderInterfaces.init();
	_fpsEstimate = 0.0f;
	_masterColor._r = 0.0f;
	_masterColor._g = 0.0f;
	_masterColor._b = 0.0f;
	_masterColor._a = 1.0f;
	_masterColorFrom._r = 0.0f;
	_masterColorFrom._g = 0.0f;
	_masterColorFrom._b = 0.0f;
	_masterColorFrom._a = 1.0f;
	_masterColorTo._r = 0.0f;
	_masterColorTo._g = 0.0f;
	_masterColorTo._b = 0.0f;
	_masterColorTo._a = 1.0f;
	initStruct(renderInterface);
}

int Scene::initStruct(RenderInterfaceBase *renderInterface) {
	_shadowMaterialIndex = -1;
	_shadowMaterial = nullptr;
	_tickAccumulator = 0.0f;
	_currentPass = 0;
	_selectedRenderInterface = nullptr;
	_deferredGroupCount = 0;
	_totalFaceCount = 0;
	_sortedTriangleCount = 0;
	_masterColorFrom._b = 1.0f;
	_masterColorFrom._g = 1.0f;
	_masterColorFrom._r = 1.0f;
	_masterColorFrom._a = 1.0f;
	_masterColorTo._b = 1.0f;
	_masterColorTo._g = 1.0f;
	_masterColorTo._r = 1.0f;
	_masterColorTo._a = 1.0f;
	_fadeFactor = 0.0f;
	_fadeStep = 0.0f;
	_masterColor._b = 1.0f;
	_masterColor._g = 1.0f;
	_masterColor._r = 1.0f;
	_masterColor._a = 1.0f;

	RenderInterfaceBase *target = renderInterface;

	if (!renderInterface)
		target = &_api->_defaultRenderInterface;

	_mainRenderInterface = nullptr;
	_shadowRenderInterface = nullptr;
	_extraRenderInterface = nullptr;
	_flags = 0x20000;
	_triangleBuffer = nullptr;
	_sortedTriangleBuffer = nullptr;
	_deferredGroupBuffer = nullptr;
	_sortedTriangleCount = 0;
	_totalFaceCount = 0;
	_deferredGroupCount = 0;
	_api->_currentScene = this;

	_api->_vertexTransform.selectVariant();
	setRenderInterface(0, target);
	setRenderInterface(0xFFFFFFFE, target);
	setViewport(_api->_windowWidth, _api->_windowHeight, 0.0f, 0.0f, _api->_windowWidth, _api->_windowHeight);

	_defaultMaterialFlags = 0;
	_defaultBodyFlags = 0;
	_defaultMeshFlags = 0;
	_defaultBodyValue = 0;
	_defaultParticleFlags = 0;
	_defaultSensorSetFlags = 0;
	_defaultLightFlags = 0;
	_defaultCameraFlags = 0;
	_materialFlagsOr = 0;
	_materialFlagsMask = 0xFFFFFFFF;
	_activeMeshList = nullptr;
	_activeBodyList = nullptr;
	_currentPath = nullptr;
	_namePrefix[0] = 0;
	_nameSubPrefix[0] = 0;
	_stats.reset();

	_physicsEnv = new PhysicsEnv();
	_physicsEnv->_unitsPerMeter = 1.0f;

	return 0;
}

Mesh *Scene::getMesh(int index) {
	ObjectNode *node = _meshes.getAt(index);
	Mesh *result = static_cast<Mesh *>(node);

	_api->_lastFoundMesh = result;

	return result;
}

Mesh *Scene::findMesh(const char *objectName) {
	ObjectNode *node = _meshes.findByName(objectName);
	Mesh *result = static_cast<Mesh *>(node);

	_api->_lastFoundMesh = result;

	return result;
}

void Scene::removeMesh(Mesh *mesh) {
	_meshes.unlinkNode(mesh);
	delete mesh;
}

Camera *Scene::getCamera(int index) {
	ObjectNode *node = _cameras.getAt(index);
	Camera *result = static_cast<Camera *>(node);

	_api->_currentCamera = result;

	return result;
}

Camera *Scene::findCamera(const char *objectName) {
	ObjectNode *node = _cameras.findByName(objectName);
	Camera *result = static_cast<Camera *>(node);

	_api->_currentCamera = result;

	return result;
}

void Scene::removeCamera(Camera *camera) {
	camera->destroy();
	_cameras.unlinkNode(camera);
	delete camera;
}

Light *Scene::getLight(int index) {
	ObjectNode *node = _lights.getAt(index);
	Light *result = static_cast<Light *>(node);

	_api->_lastFoundLight = result;

	return result;
}

Light *Scene::findLight(const char *objectName) {
	ObjectNode *node = _lights.findByName(objectName);
	Light *result = static_cast<Light *>(node);

	_api->_lastFoundLight = result;

	return result;
}

void Scene::removeLight(Light *light) {
	_lights.unlinkNode(light);
	delete light;
}

Body *Scene::getBody(int index) {
	ObjectNode *node = _bodies.getAt(index);
	Body *result = static_cast<Body *>(node);

	_api->_lastFoundBody = result;

	return result;
}

Body *Scene::findBody(const char *objectName) {
	ObjectNode *node = _bodies.findByName(objectName);
	Body *result = static_cast<Body *>(node);

	_api->_lastFoundBody = result;

	return result;
}

void Scene::removeBody(Body *body) {
	_bodies.unlinkNode(body);
	delete body;
}

SensorSet *Scene::getSensorSet(int index) {
	ObjectNode *node = _sensorSets.getAt(index);
	SensorSet *result = static_cast<SensorSet *>(node);

	_api->_lastFoundSensorSet = result;

	return result;
}

SensorSet *Scene::findSensorSet(const char *objectName) {
	ObjectNode *node = _sensorSets.findByName(objectName);
	SensorSet *result = static_cast<SensorSet *>(node);

	_api->_lastFoundSensorSet = result;

	return result;
}

ParticleSystem *Scene::getParticles(int index) {
	ObjectNode *node = _particleSystems.getAt(index);
	ParticleSystem *result = static_cast<ParticleSystem *>(node);

	_api->_lastFoundParticles = result;

	return result;
}

ParticleSystem *Scene::findParticles(const char *objectName) {
	ObjectNode *node = _particleSystems.findByName(objectName);
	ParticleSystem *result = static_cast<ParticleSystem *>(node);

	_api->_lastFoundParticles = result;

	return result;
}

Mesh *Scene::pick(float x, float y, int mode, int *result) {
	_activeMeshList->sort(kTagMesh, Scene::compareMeshDepth);

	for (NodeListEntry *entry = _activeMeshList->_head; entry; entry = entry->next) {
		Mesh *item = static_cast<Mesh *>(entry->item);

		if (!item)
			break;

		if ((item->_flags & 0x2000) != 0 && (item->_flags & 0x20001) == 0 && (item->_passFlags[item->_currentPass] & 0x400) == 0
				&& x > item->_projectedMin._x && x < item->_projectedMax._x
				&& y > item->_projectedMin._y && y < item->_projectedMax._y) {
			if (item->_attachment && (item->_flags & 0x10000) != 0) {
				Skin *skin = static_cast<Skin *>(item->_attachment);
				Body *owner = static_cast<Body *>(skin->_owner);
				ObjectNode *first = owner ? owner->_parts.head : nullptr;

				if (first) {
					BodyPart *part = static_cast<BodyPart *>(first);

					item = static_cast<Mesh *>(part->_object);
				} else {
					warning("Scene::pick(): body of the picked mesh has no parts");
				}
			}

			memcpy(&result[0], &item->_pivot._x, sizeof(int32));
			memcpy(&result[1], &item->_pivot._y, sizeof(int32));
			memcpy(&result[2], &item->_pivot._z, sizeof(int32));

			return item;
		}
	}

	return nullptr;
}

int Scene::compareMeshDepth(const void *firstSlot, const void *secondSlot) {
	NodeListEntry *entryA = *static_cast<NodeListEntry *const *>(firstSlot);
	NodeListEntry *entryB = *static_cast<NodeListEntry *const *>(secondSlot);
	Mesh *meshA = static_cast<Mesh *>(entryA->item);
	Mesh *meshB = static_cast<Mesh *>(entryB->item);

	if (meshA->_currentPass < 0 || meshA->_currentPass > 2 || meshB->_currentPass < 0 || meshB->_currentPass > 2) {
		warning("Scene::compareMeshDepth(): invalid pass index");

		return 0;
	}

	const float *depthA = &meshA->_maxZ._x;
	const float *depthB = &meshB->_maxZ._x;
	float difference = depthA[meshA->_currentPass] - depthB[meshB->_currentPass];

	if (difference > 0.0f)
		return 1;

	if (difference >= 0.0f)
		return 0;

	return -1;
}

RenderInterfaceBase *Scene::getRenderInterface(int index) {
	if (index == -2)
		return _selectedRenderInterface;

	if (index == 0)
		return _mainRenderInterface;

	if (index == 1)
		return _shadowRenderInterface;

	if (index == 2)
		return _extraRenderInterface;

	warning("Scene::getRenderInterface(): invalid index %d", index);

	return nullptr;
}

void *Scene::setRenderInterface(uint32 slot, RenderInterfaceBase *renderInterface) {
	if (!renderInterface) {
		warning("Scene::setRenderInterface(): null render interface");

		return nullptr;
	}

	if (slot == 0xFFFFFFFE) {
		_api->_currentRenderInterfaceMaterials = &renderInterface->_materials;
		_selectedRenderInterface = renderInterface;

		return renderInterface;
	}

	bool found = false;

	for (ObjectNode *node = _renderInterfaces.head; node; node = node->_nextLink) {
		if (node == renderInterface)
			found = true;
	}

	if (!found) {
		_renderInterfaces.append(renderInterface);
		_flags &= ~1u;
	}

	if (slot == 0)
		_mainRenderInterface = renderInterface;
	else if (slot == 1)
		_shadowRenderInterface = renderInterface;
	else if (slot == 2)
		_extraRenderInterface = renderInterface;

	return renderInterface;
}

int Scene::namePrefixTag(const char *text) {
	int found = 0;
	uint8 packed[4];

	for (int i = 0; i < 4; ++i) {
		char character = text[i];

		if (character == '_') {
			found = 1;
			packed[i] = 0;
		} else if (found) {
			packed[i] = 0;
		} else {
			packed[i] = static_cast<uint8>(character);
		}
	}

	return static_cast<int>(READ_LE_UINT32(packed));
}

Mesh *Scene::createMesh(const char *objectName) {
	Mesh *mesh = _mainRenderInterface->createMesh();

	mesh->_api = _api;
	mesh->_tag = kTagMesh;
	Common::strlcpy(mesh->_name, objectName, sizeof(mesh->_name));
	mesh->_meshId = namePrefixTag(objectName);
	mesh->_flags |= _defaultMeshFlags;

	if (_nameSubPrefix[0])
		Common::strlcpy(mesh->_subPrefix, _nameSubPrefix, sizeof(mesh->_subPrefix));

	return mesh;
}

Camera *Scene::createCamera(const char *objectName) {
	Camera *camera = _mainRenderInterface->createCamera();

	camera->_api = _api;
	camera->_tag = kTagCamera;
	Common::strlcpy(camera->_name, objectName, sizeof(camera->_name));
	camera->_flags |= _defaultCameraFlags;

	return camera;
}

Light *Scene::createLight(const char *objectName) {
	Light *light = new Light();

	light->_api = _api;
	light->_view._api = _api;
	light->_tag = kTagLight;
	Common::strlcpy(light->_name, objectName, sizeof(light->_name));
	light->_flags |= _defaultLightFlags;

	return light;
}

Body *Scene::createBody(const char *objectName) {
	Body *body = new Body();

	body->_api = _api;
	body->_tag = kTagBody;
	Common::strlcpy(body->_name, objectName, sizeof(body->_name));
	body->_flags |= _defaultBodyFlags;
	body->_defaultValue = _defaultBodyValue;

	return body;
}

SensorSet *Scene::createSensorSet(const char *objectName) {
	SensorSet *set = new SensorSet();

	set->_api = _api;
	set->_name[0] = 0;
	set->_tag = 0;
	set->_nextLink = nullptr;
	set->_prevLink = nullptr;
	set->_hitPoint._z = 0.0f;
	set->_hitPoint._y = 0.0f;
	set->_hitPoint._x = 0.0f;
	set->_flags = 2;
	set->_holder = nullptr;
	set->_collider = nullptr;
	set->_userPointer = nullptr;
	set->_callback = nullptr;
	set->_state = 0;
	set->_tag = kTagSensorSet;
	Common::strlcpy(set->_name, objectName, sizeof(set->_name));
	set->_flags |= _defaultSensorSetFlags;

	return set;
}

ParticleSystem *Scene::createParticles(const char *objectName) {
	ParticleSystem *particles = new ParticleSystem();

	particles->_api = _api;
	particles->_tag = kTagParticleSystem;
	Common::strlcpy(particles->_name, objectName, sizeof(particles->_name));
	particles->_flags |= _defaultParticleFlags;

	return particles;
}

Material *Scene::createMaterial(const char *objectName) {
	Material *material = _mainRenderInterface->createMaterial();

	material->_api = _api;
	Common::strlcpy(material->_name, objectName, sizeof(material->_name));
	material->_tag = kTagMaterial;
	material->_flagsB |= static_cast<uint16>(_defaultMaterialFlags);

	return material;
}

Material *Scene::findMaterial(const char *objectName) {
	ObjectNode *node = _mainRenderInterface->_materials.findByName(objectName);

	return static_cast<Material *>(node);
}

Material *Scene::getMaterial(int index) {
	ObjectNode *node = _mainRenderInterface->_materials.getAt(index);

	return static_cast<Material *>(node);
}

int *Scene::addMaterial(Material *material) {
	_mainRenderInterface->_materials.append(material);

	return &_mainRenderInterface->_materials.count;
}

Pixmap *Scene::createPixmap(const char *objectName, int type) {
	Pixmap *pixmap = _mainRenderInterface->createPixmap(type);

	pixmap->_api = _api;
	Common::strlcpy(pixmap->_name, objectName, sizeof(pixmap->_name));
	pixmap->_tag = kTagPixmap;

	return pixmap;
}

Pixmap *Scene::findPixmap(const char *objectName) {
	ObjectNode *node = _mainRenderInterface->_pixmaps.findByName(objectName);

	return static_cast<Pixmap *>(node);
}

Pixmap *Scene::getPixmap(int index) {
	ObjectNode *node = _mainRenderInterface->_pixmaps.getAt(index);

	return static_cast<Pixmap *>(node);
}

int *Scene::addPixmap(Pixmap *pixmap) {
	pixmap->_flags |= 0x200;
	_mainRenderInterface->_pixmaps.append(pixmap);

	return &_mainRenderInterface->_pixmaps.count;
}

ScenePath *Scene::addPath(char *directory) {
	ScenePath *path = nullptr;

	if (!directory)
		return nullptr;

	ScenePath *last = static_cast<ScenePath *>(_paths.tail);

	if (!last || scumm_stricmp(last->_path, directory) != 0 || (path = findPath(directory)) == nullptr) {
		path = new ScenePath(directory, _paths.count);
		path->_api = _api;
		Common::strlcpy(path->_name, Common::String::format("path_%d", _paths.count).c_str(), sizeof(path->_name));
		_paths.append(path);
	}

	_currentPath = path;
	_api->_paths.changeDirectory(path->_path);

	return path;
}

ScenePath *Scene::findPath(char *directory) {
	ScenePath *node = static_cast<ScenePath *>(_paths.head);

	if (!node)
		return nullptr;

	while (scumm_stricmp(node->_path, directory) != 0) {
		node = static_cast<ScenePath *>(node->_nextLink);

		if (!node)
			return nullptr;
	}

	return node;
}

int Scene::getCurrentPath(char *buffer, int pathIndex) {
	if ((_flags & 1) == 0) {
		_api->_debugLog.showMessage("Warning:!GetCurrentPath chiamata prima ke %s sia stata preparata", _name);

		if (!preparePaths())
			_api->_debugLog.fatalError("Error Preparing PathList!");
	}

	int position = pathIndex;

	if (pathIndex < 0) {
		if (!_currentPath) {
			warning("Scene::getCurrentPath(): no current path");

			return position;
		}

		position = _currentPath->_index;
	}

	if (buffer) {
		const char *text = nullptr;

		if (position < 0) {
			text = ".\\";
		} else if (position >= _paths.count || !_paths.indexTable) {
			warning("Scene::getCurrentPath(): path index %d out of range", position);

			return position;
		} else {
			text = static_cast<ScenePath *>(_paths.indexTable[position])->_path;
		}

		Common::strlcpy(buffer, text, 256);
	}

	return position;
}

int Scene::preparePaths() {
	if (!_paths.count)
		return 1;

	return _paths.buildIndex();
}

int Scene::loadBinary(const char *fileName, int magic) {
	char existing[256];

	_api->advanceProgress();

	Common::strlcpy(existing, _api->_paths.getFileName(fileName), sizeof(existing));

	char *directory = _api->_paths.getResourceDirectory(fileName);

	addPath(directory);

	const void **mapping = FileMapping::open(existing, &_api->_paths);

	if (mapping) {
		const uint8 *data = static_cast<const uint8 *>(mapping[1]);

		_api->_paths.mirrorFile(existing);

		bool matched = true;

		if (magic) {
			if (static_cast<int>(READ_LE_UINT32(data)) == magic)
				data += 4;
			else
				matched = false;
		}

		if (matched) {
			if (!loadChunks(const_cast<uint8 *>(data), fileName))
				return _api->_debugLog.error("e3d: Error reading %s file!", fileName);

			FileMapping::close(const_cast<void **>(mapping));

			return 1;
		}
	}

	if (_api->_verboseLogging)
		_api->_debugLog.error("e3d: Cant open %s file!", fileName);

	return 0;
}

char *Scene::prefixName(char *objectName) {
	if (!_namePrefix[0])
		return objectName;

	if (!scumm_strnicmp(objectName, _namePrefix, strlen(_namePrefix)))
		return objectName;

	Common::strlcpy(_api->_sceneNameBuffers.prefixed, Common::String::format("%s%s", _namePrefix, objectName).c_str(), sizeof(_api->_sceneNameBuffers.prefixed));

	return _api->_sceneNameBuffers.prefixed;
}

const char *Scene::afterUnderscore(const char *text) {
	int position = 0;
	char character = text[0];

	if (!character)
		return text;

	while (character != '_') {
		character = text[++position];

		if (!character)
			return text;
	}

	return &text[position + 1];
}

const char *Scene::getNamePrefix(E3dApi *owner, const char *text) {
	char *buffer = owner->_sceneNameBuffers.prefix;
	char character = text[0];
	int position = 0;

	if (!character)
		return nullptr;

	while (true) {
		if (position >= static_cast<int>(sizeof(owner->_sceneNameBuffers.prefix) - 1)) {
			warning("Scene::getNamePrefix(): name too long");

			return nullptr;
		}

		buffer[position] = character;

		if (text[position] == '_')
			break;

		character = text[position + 1];
		++position;

		if (!character)
			return nullptr;
	}

	buffer[position + 1] = 0;

	return buffer;
}

char *Scene::makeCloneName(E3dApi *owner, const char *text, const char *clonePrefix) {
	const char *rest = afterUnderscore(text);

	Common::strlcpy(owner->_sceneNameBuffers.clone, Common::String::format("%s%s", clonePrefix, rest).c_str(), sizeof(owner->_sceneNameBuffers.clone));

	return owner->_sceneNameBuffers.clone;
}

int Scene::parseFormatted(Scene *scene, const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);

	return scene->parseScript(text.c_str(), 1, nullptr);
}

int Scene::parseScript(const char *text, int fromText, ScriptWordCallback callback) {
	Tokenizer tokenizer;
	Body *holder = nullptr;
	char source[256];
	char word[1024];
	char destination[256];
	char fileName[256];
	char pixmapName[256];
	float stepCount = 0.0f;
	int token = 0;

	_api->advanceProgress();

	tokenizer._macros = &_api->_tokenizerMacros;
	tokenizer._paths = &_api->_paths;

	if (fromText) {
		tokenizer.openText(text, -1);
	} else {
		Common::strlcpy(fileName, _api->_paths.getFileName(text), sizeof(fileName));

		char *directory = _api->_paths.getResourceDirectory(text);

		addPath(directory);

		if (!tokenizer.openResource(fileName)) {
			if (_api->_verboseLogging)
				_api->_debugLog.error("e3d: Cant open %s script!", fileName);

			tokenizer.close();

			return 0;
		}
	}

	while (true) {
		if (tokenizer.getToken(0, word) < 0) {
			tokenizer.close();
			tokenizer.close();

			return 1;
		}

		if (scumm_stricmp(word, "SpecialClipFront") == 0) {
			tokenizer.readFloat(&_api->_displayFramework._renderGlobals.specialClipFront, 0);

			continue;
		}

		if (scumm_stricmp(word, "ClipFront") == 0) {
			tokenizer.readFloat(&_api->_displayFramework._renderGlobals.clipFront, 0);

			continue;
		}

		if (scumm_stricmp(word, "End.") == 0) {
			tokenizer.close();
			tokenizer.close();

			return 1;
		}

		if (scumm_stricmp(word, "Begin") == 0)
			continue;

		if (scumm_stricmp(word, "reset_master_color") == 0) {
			_masterColorFrom._b = 1.0f;
			_masterColorFrom._g = 1.0f;
			_masterColorFrom._r = 1.0f;
			_masterColorFrom._a = 1.0f;
			_fadeFactor = 0.0f;
			_fadeStep = 0.0f;

			continue;
		}

		if (scumm_stricmp(word, "master_color") == 0) {
			if (tokenizer.readFloat(&_masterColor._r, 0) && tokenizer.readFloat(&_masterColor._g, 0) && tokenizer.readFloat(&_masterColor._b, 0) && tokenizer.readFloat(&_masterColor._a, 0)) {
				Vector4 colorVector;
				Vector4 scaledVector;

				colorVector._x = _masterColor._r;
				colorVector._y = _masterColor._g;
				colorVector._z = _masterColor._b;
				colorVector._w = _masterColor._a;
				colorVector.scale(&scaledVector._x, 0.0039215689f);
				_masterColor._r = scaledVector._x;
				_masterColor._g = scaledVector._y;
				_masterColor._b = scaledVector._z;
				_masterColor._a = scaledVector._w;
			}

			continue;
		}

		if (scumm_stricmp(word, "master_color_from") == 0) {
			if (tokenizer.readFloat(&_masterColorFrom._r, 0) && tokenizer.readFloat(&_masterColorFrom._g, 0) && tokenizer.readFloat(&_masterColorFrom._b, 0) && tokenizer.readFloat(&_masterColorFrom._a, 0)) {
				Vector4 colorVector;
				Vector4 scaledVector;

				colorVector._x = _masterColorFrom._r;
				colorVector._y = _masterColorFrom._g;
				colorVector._z = _masterColorFrom._b;
				colorVector._w = _masterColorFrom._a;
				colorVector.scale(&scaledVector._x, 0.0039215689f);
				_masterColorFrom._r = scaledVector._x;
				_masterColorFrom._g = scaledVector._y;
				_masterColorFrom._b = scaledVector._z;
				_masterColorFrom._a = scaledVector._w;
			}

			continue;
		}

		if (scumm_stricmp(word, "master_color_to") == 0) {
			if (tokenizer.readFloat(&_masterColorTo._r, 0) && tokenizer.readFloat(&_masterColorTo._g, 0) && tokenizer.readFloat(&_masterColorTo._b, 0) && tokenizer.readFloat(&_masterColorTo._a, 0)) {
				Vector4 colorVector;
				Vector4 scaledVector;

				colorVector._x = _masterColorTo._r;
				colorVector._y = _masterColorTo._g;
				colorVector._z = _masterColorTo._b;
				colorVector._w = _masterColorTo._a;
				colorVector.scale(&scaledVector._x, 0.0039215689f);
				_masterColorTo._r = scaledVector._x;
				_masterColorTo._g = scaledVector._y;
				_masterColorTo._b = scaledVector._z;
				_masterColorTo._a = scaledVector._w;
			}

			continue;
		}

		if (scumm_stricmp(word, "master_color_factor") == 0) {
			tokenizer.readFloatScaled(&_fadeFactor, 100.0f, 0);

			continue;
		}

		if (scumm_stricmp(word, "master_color_blendsteps") == 0) {
			tokenizer.readFloat(&stepCount, 0);

			if (stepCount != 0.0f)
				_fadeStep = (1.0f - _fadeFactor) / stepCount;

			continue;
		}

		if (scumm_stricmp(word, "master_color_fade_out") == 0) {
			tokenizer.readFloat(&stepCount, 0);
			_masterColorFrom._r = _masterColor._r;
			_masterColorFrom._g = _masterColor._g;
			_masterColorFrom._b = _masterColor._b;
			_masterColorFrom._a = _masterColor._a;
			_fadeFactor = 0.0f;
			_masterColorTo._b = 0.0f;
			_masterColorTo._g = 0.0f;
			_masterColorTo._r = 0.0f;
			_masterColorTo._a = 1.0f;

			if (stepCount != 0.0f)
				_fadeStep = 1.0f / stepCount;

			continue;
		}

		if (scumm_stricmp(word, "master_color_fade_tocolor") == 0) {
			if (tokenizer.readFloat(&_masterColorTo._r, 0) && tokenizer.readFloat(&_masterColorTo._g, 0) && tokenizer.readFloat(&_masterColorTo._b, 0) && tokenizer.readFloat(&_masterColorTo._a, 0)) {
				Vector4 colorVector;
				Vector4 scaledVector;

				colorVector._x = _masterColorTo._r;
				colorVector._y = _masterColorTo._g;
				colorVector._z = _masterColorTo._b;
				colorVector._w = _masterColorTo._a;
				colorVector.scale(&scaledVector._x, 0.0039215689f);
				_masterColorTo._r = scaledVector._x;
				_masterColorTo._g = scaledVector._y;
				_masterColorTo._b = scaledVector._z;
				_masterColorTo._a = scaledVector._w;
			}

			_masterColorFrom._r = _masterColor._r;
			_masterColorFrom._g = _masterColor._g;
			_masterColorFrom._b = _masterColor._b;
			_masterColorFrom._a = _masterColor._a;
			_fadeFactor = 0.0f;
			tokenizer.readFloat(&stepCount, 0);

			if (stepCount != 0.0f)
				_fadeStep = 1.0f / stepCount;

			continue;
		}

		if (scumm_stricmp(word, "master_color_fade_in") == 0) {
			tokenizer.readFloat(&stepCount, 0);
			_masterColorTo._b = 1.0f;
			_masterColorTo._g = 1.0f;
			_masterColorTo._r = 1.0f;
			_masterColorTo._a = 1.0f;
			_masterColorFrom._r = _masterColor._r;
			_masterColorFrom._g = _masterColor._g;
			_masterColorFrom._b = _masterColor._b;
			_masterColorFrom._a = _masterColor._a;
			_fadeFactor = 0.0f;

			if (stepCount != 0.0f)
				_fadeStep = 1.0f / stepCount;

			continue;
		}

		if (scumm_stricmp(word, "Override") == 0) {
			_flags |= 0x10;

			continue;
		}

		if (scumm_stricmp(word, "NoOverride") == 0) {
			_flags &= ~0x10u;

			continue;
		}

		if (scumm_stricmp(word, "Prefix") == 0) {
			tokenizer.getToken(0, source);
			Common::strlcpy(_namePrefix, source, sizeof(_namePrefix));

			continue;
		}

		if (scumm_stricmp(word, "UnPrefix") == 0) {
			_namePrefix[0] = 0;

			continue;
		}

		if (scumm_stricmp(word, "SubPrefix") == 0) {
			tokenizer.getToken(0, source);
			Common::strlcpy(_nameSubPrefix, source, sizeof(_nameSubPrefix));

			continue;
		}

		if (scumm_stricmp(word, "UnSubPrefix") == 0) {
			_nameSubPrefix[0] = 0;

			continue;
		}

		if (scumm_stricmp(word, "BestQuality") == 0) {
			_flags |= 0x80;

			continue;
		}

		if (scumm_stricmp(word, "DontShade") == 0) {
			_flags |= 0x400;

			continue;
		}

		if (scumm_stricmp(word, "NoShade") == 0) {
			_flags |= 0x400;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_are_relative") == 0) {
			_defaultBodyFlags |= 8;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_are_absolute") == 0) {
			_defaultBodyFlags &= ~8u;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_are_unlocked") == 0) {
			_defaultBodyFlags |= 0x10;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_are_locked") == 0) {
			_defaultBodyFlags &= ~0x10u;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_UserTag") == 0) {
			tokenizer.readInt(&_defaultBodyValue, 0);

			continue;
		}

		if (scumm_stricmp(word, "Pixmap") == 0 || scumm_stricmp(word, "Texmap") == 0 || scumm_stricmp(word, "Screenmap") == 0) {
			int pixmapType = 0;

			if (scumm_stricmp(word, "Texmap") == 0)
				pixmapType = 2;
			else if (scumm_stricmp(word, "Screenmap") == 0)
				pixmapType = 1;

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Pixmap *pixmap = findPixmap(prefixName(source));

			if (!pixmap) {
				pixmap = createPixmap(prefixName(source), pixmapType);
				addPixmap(pixmap);
			}

			if (!pixmap->readProperties(this, &tokenizer)) {
				_api->_debugLog.error("Error pixmap script");
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "TextureMap") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Common::strlcpy(pixmapName, source, sizeof(pixmapName));

			char *dot = findChar('.', source);
			Pixmap *pixmap = nullptr;

			if (!dot) {
				warning("Scene::parseScript(): TextureMap without a texture name");
			} else {
				*dot = 0;

				Material *material = findMaterial(prefixName(source));

				if (scumm_stricmp(dot + 1, "Texture") == 0) {
					if (!material) {
						warning("Scene::parseScript(): TextureMap material %s not found", source);
					} else if (material->_texture) {
						Texture *texture = material->_texture;

						pixmap = findPixmap(prefixName(pixmapName));

						if (!pixmap) {
							pixmap = texture->createPixmap(this, prefixName(pixmapName), 0);
							addPixmap(pixmap);
						}
					}
				}
			}

			if (pixmap) {
				if (!pixmap->readProperties(this, &tokenizer)) {
					_api->_debugLog.error("Error pixmap script");
					tokenizer.close();

					return 0;
				}

				continue;
			}
		}

		if (scumm_stricmp(word, "Material") == 0) {
			bool existing = true;

			_api->advanceProgress();

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Material *material = findMaterial(prefixName(source));

			if (!material) {
				material = createMaterial(prefixName(source));
				addMaterial(material);
				existing = false;
			}

			if (!material->readProperties(this, &tokenizer)) {
				_api->_debugLog.error("Error material script");
				tokenizer.close();

				return 0;
			}

			if (existing && (_flags & 1) != 0)
				material->refresh();

			continue;
		}

		if (scumm_stricmp(word, "Mesh") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Mesh *mesh = findMesh(prefixName(source));

			if (!mesh) {
				mesh = createMesh(prefixName(source));
				_meshes.append(mesh);
			}

			if (!mesh->readProperties(this, &tokenizer)) {
				tokenizer.close();

				return 0;
			}

			if ((_flags & 2) != 0)
				mesh->_flags |= 0x800;

			if ((_flags & 4) != 0)
				mesh->_flags |= 0x1000;

			continue;
		}

		if (scumm_stricmp(word, "Sprite") == 0) {
			_api->advanceProgress();

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			if (findChar('*', source) || findChar(' ', source) || findChar('?', source)) {
				NodeList matches;
				NodeList candidates;

				candidates.fillFromSet(&_meshes, kTagMesh);
				matches.fillByPattern(&candidates, prefixName(source), kTagMesh);

				int savedPosition = tokenizer._tellFn(&tokenizer);

				for (NodeListEntry *entry = matches._head; entry; entry = entry->next) {
					Mesh *item = static_cast<Mesh *>(entry->item);

					if (!item)
						break;

					tokenizer._seekFn(&tokenizer, savedPosition);

					if (!item->_attachment) {
						MeshSprite *sprite = new MeshSprite();

						sprite->_mesh = nullptr;
						sprite->_width = 100.0f;
						sprite->_height = 100.0f;
						sprite->_sizeAspectValues[0] = 0.0f;
						sprite->_sizeAspectValues[1] = 1.0f;
						sprite->_sizeAspectValues[2] = 1.0f;
						sprite->_sizeAspectValues[3] = 1.0f;
						sprite->_useUvRect = 0;
						item->_attachment = sprite;
					}

					MeshSprite *attachment = static_cast<MeshSprite *>(item->_attachment);

					item->_flags |= 0x40000;
					attachment->create(item);

					if (!item->readProperties(this, &tokenizer)) {
						tokenizer.close();

						return 0;
					}
				}
			} else {
				Mesh *mesh = findMesh(prefixName(source));

				if (!mesh) {
					mesh = createMesh(prefixName(source));
					_meshes.append(mesh);
				}

				MeshSprite *sprite = new MeshSprite();

				sprite->_mesh = nullptr;
				sprite->_width = 100.0f;
				sprite->_height = 100.0f;
				sprite->_sizeAspectValues[0] = 0.0f;
				sprite->_sizeAspectValues[1] = 1.0f;
				sprite->_sizeAspectValues[2] = 1.0f;
				sprite->_sizeAspectValues[3] = 1.0f;
				sprite->_useUvRect = 0;

				uint32 meshFlags = mesh->_flags | 0x40000;

				mesh->_attachment = sprite;
				mesh->_flags = meshFlags;
				sprite->create(mesh);

				if (!mesh->readProperties(this, &tokenizer)) {
					tokenizer.close();

					return 0;
				}
			}

			continue;
		}

		if (scumm_stricmp(word, "PrepareMesh") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Mesh *mesh = findMesh(prefixName(source));

			if (mesh && !mesh->prepare(this)) {
				_api->_debugLog.error("Error Preparing Mesh %s", mesh->_name);
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "Particles") == 0) {
			_api->advanceProgress();

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			ParticleSystem *particles = findParticles(prefixName(source));

			if (!particles) {
				particles = createParticles(prefixName(source));
				_particleSystems.append(particles);
			}

			if (!particles->parse(this, &tokenizer)) {
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "Camera") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Camera *camera = findCamera(prefixName(source));

			if (!camera) {
				camera = createCamera(prefixName(source));
				_cameras.append(camera);
			}

			if (!camera->parse(this, &tokenizer)) {
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "Light") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Light *light = findLight(prefixName(source));

			if (!light) {
				light = createLight(prefixName(source));
				_lights.append(light);
			}

			if (!light->parse(this, &tokenizer)) {
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "Body") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Body *body = findBody(prefixName(source));

			if (!body) {
				body = createBody(prefixName(source));
				_bodies.append(body);
			}

			if (!body->readProperties(this, &tokenizer)) {
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "SensorSet") == 0) {
			_api->advanceProgress();

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			SensorSet *set = findSensorSet(prefixName(source));

			if (!set)
				set = createSensorSet(prefixName(source));

			if (!set->parse(this, &tokenizer, holder)) {
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "SensorSetHolder") == 0) {
			tokenizer.getToken(0, source);

			Body *body = findBody(prefixName(source));

			if (!body) {
				_api->_debugLog.error("SensorSet: Body %s does not exist!", prefixName(source));
				tokenizer.close();

				return 0;
			}

			holder = body;

			continue;
		}

		if (scumm_stricmp(word, "background_color:") == 0) {
			int red = 0;
			int green = 0;
			int blue = 0;

			tokenizer.readInt(&red, 0);
			tokenizer.readInt(&green, 0);
			tokenizer.readInt(&blue, 0);

			RenderInterfaceBase *renderInterface = getRenderInterface(0);

			renderInterface->setState(7, 0, red, green, blue);

			continue;
		}

		if (scumm_stricmp(word, "NoPrefilter") == 0) {
			_flags &= ~0x40u;

			continue;
		}

		if (scumm_stricmp(word, "Prefilter") == 0) {
			_flags |= 0x40;

			continue;
		}

		if (scumm_stricmp(word, "StandardQuality") == 0) {
			_flags &= ~0x80u;

			continue;
		}

		if (scumm_stricmp(word, "Shade") == 0) {
			_flags &= ~0x400u;

			continue;
		}

		if (scumm_stricmp(word, "Wireframe") == 0) {
			_flags |= 0x200000;

			continue;
		}

		if (scumm_stricmp(word, "NoWireframe") == 0) {
			_flags &= ~0x200000u;

			continue;
		}

		if (scumm_stricmp(word, "Antialiasing") == 0) {
			_flags |= 0x1000;

			continue;
		}

		if (scumm_stricmp(word, "NoAntialiasing") == 0) {
			_flags &= ~0x1000u;

			continue;
		}

		if (scumm_stricmp(word, "FullNormalsConfig") == 0) {
			_materialFlagsOr |= 5;

			continue;
		}

		if (scumm_stricmp(word, "force_none_ON") == 0) {
			_materialFlagsMask = 0;

			continue;
		}

		if (scumm_stricmp(word, "force_none_OFF") == 0) {
			_materialFlagsMask = 0xFFFFFFFF;

			continue;
		}

		if (scumm_stricmp(word, "LightsAreDisabled") == 0) {
			_defaultLightFlags |= 2;

			continue;
		}

		if (scumm_stricmp(word, "LightsAreEnabled") == 0) {
			_defaultLightFlags &= ~2u;

			continue;
		}

		if (scumm_stricmp(word, "StaticMeshes") == 0) {
			_defaultMeshFlags |= 0x4000;

			continue;
		}

		if (scumm_stricmp(word, "DinamicMeshes") == 0) {
			_defaultMeshFlags &= ~0x4000u;

			continue;
		}

		if (scumm_stricmp(word, "PickableMeshes") == 0) {
			uint32 sceneFlags = _flags | 0x8000;

			_defaultMeshFlags |= 0x2000;
			_flags = sceneFlags;

			continue;
		}

		if (scumm_stricmp(word, "NoPickableMeshes") == 0) {
			_defaultMeshFlags &= ~0x2000u;

			continue;
		}

		if (scumm_stricmp(word, "SetPath") == 0) {
			tokenizer.getToken(0, source);

			char *directory = _api->_paths.getResourceDirectory(source);

			addPath(directory);

			continue;
		}

		if (scumm_stricmp(word, "ShowSensors") == 0) {
			_flags |= 0x100000;

			continue;
		}

		if (scumm_stricmp(word, "HideSensors") == 0) {
			_flags &= ~0x100000u;

			continue;
		}

		if (scumm_stricmp(word, "ShowMessages") == 0) {
			_flags |= 0x400000;

			continue;
		}

		if (scumm_stricmp(word, "HideMessages") == 0) {
			_flags &= ~0x400000u;

			continue;
		}

		if (scumm_stricmp(word, "VerboseMode") == 0) {
			_api->_verboseLogging = 1;

			continue;
		}

		if (scumm_stricmp(word, "QuietMode") == 0) {
			_api->_verboseLogging = 0;

			continue;
		}

		if (scumm_stricmp(word, "CloneBody") == 0) {
			tokenizer.getToken(0, source);

			Body *original = findBody(source);

			tokenizer.getToken(0, source);
			tokenizer.getToken(0, destination);

			if (original && !findBody(source)) {
				Body *clone = cloneBody(original, source, destination, nullptr);

				if (!clone) {
					warning("Scene::parseScript(): CloneBody failed");
				} else {
					Common::strlcpy(clone->_name, source, sizeof(clone->_name));
					_bodies.append(clone);
					rebuildBodyList();
				}
			}

			continue;
		}

		if (scumm_stricmp(word, "blend_mesh") == 0) {
			tokenizer.getToken(0, source);

			Mesh *first = findMesh(source);

			tokenizer.getToken(0, source);

			Mesh *second = findMesh(source);

			tokenizer.getToken(0, source);

			Mesh *third = findMesh(source);
			float weight = 0.0f;

			tokenizer.readFloat(&weight, 0);

			if (first && second && third)
				first->setBlend(second, third, weight);

			continue;
		}

		if (scumm_stricmp(word, "set_usereffect_state") == 0) {
			int state = 0;

			tokenizer.getToken(0, source);
			tokenizer.readInt(&state, 0);

			Material *material = findMaterial(source);

			if (material) {
				Texture *texture = material->_texture;

				if (texture)
					texture->_userEffectState = state;
			}

			continue;
		}

		if (scumm_stricmp(word, "message") == 0) {
			tokenizer.getToken(0, word);
			_api->_debugLog.showMessage("%s", word);

			continue;
		}

		if (scumm_stricmp(word, "font") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				_api->_debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Font *font = Font::find(_api, source);

			if (!font) {
				font = new Font(_api, source);
				Font::add(_api, font);
			}

			if (!font->readProperties(this, &tokenizer)) {
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "back_pixmap") == 0) {
			tokenizer.getToken(0, pixmapName);

			Pixmap *pixmap = findPixmap(prefixName(pixmapName));

			if (pixmap) {
				const char *prefixed = prefixName(pixmapName);

				if (!_backPixmaps.find(prefixed, kListString)) {
					void *created = _backPixmaps.newNode(pixmap->_name, pixmap);

					_backPixmaps.append(created, 0);
				}
			}

			continue;
		}

		if (scumm_stricmp(word, "front_pixmap") == 0) {
			tokenizer.getToken(0, pixmapName);

			Pixmap *pixmap = findPixmap(prefixName(pixmapName));

			if (pixmap) {
				const char *prefixed = prefixName(pixmapName);

				if (!_frontPixmaps.find(prefixed, kListString)) {
					void *created = _frontPixmaps.newNode(pixmap->_name, pixmap);

					_frontPixmaps.append(created, 0);
				}
			}

			continue;
		}

		if (scumm_stricmp(word, "Pick_by_RayT") == 0) {
			_flags |= 0x1C000;

			continue;
		}

		if (scumm_stricmp(word, "No_Pick_by_RayT") == 0) {
			_flags = 0xFFFFFFFF;

			continue;
		}

		if (scumm_stricmp(word, "Pick_by_BBox") == 0) {
			_flags |= 0x10000;

			continue;
		}

		if (scumm_stricmp(word, "No_Pick_by_BBox") == 0) {
			_flags |= 0xFFFEFFFF;

			continue;
		}

		if (scumm_stricmp(word, "MaxTextureWidth") == 0) {
			tokenizer.readInt(&_api->_displayFramework._renderGlobals.textureWidthLimit, 0);

			continue;
		}

		if (scumm_stricmp(word, "MaxTextureHeight") == 0) {
			tokenizer.readInt(&_api->_displayFramework._renderGlobals.textureHeightLimit, 0);

			continue;
		}

		if (scumm_stricmp(word, "PrepareScene") == 0) {
			prepare();

			continue;
		}

		if (scumm_stricmp(word, "SetBackupPath") == 0) {
			tokenizer.getToken(0, source);
			_api->_paths.setMirrorDirectory(source);

			continue;
		}

		if (scumm_stricmp(word, "ResetParticles") == 0) {
			_physicsEnv->setupParticles(this);

			continue;
		}

		if (callback)
			callback(this, &tokenizer, word);

		if (_physicsEnv)
			_physicsEnv->readKeyword(this, &tokenizer, word);
	}
}

char *Scene::loadChunks(void *data, const char *fileName) {
	if (!data)
		return nullptr;

	const uint8 *cursor = static_cast<const uint8 *>(data);
	uint32 magic = READ_LE_UINT32(cursor);

	if (magic != 0x0E3D0002) {
		if (magic != 0x0E3D0001)
			return nullptr;

		const char *shownName = fileName;

		if (!fileName)
			shownName = "Unknow file";

		_api->_debugLog.error("WARNING! Old version! %s", shownName);
	}

	_flags &= ~1u;

	uint32 chunk = READ_LE_UINT32(cursor + 4);
	const uint8 *payload = cursor + 8;

	if (chunk == 0xFFFFED00) {
		if (_api->_verboseLogging)
			_api->_debugLog.error("end binay reading.........");

		return const_cast<char *>(reinterpret_cast<const char *>(payload));
	}

	while (true) {
		_api->advanceProgress();

		const uint8 *next = nullptr;

		if (chunk > 0xF003AABB) {
			const char *bodyName = nullptr;
			uint8 *bodyData = nullptr;
			bool create = false;

			if (chunk == 0xF004AABB) {
				bodyName = reinterpret_cast<const char *>(payload);
				bodyData = const_cast<uint8 *>(payload + 32);
				create = true;
			} else if (chunk == 0xF007AABB) {
				Body *body = findBody(reinterpret_cast<const char *>(payload));

				if (!body)
					return nullptr;

				next = reinterpret_cast<const uint8 *>(body->readAnimation(0, const_cast<char *>(reinterpret_cast<const char *>(payload + 32))));
			} else if (chunk == 0xF044AABB) {
				bodyName = reinterpret_cast<const char *>(payload + 8);
				bodyData = const_cast<uint8 *>(payload + 40);
				create = true;
			} else {
				_api->_debugLog.error("CHUNK NOT FOUND!!!!");

				return nullptr;
			}

			if (create) {
				for (ObjectNode *node = _bodies.head; node; node = node->_nextLink) {
					if (scumm_stricmp(bodyName, node->_name) == 0) {
						_api->_debugLog.error("Body %s already exist!", bodyName);

						return nullptr;
					}
				}

				Body *body = createBody(bodyName);

				next = reinterpret_cast<const uint8 *>(body->readParts(this, reinterpret_cast<int *>(bodyData)));
				_bodies.append(body);
			}
		} else if (chunk == 0xF003AABB) {
			const char *meshName = reinterpret_cast<const char *>(payload);

			if (_api->_verboseLogging)
				_api->_debugLog.error("load mesh %s", meshName);

			Mesh *mesh = createMesh(meshName);

			next = reinterpret_cast<const uint8 *>(mesh->loadPayload(this, const_cast<uint8 *>(payload + 32)));

			if ((_flags & 2) != 0)
				mesh->_flags |= 0x800;

			if ((_flags & 4) != 0)
				mesh->_flags |= 0x1000;

			_meshes.append(mesh);
		} else if (chunk == 0xF000AABB) {
			const char *materialName = reinterpret_cast<const char *>(payload);

			if (_api->_verboseLogging)
				_api->_debugLog.error("load material %s", materialName);

			Material *material = createMaterial(materialName);

			next = reinterpret_cast<const uint8 *>(material->readBinary(this, reinterpret_cast<uint32 *>(const_cast<uint8 *>(payload + 32))));
			addMaterial(material);
		} else if (chunk == 0xF001AABB) {
			const char *cameraName = reinterpret_cast<const char *>(payload);

			if (_api->_verboseLogging)
				_api->_debugLog.error("load camera %s", cameraName);

			Camera *camera = createCamera(cameraName);

			next = static_cast<const uint8 *>(camera->loadPayload(this, const_cast<uint8 *>(payload + 32)));
			_cameras.append(camera);
		} else if (chunk == 0xF002AABB) {
			const char *lightName = reinterpret_cast<const char *>(payload);

			if (_api->_verboseLogging)
				_api->_debugLog.error("load light %s", lightName);

			Light *light = createLight(lightName);

			next = static_cast<const uint8 *>(light->loadPayload(this, const_cast<uint8 *>(payload + 32)));
			_lights.append(light);
		} else {
			_api->_debugLog.error("CHUNK NOT FOUND!!!!");

			return nullptr;
		}

		if (!next) {
			warning("Scene::loadChunks(): chunk %08X could not be loaded", chunk);

			return nullptr;
		}

		chunk = READ_LE_UINT32(next);
		payload = next + 4;

		if (chunk == 0xFFFFED00) {
			if (_api->_verboseLogging)
				_api->_debugLog.error("end binay reading.........");

			return const_cast<char *>(reinterpret_cast<const char *>(payload));
		}
	}
}

int Scene::prepareRenderInterfaceByIndex(int index) {
	RenderInterfaceBase *renderInterface = nullptr;

	if (index >= 0)
		renderInterface = getRenderInterface(index);
	else
		renderInterface = _selectedRenderInterface;

	if (renderInterface)
		return prepareRenderInterface(renderInterface);

	return 0;
}

int Scene::prepareRenderInterface(RenderInterfaceBase *renderInterface) {
	_meshesAll.reset();

	for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->_flags & 0x20000) == 0 && (mesh->_flags & 0x200000) != 0)
			_meshesAll.addUnique(mesh);
	}

	for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->_flags & 0x220000) == 0)
			_meshesAll.addUnique(mesh);
	}

	if (renderInterface->_animatedTextures) {
		for (ObjectNode *node = renderInterface->_materials.head; node; node = node->_nextLink) {
			Material *material = static_cast<Material *>(node);

			material->update(this, 0);
		}

		ObjectNode **indexTable = renderInterface->_materials.indexTable;

		for (NodeListEntry *entry = _meshesAll._head; entry; entry = entry->next) {
			Mesh *mesh = static_cast<Mesh *>(entry->item);

			if (!mesh)
				break;

			for (int32 i = 0; i < mesh->_groupCount; ++i) {
				int materialIndex = static_cast<MeshGroup *>(mesh->_groups)[i].materialIndex;

				if (!indexTable || materialIndex < 0 || materialIndex >= renderInterface->_materials.count) {
					warning("Scene::prepareRenderInterface(): material index %d out of range", materialIndex);

					continue;
				}

				Material *material = static_cast<Material *>(indexTable[materialIndex]);

				if (material)
					material->update(this, 1);
			}
		}
	}

	setMeshDrawList(&_meshesAll);
	_physicsEnv->rebuildLists(this);

	return 1;
}

int Scene::animate(float time, int tick) {
	if (!_activeBodyList) {
		warning("Scene::animate(): scene is not prepared");

		return 0;
	}

	for (NodeListEntry *entry = _activeBodyList->_head; entry; entry = entry->next) {
		Body *item = static_cast<Body *>(entry->item);

		if (!item)
			break;

		if ((item->_flags & 0x40) != 0)
			item->step(time, tick);
	}

	for (NodeListEntry *entry = _activeBodyList->_head; entry; entry = entry->next) {
		Body *item = static_cast<Body *>(entry->item);

		if (!item)
			break;

		if ((item->_flags & 0x40) == 0)
			item->step(time, tick);
	}

	ListIterator iterator;

	iterator._list = &_links;
	iterator._valid = false;

	void **entry = nullptr;

	while (true) {
		if (!iterator._valid)
			iterator.init(0, nullptr, true, 1);

		entry = (iterator.*iterator._nextFunc)();
		iterator._valid = entry != nullptr;

		if (!entry)
			break;

		static_cast<PropertyLink *>(reinterpret_cast<ListNode *>(entry)->_value)->step();
	}

	return 0;
}

int Scene::step(float time, StepCallback tickBeforeCallback, int tickBeforeArgument, StepCallback tickAfterCallback, int tickAfterArgument, StepCallback sliceBeforeCallback, int sliceBeforeArgument, StepCallback sliceAfterCallback, int sliceAfterArgument) {
	float fade = time * _fadeStep + _fadeFactor;

	_fadeFactor = fade;

	if (fade > 1.0f)
		_fadeFactor = 1.0f;

	float fadeValue = _fadeFactor;
	float fadeInverse = 1.0f - fadeValue;

	_masterColor._a = fadeInverse * _masterColorFrom._a + fadeValue * _masterColorTo._a;
	_masterColor._r = fadeValue * _masterColorTo._r + fadeInverse * _masterColorFrom._r;
	_masterColor._g = fadeInverse * _masterColorFrom._g + fadeValue * _masterColorTo._g;
	_masterColor._b = fadeInverse * _masterColorFrom._b + fadeValue * _masterColorTo._b;

	if ((_flags & 1) == 0) {
		int prepared = prepare();

		if (!prepared)
			return prepared;
	}

	float remaining = time;
	float slice = time;
	RenderInterfaceBase *renderInterface = _selectedRenderInterface;
	bool tick = false;

	if (time < 1.0f) {
		float fraction = time - static_cast<float>(static_cast<int>(time));
		float accumulated;

		slice = fraction;
		accumulated = slice + _tickAccumulator;
		_tickAccumulator = accumulated;

		if (accumulated < 1.0f) {
			tick = false;
		} else {
			accumulated -= 1.0f;
			_tickAccumulator = accumulated;
			tick = true;
		}

		remaining = slice;
	} else {
		tick = true;
		slice = 1.0f;
	}

	if (remaining > 0.0) {
		do {
			if (sliceBeforeCallback)
				sliceBeforeCallback(sliceBeforeArgument);

			if (tick && tickBeforeCallback)
				tickBeforeCallback(tickBeforeArgument);

			animate(slice, tick ? 1 : 0);
			renderInterface->updateAnimation(_flags & 0x2000, slice);
			_flags &= ~0x2000u;

			if (sliceAfterCallback)
				sliceAfterCallback(sliceAfterArgument);

			if (tick && tickAfterCallback)
				tickAfterCallback(tickAfterArgument);

			if (_physicsEnv)
				_physicsEnv->stepParticles(this, slice);

			if (slice < 1.0)
				break;

			remaining = remaining - slice;

			if (remaining < 1.0f) {
				float accumulated = remaining + _tickAccumulator;

				slice = remaining;
				_tickAccumulator = accumulated;

				if (accumulated < 1.0f) {
					tick = false;
				} else {
					accumulated -= 1.0f;
					_tickAccumulator = accumulated;
					tick = true;
				}
			}
		} while (remaining > 0.0);
	}

	_fpsEstimate = static_cast<float>(_api->_timing.getFramesPerSecond());

	return 1;
}

int Scene::prepareView(Camera *camera, int pass) {
	_stats.resetPassCounters();

	if ((_flags & 1) == 0) {
		int prepared = prepare();

		if (!prepared)
			return prepared;
	}

	Camera *view = camera;

	if (!view) {
		view = getCamera(0);

		if (!view)
			return 1;
	}

	_currentPass = pass;
	view->updateView();

	if (!_selectedRenderInterface)
		setRenderInterface(0xFFFFFFFE, _mainRenderInterface);

	int result = _selectedRenderInterface->transformMeshes(this, view);

	if (result) {
		if (_currentPass != 1) {
			result = _selectedRenderInterface->lightMeshes(this, view);

			if (!result)
				return result;

			if ((_flags & 0x4000) != 0) {
				uint32 staticPass = _flags & 0x8000;

				for (NodeListEntry *entry = _activeMeshList->_head; entry; entry = entry->next) {
					Mesh *item = static_cast<Mesh *>(entry->item);

					if (!item)
						break;

					uint32 itemFlags = item->_flags;

					item->_currentPass = 0;
					item->_currentProjectedVertices = item->_projectedVertices[0];

					if ((itemFlags & 0x2000) != 0 && !((itemFlags & 0x10060001) | (item->_flags2 & 0x80000000) | ((item->_passFlags[0] >> 10) & 1)) && ((itemFlags & 0x4000) == 0 || staticPass)) {
						item->_currentPass = 2;
						item->_currentProjectedVertices = item->_projectedVertices[2];
						item->updateTransform(this, nullptr);
						item->transformVertices(this, nullptr);
						item->computeFaceNormals();
					}

					item->_currentPass = 0;
					item->_currentProjectedVertices = item->_projectedVertices[0];
				}

				_flags &= ~0x8000u;
			}
		}

		return 1;
	}

	return result;
}

int Scene::renderPass(RenderInterfaceBase *renderInterface, int pass) {
	RenderInterfaceBase *target = renderInterface;

	if (!renderInterface)
		target = _mainRenderInterface;

	setRenderInterface(0xFFFFFFFE, target);
	_api->_currentRenderInterfaceMaterials = &_selectedRenderInterface->_materials;

	bool prepared = (_flags & 1) != 0;

	_currentPass = pass;

	int result = 1;

	if (!prepared)
		result = prepare();

	if (prepared || result) {
		uint32 timeStamp = _api->_timing.readTimeStamp();
		int rendered = _selectedRenderInterface->renderingPipeline(this);

		_api->_debugLog._sceneRenderTimer += _api->_timing.readTimeStamp() - timeStamp;

		if (_stats._postDrawCallback)
			_stats._postDrawCallback();
		else
			warning("Scene::renderPass(): no post draw callback");

		return rendered;
	}

	return result;
}

int Scene::drawBackPixmaps() {
	ListIterator iterator;

	iterator._list = &_backPixmaps;
	iterator._valid = false;

	void **entry = nullptr;

	while (true) {
		if (!iterator._valid)
			iterator.init(0, nullptr, true, 1);

		entry = (iterator.*iterator._nextFunc)();
		iterator._valid = entry != nullptr;

		if (!entry)
			break;

		static_cast<Pixmap *>(reinterpret_cast<ListNode *>(entry)->_value)->run(this);
	}

	return 0;
}

int Scene::drawFrontPixmaps() {
	ListIterator iterator;

	iterator._list = &_frontPixmaps;
	iterator._valid = false;

	void **entry = nullptr;

	while (true) {
		if (!iterator._valid)
			iterator.init(0, nullptr, true, 1);

		entry = (iterator.*iterator._nextFunc)();
		iterator._valid = entry != nullptr;

		if (!entry)
			break;

		static_cast<Pixmap *>(reinterpret_cast<ListNode *>(entry)->_value)->run(this);
	}

	return 0;
}

int Scene::setViewport(float width, float height, float x0, float y0, float x1, float y1) {
	_api->_viewport.centerX = static_cast<float>(ceil(width * 0.5f - 1.0f));
	_api->_viewport.centerY = static_cast<float>(ceil(height * 0.5f - 0.5f));
	_api->_viewport.x0 = static_cast<float>(ceil(x0));
	_api->_viewport.x1 = static_cast<float>(floor(x1));
	_api->_viewport.y0 = static_cast<float>(ceil(y0));
	_api->_viewport.y1 = static_cast<float>(floor(y1));
	_api->_windowWidth = static_cast<float>(ceil(width));
	_api->_windowHeight = static_cast<float>(ceil(height));

	int result = 0;

	for (ObjectNode *node = _cameras.head; node; node = node->_nextLink) {
		Camera *camera = static_cast<Camera *>(node);
		float projectionHeight = _api->_viewport.y1 - _api->_viewport.y0;
		float projectionWidth = _api->_viewport.x1 - _api->_viewport.x0;

		result = camera->setProjection(projectionWidth, projectionHeight, 0.0f, 0.0f);
	}

	return result;
}

void Scene::pushViewport(E3dApi *owner, float width, float height, float x0, float y0, float x1, float y1) {
	float centerX = owner->_viewport.centerX;
	float centerY = owner->_viewport.centerY;

	owner->_savedWindowWidth = owner->_windowWidth;
	owner->_savedWindowHeight = owner->_windowHeight;
	owner->_savedViewport.x0 = owner->_viewport.x0;
	owner->_savedViewport.y0 = owner->_viewport.y0;
	owner->_viewport.centerX = width * 0.5f;
	owner->_savedViewport.x1 = owner->_viewport.x1;
	owner->_savedViewport.y1 = owner->_viewport.y1;
	owner->_savedViewport.centerX = centerX;
	owner->_viewport.centerY = height * 0.5f;
	owner->_savedViewport.centerY = centerY;
	owner->_windowWidth = width;
	owner->_windowHeight = height;
	owner->_viewport.x0 = x0;
	owner->_viewport.y0 = y0;
	owner->_viewport.x1 = x1;
	owner->_viewport.y1 = y1;
}

void Scene::popViewport(E3dApi *owner) {
	owner->_windowWidth = owner->_savedWindowWidth;
	owner->_windowHeight = owner->_savedWindowHeight;
	owner->_viewport.x0 = owner->_savedViewport.x0;
	owner->_viewport.y0 = owner->_savedViewport.y0;
	owner->_viewport.x1 = owner->_savedViewport.x1;
	owner->_viewport.y1 = owner->_savedViewport.y1;
	owner->_viewport.centerX = owner->_savedViewport.centerX;
	owner->_viewport.centerY = owner->_savedViewport.centerY;
}

BodyPart *Scene::bindObject(Body *owner, char *objectName, char *partName) {
	Mesh *mesh = findMesh(objectName);

	if (mesh) {
		BodyPart *result = mesh->createPart(0, owner);

		mesh->_boundPart = result;

		return result;
	}

	Camera *camera = findCamera(objectName);

	if (camera)
		return camera->createPart(partName, 0);

	Light *light = findLight(objectName);

	if (light)
		return light->createPart(partName, 0);

	_api->_debugLog.error("J_Body(%s): Cannot find %s as valid object", objectName, partName);

	return nullptr;
}

int Scene::prepareObjects(RenderInterfaceBase *renderInterface) {
	for (ObjectNode *node = _bodies.head; node; node = node->_nextLink) {
		Body *body = static_cast<Body *>(node);

		if (!body->buildTables())
			return _api->_debugLog.error("e3d: Error Preparing Scene, building animation tables");
	}

	for (ObjectNode *node = renderInterface->_materials.head; node; node = node->_nextLink) {
		Material *material = static_cast<Material *>(node);

		_api->advanceProgress();

		if ((material->_flagsB & 0x20) != 0) {
			for (SubMaterial *sub = material->_subMaterialHead; sub; sub = sub->next) {
				int found = -1;
				int position = 0;

				for (ObjectNode *candidate = renderInterface->_materials.head; candidate; candidate = candidate->_nextLink) {
					if (scumm_stricmp(sub->name, candidate->_name) == 0) {
						found = position;

						break;
					}

					++position;
				}

				if (found < 0)
					_api->_debugLog.fatalError("Cant Find sub Material %s", sub->name);

				sub->index = found;
			}
		}
	}

	uint32 meshFlagsOr = 0;

	_flags &= ~8u;

	for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		_api->advanceProgress();

		meshFlagsOr |= mesh->_flags;

		if (!mesh->prepare(this))
			return _api->_debugLog.error("Error Preparing Mesh %s", mesh->_name);

		_stats.addPreparedMesh(mesh);
	}

	if ((meshFlagsOr & 0x800) != 0)
		_flags |= 2;

	for (ObjectNode *node = _lights.head; node; node = node->_nextLink) {
		Light *light = static_cast<Light *>(node);

		_api->advanceProgress();

		if (light->_litmapMaterial) {
			int found = -1;
			int position = 0;

			for (ObjectNode *candidate = renderInterface->_materials.head; candidate; candidate = candidate->_nextLink) {
				if (scumm_stricmp(light->_litmapMaterial->_name, candidate->_name) == 0) {
					found = position;

					break;
				}

				++position;
			}

			light->_litmapMaterialIndex = found;
		}
	}

	if (_shadowMaterial) {
		int found = -1;
		int position = 0;

		for (ObjectNode *candidate = renderInterface->_materials.head; candidate; candidate = candidate->_nextLink) {
			if (scumm_stricmp(_shadowMaterial->_name, candidate->_name) == 0) {
				found = position;

				break;
			}

			++position;
		}

		_shadowMaterialIndex = found;
	}

	int32 groupTotal = 0;

	_totalFaceCount = 0;

	for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		_api->advanceProgress();

		if ((mesh->_flags & 0x20000) == 0)
			_totalFaceCount += mesh->_faceCount;

		groupTotal += mesh->_groupCount;
	}

	if ((_flags & 2) != 0 && !_triangleBuffer) {
		uint8 *buffer = static_cast<uint8 *>(malloc(2 * _totalFaceCount * sizeof(void *)));

		if (!buffer)
			return 0;

		_triangleBuffer = buffer;
		_sortedTriangleBuffer = buffer + _totalFaceCount * sizeof(void *);
	}

	if (groupTotal) {
		_deferredGroupCount = 0;
		_deferredGroupBuffer = malloc(groupTotal * 2 * sizeof(void *));

		if (!_deferredGroupBuffer)
			return 0;
	}

	return 1;
}

int Scene::setupRenderInterface(RenderInterfaceBase *renderInterface) {
	RenderInterfaceBase *primary = _mainRenderInterface;

	if (renderInterface != primary) {
		RenderInterfaceBase *sibling = nullptr;

		for (ObjectNode *node = _renderInterfaces.head; node; node = node->_nextLink) {
			RenderInterfaceBase *candidate = static_cast<RenderInterfaceBase *>(node);

			if (renderInterface != candidate && renderInterface->_kind == candidate->_kind) {
				sibling = candidate;

				break;
			}
		}

		if (sibling) {
			renderInterface->copyState(sibling);
		} else {
			for (ObjectNode *node = primary->_materials.head; node; node = node->_nextLink) {
				Material *source = static_cast<Material *>(node);

				_api->advanceProgress();

				Material *created = renderInterface->createMaterial();

				source->copyTo(static_cast<RenderMaterial *>(created));
				created->_api = _api;
				Common::strlcpy(created->_name, source->_name, sizeof(created->_name));
				renderInterface->_materials.append(created);
			}

			renderInterface->_materials.buildIndex();
		}
	}

	if (!renderInterface->endDefineMaterials(this))
		return _api->_debugLog.error("scene_prepare: Error Preparing The Materials");

	if (!renderInterface->prepare(this))
		return _api->_debugLog.error("scene_prepare: Error Preparing The Renderer");

	_api->_debugLog.error("Rendernding Interfaces Prepared!");
	renderInterface->updateAnimation(0x2000, 1.0f);

	if (renderInterface == _mainRenderInterface) {
		for (ObjectNode *node = renderInterface->_materials.head; node; node = node->_nextLink) {
			Material *material = static_cast<Material *>(node);

			_api->advanceProgress();

			Texture *texture = material->_texture;

			if (texture && texture->_pixmap)
				texture->_pixmap = texture->createPixmap(this, nullptr, 1);

			texture = material->_lightMap;

			if (texture && texture->_pixmap)
				texture->_pixmap = texture->createPixmap(this, nullptr, 1);

			texture = material->_bumpMap;

			if (texture && texture->_pixmap)
				texture->_pixmap = texture->createPixmap(this, nullptr, 1);
		}
	}

	return 1;
}

int Scene::prepare() {
	_api->_debugLog.error("Scene->Prepare() Begin");

	if ((_flags & 1) != 0)
		return 1;

	if (!_api->_systemFont && !_api->_systemFontFailed) {
		char fontName[8] = "sysfont";
		char fontPath[256] = "sysfont.tga";

		_api->_systemFont = new Font(_api, fontName);

		if (!_api->_systemFont->load(fontPath)) {
			delete _api->_systemFont;
			_api->_systemFont = nullptr;
			_api->_systemFontFailed = true;
		}
	}

	_mainRenderInterface->_materials.buildIndex();

	int result = preparePaths();

	if (!result)
		return result;

	if (!prepareObjects(_mainRenderInterface))
		return 0;

	_api->_debugLog.error("Scene->Prepare() Prepare RIs");

	for (ObjectNode *node = _renderInterfaces.head; node; node = node->_nextLink) {
		RenderInterfaceBase *renderInterface = static_cast<RenderInterfaceBase *>(node);

		if (!setupRenderInterface(renderInterface))
			return 0;
	}

	_api->_debugLog.error("Scene->Prepare() Lights list dest+clear");

	for (ObjectNode *node = _lights.head; node; node = node->_nextLink) {
		Light *light = static_cast<Light *>(node);

		_api->advanceProgress();

		if ((light->_flags & 8) != 0) {
			RenderInterfaceBase *shadow = getRenderInterface(1);

			if (!shadow || !light->_litmapMaterial) {
				warning("Scene::prepare(): shadow light without shadow render interface");
			} else {
				shadow->setState(7, 0, 255, 255, 255);
				shadow->beginFrame();
			}
		}
	}

	_api->_debugLog.error("Scene->Prepare() hit list allocation");
	_flags |= 1;

	int totalMemory = 0;
	int freeMemory = 0;

	_mainRenderInterface->queryVideoMemory(&totalMemory, &freeMemory, 0);
	_api->_debugLog.error("Scene->Prepare() RENDER_MAIN: TextureSpace %d, free %d", totalMemory, freeMemory);
	_api->_debugLog.error("Scene->Prepare() Data Set Definition");

	_meshesSorted.fillFromSet(&_meshes, kTagMesh);
	_meshesSorted.reset();
	_meshesSorted.reserve(_meshes.count);

	for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->_flags & 0x200000) != 0)
			_meshesSorted.addUnique(mesh);
	}

	for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->_flags & 0x200000) == 0)
			_meshesSorted.addUnique(mesh);
	}

	_api->_debugLog.error("Scene->Prepare() Data Set Optimize Definition");
	_meshesAll.fillFromSet(&_meshes, kTagMesh);
	_bodiesAll.fillFromSet(&_bodies, kTagBody);
	_meshesDrawCopy.copyFrom(&_meshesSorted);
	_activeMeshList = &_meshesSorted;
	_activeBodyList = &_bodiesAll;
	_physicsEnv->fillListsFromScene(this);
	_physicsEnv->rebuildLists(this);
	_api->_debugLog.error("Scene->Prepare() End");

	return 1;
}

void Scene::setMeshDrawList(NodeList *list) {
	_activeMeshList = list;
}

Scene::~Scene() {
	clear();
}

void Scene::destroy(Scene *scene) {
	scene->_api->_sceneList.unlinkNode(scene);
	delete scene;
}

Scene *Scene::create(E3dApi *owner, const char *sceneName, RenderInterfaceBase *renderInterface) {
	if (!sceneName)
		return nullptr;

	RenderInterfaceBase *target = renderInterface;
	Scene *scene = nullptr;

	if (!renderInterface)
		target = owner->_renderInterface;

	if (owner->_sceneList.count) {
		for (ObjectNode *node = owner->_sceneList.head; node; node = node->_nextLink) {
			if (scumm_stricmp(sceneName, node->_name) == 0) {
				scene = static_cast<Scene *>(node);

				break;
			}
		}
	}

	if (!scene) {
		scene = new Scene(owner, target);
		Common::strlcpy(scene->_name, sceneName, sizeof(scene->_name));
		owner->_sceneList.append(scene);
		scene->_flags |= 0x100;
	}

	owner->_currentScene = scene;

	uint32 sceneFlags = scene->_flags;

	if ((sceneFlags & 1) == 0)
		scene->_flags = (sceneFlags & 0xFFFFFFFA) | 4;

	return scene;
}

int Scene::destroyAll(E3dApi *owner) {
	int result = owner->_destroyAllRunning ? 1 : 0;

	if (!owner->_destroyAllRunning) {
		owner->_destroyAllRunning = true;

		for (ObjectNode *node = owner->_sceneList.head; node; node = node->_nextLink)
			result = static_cast<Scene *>(node)->clear();
	}

	return result;
}

int Scene::clear() {
	RenderInterfaceBase *keptRenderInterface = _mainRenderInterface;
	int result = static_cast<int>(_flags);

	if ((_flags & 0x20) == 0) {
		_flags |= 0x20;
		destroyRenderObjects();
		destroyObjectLists();

		ListIterator iterator;

		iterator._list = &_properties;
		iterator._valid = false;
		iterator.init(0, nullptr, true, 1);

		void **entry = (iterator.*iterator._nextFunc)();

		iterator._valid = entry != nullptr;

		while (entry) {
			void **value = static_cast<void **>(entry[1]);

			if (value)
				operator delete(entry[1]);

			if (entry != value && (_properties._flags & 2) == 0)
				operator delete(entry);

			entry = (iterator.*iterator._nextFunc)();
			iterator._valid = entry != nullptr;
		}

		_properties.clear(false);
		_links.clear(true);
		_meshesSorted.clear();
		_meshesAll.clear();
		_bodiesAll.clear();
		_meshesDrawCopy.clear();
		_backPixmaps.clear(true);
		_frontPixmaps.clear(true);

		ObjectNode *path = _paths.head;

		while (path) {
			ObjectNode *following = path->_nextLink;

			delete path;
			path = following;
		}

		if (_paths.indexTable) {
			free(_paths.indexTable);
			_paths.indexTable = nullptr;
		}

		_paths.head = nullptr;
		_paths.tail = nullptr;
		_paths.count = 0;
		_paths.indexCapacity = 0;

		if (_physicsEnv)
			delete _physicsEnv;

		initStruct(keptRenderInterface);
		_api->_tokenizerMacros.resetMacros();
	}

	return result;
}

void Scene::destroyRenderObjects() {
	ObjectNode *node = _renderInterfaces.head;

	while (node) {
		ObjectNode *following = node->_nextLink;

		static_cast<RenderInterfaceBase *>(node)->destroy();
		node = following;
	}

	_renderInterfaces.release();
}

void Scene::destroyObjectLists() {
	ObjectNode *node = _meshes.head;

	while (node) {
		ObjectNode *following = node->_nextLink;

		delete static_cast<Mesh *>(node);
		node = following;
	}

	_meshes.release();
	node = _cameras.head;

	while (node) {
		ObjectNode *following = node->_nextLink;
		Camera *camera = static_cast<Camera *>(node);

		camera->destroy();
		delete camera;
		node = following;
	}

	_cameras.release();
	node = _lights.head;

	while (node) {
		ObjectNode *following = node->_nextLink;

		delete static_cast<Light *>(node);
		node = following;
	}

	_lights.release();
	node = _particleSystems.head;

	while (node) {
		ObjectNode *following = node->_nextLink;

		delete static_cast<ParticleSystem *>(node);
		node = following;
	}

	_particleSystems.release();
	node = _bodies.head;

	while (node) {
		ObjectNode *following = node->_nextLink;

		delete static_cast<Body *>(node);
		node = following;
	}

	_bodies.release();
	_physicsEnv->releaseAll();

	if (_deferredGroupBuffer)
		free(_deferredGroupBuffer);
}

int Scene::rebuildMeshLists() {
	_meshesSorted.fillFromSet(&_meshes, kTagMesh);
	_meshesSorted.reset();

	for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->_flags & 0x200000) != 0)
			_meshesSorted.addUnique(mesh);
	}

	for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->_flags & 0x200000) == 0)
			_meshesSorted.addUnique(mesh);
	}

	_meshesAll.fillFromSet(&_meshes, kTagMesh);

	return _meshesDrawCopy.copyFrom(&_meshesSorted);
}

int Scene::rebuildBodyList() {
	return _bodiesAll.fillFromSet(&_bodies, kTagBody);
}

void DynArray::free() {
	if (_data)
		operator delete(_data);

	_capacity = 0;
	_size = 0;
	_data = nullptr;
}

void DynArrayB::free() {
	if (_data)
		operator delete(_data);

	_capacity = 0;
	_size = 0;
	_data = nullptr;
}

NodeList::NodeList() {
	_storage = nullptr;
	_tail = nullptr;
	_head = nullptr;
	_count = 0;
	_capacity = 0;
	_used = 0;
	_matchWildcard = nullptr;
	_matchEntry = nullptr;
	_matchPattern[0] = 0;
}

NodeList::~NodeList() {
	if (_capacity && _storage) {
		delete[] _storage;
		_storage = nullptr;
	}

	_tokenizer.close();
}

void NodeList::clear() {
	if (_capacity) {
		if (_storage) {
			delete[] _storage;
			_storage = nullptr;
		}

		_capacity = 0;
		_head = nullptr;
		_tail = nullptr;
		_count = 0;
		_used = 0;
	} else {
		NodeListEntry *entry = _head;

		while (entry) {
			NodeListEntry *following = entry->next;

			delete entry;
			entry = following;
		}

		_head = nullptr;
		_tail = nullptr;
		_count = 0;
		_used = 0;
	}
}

int NodeList::reserve(int32 entryCount) {
	if (entryCount > _capacity) {
		if (_storage) {
			delete[] _storage;
			_storage = nullptr;
		}

		int32 newCapacity = 2 * entryCount;

		_storage = new NodeListEntry[newCapacity];

		for (int32 i = 0; i < newCapacity; ++i) {
			_storage[i].item = nullptr;
			_storage[i].next = nullptr;
		}

		_capacity = newCapacity;
		_used = 0;
		_count = 0;
	}

	return 1;
}

int NodeList::linkNode(NodeListEntry *entry) {
	if (_tail)
		_tail->next = entry;

	int result = _head ? 1 : 0;

	if (!_head)
		_head = entry;

	_tail = entry;
	entry->next = nullptr;
	++_count;

	return result;
}

void NodeList::addAll(NodeList *other) {
	for (NodeListEntry *entry = other->_head; entry; entry = entry->next)
		addUnique(entry->item);
}

int NodeList::addUnique(void *item) {
	if (find(item))
		return 1;

	if (!_storage) {
		NodeListEntry *entry = new NodeListEntry();

		entry->item = item;
		linkNode(entry);

		return 1;
	}

	if (_used == _capacity)
		return 0;

	NodeListEntry *entry = &_storage[_used];

	++_used;
	entry->item = item;
	linkNode(entry);

	return 1;
}

void *NodeList::find(void *item) {
	NodeListEntry *entry = _head;

	if (!entry)
		return nullptr;

	while (entry->item != item) {
		entry = entry->next;

		if (!entry)
			return nullptr;
	}

	return entry;
}

int NodeList::reset() {
	_count = 0;
	_tail = nullptr;
	_head = nullptr;
	_used = 0;

	return 0;
}

int NodeList::sort(int mode, int (*compare)(const void *left, const void *right)) {
	if (!_count)
		return mode;

	NodeListEntry **base = new NodeListEntry *[_count];
	int32 collected = 0;
	int32 total = _count;

	for (NodeListEntry *entry = _head; entry; entry = entry->next) {
		if (collected < total)
			base[collected] = entry;

		++collected;
	}

	if (_count != collected) {
		warning("NodeList::sort(): nodes differ %d %d", _count, collected);

		for (int32 i = 0; i < collected && i < total; ++i) {
			ObjectNode *object = static_cast<ObjectNode *>(base[i]->item);

			warning("NodeList::sort(): [%d] %s", i, object ? object->_name : "");
		}

		if (collected < total)
			total = collected;
	}

	sortPointers(reinterpret_cast<void **>(base), total, mode, compare);
	reset();

	for (int32 i = 0; i < total; ++i) {
		linkNode(base[i]);
		++_used;
	}

	delete[] base;

	return 0;
}

int NodeList::compareByName(int mode, void **firstSlot, void **secondSlot) {
	NodeListEntry *first = static_cast<NodeListEntry *>(*firstSlot);
	NodeListEntry *second = static_cast<NodeListEntry *>(*secondSlot);
	const char *secondName = ListNode::getName(second->item, mode);
	const char *firstName = ListNode::getName(first->item, mode);

	if (!firstName || !secondName) {
		warning("NodeList::compareByName(): unknown sort key %d", mode);

		return 0;
	}

	return scumm_stricmp(firstName, secondName);
}

void NodeList::sortPointers(void **base, int32 count, int mode, int (*compare)(const void *left, const void *right)) {
	int32 lowStack[30];
	int32 highStack[30];
	int32 stackSize = 0;
	int32 low = 0;
	int32 high = count - 1;

	if (count < 2)
		return;

	while (true) {
		int32 size = high - low + 1;

		if (size <= 8) {
			while (high > low) {
				int32 maximum = low;

				for (int32 candidate = low + 1; candidate <= high; ++candidate) {
					int comparison = compare ? compare(&base[candidate], &base[maximum]) : compareByName(mode, &base[candidate], &base[maximum]);

					if (comparison > 0)
						maximum = candidate;
				}

				void *swap = base[maximum];

				base[maximum] = base[high];
				base[high] = swap;
				--high;
			}
		} else {
			int32 middle = low + size / 2;
			void *swap = base[middle];

			base[middle] = base[low];
			base[low] = swap;

			int32 lowGuy = low;
			int32 highGuy = high + 1;

			while (true) {
				do {
					++lowGuy;
				} while (lowGuy <= high && (compare ? compare(&base[lowGuy], &base[low]) : compareByName(mode, &base[lowGuy], &base[low])) <= 0);

				do {
					--highGuy;
				} while (highGuy > low && (compare ? compare(&base[highGuy], &base[low]) : compareByName(mode, &base[highGuy], &base[low])) >= 0);

				if (highGuy < lowGuy)
					break;

				swap = base[lowGuy];
				base[lowGuy] = base[highGuy];
				base[highGuy] = swap;
			}

			swap = base[low];
			base[low] = base[highGuy];
			base[highGuy] = swap;

			bool descend = false;

			if (4 * (highGuy - low) - 1 >= 4 * (high - lowGuy)) {
				if (low + 1 < highGuy) {
					if (stackSize >= 30) {
						warning("NodeList::sortPointers(): partition stack overflow");

						return;
					}

					lowStack[stackSize] = low;
					highStack[stackSize] = highGuy - 1;
					++stackSize;
				}

				if (lowGuy < high) {
					low = lowGuy;
					descend = true;
				}
			} else {
				if (lowGuy < high) {
					if (stackSize >= 30) {
						warning("NodeList::sortPointers(): partition stack overflow");

						return;
					}

					lowStack[stackSize] = lowGuy;
					highStack[stackSize] = high;
					++stackSize;
				}

				if (low + 1 < highGuy) {
					high = highGuy - 1;
					descend = true;
				}
			}

			if (descend)
				continue;
		}

		if (stackSize == 0)
			return;

		--stackSize;
		low = lowStack[stackSize];
		high = highStack[stackSize];
	}
}

int NodeList::fillFromSet(void *set, int mode) {
	ObjectList *objects = static_cast<ObjectList *>(set);

	reset();
	reserve(objects->count);

	if (mode == 0 || mode == kTagBody || mode == kTagMesh || mode == kTagSensorSet) {
		for (ObjectNode *node = objects->head; node; node = node->_nextLink)
			addUnique(node);
	}

	return 1;
}

int NodeList::copyFrom(NodeList *source) {
	reset();

	int result = reserve(source->_count);

	if (result) {
		for (NodeListEntry *entry = source->_head; entry; entry = entry->next)
			addUnique(entry->item);

		return 1;
	}

	return result;
}

void *NodeList::findByName(const char *objectName, int mode) {
	NodeListEntry *entry = _head;

	if (!entry)
		return nullptr;

	while (true) {
		const char *entryName = ListNode::getName(entry->item, mode);

		if (!entryName) {
			warning("NodeList::findByName(): unknown key kind %d", mode);

			return nullptr;
		}

		if (scumm_stricmp(objectName, entryName) == 0)
			break;

		entry = entry->next;

		if (!entry)
			return nullptr;
	}

	return entry;
}

int NodeList::fillByPattern(NodeList *source, const char *pattern, int mode) {
	reserve(_count);
	reset();
	source->beginMatch(pattern, mode);

	for (NodeListEntry *entry = static_cast<NodeListEntry *>(source->nextMatch(mode)); entry; entry = static_cast<NodeListEntry *>(source->nextMatch(mode)))
		addUnique(entry->item);

	return 1;
}

int NodeList::beginMatch(const char *pattern, int mode) {
	const char *text = pattern;

	if (!pattern)
		text = "*";

	_tokenizer.openText(text, -1);
	_tokenizer._flags &= ~8u;
	_matchWildcard = text;
	_matchEntry = nullptr;

	return 1;
}

void *NodeList::nextMatch(int mode) {
	while (true) {
		NodeListEntry *entry = _matchEntry;

		if (!entry) {
			if (_tokenizer.getToken(0, _matchPattern) < 0)
				return nullptr;

			void *result = findByName(_matchPattern, mode);

			if (result)
				return result;

			if (!containsChar(_matchPattern, '*'))
				continue;

			entry = _head;
			_matchEntry = entry;
		}

		if (!entry) {
			warning("NodeList::nextMatch(): empty list");

			_matchEntry = nullptr;

			continue;
		}

		const char *entryName = ListNode::getName(entry->item, mode);

		_matchEntry = entry->next;

		if (!entryName) {
			warning("NodeList::nextMatch(): unknown key kind %d", mode);

			continue;
		}

		if (!compareWildcardIgnoreCase(_matchPattern, const_cast<char *>(entryName)))
			return entry;
	}
}

char *ListNode::getName(void *item, int kind) {
	if (!item)
		return nullptr;

	if (kind == kTagMesh || kind == kTagMaterial || kind == kTagCamera || kind == kTagLight
			|| kind == kTagSensorSet || kind == kTagBody || kind == 0)
		return static_cast<ObjectNode *>(item)->_name;

	return nullptr;
}

Body *Scene::cloneBody(Body *source, char *newName, char *clonePrefix, Body *target) {
	Body *clone = source->cloneHeader(this, newName, target);

	if (!clone) {
		warning("Scene::cloneBody(): cannot clone the body header");

		return nullptr;
	}

	for (ObjectNode *node = source->_parts.head; node; node = node->_nextLink) {
		BodyPart *part = static_cast<BodyPart *>(node);

		if (part->_kindTag != kTagDummyPart)
			part->cloneInto(this, clonePrefix);
	}

	rebuildMeshLists();
	source->cloneParts(this, clonePrefix, clone);
	clone->_sensorSets.reserve(source->_sensorSets._count);
	clone->_sensorSets.reset();

	for (NodeListEntry *entry = source->_sensorSets._head; entry; entry = entry->next) {
		SensorSet *original = static_cast<SensorSet *>(entry->item);

		if (!original)
			break;

		char *setName = makeCloneName(_api, original->_name, clonePrefix);
		SensorSet *set = createSensorSet(setName);

		set->_holder = clone;
		set->_state = 0;
		set->_userPointer = nullptr;
		set->_collider = nullptr;
		set->_callback = nullptr;
		set->_flags = original->_flags;
		set->_meshes.reserve(original->_meshes._count);
		set->_meshes.reset();

		for (NodeListEntry *meshEntry = original->_meshes._head; meshEntry; meshEntry = meshEntry->next) {
			Mesh *originalMesh = static_cast<Mesh *>(meshEntry->item);

			if (!originalMesh)
				break;

			char *meshName = makeCloneName(_api, originalMesh->_name, clonePrefix);
			Mesh *found = nullptr;

			for (ObjectNode *node = _meshes.head; node; node = node->_nextLink) {
				if (scumm_stricmp(meshName, node->_name) == 0) {
					found = static_cast<Mesh *>(node);

					break;
				}
			}

			if (!found) {
				_api->_debugLog.showMessage("Errore Cloning %s : Sensor %s non trovato per %s", clone->_name, meshName, originalMesh->_name);

				return clone;
			}

			set->_meshes.addUnique(found);
		}

		clone->_sensorSets.addUnique(set);
	}

	_bodies.append(clone);
	rebuildBodyList();
	_physicsEnv->rebuildLists(this);

	return clone;
}

Property *Scene::findProperty(const char *propertyName) {
	if (!_properties._count)
		initProperties();

	return static_cast<Property *>(_properties.find(propertyName, kListStringNoCase));
}

void Scene::initProperties() {
}

} // End of namespace E3d
} // End of namespace ZeroComico
