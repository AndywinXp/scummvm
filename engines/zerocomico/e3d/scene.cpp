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

namespace {

union ListKeyBits {
	void *pointer;
	int32 integer;
	uint32 unsignedInteger;
	float real;
	ListCompareFn callback;
};

} // End of anonymous namespace

int32 ListNode::keyInt() const {
	ListKeyBits bits;

	bits.pointer = key;

	return bits.integer;
}

uint32 ListNode::keyUInt() const {
	ListKeyBits bits;

	bits.pointer = key;

	return bits.unsignedInteger;
}

float ListNode::keyFloat() const {
	ListKeyBits bits;

	bits.pointer = key;

	return bits.real;
}

const char *ListNode::keyString() const {
	return static_cast<const char *>(key);
}

ListCompareFn ListNode::keyCallback() const {
	ListKeyBits bits;

	bits.pointer = key;

	return bits.callback;
}

void ListNode::setKeyInt(int32 number) {
	ListKeyBits bits;

	bits.pointer = nullptr;
	bits.integer = number;
	key = bits.pointer;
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
		current = current->next;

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
		current = current->next;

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
		current = current->next;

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
		current = current->next;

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
		current = current->next;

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
		current = current->next;

		if (!current)
			return nullptr;
	}

	return current;
}

List::List(bool pooled, ListPoolRegistry *poolRegistry) {
	count = 0;
	indexCapacity = 0;
	searchIndex = 0;
	tail = nullptr;
	head = nullptr;
	indexTable = nullptr;
	flags = pooled ? 2 : 0;
	pools = poolRegistry;
}

List::~List() {
	clear(false);
}

void *List::newNode(void *key, void *value) {
	ListNode *result = nullptr;

	if ((flags & 2) != 0 && pools) {
		ListPoolRegistry *registry = pools;
		ListPool *pool = registry->current;
		ListPool *found = nullptr;

		if (pool && pool->stack.top) {
			uint8 slot = static_cast<uint8>(pool->stack.pop());
			int32 nodeIndex = 16 * slot;

			if (nodeIndex < pool->nodeCapacity) {
				result = pool->nodeBuffer + nodeIndex;
			} else {
				warning("List::newNode(): pool slot %d out of range", nodeIndex);
			}
		}

		if (!result) {
			ListIterator iterator;

			iterator.list = &registry->pools;
			iterator.valid = false;
			iterator.init(0, nullptr, false, 1);

			bool valid = iterator.valid;

			while (true) {
				if (!valid)
					iterator.init(0, nullptr, true, 1);

				void **entry = (iterator.*iterator.nextFunc)();

				valid = entry != nullptr;
				iterator.valid = valid;

				if (!entry)
					break;

				found = static_cast<ListPool *>(reinterpret_cast<ListNode *>(entry)->value);

				if (found->stack.top) {
					registry->current = found;
					break;
				}
			}

			if (!found) {
				ListPool *created = new ListPool();

				created->node.init();
				created->stack.init();
				created->nodeCapacity = 256;
				created->node.value = created;
				created->allocNodes(256);
				created->stack.reserve(created->nodeCapacity);
				created->stack.growStep = 0;

				for (int32 i = created->nodeCapacity - 1; i >= 0; --i)
					created->stack.push(static_cast<uint8>(i));

				registry->current = created;
				registry->pools.append(created, 0);
			}

			result = static_cast<ListNode *>(registry->current->takeNode());
		}
	} else {
		result = new ListNode();
		result->key = nullptr;
		result->value = nullptr;
		result->next = nullptr;
		result->prev = nullptr;
	}

	if (!result)
		return nullptr;

	result->key = key;
	result->value = value;

	return result;
}

void List::freeNode(void *block) {
	if ((flags & 2) != 0 && pools) {
		ListPoolRegistry *registry = pools;
		ListPool *pool = nullptr;
		int32 slot = 0;
		ListIterator iterator;

		iterator.list = &registry->pools;
		iterator.valid = false;
		iterator.init(0, nullptr, false, -1);

		bool valid = iterator.valid;

		do {
			if (!valid)
				iterator.init(0, nullptr, true, 1);

			void **entry = (iterator.*iterator.nextFunc)();

			valid = entry != nullptr;
			iterator.valid = valid;

			if (!entry)
				break;

			pool = static_cast<ListPool *>(reinterpret_cast<ListNode *>(entry)->value);
			slot = static_cast<int32>(static_cast<ListNode *>(block) - pool->nodeBuffer);
		} while (slot < 0 || slot >= pool->nodeCapacity);

		if (pool) {
			pool->stack.push(static_cast<uint8>(slot));

			if (pool->stack.top == pool->stack.limit) {
				registry->pools.unlinkNode(pool);
				operator delete(pool->nodeBuffer);
				pool->stack.free();
				pool->stack.free();
				delete pool;

				ListIterator again;

				again.list = &registry->pools;
				again.valid = false;
				again.init(0, nullptr, false, -1);

				bool againValid = again.valid;

				do {
					if (!againValid)
						again.init(0, nullptr, true, 1);

					void **entry = (again.*again.nextFunc)();

					againValid = entry != nullptr;
					again.valid = againValid;

					if (!entry)
						break;

					pool = static_cast<ListPool *>(reinterpret_cast<ListNode *>(entry)->value);
				} while (!pool->stack.top);
			}

			registry->current = pool;
		}
	} else {
		operator delete(block);
	}
}

void *List::append(void *data, int flag) {
	ListNode *node = static_cast<ListNode *>(data);

	if (flag)
		node->setKeyInt(flag);

	if (head) {
		tail->next = node;
		node->prev = tail;
		node->next = nullptr;
		tail = node;
		++count;
	} else {
		head = node;
		tail = node;
		node->next = nullptr;
		node->prev = nullptr;
		count = 1;
	}

	return data;
}

void *List::getAt(int index) {
	if (!count || index >= count || index < 0)
		return nullptr;

	if (indexTable && (flags & 1) != 0)
		return indexTable[index];

	ListNode *node = head;
	int position = 0;

	if (!node)
		return nullptr;

	while (index != position) {
		node = node->next;
		++position;

		if (!node)
			return nullptr;
	}

	return node;
}

void List::insertAfter(void *anchor, void *inserted) {
	ListNode *anchorNode = static_cast<ListNode *>(anchor);
	ListNode *insertedNode = static_cast<ListNode *>(inserted);

	if (anchorNode->next) {
		insertedNode->prev = anchorNode;
		ListNode *following = anchorNode->next;

		insertedNode->next = following;
		following->prev = insertedNode;
		anchorNode->next = insertedNode;
		++count;
	} else {
		anchorNode->next = insertedNode;
		insertedNode->prev = anchorNode;
		insertedNode->next = nullptr;
		tail = insertedNode;
		++count;
	}
}

void List::insertBefore(void *anchor, void *inserted) {
	ListNode *anchorNode = static_cast<ListNode *>(anchor);
	ListNode *insertedNode = static_cast<ListNode *>(inserted);
	ListNode *previous = anchorNode->prev;

	if (previous) {
		insertedNode->prev = previous;
		previous->next = insertedNode;
		anchorNode->prev = insertedNode;
		insertedNode->next = anchorNode;
	} else {
		head = insertedNode;
		insertedNode->prev = nullptr;
		insertedNode->next = anchorNode;
		anchorNode->prev = insertedNode;
	}
}

int List::unlinkNode(void *node) {
	ListNode *target = static_cast<ListNode *>(node);
	ListNode *following = target->next;

	if (following) {
		ListNode *previous = target->prev;

		if (previous) {
			previous->next = following;
			target->next->prev = target->prev;
		} else {
			head = following;
			target->next->prev = nullptr;
		}

		--count;

		return count;
	}

	ListNode *previous = target->prev;

	if (previous) {
		previous->next = nullptr;
		tail = target->prev;
		--count;

		return count;
	}

	tail = nullptr;
	head = nullptr;
	count = 0;

	return 0;
}

void *List::find(const void *key, int kind) {
	static const ListFindFn findFunctions[8] = {
		nullptr, findByString, findByStringNoCase, findByInt, findByUInt, findByFloat, findByCallback, nullptr
	};
	ListNode probe;

	probe.key = const_cast<void *>(key);
	probe.value = nullptr;
	probe.prev = nullptr;
	probe.next = nullptr;

	if (count == 0)
		return nullptr;

	searchIndex = -1;

	if (kind < 0 || kind > 7 || !findFunctions[kind]) {
		warning("List::find(): invalid kind %d", kind);

		return nullptr;
	}

	return findFunctions[kind](head, &probe);
}

bool List::sort(int kind) {
	static const ListSortFn sortFunctions[8] = {
		nullptr, sortByString, sortByStringNoCase, sortByInt, sortByUInt, sortByFloat, sortByCallback, nullptr
	};

	if (!indexTable && !buildPointerTable())
		return false;

	if (kind < 0 || kind > 7 || !sortFunctions[kind]) {
		warning("List::sort(): invalid kind %d", kind);

		return false;
	}

	sortFunctions[kind](indexTable, 0, count - 1);
	flags |= 1;

	return true;
}

void List::relinkFromTable() {
	if (!indexTable)
		return;

	ListNode *previous = nullptr;
	int position = 0;

	head = static_cast<ListNode *>(indexTable[0]);

	if (count - 1 > 0) {
		do {
			ListNode *current = static_cast<ListNode *>(indexTable[position]);
			ListNode *following = static_cast<ListNode *>(indexTable[position + 1]);

			current->prev = previous;
			current->next = following;
			previous = current;
			++position;
		} while (position < count - 1);
	}

	static_cast<ListNode *>(indexTable[count - 1])->next = nullptr;
	tail = static_cast<ListNode *>(indexTable[count - 1]);
}

void List::resetHeader() {
	count = 0;
	head = nullptr;
	tail = nullptr;
	flags = 0;
}

void List::clear(bool freeData) {
	if (indexTable)
		delete[] indexTable;

	ListNode *node = head;

	if ((flags & 2) != 0 || freeData) {
		while (node) {
			ListNode *current = node;

			node = node->next;
			freeNode(current);
		}
	}

	count = 0;
	flags = 0;
	indexCapacity = 0;
	tail = nullptr;
	head = nullptr;
	indexTable = nullptr;
}

void *List::appendCopy(List *source, int sortKind, const char *pattern, bool caseSensitive, int direction) {
	ListIterator iterator;

	iterator.list = source;
	iterator.valid = false;
	iterator.init(sortKind, pattern, caseSensitive, direction);

	void **entry = (iterator.*iterator.nextFunc)();

	iterator.valid = entry != nullptr;

	while (entry) {
		ListNode *sourceNode = reinterpret_cast<ListNode *>(entry);
		void *created = newNode(sourceNode->key, sourceNode->value);

		append(created, 0);

		entry = (iterator.*iterator.nextFunc)();
		iterator.valid = entry != nullptr;
	}

	return nullptr;
}

bool List::buildPointerTable() {
	if (indexTable && count > indexCapacity) {
		delete[] indexTable;
		indexTable = nullptr;
	}

	if (!indexTable)
		indexTable = new void *[count];

	ListNode *node = head;

	if (node) {
		int position = 0;

		do {
			indexTable[position] = node;
			node = node->next;
			++position;
		} while (node);
	}

	indexCapacity = count;

	return true;
}

