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

#include "gk3/game/srep_rtti_base.h"

namespace Gk3 {

class Caption;
class PauseCookie;
class RCBarData;
class SoundTrackPauseCookie;

template<class T>
struct SRepClassName {
	static const char *get() { return nullptr; }
};

template<>
struct SRepClassName<Caption> {
	static const char *get() { return "Caption"; }
};

template<>
struct SRepClassName<PauseCookie> {
	static const char *get() { return "PauseCookie"; }
};

template<>
struct SRepClassName<RCBarData> {
	static const char *get() { return "RCBarData"; }
};

template<>
struct SRepClassName<SoundTrackPauseCookie> {
	static const char *get() { return "SoundTrackPauseCookie"; }
};

template<class T>
class RefPtr {
public:
	RefPtr() : _block(nullptr), _ptr(nullptr) {}

	explicit RefPtr(T *raw) : _block(nullptr), _ptr(nullptr) {
		if (raw)
			createBlock(raw);
	}

	RefPtr(const RefPtr &other) : _block(other._block), _ptr(other.get()) {
		if (_block)
			_block->addRef();
	}

	template<class U>
	RefPtr(const RefPtr<U> &other) : _block(other._block), _ptr(other.get()) {
		if (_block)
			_block->addRef();
	}

	~RefPtr() {
		if (_block)
			_block->release();
	}

	RefPtr &operator=(const RefPtr &other) {
		if (get() != other.get()) {
			if (_block)
				_block->release();

			_block = other._block;
			_ptr = other.get();

			if (_block)
				_block->addRef();
		}

		return *this;
	}

	template<class U>
	RefPtr &operator=(const RefPtr<U> &other) {
		if (get() != other.get()) {
			if (_block)
				_block->release();

			_block = other._block;
			_ptr = other.get();

			if (_block)
				_block->addRef();
		}

		return *this;
	}

	void reset() {
		if (_block) {
			_block->release();
			_block = nullptr;
			_ptr = nullptr;
		}
	}

	void reset(T *raw) {
		if (get() != raw) {
			if (_block)
				_block->release();

			_block = nullptr;
			_ptr = nullptr;

			if (raw)
				createBlock(raw);
		}
	}

	T *get() const {
		if (_block && !_ptr)
			_ptr = static_cast<T *>(_block->getPointee());

		return _ptr;
	}

	int getRefCount() const {
		return _block ? _block->getRefCount() : 0;
	}

	T *operator->() const {
		return get();
	}

	bool operator==(const RefPtr &other) const {
		return get() == other.get();
	}

	SRepRttiBase *getBlock() const {
		return _block;
	}

	void setBlock(SRepRttiBase *block) {
		if (block != _block) {
			_block = block;
			_ptr = nullptr;

			if (_block)
				_block->setDestroyPointee(&destroyPointee);
		}
	}

private:
	template<class U> friend class RefPtr;

	static void destroyPointee(void *pointee) {
		delete static_cast<T *>(pointee);
	}

	void createBlock(T *raw) {
		_block = new SRepRttiBase(raw, &destroyPointee, SRepClassName<T>::get());
		_ptr = raw;
	}

	SRepRttiBase *_block;
	mutable T *_ptr;
};

} // End of namespace Gk3

#endif // GK3_REF_PTR_H
