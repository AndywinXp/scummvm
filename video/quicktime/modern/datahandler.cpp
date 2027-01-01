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

#include "video/quicktime/modern/datahandler.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const int64 kLargestOffset = 0x7FFFFFFF;

struct Binding {
	Common::SeekableReadStream *stream;
	bool owned;
	bool open;
	DataRef reference;

	Binding() : stream(nullptr), owned(false), open(false) {}
	~Binding() {
		release();
	}

	void release() {
		if (owned)
			delete stream;

		stream = nullptr;
		owned = false;
		open = false;
	}
};

Binding *bindingOf(ComponentInstance *instance) {
	return (Binding *)Component::storage(instance);
}

// The offsets and the sizes of a data handler are 32 bit numbers: the data beyond 2 GB cannot be
// named
void warnIfTooLarge(const Binding &binding) {
	if (binding.stream && binding.stream->size() > kLargestOffset)
		warning("QuickTimeModern: the data is larger than 2 GB, what lies beyond the first 2147483647 bytes cannot be read");
}

ComponentResult fileSizeOf(const Binding *binding, int32 &size) {
	size = 0;
	if (!binding || !binding->stream)
		return kInvalidDataRef;

	size = (int32)MIN<int64>(binding->stream->size(), kLargestOffset);
	return kNoErr;
}

ComponentResult readFrom(const Binding *binding, void *buffer, int32 offset, int32 size) {
	if (!binding || !binding->stream)
		return kInvalidDataRef;

	if (!binding->open)
		return kDataNotOpenForRead;

	if (offset < 0 || size < 0 || (size != 0 && !buffer))
		return kParamErr;

	if (size == 0)
		return kNoErr;

	// Streams are shared between instances, so every read finds its place first
	if (!binding->stream->seek(offset, SEEK_SET))
		return kEndOfDataReached;

	return binding->stream->read(buffer, size) == (uint32)size ? (ComponentResult)kNoErr : (ComponentResult)kEndOfDataReached;
}

} // End of anonymous namespace

uint registerDataHandlers(QuickTime::ComponentManager &manager, StreamTable &streams, DataRefResolver *resolver) {
	uint registered = 0;
	ComponentInfo info;
	info.name = "Stream Data Handler";
	if (manager.registerComponent(ComponentDescription(kDataHandlerComponentType, kStreamDataRefType, MKTAG('a', 'p', 'p', 'l')), info,
			new StreamDataHandler(streams), kRegisterOwned))
		registered++;

	const OSType referenceTypes[] = {MKTAG('a', 'l', 'i', 's'), MKTAG('u', 'r', 'l', ' '), MKTAG('r', 's', 'r', 'c')};
	info.name = "Resolver Data Handler";
	for (uint i = 0; i < ARRAYSIZE(referenceTypes); i++) {
		if (manager.registerComponent(ComponentDescription(kDataHandlerComponentType, referenceTypes[i], MKTAG('a', 'p', 'p', 'l')), info,
				new ResolverDataHandler(resolver), kRegisterOwned))
			registered++;
	}

	return registered;
}

StreamTable::StreamTable() : _nextId(1) {
}

StreamTable::~StreamTable() {
	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].dispose)
			delete _entries[i].stream;
	}
}

uint32 StreamTable::add(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) {
	Entry entry;
	entry.id = _nextId++;
	entry.stream = stream;
	entry.dispose = dispose == DisposeAfterUse::YES;
	_entries.push_back(entry);
	return entry.id;
}

Common::SeekableReadStream *StreamTable::get(uint32 id) const {
	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].id == id)
			return _entries[i].stream;
	}

	return nullptr;
}

void StreamTable::remove(uint32 id) {
	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].id == id) {
			if (_entries[i].dispose)
				delete _entries[i].stream;

			_entries.remove_at(i);
			return;
		}
	}
}

DataRef StreamTable::referenceTo(uint32 id) {
	DataRef reference;
	reference.type = kStreamDataRefType;
	reference.path = Common::String::format("%u", id);
	return reference;
}

uint32 StreamTable::idOf(const DataRef &reference) {
	if (reference.type != kStreamDataRefType)
		return 0;

	return (uint32)reference.path.asUint64();
}

ComponentResult StreamDataHandler::open(ComponentInstance *instance) {
	setStorage(instance, new Binding());
	return kNoErr;
}

void StreamDataHandler::close(ComponentInstance *instance) {
	delete bindingOf(instance);
	setStorage(instance, nullptr);
}

ComponentResult StreamDataHandler::setDataRef(ComponentInstance *instance, const DataRef &ref) {
	Binding *binding = bindingOf(instance);
	Common::SeekableReadStream *stream = _streams.get(StreamTable::idOf(ref));
	if (!binding || !stream)
		return kInvalidDataRef;

	binding->stream = stream;
	binding->reference = ref;
	return kNoErr;
}