int ListIterator::init(int sortKind, const char *patternText, bool caseSensitive, int direction) {
	if (caseSensitive)
		compareFunc = compareWildcard;
	else
		compareFunc = compareWildcardIgnoreCase;

	pattern = patternText;
	step = direction > 0 ? 1 : -1;

	if (direction <= 0) {
		step = -1;
		node = list->tail;
		index = list->count - 1;
	} else {
		step = 1;
		node = list->head;
		index = 0;
	}

	if (sortKind) {
		list->sort(sortKind);
		valid = true;

		if (step <= 0)
			nextFunc = &ListIterator::prevIndexed;
		else
			nextFunc = &ListIterator::nextIndexed;
	} else {
		valid = true;

		if (step <= 0)
			nextFunc = &ListIterator::prevLinked;
		else
			nextFunc = &ListIterator::nextLinked;
	}

	return step;
}

void ListIterator::initFrom(ListNode *start, const char *patternText, bool caseSensitive, int direction) {
	init(0, patternText, caseSensitive, direction);
	node = start;
}

void **ListIterator::nextLinked() {
	ListNode *current = node;

	if (!current)
		return nullptr;

	if (pattern) {
		do {
			if (!compareFunc(const_cast<char *>(pattern), const_cast<char *>(current->keyString())))
				break;

			current = current->next;
		} while (current);

		node = current;

		if (!current)
			return nullptr;
	}

	node = current->next;

	return &current->key;
}

void **ListIterator::nextIndexed() {
	if (index >= list->count)
		return nullptr;

	ListNode *result = static_cast<ListNode *>(list->indexTable[index]);

	index++;

	if (pattern && index < list->count) {
		do {
			if (!compareFunc(const_cast<char *>(pattern), const_cast<char *>(result->keyString())))
				break;

			int position = index;

			result = static_cast<ListNode *>(list->indexTable[position++]);
			index = position;
		} while (index < list->count);
	}

	return &result->key;
}

void **ListIterator::prevLinked() {
	ListNode *current = node;

	if (!current)
		return nullptr;

	if (pattern) {
		do {
			if (!compareFunc(const_cast<char *>(pattern), const_cast<char *>(current->keyString())))
				break;

			current = current->prev;
		} while (current);

		node = current;

		if (!current)
			return nullptr;
	}

	node = current->prev;

	return &current->key;
}

void **ListIterator::prevIndexed() {
	if (index < 0)
		return nullptr;

	ListNode *result = static_cast<ListNode *>(list->indexTable[index]);

	index--;

	if (pattern && index >= 0) {
		do {
			if (!compareFunc(const_cast<char *>(pattern), const_cast<char *>(result->keyString())))
				break;

			int position = index;

			result = static_cast<ListNode *>(list->indexTable[position--]);
			index = position;
		} while (index >= 0);
	}

	return &result->key;
}

void ListNode::init() {
	key = nullptr;
	value = nullptr;
	next = nullptr;
	prev = nullptr;
}

void *ListPool::takeNode() {
	if (!stack.top)
		return nullptr;

	int32 top = stack.top;
	uint8 slot = stack.data[top - 1];
	int32 nodeIndex = 16 * slot;

	stack.top = top - 1;

	if (nodeIndex >= nodeCapacity) {
		warning("ListPool::takeNode(): slot %d out of range", nodeIndex);

		return nullptr;
	}

	return nodeBuffer + nodeIndex;
}

char ByteStack::push(uint8 value) {
	if (top >= limit) {
		if (!growStep)
			return 0;

		int32 newLimit = growStep + limit;

		if (newLimit > capacity) {
			uint8 *grown = new uint8[newLimit];

			if (data) {
				for (int32 i = 0; i < limit; ++i)
					grown[i] = data[i];

				delete[] data;
				capacity = 0;
				limit = 0;
				data = nullptr;
			}

			data = grown;
			capacity = newLimit;
		}

		limit = newLimit;
	}

	data[top++] = value;

	return 1;
}

char ByteStack::pop() {
	if (!top)
		return 0;

	char result = static_cast<char>(data[top - 1]);

	top--;

	return result;
}

bool ListPool::allocNodes(int32 capacityCount) {
	nodeCapacity = capacityCount;

	ListNode *buffer = static_cast<ListNode *>(operator new(capacityCount * sizeof(ListNode)));

	for (int32 i = 0; i < capacityCount; ++i) {
		buffer[i].key = nullptr;
		buffer[i].value = nullptr;
		buffer[i].next = nullptr;
		buffer[i].prev = nullptr;
	}

	nodeBuffer = buffer;

	return buffer != nullptr;
}

char ByteStack::reserve(int32 newLimit) {
	if (newLimit > capacity) {
		uint8 *grown = new uint8[newLimit];

		if (data) {
			for (int32 i = 0; i < limit; ++i)
				grown[i] = data[i];

			delete[] data;
			capacity = 0;
			limit = 0;
			data = nullptr;
		}

		data = grown;
		capacity = newLimit;
	}

	limit = newLimit;

	return 1;
}

void ByteStack::init() {
	capacity = 0;
	limit = 0;
	data = nullptr;
	top = 0;
	growStep = 64;
}

void ByteStack::free() {
	if (data)
		delete[] data;

	capacity = 0;
	limit = 0;
	data = nullptr;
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
		tail->nextLink = node;
		node->prevLink = tail;
		node->nextLink = nullptr;
		tail = node;
		++count;
	} else {
		head = node;
		tail = node;
		node->nextLink = nullptr;
		node->prevLink = nullptr;
		count = 1;
	}
}

