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

#ifndef GK3_REF_PTR_H
#define GK3_REF_PTR_H

#include "common/scummsys.h"

namespace Gk3 {

class SharedBlock {
public:
	SharedBlock() : _refCount(1) {}
	virtual ~SharedBlock() {}

	virtual void destroyObject() = 0;

	int _refCount;
};

template<class T>
class RefCountedBlock : public SharedBlock {
public:
	explicit RefCountedBlock(T *object) : _object(object) {}

	void destroyObject() override {
		delete _object;
		_object = nullptr;
	}

	static void release(SharedBlock *block) {
		if (block) {
			if (block->_refCount-- == 1) {
				block->destroyObject();
				delete block;
			}
		}
	}

	T *_object;
};

template<class T>
class RefPtr {
public:
	RefPtr() : _block(nullptr), _ptr(nullptr) {}

	explicit RefPtr(T *raw) : _block(nullptr), _ptr(nullptr) {
		if (raw) {
			_block = new RefCountedBlock<T>(raw);
			_ptr = raw;
		}
	}

	RefPtr(const RefPtr &other) : _block(other._block), _ptr(other._ptr) {
		if (_block)
			++_block->_refCount;
	}

	template<class U>
	RefPtr(const RefPtr<U> &other) : _block(other._block), _ptr(other._ptr) {
		if (_block)
			++_block->_refCount;
	}

	~RefPtr() {
		RefCountedBlock<T>::release(_block);
	}

	RefPtr &operator=(const RefPtr &other) {
		if (_ptr != other._ptr) {
			RefCountedBlock<T>::release(_block);
			_block = other._block;
			_ptr = other._ptr;

			if (_block)
				++_block->_refCount;
		}

		return *this;
	}

	template<class U>
	RefPtr &operator=(const RefPtr<U> &other) {
		if (_ptr != other._ptr) {
			RefCountedBlock<T>::release(_block);
			_block = other._block;
			_ptr = other._ptr;

			if (_block)
				++_block->_refCount;
		}

		return *this;
	}

	void reset() {
		if (_ptr) {
			RefCountedBlock<T>::release(_block);
			_block = nullptr;
			_ptr = nullptr;
		}
	}

	void reset(T *raw) {
		if (_ptr != raw) {
			RefCountedBlock<T>::release(_block);
			_block = nullptr;
			_ptr = nullptr;

			if (raw) {
				_block = new RefCountedBlock<T>(raw);
				_ptr = raw;
			}
		}
	}

	T *get() const {
		return _ptr;
	}

	T *operator->() const {
		return _ptr;
	}

	bool operator==(const RefPtr &other) const {
		return _ptr == other._ptr;
	}

private:
	template<class U> friend class RefPtr;

	SharedBlock *_block;
	T *_ptr;
};

} // End of namespace Gk3

#endif // GK3_REF_PTR_H
