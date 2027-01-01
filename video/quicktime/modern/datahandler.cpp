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
	return kNoErr;
}

void StreamDataHandler::close(ComponentInstance *instance) {
}

ComponentResult StreamDataHandler::setDataRef(ComponentInstance *instance, const DataRef &ref) {
	return _streams.get(StreamTable::idOf(ref)) ? kNoErr : kInvalidDataRef;
}

ComponentResult StreamDataHandler::openForRead(ComponentInstance *instance) {
	return kNoErr;
}

ComponentResult StreamDataHandler::closeForRead(ComponentInstance *instance) {
	return kNoErr;
}

ComponentResult StreamDataHandler::getFileSize(ComponentInstance *instance, int32 &size) {
	size = 0;
	return kNoErr;
}

ComponentResult StreamDataHandler::getData(ComponentInstance *instance, void *buffer, int32 offset, int32 size) {
	warning("QuickTimeModern: the stream data handler does not read yet");
	return kDataNotOpenForRead;
}

bool StreamDataHandler::canUseDataRef(const DataRef &ref) {
	return ref.type == kStreamDataRefType && _streams.get(StreamTable::idOf(ref)) != nullptr;
}

ComponentResult ResolverDataHandler::open(ComponentInstance *instance) {
	return kNoErr;
}

void ResolverDataHandler::close(ComponentInstance *instance) {
}

ComponentResult ResolverDataHandler::setDataRef(ComponentInstance *instance, const DataRef &ref) {
	return _resolver ? kNoErr : kCouldNotResolveDataRef;
}

ComponentResult ResolverDataHandler::openForRead(ComponentInstance *instance) {
	return kNoErr;
}

ComponentResult ResolverDataHandler::closeForRead(ComponentInstance *instance) {
	return kNoErr;
}

ComponentResult ResolverDataHandler::getFileSize(ComponentInstance *instance, int32 &size) {
	size = 0;
	return kNoErr;
}

ComponentResult ResolverDataHandler::getData(ComponentInstance *instance, void *buffer, int32 offset, int32 size) {
	warning("QuickTimeModern: the resolver data handler does not read yet");
	return kDataNotOpenForRead;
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