void ObjectList::unlinkNode(ObjectNode *node) {
	ObjectNode *following = node->nextLink;

	if (following) {
		ObjectNode *previous = node->prevLink;

		if (previous) {
			previous->nextLink = following;
			node->nextLink->prevLink = node->prevLink;
		} else {
			head = following;
			node->nextLink->prevLink = nullptr;
		}
	} else {
		ObjectNode *previous = node->prevLink;

		if (!previous) {
			tail = nullptr;
			head = nullptr;
			count = 0;

			return;
		}

		previous->nextLink = nullptr;
		tail = node->prevLink;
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
		node = node->nextLink;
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

	while (scumm_stricmp(objectName, node->name) != 0) {
		node = node->nextLink;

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
		node = node->nextLink;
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
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	index = pathIndex;
	api = nullptr;
	Common::strlcpy(path, pathText, sizeof(path));
}

Scene::Scene(E3dApi *owner) {
	api = owner;
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	meshes.init();
	cameras.init();
	lights.init();
	bodies.init();
	sensorSets.init();
	particleSystems.init();
	paths.init();
	objectList196.init();
	renderInterfaces.init();
	fpsEstimate = 0.0f;
	unk0348[0] = 0;
	unk0348[1] = 0;
	unk0348[2] = 0;
	unk0348[3] = 0;
	unk0348[4] = 0;
	masterColor.r = 0.0f;
	masterColor.g = 0.0f;
	masterColor.b = 0.0f;
	masterColor.a = 1.0f;
	masterColorFrom.r = 0.0f;
	masterColorFrom.g = 0.0f;
	masterColorFrom.b = 0.0f;
	masterColorFrom.a = 1.0f;
	masterColorTo.r = 0.0f;
	masterColorTo.g = 0.0f;
	masterColorTo.b = 0.0f;
	masterColorTo.a = 1.0f;
	initStruct(nullptr);
}

Scene::Scene(E3dApi *owner, RenderInterfaceBase *renderInterface) {
	api = owner;
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	meshes.init();
	cameras.init();
	lights.init();
	bodies.init();
	sensorSets.init();
	particleSystems.init();
	paths.init();
	objectList196.init();
	renderInterfaces.init();
	fpsEstimate = 0.0f;
	unk0348[0] = 0;
	unk0348[1] = 0;
	unk0348[2] = 0;
	unk0348[3] = 0;
	unk0348[4] = 0;
	masterColor.r = 0.0f;
	masterColor.g = 0.0f;
	masterColor.b = 0.0f;
	masterColor.a = 1.0f;
	masterColorFrom.r = 0.0f;
	masterColorFrom.g = 0.0f;
	masterColorFrom.b = 0.0f;
	masterColorFrom.a = 1.0f;
	masterColorTo.r = 0.0f;
	masterColorTo.g = 0.0f;
	masterColorTo.b = 0.0f;
	masterColorTo.a = 1.0f;
	initStruct(renderInterface);
}

int Scene::initStruct(RenderInterfaceBase *renderInterface) {
	unk0394[0] = 0;
	unk0394[1] = 0;
	shadowMaterialIndex = -1;
	shadowMaterial = nullptr;
	tickAccumulator = 0.0f;
	currentPass = 0;
	selectedRenderInterface = nullptr;
	deferredGroupCount = 0;
	totalFaceCount = 0;
	sortedTriangleCount = 0;
	masterColorFrom.b = 1.0f;
	masterColorFrom.g = 1.0f;
	masterColorFrom.r = 1.0f;
	masterColorFrom.a = 1.0f;
	masterColorTo.b = 1.0f;
	masterColorTo.g = 1.0f;
	masterColorTo.r = 1.0f;
	masterColorTo.a = 1.0f;
	fadeFactor = 0.0f;
	fadeStep = 0.0f;
	masterColor.b = 1.0f;
	masterColor.g = 1.0f;
	masterColor.r = 1.0f;
	masterColor.a = 1.0f;
	unk048C = 0;

	RenderInterfaceBase *target = renderInterface;

	if (!renderInterface)
		target = &api->defaultRenderInterface;

	mainRenderInterface = nullptr;
	shadowRenderInterface = nullptr;
	extraRenderInterface = nullptr;
	flags = 0x20000;
	triangleBuffer = nullptr;
	sortedTriangleBuffer = nullptr;
	deferredGroupBuffer = nullptr;
	sortedTriangleCount = 0;
	totalFaceCount = 0;
	deferredGroupCount = 0;
	api->currentScene = this;

	api->vertexTransform.selectVariant();
	setRenderInterface(0, target);
	setRenderInterface(0xFFFFFFFE, target);
	setViewport(api->windowWidth, api->windowHeight, 0.0f, 0.0f, api->windowWidth, api->windowHeight);

	defaultMaterialFlags = 0;
	defaultBodyFlags = 0;
	defaultMeshFlags = 0;
	defaultBodyValue = 0;
	defaultParticleFlags = 0;
	defaultSensorSetFlags = 0;
	defaultLightFlags = 0;
	defaultCameraFlags = 0;
	materialFlagsOr = 0;
	materialFlagsMask = 0xFFFFFFFF;
	activeMeshList = nullptr;
	activeBodyList = nullptr;
	currentPath = nullptr;
	namePrefix[0] = 0;
	nameSubPrefix[0] = 0;
	stats.reset();

	physicsEnv = new PhysicsEnv();
	physicsEnv->unitsPerMeter = 1.0f;

	return 0;
}

Mesh *Scene::getMesh(int index) {
	ObjectNode *node = meshes.getAt(index);
	Mesh *result = static_cast<Mesh *>(node);

	api->lastFoundMesh = result;

	return result;
}

Mesh *Scene::findMesh(const char *objectName) {
	ObjectNode *node = meshes.findByName(objectName);
	Mesh *result = static_cast<Mesh *>(node);

	api->lastFoundMesh = result;

	return result;
}

void Scene::removeMesh(Mesh *mesh) {
	meshes.unlinkNode(mesh);
	delete mesh;
}

Camera *Scene::getCamera(int index) {
	ObjectNode *node = cameras.getAt(index);
	Camera *result = static_cast<Camera *>(node);

	api->currentCamera = result;

	return result;
}

Camera *Scene::findCamera(const char *objectName) {
	ObjectNode *node = cameras.findByName(objectName);
	Camera *result = static_cast<Camera *>(node);

	api->currentCamera = result;

	return result;
}

void Scene::removeCamera(Camera *camera) {
	camera->destroy();
	cameras.unlinkNode(camera);
	delete camera;
}

Light *Scene::getLight(int index) {
	ObjectNode *node = lights.getAt(index);
	Light *result = static_cast<Light *>(node);

	api->lastFoundLight = result;

	return result;
}

Light *Scene::findLight(const char *objectName) {
	ObjectNode *node = lights.findByName(objectName);
	Light *result = static_cast<Light *>(node);

	api->lastFoundLight = result;

	return result;
}

void Scene::removeLight(Light *light) {
	lights.unlinkNode(light);
	delete light;
}

Body *Scene::getBody(int index) {
	ObjectNode *node = bodies.getAt(index);
	Body *result = static_cast<Body *>(node);

	api->lastFoundBody = result;

	return result;
}

Body *Scene::findBody(const char *objectName) {
	ObjectNode *node = bodies.findByName(objectName);
	Body *result = static_cast<Body *>(node);

	api->lastFoundBody = result;

	return result;
}

void Scene::removeBody(Body *body) {
	bodies.unlinkNode(body);
	delete body;
}

SensorSet *Scene::getSensorSet(int index) {
	ObjectNode *node = sensorSets.getAt(index);
	SensorSet *result = static_cast<SensorSet *>(node);

	api->lastFoundSensorSet = result;

	return result;
}

SensorSet *Scene::findSensorSet(const char *objectName) {
	ObjectNode *node = sensorSets.findByName(objectName);
	SensorSet *result = static_cast<SensorSet *>(node);

	api->lastFoundSensorSet = result;

	return result;
}

ParticleSystem *Scene::getParticles(int index) {
	ObjectNode *node = particleSystems.getAt(index);
	ParticleSystem *result = static_cast<ParticleSystem *>(node);

	api->lastFoundParticles = result;

	return result;
}

ParticleSystem *Scene::findParticles(const char *objectName) {
	ObjectNode *node = particleSystems.findByName(objectName);
	ParticleSystem *result = static_cast<ParticleSystem *>(node);

	api->lastFoundParticles = result;

	return result;
}

Mesh *Scene::pick(float x, float y, int mode, int *result) {
	activeMeshList->sort(kTagMesh, Scene::compareMeshDepth);

	for (NodeListEntry *entry = activeMeshList->head; entry; entry = entry->next) {
		Mesh *item = static_cast<Mesh *>(entry->item);

		if (!item)
			break;

		if ((item->flags & 0x2000) != 0 && (item->flags & 0x20001) == 0 && (item->passFlags[item->currentPass] & 0x400) == 0
				&& x > item->projectedMin.x && x < item->projectedMax.x
				&& y > item->projectedMin.y && y < item->projectedMax.y) {
			if (item->attachment && (item->flags & 0x10000) != 0) {
				Skin *skin = static_cast<Skin *>(item->attachment);
				Body *owner = static_cast<Body *>(skin->owner);
				ObjectNode *first = owner ? owner->parts.head : nullptr;

				if (first) {
					BodyPart *part = static_cast<BodyPart *>(first);

					item = static_cast<Mesh *>(part->object);
				} else {
					warning("Scene::pick(): body of the picked mesh has no parts");
				}
			}

			memcpy(&result[0], &item->pivot.x, sizeof(int32));
			memcpy(&result[1], &item->pivot.y, sizeof(int32));
			memcpy(&result[2], &item->pivot.z, sizeof(int32));

			return item;
		}
	}

	return nullptr;
}

int Scene::compareMeshDepth(const void *a, const void *b) {
	NodeListEntry *entryA = *static_cast<NodeListEntry *const *>(a);
	NodeListEntry *entryB = *static_cast<NodeListEntry *const *>(b);
	Mesh *meshA = static_cast<Mesh *>(entryA->item);
	Mesh *meshB = static_cast<Mesh *>(entryB->item);

	if (meshA->currentPass < 0 || meshA->currentPass > 2 || meshB->currentPass < 0 || meshB->currentPass > 2) {
		warning("Scene::compareMeshDepth(): invalid pass index");

		return 0;
	}

	const float *depthA = &meshA->maxZ.x;
	const float *depthB = &meshB->maxZ.x;
	double difference = depthA[meshA->currentPass] - depthB[meshB->currentPass];

	if (difference > 0.0)
		return 1;

	if (difference >= 0.0)
		return 0;

	return -1;
}

RenderInterfaceBase *Scene::getRenderInterface(int index) {
	if (index == -2)
		return selectedRenderInterface;

	if (index == 0)
		return mainRenderInterface;

	if (index == 1)
		return shadowRenderInterface;

	if (index == 2)
		return extraRenderInterface;

	warning("Scene::getRenderInterface(): invalid index %d", index);

	return nullptr;
}

void *Scene::setRenderInterface(uint32 slot, RenderInterfaceBase *renderInterface) {
	if (!renderInterface) {
		warning("Scene::setRenderInterface(): null render interface");

		return nullptr;
	}

	if (slot == 0xFFFFFFFE) {
		api->currentRenderInterfaceMaterials = &renderInterface->materials;
		selectedRenderInterface = renderInterface;

		return renderInterface;
	}

	bool found = false;

	for (ObjectNode *node = renderInterfaces.head; node; node = node->nextLink) {
		if (node == renderInterface)
			found = true;
	}

	if (!found) {
		renderInterfaces.append(renderInterface);
		flags &= ~1u;
	}

	if (slot == 0)
		mainRenderInterface = renderInterface;
	else if (slot == 1)
		shadowRenderInterface = renderInterface;
	else if (slot == 2)
		extraRenderInterface = renderInterface;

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
	Mesh *mesh = mainRenderInterface->createMesh();

	mesh->api = api;
	mesh->tag = kTagMesh;
	strncpy(mesh->name, objectName, sizeof(mesh->name));
	mesh->meshId = namePrefixTag(objectName);
	mesh->flags |= defaultMeshFlags;

	if (nameSubPrefix[0])
		Common::strlcpy(mesh->subPrefix, nameSubPrefix, sizeof(mesh->subPrefix));

	return mesh;
}

Camera *Scene::createCamera(const char *objectName) {
	Camera *camera = mainRenderInterface->createCamera();

	camera->api = api;
	camera->tag = kTagCamera;
	strncpy(camera->name, objectName, sizeof(camera->name));
	camera->flags |= defaultCameraFlags;

	return camera;
}

Light *Scene::createLight(const char *objectName) {
	Light *light = new Light();

	light->api = api;
	light->view.api = api;
	light->tag = kTagLight;
	strncpy(light->name, objectName, sizeof(light->name));
	light->flags |= defaultLightFlags;

	return light;
}

Body *Scene::createBody(const char *objectName) {
	Body *body = new Body();

	body->api = api;
	body->tag = kTagBody;
	strncpy(body->name, objectName, sizeof(body->name));
	body->flags |= defaultBodyFlags;
	body->defaultValue = defaultBodyValue;

	return body;
}

SensorSet *Scene::createSensorSet(const char *objectName) {
	SensorSet *set = new SensorSet();

	set->api = api;
	set->name[0] = 0;
	set->tag = 0;
	set->nextLink = nullptr;
	set->prevLink = nullptr;
	set->hitPoint.z = 0.0f;
	set->hitPoint.y = 0.0f;
	set->hitPoint.x = 0.0f;
	set->flags = 2;
	set->holder = nullptr;
	set->collider = nullptr;
	set->userPointer = nullptr;
	set->callback = nullptr;
	set->state = 0;
	set->tag = kTagSensorSet;
	strncpy(set->name, objectName, sizeof(set->name));
	set->flags |= defaultSensorSetFlags;

	return set;
}

ParticleSystem *Scene::createParticles(const char *objectName) {
	ParticleSystem *particles = new ParticleSystem();

	particles->api = api;
	particles->tag = kTagParticleSystem;
	strncpy(particles->name, objectName, sizeof(particles->name));
	particles->flags |= defaultParticleFlags;

	return particles;
}

Material *Scene::createMaterial(const char *objectName) {
	Material *material = mainRenderInterface->createMaterial();

	material->api = api;
	Common::strlcpy(material->name, objectName, sizeof(material->name));
	material->tag = kTagMaterial;
	material->flagsB |= static_cast<uint16>(defaultMaterialFlags);

	return material;
}

Material *Scene::findMaterial(const char *objectName) {
	ObjectNode *node = mainRenderInterface->materials.findByName(objectName);

	return static_cast<Material *>(node);
}

Material *Scene::getMaterial(int index) {
	ObjectNode *node = mainRenderInterface->materials.getAt(index);

	return static_cast<Material *>(node);
}

int *Scene::addMaterial(Material *material) {
	mainRenderInterface->materials.append(material);

	return &mainRenderInterface->materials.count;
}

Pixmap *Scene::createPixmap(const char *objectName, int type) {
	Pixmap *pixmap = mainRenderInterface->createPixmap(type);

	pixmap->api = api;
	Common::strlcpy(pixmap->name, objectName, sizeof(pixmap->name));
	pixmap->tag = kTagPixmap;

	return pixmap;
}

Pixmap *Scene::findPixmap(const char *objectName) {
	ObjectNode *node = mainRenderInterface->pixmaps.findByName(objectName);

	return static_cast<Pixmap *>(node);
}

Pixmap *Scene::getPixmap(int index) {
	ObjectNode *node = mainRenderInterface->pixmaps.getAt(index);

	return static_cast<Pixmap *>(node);
}

int *Scene::addPixmap(Pixmap *pixmap) {
	pixmap->flags |= 0x200;
	mainRenderInterface->pixmaps.append(pixmap);

	return &mainRenderInterface->pixmaps.count;
}

ScenePath *Scene::addPath(char *directory) {
	ScenePath *path = nullptr;

	if (!directory)
		return nullptr;

	ScenePath *last = static_cast<ScenePath *>(paths.tail);

	if (!last || scumm_stricmp(last->path, directory) != 0 || (path = findPath(directory)) == nullptr) {
		path = new ScenePath(directory, paths.count);
		path->api = api;
		Common::strlcpy(path->name, Common::String::format("path_%d", paths.count).c_str(), sizeof(path->name));
		paths.append(path);
	}

	currentPath = path;
	api->paths.changeDirectory(path->path);

	return path;
}

ScenePath *Scene::findPath(char *directory) {
	ScenePath *node = static_cast<ScenePath *>(paths.head);

	if (!node)
		return nullptr;

	while (scumm_stricmp(node->path, directory) != 0) {
		node = static_cast<ScenePath *>(node->nextLink);

		if (!node)
			return nullptr;
	}

	return node;
}

int Scene::getCurrentPath(char *buffer, int pathIndex) {
	if ((flags & 1) == 0) {
		api->debugLog.showMessage("Warning:!GetCurrentPath chiamata prima ke %s sia stata preparata", name);

		if (!preparePaths())
			api->debugLog.fatalError("Error Preparing PathList!");
	}

	int position = pathIndex;

	if (pathIndex < 0) {
		if (!currentPath) {
			warning("Scene::getCurrentPath(): no current path");

			return position;
		}

		position = currentPath->index;
	}

	if (buffer) {
		const char *text = nullptr;

		if (position < 0) {
			text = ".\\";
		} else if (position >= paths.count || !paths.indexTable) {
			warning("Scene::getCurrentPath(): path index %d out of range", position);

			return position;
		} else {
			text = static_cast<ScenePath *>(paths.indexTable[position])->path;
		}

		Common::strlcpy(buffer, text, 256);
	}

	return position;
}

int Scene::preparePaths() {
	if (!paths.count)
		return 1;

	return paths.buildIndex();
}

int Scene::loadBinary(const char *fileName, int magic) {
	char existing[256];

	if (api->progressCounter)
		++*api->progressCounter;

	Common::strlcpy(existing, api->paths.getFileName(fileName), sizeof(existing));

	char *directory = api->paths.getResourceDirectory(fileName);

	addPath(directory);

	const void **mapping = FileMapping::open(existing, &api->paths);

	if (mapping) {
		const uint8 *data = static_cast<const uint8 *>(mapping[1]);

		api->paths.mirrorFile(existing);

		bool matched = true;

		if (magic) {
			if (static_cast<int>(READ_LE_UINT32(data)) == magic)
				data += 4;
			else
				matched = false;
		}

		if (matched) {
			if (!loadChunks(const_cast<uint8 *>(data), fileName))
				return api->debugLog.error("e3d: Error reading %s file!", fileName);

			FileMapping::close(const_cast<void **>(mapping));

			return 1;
		}
	}

	if (api->verboseLogging)
		api->debugLog.error("e3d: Cant open %s file!", fileName);

	return 0;
}

char *Scene::prefixName(char *objectName) {
	if (!namePrefix[0])
		return objectName;

	if (!scumm_strnicmp(objectName, namePrefix, strlen(namePrefix)))
		return objectName;

	Common::strlcpy(api->sceneNameBuffers.prefixed, Common::String::format("%s%s", namePrefix, objectName).c_str(), sizeof(api->sceneNameBuffers.prefixed));

	return api->sceneNameBuffers.prefixed;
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
	char *buffer = owner->sceneNameBuffers.prefix;
	char character = text[0];
	int position = 0;

	if (!character)
		return nullptr;

	while (true) {
		if (position >= static_cast<int>(sizeof(owner->sceneNameBuffers.prefix) - 1)) {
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

	Common::strlcpy(owner->sceneNameBuffers.clone, Common::String::format("%s%s", clonePrefix, rest).c_str(), sizeof(owner->sceneNameBuffers.clone));

	return owner->sceneNameBuffers.clone;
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

	if (api->progressCounter)
		++*api->progressCounter;

	tokenizer.macros = &api->tokenizerMacros;
	tokenizer.paths = &api->paths;

	if (fromText) {
		tokenizer.openText(text, -1);
	} else {
		Common::strlcpy(fileName, api->paths.getFileName(text), sizeof(fileName));

		char *directory = api->paths.getResourceDirectory(text);

		addPath(directory);

		if (!tokenizer.openResource(fileName)) {
			if (api->verboseLogging)
				api->debugLog.error("e3d: Cant open %s script!", fileName);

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
			tokenizer.readFloat(&api->displayFramework.renderGlobals.specialClipFront, 0);

			continue;
		}

		if (scumm_stricmp(word, "ClipFront") == 0) {
			tokenizer.readFloat(&api->displayFramework.renderGlobals.clipFront, 0);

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
			masterColorFrom.b = 1.0f;
			masterColorFrom.g = 1.0f;
			masterColorFrom.r = 1.0f;
			masterColorFrom.a = 1.0f;
			fadeFactor = 0.0f;
			fadeStep = 0.0f;

			continue;
		}

		if (scumm_stricmp(word, "master_color") == 0) {
			if (tokenizer.readFloat(&masterColor.r, 0) && tokenizer.readFloat(&masterColor.g, 0) && tokenizer.readFloat(&masterColor.b, 0) && tokenizer.readFloat(&masterColor.a, 0)) {
				Vector4 colorVector;
				Vector4 scaledVector;

				colorVector.x = masterColor.r;
				colorVector.y = masterColor.g;
				colorVector.z = masterColor.b;
				colorVector.w = masterColor.a;
				colorVector.scale(&scaledVector.x, 0.0039215689f);
				masterColor.r = scaledVector.x;
				masterColor.g = scaledVector.y;
				masterColor.b = scaledVector.z;
				masterColor.a = scaledVector.w;
			}

			continue;
		}

		if (scumm_stricmp(word, "master_color_from") == 0) {
			if (tokenizer.readFloat(&masterColorFrom.r, 0) && tokenizer.readFloat(&masterColorFrom.g, 0) && tokenizer.readFloat(&masterColorFrom.b, 0) && tokenizer.readFloat(&masterColorFrom.a, 0)) {
				Vector4 colorVector;
				Vector4 scaledVector;

				colorVector.x = masterColorFrom.r;
				colorVector.y = masterColorFrom.g;
				colorVector.z = masterColorFrom.b;
				colorVector.w = masterColorFrom.a;
				colorVector.scale(&scaledVector.x, 0.0039215689f);
				masterColorFrom.r = scaledVector.x;
				masterColorFrom.g = scaledVector.y;
				masterColorFrom.b = scaledVector.z;
				masterColorFrom.a = scaledVector.w;
			}

			continue;
		}

		if (scumm_stricmp(word, "master_color_to") == 0) {
			if (tokenizer.readFloat(&masterColorTo.r, 0) && tokenizer.readFloat(&masterColorTo.g, 0) && tokenizer.readFloat(&masterColorTo.b, 0) && tokenizer.readFloat(&masterColorTo.a, 0)) {
				Vector4 colorVector;
				Vector4 scaledVector;

				colorVector.x = masterColorTo.r;
				colorVector.y = masterColorTo.g;
				colorVector.z = masterColorTo.b;
				colorVector.w = masterColorTo.a;
				colorVector.scale(&scaledVector.x, 0.0039215689f);
				masterColorTo.r = scaledVector.x;
				masterColorTo.g = scaledVector.y;
				masterColorTo.b = scaledVector.z;
				masterColorTo.a = scaledVector.w;
			}

			continue;
		}

		if (scumm_stricmp(word, "master_color_factor") == 0) {
			tokenizer.readFloatScaled(&fadeFactor, 100.0f, 0);

			continue;
		}

		if (scumm_stricmp(word, "master_color_blendsteps") == 0) {
			tokenizer.readFloat(&stepCount, 0);

			if (stepCount != 0.0f)
				fadeStep = (1.0f - fadeFactor) / stepCount;

			continue;
		}

		if (scumm_stricmp(word, "master_color_fade_out") == 0) {
			tokenizer.readFloat(&stepCount, 0);
			masterColorFrom.r = masterColor.r;
			masterColorFrom.g = masterColor.g;
			masterColorFrom.b = masterColor.b;
			masterColorFrom.a = masterColor.a;
			fadeFactor = 0.0f;
			masterColorTo.b = 0.0f;
			masterColorTo.g = 0.0f;
			masterColorTo.r = 0.0f;
			masterColorTo.a = 1.0f;

			if (stepCount != 0.0f)
				fadeStep = 1.0f / stepCount;

			continue;
		}

		if (scumm_stricmp(word, "master_color_fade_tocolor") == 0) {
			if (tokenizer.readFloat(&masterColorTo.r, 0) && tokenizer.readFloat(&masterColorTo.g, 0) && tokenizer.readFloat(&masterColorTo.b, 0) && tokenizer.readFloat(&masterColorTo.a, 0)) {
				Vector4 colorVector;
				Vector4 scaledVector;

				colorVector.x = masterColorTo.r;
				colorVector.y = masterColorTo.g;
				colorVector.z = masterColorTo.b;
				colorVector.w = masterColorTo.a;
				colorVector.scale(&scaledVector.x, 0.0039215689f);
				masterColorTo.r = scaledVector.x;
				masterColorTo.g = scaledVector.y;
				masterColorTo.b = scaledVector.z;
				masterColorTo.a = scaledVector.w;
			}

			masterColorFrom.r = masterColor.r;
			masterColorFrom.g = masterColor.g;
			masterColorFrom.b = masterColor.b;
			masterColorFrom.a = masterColor.a;
			fadeFactor = 0.0f;
			tokenizer.readFloat(&stepCount, 0);

			if (stepCount != 0.0f)
				fadeStep = 1.0f / stepCount;

			continue;
		}

		if (scumm_stricmp(word, "master_color_fade_in") == 0) {
			tokenizer.readFloat(&stepCount, 0);
			masterColorTo.b = 1.0f;
			masterColorTo.g = 1.0f;
			masterColorTo.r = 1.0f;
			masterColorTo.a = 1.0f;
			masterColorFrom.r = masterColor.r;
			masterColorFrom.g = masterColor.g;
			masterColorFrom.b = masterColor.b;
			masterColorFrom.a = masterColor.a;
			fadeFactor = 0.0f;

			if (stepCount != 0.0f)
				fadeStep = 1.0f / stepCount;

			continue;
		}

		if (scumm_stricmp(word, "Override") == 0) {
			flags |= 0x10;

			continue;
		}

		if (scumm_stricmp(word, "NoOverride") == 0) {
			flags &= ~0x10u;

			continue;
		}

		if (scumm_stricmp(word, "Prefix") == 0) {
			tokenizer.getToken(0, source);
			Common::strlcpy(namePrefix, source, sizeof(namePrefix));

			continue;
		}

		if (scumm_stricmp(word, "UnPrefix") == 0) {
			namePrefix[0] = 0;

			continue;
		}

		if (scumm_stricmp(word, "SubPrefix") == 0) {
			tokenizer.getToken(0, source);
			Common::strlcpy(nameSubPrefix, source, sizeof(nameSubPrefix));

			continue;
		}

		if (scumm_stricmp(word, "UnSubPrefix") == 0) {
			nameSubPrefix[0] = 0;

			continue;
		}

		if (scumm_stricmp(word, "BestQuality") == 0) {
			flags |= 0x80;

			continue;
		}

		if (scumm_stricmp(word, "DontShade") == 0) {
			flags |= 0x400;

			continue;
		}

		if (scumm_stricmp(word, "NoShade") == 0) {
			flags |= 0x400;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_are_relative") == 0) {
			defaultBodyFlags |= 8;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_are_absolute") == 0) {
			defaultBodyFlags &= ~8u;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_are_unlocked") == 0) {
			defaultBodyFlags |= 0x10;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_are_locked") == 0) {
			defaultBodyFlags &= ~0x10u;

			continue;
		}

		if (scumm_stricmp(word, "Bodies_UserTag") == 0) {
			tokenizer.readInt(&defaultBodyValue, 0);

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
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Pixmap *pixmap = findPixmap(prefixName(source));

			if (!pixmap) {
				pixmap = createPixmap(prefixName(source), pixmapType);
				addPixmap(pixmap);
			}

			if (!pixmap->readProperties(this, &tokenizer)) {
				api->debugLog.error("Error pixmap script");
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "TextureMap") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				api->debugLog.error("Errore nel parsing %d", token);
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
					} else if (material->texture) {
						Texture *texture = material->texture;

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
					api->debugLog.error("Error pixmap script");
					tokenizer.close();

					return 0;
				}

				continue;
			}
		}

		if (scumm_stricmp(word, "Material") == 0) {
			bool existing = true;

			if (api->progressCounter)
				++*api->progressCounter;

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				api->debugLog.error("Errore nel parsing %d", token);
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
				api->debugLog.error("Error material script");
				tokenizer.close();

				return 0;
			}

			if (existing && (flags & 1) != 0)
				material->refresh();

			continue;
		}

		if (scumm_stricmp(word, "Mesh") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Mesh *mesh = findMesh(prefixName(source));

			if (!mesh) {
				mesh = createMesh(prefixName(source));
				meshes.append(mesh);
			}

			if (!mesh->readProperties(this, &tokenizer)) {
				tokenizer.close();

				return 0;
			}

			if ((flags & 2) != 0)
				mesh->flags |= 0x800;

			if ((flags & 4) != 0)
				mesh->flags |= 0x1000;

			continue;
		}

		if (scumm_stricmp(word, "Sprite") == 0) {
			if (api->progressCounter)
				++*api->progressCounter;

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			if (findChar('*', source) || findChar(' ', source) || findChar('?', source)) {
				NodeList matches;
				NodeList candidates;

				candidates.fillFromSet(&meshes, kTagMesh);
				matches.fillByPattern(&candidates, prefixName(source), kTagMesh);

				int savedPosition = tokenizer.tellFn(&tokenizer);

				for (NodeListEntry *entry = matches.head; entry; entry = entry->next) {
					Mesh *item = static_cast<Mesh *>(entry->item);

					if (!item)
						break;

					tokenizer.seekFn(&tokenizer, savedPosition);

					if (!item->attachment) {
						MeshSprite *sprite = new MeshSprite();

						sprite->mesh = nullptr;
						sprite->width = 100.0f;
						sprite->height = 100.0f;
						sprite->unk000C[0] = 0.0f;
						sprite->unk000C[1] = 1.0f;
						sprite->unk000C[2] = 1.0f;
						sprite->unk000C[3] = 1.0f;
						sprite->useUvRect = 0;
						item->attachment = sprite;
					}

					MeshSprite *attachment = static_cast<MeshSprite *>(item->attachment);

					item->flags |= 0x40000;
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
					meshes.append(mesh);
				}

				MeshSprite *sprite = new MeshSprite();

				sprite->mesh = nullptr;
				sprite->width = 100.0f;
				sprite->height = 100.0f;
				sprite->unk000C[0] = 0.0f;
				sprite->unk000C[1] = 1.0f;
				sprite->unk000C[2] = 1.0f;
				sprite->unk000C[3] = 1.0f;
				sprite->useUvRect = 0;

				uint32 meshFlags = mesh->flags | 0x40000;

				mesh->attachment = sprite;
				mesh->flags = meshFlags;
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
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Mesh *mesh = findMesh(prefixName(source));

			if (mesh && !mesh->prepare(this)) {
				api->debugLog.error("Error Preparing Mesh %s", mesh->name);
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "Particles") == 0) {
			if (api->progressCounter)
				++*api->progressCounter;

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			ParticleSystem *particles = findParticles(prefixName(source));

			if (!particles) {
				particles = createParticles(prefixName(source));
				particleSystems.append(particles);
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
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Camera *camera = findCamera(prefixName(source));

			if (!camera) {
				camera = createCamera(prefixName(source));
				cameras.append(camera);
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
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Light *light = findLight(prefixName(source));

			if (!light) {
				light = createLight(prefixName(source));
				lights.append(light);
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
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Body *body = findBody(prefixName(source));

			if (!body) {
				body = createBody(prefixName(source));
				bodies.append(body);
			}

			if (!body->readProperties(this, &tokenizer)) {
				tokenizer.close();

				return 0;
			}

			continue;
		}

		if (scumm_stricmp(word, "SensorSet") == 0) {
			if (api->progressCounter)
				++*api->progressCounter;

			token = tokenizer.getToken(0, source);

			if (token < 0) {
				api->debugLog.error("Errore nel parsing %d", token);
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
				api->debugLog.error("SensorSet: Body %s does not exist!", prefixName(source));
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
			flags &= ~0x40u;

			continue;
		}

		if (scumm_stricmp(word, "Prefilter") == 0) {
			flags |= 0x40;

			continue;
		}

		if (scumm_stricmp(word, "StandardQuality") == 0) {
			flags &= ~0x80u;

			continue;
		}

		if (scumm_stricmp(word, "Shade") == 0) {
			flags &= ~0x400u;

			continue;
		}

		if (scumm_stricmp(word, "Wireframe") == 0) {
			flags |= 0x200000;

			continue;
		}

		if (scumm_stricmp(word, "NoWireframe") == 0) {
			flags &= ~0x200000u;

			continue;
		}

		if (scumm_stricmp(word, "Antialiasing") == 0) {
			flags |= 0x1000;

			continue;
		}

		if (scumm_stricmp(word, "NoAntialiasing") == 0) {
			flags &= ~0x1000u;

			continue;
		}

		if (scumm_stricmp(word, "FullNormalsConfig") == 0) {
			materialFlagsOr |= 5;

			continue;
		}

		if (scumm_stricmp(word, "force_none_ON") == 0) {
			materialFlagsMask = 0;

			continue;
		}

		if (scumm_stricmp(word, "force_none_OFF") == 0) {
			materialFlagsMask = 0xFFFFFFFF;

			continue;
		}

		if (scumm_stricmp(word, "LightsAreDisabled") == 0) {
			defaultLightFlags |= 2;

			continue;
		}

		if (scumm_stricmp(word, "LightsAreEnabled") == 0) {
			defaultLightFlags &= ~2u;

			continue;
		}

		if (scumm_stricmp(word, "StaticMeshes") == 0) {
			defaultMeshFlags |= 0x4000;

			continue;
		}

		if (scumm_stricmp(word, "DinamicMeshes") == 0) {
			defaultMeshFlags &= ~0x4000u;

			continue;
		}

		if (scumm_stricmp(word, "PickableMeshes") == 0) {
			uint32 sceneFlags = flags | 0x8000;

			defaultMeshFlags |= 0x2000;
			flags = sceneFlags;

			continue;
		}

		if (scumm_stricmp(word, "NoPickableMeshes") == 0) {
			defaultMeshFlags &= ~0x2000u;

			continue;
		}

		if (scumm_stricmp(word, "SetPath") == 0) {
			tokenizer.getToken(0, source);

			char *directory = api->paths.getResourceDirectory(source);

			addPath(directory);

			continue;
		}

		if (scumm_stricmp(word, "ShowSensors") == 0) {
			flags |= 0x100000;

			continue;
		}

		if (scumm_stricmp(word, "HideSensors") == 0) {
			flags &= ~0x100000u;

			continue;
		}

		if (scumm_stricmp(word, "ShowMessages") == 0) {
			flags |= 0x400000;

			continue;
		}

		if (scumm_stricmp(word, "HideMessages") == 0) {
			flags &= ~0x400000u;

			continue;
		}

		if (scumm_stricmp(word, "VerboseMode") == 0) {
			api->verboseLogging = 1;

			continue;
		}

		if (scumm_stricmp(word, "QuietMode") == 0) {
			api->verboseLogging = 0;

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
					strncpy(clone->name, source, sizeof(clone->name));
					bodies.append(clone);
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
				Texture *texture = material->texture;

				if (texture)
					texture->userEffectState = state;
			}

			continue;
		}

		if (scumm_stricmp(word, "message") == 0) {
			tokenizer.getToken(0, word);
			api->debugLog.showMessage("%s", word);

			continue;
		}

		if (scumm_stricmp(word, "font") == 0) {
			token = tokenizer.getToken(0, source);

			if (token < 0) {
				api->debugLog.error("Errore nel parsing %d", token);
				tokenizer.close();

				return 0;
			}

			Font *font = Font::find(api, source);

			if (!font) {
				font = new Font(api, source);
				Font::add(api, font);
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

				if (!backPixmaps.find(prefixed, kListString)) {
					void *created = backPixmaps.newNode(pixmap->name, pixmap);

					backPixmaps.append(created, 0);
				}
			}

			continue;
		}

		if (scumm_stricmp(word, "front_pixmap") == 0) {
			tokenizer.getToken(0, pixmapName);

			Pixmap *pixmap = findPixmap(prefixName(pixmapName));

			if (pixmap) {
				const char *prefixed = prefixName(pixmapName);

				if (!frontPixmaps.find(prefixed, kListString)) {
					void *created = frontPixmaps.newNode(pixmap->name, pixmap);

					frontPixmaps.append(created, 0);
				}
			}

			continue;
		}

		if (scumm_stricmp(word, "Pick_by_RayT") == 0) {
			flags |= 0x1C000;

			continue;
		}

		if (scumm_stricmp(word, "No_Pick_by_RayT") == 0) {
			flags = 0xFFFFFFFF;

			continue;
		}

		if (scumm_stricmp(word, "Pick_by_BBox") == 0) {
			flags |= 0x10000;

			continue;
		}

		if (scumm_stricmp(word, "No_Pick_by_BBox") == 0) {
			flags |= 0xFFFEFFFF;

			continue;
		}

		if (scumm_stricmp(word, "MaxTextureWidth") == 0) {
			tokenizer.readInt(&api->displayFramework.renderGlobals.textureWidthLimit, 0);

			continue;
		}

		if (scumm_stricmp(word, "MaxTextureHeight") == 0) {
			tokenizer.readInt(&api->displayFramework.renderGlobals.textureHeightLimit, 0);

			continue;
		}

		if (scumm_stricmp(word, "PrepareScene") == 0) {
			prepare();

			continue;
		}

		if (scumm_stricmp(word, "SetBackupPath") == 0) {
			tokenizer.getToken(0, source);
			api->paths.setMirrorDirectory(source);

			continue;
		}

		if (scumm_stricmp(word, "ResetParticles") == 0) {
			physicsEnv->setupParticles(this);

			continue;
		}

		if (callback)
			callback(this, &tokenizer, word);

		if (physicsEnv)
			physicsEnv->readKeyword(this, &tokenizer, word);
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

		api->debugLog.error("WARNING! Old version! %s", shownName);
	}

	flags &= ~1u;

	uint32 chunk = READ_LE_UINT32(cursor + 4);
	const uint8 *payload = cursor + 8;

	if (chunk == 0xFFFFED00) {
		if (api->verboseLogging)
			api->debugLog.error("end binay reading.........");

		return const_cast<char *>(reinterpret_cast<const char *>(payload));
	}

	while (true) {
		if (api->progressCounter)
			++*api->progressCounter;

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
				api->debugLog.error("CHUNK NOT FOUND!!!!");

				return nullptr;
			}

			if (create) {
				for (ObjectNode *node = bodies.head; node; node = node->nextLink) {
					if (scumm_stricmp(bodyName, node->name) == 0) {
						api->debugLog.error("Body %s already exist!", bodyName);

						return nullptr;
					}
				}

				Body *body = createBody(bodyName);

				next = reinterpret_cast<const uint8 *>(body->readParts(this, reinterpret_cast<int *>(bodyData)));
				bodies.append(body);
			}
		} else if (chunk == 0xF003AABB) {
			const char *meshName = reinterpret_cast<const char *>(payload);

			if (api->verboseLogging)
				api->debugLog.error("load mesh %s", meshName);

			Mesh *mesh = createMesh(meshName);

			next = reinterpret_cast<const uint8 *>(mesh->loadPayload(this, const_cast<uint8 *>(payload + 32)));

			if ((flags & 2) != 0)
				mesh->flags |= 0x800;

			if ((flags & 4) != 0)
				mesh->flags |= 0x1000;

			meshes.append(mesh);
		} else if (chunk == 0xF000AABB) {
			const char *materialName = reinterpret_cast<const char *>(payload);

			if (api->verboseLogging)
				api->debugLog.error("load material %s", materialName);

			Material *material = createMaterial(materialName);

			next = reinterpret_cast<const uint8 *>(material->readBinary(this, reinterpret_cast<uint32 *>(const_cast<uint8 *>(payload + 32))));
			addMaterial(material);
		} else if (chunk == 0xF001AABB) {
			const char *cameraName = reinterpret_cast<const char *>(payload);

			if (api->verboseLogging)
				api->debugLog.error("load camera %s", cameraName);

			Camera *camera = createCamera(cameraName);

			next = static_cast<const uint8 *>(camera->loadPayload(this, const_cast<uint8 *>(payload + 32)));
			cameras.append(camera);
		} else if (chunk == 0xF002AABB) {
			const char *lightName = reinterpret_cast<const char *>(payload);

			if (api->verboseLogging)
				api->debugLog.error("load light %s", lightName);

			Light *light = createLight(lightName);

			next = static_cast<const uint8 *>(light->loadPayload(this, const_cast<uint8 *>(payload + 32)));
			lights.append(light);
		} else {
			api->debugLog.error("CHUNK NOT FOUND!!!!");

			return nullptr;
		}

		if (!next) {
			warning("Scene::loadChunks(): chunk %08X could not be loaded", chunk);

			return nullptr;
		}

		chunk = READ_LE_UINT32(next);
		payload = next + 4;

		if (chunk == 0xFFFFED00) {
			if (api->verboseLogging)
				api->debugLog.error("end binay reading.........");

			return const_cast<char *>(reinterpret_cast<const char *>(payload));
		}
	}
}

int Scene::prepareRenderInterfaceByIndex(int index) {
	RenderInterfaceBase *renderInterface = nullptr;

	if (index >= 0)
		renderInterface = getRenderInterface(index);
	else
		renderInterface = selectedRenderInterface;

	if (renderInterface)
		return prepareRenderInterface(renderInterface);

	return 0;
}

int Scene::prepareRenderInterface(RenderInterfaceBase *renderInterface) {
	meshesAll.reset();

	for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->flags & 0x20000) == 0 && (mesh->flags & 0x200000) != 0)
			meshesAll.addUnique(mesh);
	}

	for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->flags & 0x220000) == 0)
			meshesAll.addUnique(mesh);
	}

	if (renderInterface->animatedTextures) {
		for (ObjectNode *node = renderInterface->materials.head; node; node = node->nextLink) {
			Material *material = static_cast<Material *>(node);

			material->update(this, 0);
		}

		ObjectNode **indexTable = renderInterface->materials.indexTable;

		for (NodeListEntry *entry = meshesAll.head; entry; entry = entry->next) {
			Mesh *mesh = static_cast<Mesh *>(entry->item);

			if (!mesh)
				break;

			for (int32 i = 0; i < mesh->groupCount; ++i) {
				int materialIndex = static_cast<MeshGroup *>(mesh->groups)[i].materialIndex;

				if (!indexTable || materialIndex < 0 || materialIndex >= renderInterface->materials.count) {
					warning("Scene::prepareRenderInterface(): material index %d out of range", materialIndex);

					continue;
				}

				Material *material = static_cast<Material *>(indexTable[materialIndex]);

				if (material)
					material->update(this, 1);
			}
		}
	}

	setMeshDrawList(&meshesAll);
	physicsEnv->rebuildLists(this);

	return 1;
}