ComponentResult StreamDataHandler::openForRead(ComponentInstance *instance) {
	Binding *binding = bindingOf(instance);
	if (!binding || !binding->stream)
		return kInvalidDataRef;

	warnIfTooLarge(*binding);
	binding->open = true;
	return kNoErr;
}

ComponentResult StreamDataHandler::closeForRead(ComponentInstance *instance) {
	Binding *binding = bindingOf(instance);
	if (binding)
		binding->open = false;

	return kNoErr;
}

ComponentResult StreamDataHandler::getFileSize(ComponentInstance *instance, int32 &size) {
	return fileSizeOf(bindingOf(instance), size);
}

ComponentResult StreamDataHandler::getData(ComponentInstance *instance, void *buffer, int32 offset, int32 size) {
	return readFrom(bindingOf(instance), buffer, offset, size);
}

bool StreamDataHandler::canUseDataRef(const DataRef &ref) {
	return ref.type == kStreamDataRefType && _streams.get(StreamTable::idOf(ref)) != nullptr;
}

ComponentResult ResolverDataHandler::open(ComponentInstance *instance) {
	setStorage(instance, new Binding());
	return kNoErr;
}

void ResolverDataHandler::close(ComponentInstance *instance) {
	delete bindingOf(instance);
	setStorage(instance, nullptr);
}

ComponentResult ResolverDataHandler::setDataRef(ComponentInstance *instance, const DataRef &ref) {
	Binding *binding = bindingOf(instance);
	if (!_resolver || !binding)
		return kCouldNotResolveDataRef;

	// A new reference is resolved when the instance is opened again
	binding->release();
	binding->reference = ref;
	return kNoErr;
}

ComponentResult ResolverDataHandler::openForRead(ComponentInstance *instance) {
	Binding *binding = bindingOf(instance);
	if (!_resolver || !binding || binding->reference.type == 0)
		return kCouldNotResolveDataRef;

	if (!binding->stream) {
		binding->stream = _resolver->open(binding->reference);
		if (!binding->stream)
			return kCouldNotResolveDataRef;

		binding->owned = true;
	}

	warnIfTooLarge(*binding);
	binding->open = true;
	return kNoErr;
}

ComponentResult ResolverDataHandler::closeForRead(ComponentInstance *instance) {
	Binding *binding = bindingOf(instance);
	if (binding)
		binding->open = false;

	return kNoErr;
}

ComponentResult ResolverDataHandler::getFileSize(ComponentInstance *instance, int32 &size) {
	return fileSizeOf(bindingOf(instance), size);
}

ComponentResult ResolverDataHandler::getData(ComponentInstance *instance, void *buffer, int32 offset, int32 size) {
	return readFrom(bindingOf(instance), buffer, offset, size);
}

bool ResolverDataHandler::canUseDataRef(const DataRef &ref) {
	return _resolver != nullptr;
}

DataSource::DataSource(QuickTime::ComponentManager &manager, ComponentInstance *handler) : _manager(manager), _handler(handler) {
}

DataSource::~DataSource() {
	if (_handler) {
		_manager.call(_handler, kDataHandlerCloseForRead, nullptr);
		_manager.close(_handler);
	}
}

DataSource *DataSource::open(QuickTime::ComponentManager &manager, const DataRef &ref, ComponentResult &error) {
	error = kNoDataHandler;

	// A reference without a type would match every data handler
	if (ref.type == 0)
		return nullptr;

	const ComponentDescription criteria(kDataHandlerComponentType, ref.type, 0);
	for (ComponentID id = manager.findNext(0, criteria); id != 0; id = manager.findNext(id, criteria)) {
		ComponentInstance *instance = nullptr;
		ComponentResult result = manager.openComponent(id, instance);
		if (result != kNoErr) {
			error = result;
			continue;
		}

		DataRef reference = ref;
		if (manager.call(instance, kDataHandlerCanUseDataRef, &reference) != 1) {
			manager.close(instance);
			continue;
		}

		result = manager.call(instance, kDataHandlerSetDataRef, &reference);
		if (result == kNoErr)
			result = manager.call(instance, kDataHandlerOpenForRead, nullptr);

		if (result != kNoErr) {
			error = result;
			manager.close(instance);
			continue;
		}

		error = kNoErr;
		return new DataSource(manager, instance);
	}

	return nullptr;
}

ComponentResult DataSource::read(void *buffer, int32 offset, int32 size) {
	DataHandlerRead request;
	request.buffer = buffer;
	request.offset = offset;
	request.size = size;
	return _manager.call(_handler, kDataHandlerGetData, &request);
}

int32 DataSource::size() {
	int32 size = 0;
	_manager.call(_handler, kDataHandlerGetFileSize, &size);
	return size;
}

} // End of namespace QuickTimeModern