int Scene::animate(float time, int tick) {
	if (!activeBodyList) {
		warning("Scene::animate(): scene is not prepared");

		return 0;
	}

	for (NodeListEntry *entry = activeBodyList->head; entry; entry = entry->next) {
		Body *item = static_cast<Body *>(entry->item);

		if (!item)
			break;

		if ((item->flags & 0x40) != 0)
			item->step(time, tick);
	}

	for (NodeListEntry *entry = activeBodyList->head; entry; entry = entry->next) {
		Body *item = static_cast<Body *>(entry->item);

		if (!item)
			break;

		if ((item->flags & 0x40) == 0)
			item->step(time, tick);
	}

	ListIterator iterator;

	iterator.list = &links;
	iterator.valid = false;

	void **entry = nullptr;

	while (true) {
		if (!iterator.valid)
			iterator.init(0, nullptr, true, 1);

		entry = (iterator.*iterator.nextFunc)();
		iterator.valid = entry != nullptr;

		if (!entry)
			break;

		static_cast<PropertyLink *>(reinterpret_cast<ListNode *>(entry)->value)->step();
	}

	return 0;
}

int Scene::step(float time, StepCallback callback0, int arg0, StepCallback callback1, int arg1, StepCallback callback2, int arg2, StepCallback callback3, int arg3) {
	double fade = static_cast<double>(time) * fadeStep + fadeFactor;

	fadeFactor = static_cast<float>(fade);

	if (fade > 1.0)
		fadeFactor = 1.0f;

	double fadeValue = fadeFactor;

	masterColor.a = static_cast<float>((1.0 - fadeValue) * masterColorFrom.a + fadeValue * masterColorTo.a);
	masterColor.r = static_cast<float>(fadeValue * masterColorTo.r + (1.0 - fadeValue) * masterColorFrom.r);
	masterColor.g = static_cast<float>((1.0 - fadeValue) * masterColorFrom.g + fadeValue * masterColorTo.g);
	masterColor.b = static_cast<float>((1.0 - fadeValue) * masterColorFrom.b + fadeValue * masterColorTo.b);

	if ((flags & 1) == 0) {
		int prepared = prepare();

		if (!prepared)
			return prepared;
	}

	float remaining = time;
	float slice = time;
	RenderInterfaceBase *renderInterface = selectedRenderInterface;
	bool tick = false;

	if (time < 1.0) {
		double fraction = time - static_cast<double>(static_cast<int>(time));
		double accumulated;

		slice = static_cast<float>(fraction);
		accumulated = slice + static_cast<double>(tickAccumulator);
		tickAccumulator = static_cast<float>(accumulated);

		if (accumulated < 1.0) {
			tick = false;
		} else {
			accumulated -= 1.0;
			tickAccumulator = static_cast<float>(accumulated);
			tick = true;
		}

		remaining = slice;
	} else {
		tick = true;
		slice = 1.0f;
	}

	if (remaining > 0.0) {
		do {
			if (callback2)
				callback2(arg2);

			if (tick && callback0)
				callback0(arg0);

			animate(slice, tick ? 1 : 0);
			renderInterface->updateAnimation(flags & 0x2000, slice);
			flags &= ~0x2000u;

			if (callback3)
				callback3(arg3);

			if (tick && callback1)
				callback1(arg1);

			if (physicsEnv)
				physicsEnv->stepParticles(this, slice);

			if (slice < 1.0)
				break;

			double left = remaining - slice;

			remaining = static_cast<float>(left);

			if (remaining < 1.0) {
				double accumulated = remaining + static_cast<double>(tickAccumulator);

				slice = remaining;
				tickAccumulator = static_cast<float>(accumulated);

				if (accumulated < 1.0) {
					tick = false;
				} else {
					accumulated -= 1.0;
					tickAccumulator = static_cast<float>(accumulated);
					tick = true;
				}
			}
		} while (remaining > 0.0);
	}

	fpsEstimate = static_cast<float>(api->timing.getFramesPerSecond());

	return 1;
}

int Scene::prepareView(Camera *camera, int pass) {
	stats.resetPassCounters();

	if ((flags & 1) == 0) {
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

	currentPass = pass;
	view->updateView();

	if (!selectedRenderInterface)
		setRenderInterface(0xFFFFFFFE, mainRenderInterface);

	int result = selectedRenderInterface->prepareCamera(this, view);

	if (result) {
		if (currentPass != 1) {
			result = selectedRenderInterface->transformMeshes(this, view);

			if (!result)
				return result;

			if ((flags & 0x4000) != 0) {
				uint32 staticPass = flags & 0x8000;

				for (NodeListEntry *entry = activeMeshList->head; entry; entry = entry->next) {
					Mesh *item = static_cast<Mesh *>(entry->item);

					if (!item)
						break;

					uint32 itemFlags = item->flags;

					item->currentPass = 0;
					item->currentProjectedVertices = item->projectedVertices[0];

					if ((itemFlags & 0x2000) != 0 && !((itemFlags & 0x10060001) | (item->flags2 & 0x80000000) | ((item->passFlags[0] >> 10) & 1)) && ((itemFlags & 0x4000) == 0 || staticPass)) {
						item->currentPass = 2;
						item->currentProjectedVertices = item->projectedVertices[2];
						item->updateTransform(this, nullptr);
						item->transformVertices(this, nullptr);
						item->computeFaceNormals();
					}

					item->currentPass = 0;
					item->currentProjectedVertices = item->projectedVertices[0];
				}

				flags &= ~0x8000u;
			}
		}

		return 1;
	}

	return result;
}

int Scene::renderPass(RenderInterfaceBase *renderInterface, int pass) {
	RenderInterfaceBase *target = renderInterface;

	if (!renderInterface)
		target = mainRenderInterface;

	setRenderInterface(0xFFFFFFFE, target);
	api->currentRenderInterfaceMaterials = &selectedRenderInterface->materials;

	bool prepared = (flags & 1) != 0;

	currentPass = pass;

	int result = 1;

	if (!prepared)
		result = prepare();

	if (prepared || result) {
		uint32 timeStamp = api->timing.readTimeStamp();
		int rendered = selectedRenderInterface->renderingPipeline(this);

		api->debugLog.sceneRenderTimer += api->timing.readTimeStamp() - timeStamp;

		if (stats.postDrawCallback)
			stats.postDrawCallback();
		else
			warning("Scene::renderPass(): no post draw callback");

		return rendered;
	}

	return result;
}

int Scene::drawBackPixmaps() {
	ListIterator iterator;

	iterator.list = &backPixmaps;
	iterator.valid = false;

	void **entry = nullptr;

	while (true) {
		if (!iterator.valid)
			iterator.init(0, nullptr, true, 1);

		entry = (iterator.*iterator.nextFunc)();
		iterator.valid = entry != nullptr;

		if (!entry)
			break;

		static_cast<Pixmap *>(reinterpret_cast<ListNode *>(entry)->value)->run(this);
	}

	return 0;
}

int Scene::drawFrontPixmaps() {
	ListIterator iterator;

	iterator.list = &frontPixmaps;
	iterator.valid = false;

	void **entry = nullptr;

	while (true) {
		if (!iterator.valid)
			iterator.init(0, nullptr, true, 1);

		entry = (iterator.*iterator.nextFunc)();
		iterator.valid = entry != nullptr;

		if (!entry)
			break;

		static_cast<Pixmap *>(reinterpret_cast<ListNode *>(entry)->value)->run(this);
	}

	return 0;
}

int Scene::setViewport(float width, float height, float x0, float y0, float x1, float y1) {
	api->viewport.centerX = static_cast<float>(ceil(width * 0.5 - 1.0));
	api->viewport.centerY = static_cast<float>(ceil(height * 0.5 - 0.5));
	api->viewport.x0 = static_cast<float>(ceil(x0));
	api->viewport.x1 = static_cast<float>(floor(x1));
	api->viewport.y0 = static_cast<float>(ceil(y0));
	api->viewport.y1 = static_cast<float>(floor(y1));
	api->windowWidth = static_cast<float>(ceil(width));
	api->windowHeight = static_cast<float>(ceil(height));

	int result = 0;

	for (ObjectNode *node = cameras.head; node; node = node->nextLink) {
		Camera *camera = static_cast<Camera *>(node);
		float projectionHeight = api->viewport.y1 - api->viewport.y0;
		float projectionWidth = api->viewport.x1 - api->viewport.x0;

		result = camera->setProjection(projectionWidth, projectionHeight, 0.0f, 0.0f);
	}

	return result;
}

void Scene::pushViewport(E3dApi *owner, float width, float height, float x0, float y0, float x1, float y1) {
	float centerX = owner->viewport.centerX;
	float centerY = owner->viewport.centerY;

	owner->savedWindowWidth = owner->windowWidth;
	owner->savedWindowHeight = owner->windowHeight;
	owner->savedViewport.x0 = owner->viewport.x0;
	owner->savedViewport.y0 = owner->viewport.y0;
	owner->viewport.centerX = width * 0.5f;
	owner->savedViewport.x1 = owner->viewport.x1;
	owner->savedViewport.y1 = owner->viewport.y1;
	owner->savedViewport.centerX = centerX;
	owner->viewport.centerY = height * 0.5f;
	owner->savedViewport.centerY = centerY;
	owner->windowWidth = width;
	owner->windowHeight = height;
	owner->viewport.x0 = x0;
	owner->viewport.y0 = y0;
	owner->viewport.x1 = x1;
	owner->viewport.y1 = y1;
}

void Scene::popViewport(E3dApi *owner) {
	owner->windowWidth = owner->savedWindowWidth;
	owner->windowHeight = owner->savedWindowHeight;
	owner->viewport.x0 = owner->savedViewport.x0;
	owner->viewport.y0 = owner->savedViewport.y0;
	owner->viewport.x1 = owner->savedViewport.x1;
	owner->viewport.y1 = owner->savedViewport.y1;
	owner->viewport.centerX = owner->savedViewport.centerX;
	owner->viewport.centerY = owner->savedViewport.centerY;
}

BodyPart *Scene::bindObject(Body *owner, char *objectName, char *partName) {
	Mesh *mesh = findMesh(objectName);

	if (mesh) {
		BodyPart *result = mesh->createPart(0, owner);

		mesh->boundPart = result;

		return result;
	}

	Camera *camera = findCamera(objectName);

	if (camera)
		return camera->createPart(partName, 0);

	Light *light = findLight(objectName);

	if (light)
		return light->createPart(partName, 0);

	api->debugLog.error("J_Body(%s): Cannot find %s as valid object", objectName, partName);

	return nullptr;
}

int Scene::prepareObjects(RenderInterfaceBase *renderInterface) {
	for (ObjectNode *node = bodies.head; node; node = node->nextLink) {
		Body *body = static_cast<Body *>(node);

		if (!body->buildTables())
			return api->debugLog.error("e3d: Error Preparing Scene, building animation tables");
	}

	for (ObjectNode *node = renderInterface->materials.head; node; node = node->nextLink) {
		Material *material = static_cast<Material *>(node);

		if (api->progressCounter)
			++*api->progressCounter;

		if ((material->flagsB & 0x20) != 0) {
			for (SubMaterial *sub = material->subMaterialHead; sub; sub = sub->next) {
				int found = -1;
				int position = 0;

				for (ObjectNode *candidate = renderInterface->materials.head; candidate; candidate = candidate->nextLink) {
					if (scumm_stricmp(sub->name, candidate->name) == 0) {
						found = position;

						break;
					}

					++position;
				}

				if (found < 0)
					api->debugLog.fatalError("Cant Find sub Material %s", sub->name);

				sub->index = found;
			}
		}
	}

	uint32 meshFlagsOr = 0;

	flags &= ~8u;

	for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if (api->progressCounter)
			++*api->progressCounter;

		meshFlagsOr |= mesh->flags;

		if (!mesh->prepare(this))
			return api->debugLog.error("Error Preparing Mesh %s", mesh->name);

		stats.addPreparedMesh(mesh);
	}

	if ((meshFlagsOr & 0x800) != 0)
		flags |= 2;

	for (ObjectNode *node = lights.head; node; node = node->nextLink) {
		Light *light = static_cast<Light *>(node);

		if (api->progressCounter)
			++*api->progressCounter;

		if (light->litmapMaterial) {
			int found = -1;
			int position = 0;

			for (ObjectNode *candidate = renderInterface->materials.head; candidate; candidate = candidate->nextLink) {
				if (scumm_stricmp(light->litmapMaterial->name, candidate->name) == 0) {
					found = position;

					break;
				}

				++position;
			}

			light->litmapMaterialIndex = found;
		}
	}

	if (shadowMaterial) {
		int found = -1;
		int position = 0;

		for (ObjectNode *candidate = renderInterface->materials.head; candidate; candidate = candidate->nextLink) {
			if (scumm_stricmp(shadowMaterial->name, candidate->name) == 0) {
				found = position;

				break;
			}

			++position;
		}

		shadowMaterialIndex = found;
	}

	int32 groupTotal = 0;

	totalFaceCount = 0;

	for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if (api->progressCounter)
			++*api->progressCounter;

		if ((mesh->flags & 0x20000) == 0)
			totalFaceCount += mesh->faceCount;

		groupTotal += mesh->groupCount;
	}

	if ((flags & 2) != 0 && !triangleBuffer) {
		uint8 *buffer = static_cast<uint8 *>(malloc(2 * totalFaceCount * sizeof(void *)));

		if (!buffer)
			return 0;

		triangleBuffer = buffer;
		sortedTriangleBuffer = buffer + totalFaceCount * sizeof(void *);
	}

	if (groupTotal) {
		deferredGroupCount = 0;
		deferredGroupBuffer = malloc(groupTotal * 2 * sizeof(void *));

		if (!deferredGroupBuffer)
			return 0;
	}

	return 1;
}

int Scene::setupRenderInterface(RenderInterfaceBase *renderInterface) {
	RenderInterfaceBase *primary = mainRenderInterface;

	if (renderInterface != primary) {
		RenderInterfaceBase *sibling = nullptr;

		for (ObjectNode *node = renderInterfaces.head; node; node = node->nextLink) {
			RenderInterfaceBase *candidate = static_cast<RenderInterfaceBase *>(node);

			if (renderInterface != candidate && renderInterface->kind == candidate->kind) {
				sibling = candidate;

				break;
			}
		}

		if (sibling) {
			renderInterface->copyState(sibling);
		} else {
			for (ObjectNode *node = primary->materials.head; node; node = node->nextLink) {
				Material *source = static_cast<Material *>(node);

				if (api->progressCounter)
					++*api->progressCounter;

				Material *created = renderInterface->createMaterial();

				source->copyTo(static_cast<RenderMaterial *>(created));
				created->api = api;
				strncpy(created->name, source->name, sizeof(created->name));
				renderInterface->materials.append(created);
			}

			renderInterface->materials.buildIndex();
		}
	}

	if (!renderInterface->endDefineMaterials(this))
		return api->debugLog.error("scene_prepare: Error Preparing The Materials");

	if (!renderInterface->prepare(this))
		return api->debugLog.error("scene_prepare: Error Preparing The Renderer");

	api->debugLog.error("Rendernding Interfaces Prepared!");
	renderInterface->updateAnimation(0x2000, 1.0f);

	if (renderInterface == mainRenderInterface) {
		for (ObjectNode *node = renderInterface->materials.head; node; node = node->nextLink) {
			Material *material = static_cast<Material *>(node);

			if (api->progressCounter)
				++*api->progressCounter;

			Texture *texture = material->texture;

			if (texture && texture->pixmap)
				texture->pixmap = texture->createPixmap(this, nullptr, 1);

			texture = material->lightMap;

			if (texture && texture->pixmap)
				texture->pixmap = texture->createPixmap(this, nullptr, 1);

			texture = material->bumpMap;

			if (texture && texture->pixmap)
				texture->pixmap = texture->createPixmap(this, nullptr, 1);
		}
	}

	return 1;
}

int Scene::prepare() {
	api->debugLog.error("Scene->Prepare() Begin");

	if ((flags & 1) != 0)
		return 1;

	if (!api->systemFont && !api->systemFontFailed) {
		char fontName[8] = "sysfont";
		char fontPath[256] = "sysfont.tga";

		api->systemFont = new Font(api, fontName);

		if (!api->systemFont->load(fontPath)) {
			delete api->systemFont;
			api->systemFont = nullptr;
			api->systemFontFailed = true;
		}
	}

	mainRenderInterface->materials.buildIndex();

	int result = preparePaths();

	if (!result)
		return result;

	if (!prepareObjects(mainRenderInterface))
		return 0;

	api->debugLog.error("Scene->Prepare() Prepare RIs");

	for (ObjectNode *node = renderInterfaces.head; node; node = node->nextLink) {
		RenderInterfaceBase *renderInterface = static_cast<RenderInterfaceBase *>(node);

		if (!setupRenderInterface(renderInterface))
			return 0;
	}

	api->debugLog.error("Scene->Prepare() Lights list dest+clear");

	for (ObjectNode *node = lights.head; node; node = node->nextLink) {
		Light *light = static_cast<Light *>(node);

		if (api->progressCounter)
			++*api->progressCounter;

		if ((light->flags & 8) != 0) {
			RenderInterfaceBase *shadow = getRenderInterface(1);

			if (!shadow || !light->litmapMaterial) {
				warning("Scene::prepare(): shadow light without shadow render interface");
			} else {
				shadow->emptySlot33(light->litmapMaterial->texture);
				shadow->setState(7, 0, 255, 255, 255);
				shadow->beginFrame();
				shadow->slot19();
			}
		}
	}

	api->debugLog.error("Scene->Prepare() hit list allocation");
	flags |= 1;

	int totalMemory = 0;
	int freeMemory = 0;

	mainRenderInterface->queryVideoMemory(&totalMemory, &freeMemory, 0);
	api->debugLog.error("Scene->Prepare() RENDER_MAIN: TextureSpace %d, free %d", totalMemory, freeMemory);
	api->debugLog.error("Scene->Prepare() Data Set Definition");

	meshesSorted.fillFromSet(&meshes, kTagMesh);
	meshesSorted.reset();
	meshesSorted.reserve(meshes.count);

	for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->flags & 0x200000) != 0)
			meshesSorted.addUnique(mesh);
	}

	for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->flags & 0x200000) == 0)
			meshesSorted.addUnique(mesh);
	}

	api->debugLog.error("Scene->Prepare() Data Set Optimize Definition");
	meshesAll.fillFromSet(&meshes, kTagMesh);
	bodiesAll.fillFromSet(&bodies, kTagBody);
	meshesDrawCopy.copyFrom(&meshesSorted);
	activeMeshList = &meshesSorted;
	activeBodyList = &bodiesAll;
	physicsEnv->fillListsFromScene(this);
	physicsEnv->rebuildLists(this);
	api->debugLog.error("Scene->Prepare() End");

	return 1;
}

void Scene::setMeshDrawList(NodeList *list) {
	activeMeshList = list;
}

Scene::~Scene() {
	clear();
}

void Scene::destroy(Scene *scene) {
	scene->api->sceneList.unlinkNode(scene);
	delete scene;
}

Scene *Scene::create(E3dApi *owner, const char *sceneName, RenderInterfaceBase *renderInterface) {
	if (!sceneName)
		return nullptr;

	RenderInterfaceBase *target = renderInterface;
	Scene *scene = nullptr;

	if (!renderInterface)
		target = owner->renderInterface;

	if (owner->sceneList.count) {
		for (ObjectNode *node = owner->sceneList.head; node; node = node->nextLink) {
			if (scumm_stricmp(sceneName, node->name) == 0) {
				scene = static_cast<Scene *>(node);

				break;
			}
		}
	}

	if (!scene) {
		scene = new Scene(owner, target);
		strncpy(scene->name, sceneName, sizeof(scene->name));
		owner->sceneList.append(scene);
		scene->flags |= 0x100;
	}

	owner->currentScene = scene;

	uint32 sceneFlags = scene->flags;

	if ((sceneFlags & 1) == 0)
		scene->flags = (sceneFlags & 0xFFFFFFFA) | 4;

	return scene;
}

int Scene::destroyAll(E3dApi *owner) {
	int result = owner->destroyAllRunning ? 1 : 0;

	if (!owner->destroyAllRunning) {
		owner->destroyAllRunning = true;

		for (ObjectNode *node = owner->sceneList.head; node; node = node->nextLink)
			result = static_cast<Scene *>(node)->clear();
	}

	return result;
}

int Scene::clear() {
	RenderInterfaceBase *keptRenderInterface = mainRenderInterface;
	int result = static_cast<int>(flags);

	if ((flags & 0x20) == 0) {
		flags |= 0x20;
		destroyRenderObjects();
		destroyObjectLists();

		ListIterator iterator;

		iterator.list = &blockList1136;
		iterator.valid = false;
		iterator.init(0, nullptr, true, 1);

		void **entry = (iterator.*iterator.nextFunc)();

		iterator.valid = entry != nullptr;

		while (entry) {
			void **value = static_cast<void **>(entry[1]);

			if (value)
				operator delete(entry[1]);

			if (entry != value && (blockList1136.flags & 2) == 0)
				operator delete(entry);

			entry = (iterator.*iterator.nextFunc)();
			iterator.valid = entry != nullptr;
		}

		blockList1136.clear(false);
		links.clear(true);
		meshesSorted.clear();
		meshesAll.clear();
		bodiesAll.clear();
		meshesDrawCopy.clear();
		backPixmaps.clear(true);
		frontPixmaps.clear(true);

		ObjectNode *path = paths.head;

		while (path) {
			ObjectNode *following = path->nextLink;

			delete path;
			path = following;
		}

		if (paths.indexTable) {
			free(paths.indexTable);
			paths.indexTable = nullptr;
		}

		paths.head = nullptr;
		paths.tail = nullptr;
		paths.count = 0;
		paths.indexCapacity = 0;

		if (physicsEnv)
			delete physicsEnv;

		initStruct(keptRenderInterface);
		api->tokenizerMacros.resetMacros();
	}

	return result;
}

void Scene::destroyRenderObjects() {
	ObjectNode *node = renderInterfaces.head;

	while (node) {
		ObjectNode *following = node->nextLink;

		static_cast<RenderInterfaceBase *>(node)->destroy();
		node = following;
	}

	renderInterfaces.release();
}

void Scene::destroyObjectLists() {
	ObjectNode *node = meshes.head;

	while (node) {
		ObjectNode *following = node->nextLink;

		delete static_cast<Mesh *>(node);
		node = following;
	}

	meshes.release();
	node = cameras.head;

	while (node) {
		ObjectNode *following = node->nextLink;
		Camera *camera = static_cast<Camera *>(node);

		camera->destroy();
		delete camera;
		node = following;
	}

	cameras.release();
	node = lights.head;

	while (node) {
		ObjectNode *following = node->nextLink;

		delete static_cast<Light *>(node);
		node = following;
	}

	lights.release();
	node = particleSystems.head;

	while (node) {
		ObjectNode *following = node->nextLink;

		delete static_cast<ParticleSystem *>(node);
		node = following;
	}

	particleSystems.release();
	node = bodies.head;

	while (node) {
		ObjectNode *following = node->nextLink;

		delete static_cast<Body *>(node);
		node = following;
	}

	bodies.release();
	physicsEnv->releaseAll();

	if (deferredGroupBuffer)
		free(deferredGroupBuffer);
}

int Scene::rebuildMeshLists() {
	meshesSorted.fillFromSet(&meshes, kTagMesh);
	meshesSorted.reset();

	for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->flags & 0x200000) != 0)
			meshesSorted.addUnique(mesh);
	}

	for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if ((mesh->flags & 0x200000) == 0)
			meshesSorted.addUnique(mesh);
	}

	meshesAll.fillFromSet(&meshes, kTagMesh);

	return meshesDrawCopy.copyFrom(&meshesSorted);
}

int Scene::rebuildBodyList() {
	return bodiesAll.fillFromSet(&bodies, kTagBody);
}

void DynArray::free() {
	if (data)
		operator delete(data);

	capacity = 0;
	size = 0;
	data = nullptr;
}

void DynArrayB::free() {
	if (data)
		operator delete(data);

	capacity = 0;
	size = 0;
	data = nullptr;
}

NodeList::NodeList() {
	storage = nullptr;
	tail = nullptr;
	head = nullptr;
	count = 0;
	capacity = 0;
	used = 0;
	matchWildcard = nullptr;
	matchEntry = nullptr;
	matchPattern[0] = 0;
}

NodeList::~NodeList() {
	if (capacity && storage) {
		delete[] storage;
		storage = nullptr;
	}

	tokenizer.close();
}

void NodeList::clear() {
	if (capacity) {
		if (storage) {
			delete[] storage;
			storage = nullptr;
		}

		capacity = 0;
		head = nullptr;
		tail = nullptr;
		count = 0;
		used = 0;
	} else {
		NodeListEntry *entry = head;

		while (entry) {
			NodeListEntry *following = entry->next;

			delete entry;
			entry = following;
		}

		head = nullptr;
		tail = nullptr;
		count = 0;
		used = 0;
	}
}

int NodeList::reserve(int32 entryCount) {
	if (entryCount > capacity) {
		if (storage) {
			delete[] storage;
			storage = nullptr;
		}

		int32 newCapacity = 2 * entryCount;

		storage = new NodeListEntry[newCapacity];

		for (int32 i = 0; i < newCapacity; ++i) {
			storage[i].item = nullptr;
			storage[i].next = nullptr;
		}

		capacity = newCapacity;
		used = 0;
		count = 0;
	}

	return 1;
}

int NodeList::linkNode(NodeListEntry *entry) {
	if (tail)
		tail->next = entry;

	int result = head ? 1 : 0;

	if (!head)
		head = entry;

	tail = entry;
	entry->next = nullptr;
	++count;

	return result;
}

void NodeList::addAll(NodeList *other) {
	for (NodeListEntry *entry = other->head; entry; entry = entry->next)
		addUnique(entry->item);
}

int NodeList::addUnique(void *item) {
	if (find(item))
		return 1;

	if (!storage) {
		NodeListEntry *entry = new NodeListEntry();

		entry->item = item;
		linkNode(entry);

		return 1;
	}

	if (used == capacity)
		return 0;

	NodeListEntry *entry = &storage[used];

	++used;
	entry->item = item;
	linkNode(entry);

	return 1;
}

void *NodeList::find(void *item) {
	NodeListEntry *entry = head;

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
	count = 0;
	tail = nullptr;
	head = nullptr;
	used = 0;

	return 0;
}

int NodeList::sort(int mode, int (*compare)(const void *, const void *)) {
	if (!count)
		return mode;

	NodeListEntry **base = new NodeListEntry *[count];
	int32 collected = 0;
	int32 total = count;

	for (NodeListEntry *entry = head; entry; entry = entry->next) {
		if (collected < total)
			base[collected] = entry;

		++collected;
	}

	if (count != collected) {
		warning("NodeList::sort(): nodes differ %d %d", count, collected);

		for (int32 i = 0; i < collected && i < total; ++i) {
			ObjectNode *object = static_cast<ObjectNode *>(base[i]->item);

			warning("NodeList::sort(): [%d] %s", i, object ? object->name : "");
		}

		if (collected < total)
			total = collected;
	}

	sortPointers(reinterpret_cast<void **>(base), total, mode, compare);
	reset();

	for (int32 i = 0; i < total; ++i) {
		linkNode(base[i]);
		++used;
	}

	delete[] base;

	return 0;
}

int NodeList::compareByName(int mode, void **a, void **b) {
	NodeListEntry *first = static_cast<NodeListEntry *>(*a);
	NodeListEntry *second = static_cast<NodeListEntry *>(*b);
	const char *secondName = ListNode::getName(second->item, mode);
	const char *firstName = ListNode::getName(first->item, mode);

	if (!firstName || !secondName) {
		warning("NodeList::compareByName(): unknown sort key %d", mode);

		return 0;
	}

	return scumm_stricmp(firstName, secondName);
}

void NodeList::sortPointers(void **base, int32 count, int mode, int (*compare)(const void *, const void *)) {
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

				for (int32 p = low + 1; p <= high; ++p) {
					int comparison = compare ? compare(&base[p], &base[maximum]) : compareByName(mode, &base[p], &base[maximum]);

					if (comparison > 0)
						maximum = p;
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
		for (ObjectNode *node = objects->head; node; node = node->nextLink)
			addUnique(node);
	}

	return 1;
}

int NodeList::copyFrom(NodeList *source) {
	reset();

	int result = reserve(source->count);

	if (result) {
		for (NodeListEntry *entry = source->head; entry; entry = entry->next)
			addUnique(entry->item);

		return 1;
	}

	return result;
}

void *NodeList::findByName(const char *objectName, int mode) {
	NodeListEntry *entry = head;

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
	reserve(count);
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

	tokenizer.openText(text, -1);
	tokenizer.flags &= ~8u;
	matchWildcard = text;
	matchEntry = nullptr;

	return 1;
}

void *NodeList::nextMatch(int mode) {
	while (true) {
		NodeListEntry *entry = matchEntry;

		if (!entry) {
			if (tokenizer.getToken(0, matchPattern) < 0)
				return nullptr;

			void *result = findByName(matchPattern, mode);

			if (result)
				return result;

			if (!containsChar(matchPattern, '*'))
				continue;

			entry = head;
			matchEntry = entry;
		}

		if (!entry) {
			warning("NodeList::nextMatch(): empty list");

			matchEntry = nullptr;

			continue;
		}

		const char *entryName = ListNode::getName(entry->item, mode);

		matchEntry = entry->next;

		if (!entryName) {
			warning("NodeList::nextMatch(): unknown key kind %d", mode);

			continue;
		}

		if (!compareWildcardIgnoreCase(matchPattern, const_cast<char *>(entryName)))
			return entry;
	}
}

char *ListNode::getName(void *item, int kind) {
	if (!item)
		return nullptr;

	if (kind == kTagMesh || kind == kTagMaterial || kind == kTagCamera || kind == kTagLight
			|| kind == kTagSensorSet || kind == kTagBody || kind == 0)
		return static_cast<ObjectNode *>(item)->name;

	return nullptr;
}

Body *Scene::cloneBody(Body *source, char *newName, char *clonePrefix, Body *target) {
	Body *clone = source->cloneHeader(this, newName, target);

	if (!clone) {
		warning("Scene::cloneBody(): cannot clone the body header");

		return nullptr;
	}

	for (ObjectNode *node = source->parts.head; node; node = node->nextLink) {
		BodyPart *part = static_cast<BodyPart *>(node);

		if (part->kindTag != kTagDummyPart)
			part->cloneInto(this, clonePrefix);
	}

	rebuildMeshLists();
	source->cloneParts(this, clonePrefix, clone);
	clone->sensorSets.reserve(source->sensorSets.count);
	clone->sensorSets.reset();

	for (NodeListEntry *entry = source->sensorSets.head; entry; entry = entry->next) {
		SensorSet *original = static_cast<SensorSet *>(entry->item);

		if (!original)
			break;

		char *setName = makeCloneName(api, original->name, clonePrefix);
		SensorSet *set = createSensorSet(setName);

		set->holder = clone;
		set->state = 0;
		set->userPointer = nullptr;
		set->collider = nullptr;
		set->callback = nullptr;
		set->flags = original->flags;
		set->meshes.reserve(original->meshes.count);
		set->meshes.reset();

		for (NodeListEntry *meshEntry = original->meshes.head; meshEntry; meshEntry = meshEntry->next) {
			Mesh *originalMesh = static_cast<Mesh *>(meshEntry->item);

			if (!originalMesh)
				break;

			char *meshName = makeCloneName(api, originalMesh->name, clonePrefix);
			Mesh *found = nullptr;

			for (ObjectNode *node = meshes.head; node; node = node->nextLink) {
				if (scumm_stricmp(meshName, node->name) == 0) {
					found = static_cast<Mesh *>(node);

					break;
				}
			}

			if (!found) {
				api->debugLog.showMessage("Errore Cloning %s : Sensor %s non trovato per %s", clone->name, meshName, originalMesh->name);

				return clone;
			}

			set->meshes.addUnique(found);
		}

		clone->sensorSets.addUnique(set);
	}

	bodies.append(clone);
	rebuildBodyList();
	physicsEnv->rebuildLists(this);

	return clone;
}

Property *Scene::findProperty(const char *propertyName) {
	if (!blockList1136.count)
		initProperties();

	return static_cast<Property *>(blockList1136.find(propertyName, kListStringNoCase));
}

void Scene::initProperties() {
}

} // End of namespace E3d
} // End of namespace ZeroComico
