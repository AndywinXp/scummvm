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

#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sidney/sidney_email_file.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_fingerprint_file.h"

namespace Gk3 {

SidneyFile::SidneyFile() : _fileType(0) {
}

SidneyFile::SidneyFile(int type) : _fileType(type) {
}

SidneyFile::SidneyFile(void *dynamicCtor) : _fileType(0) {
}

SidneyFile::~SidneyFile() {
	for (uint32 i = 0; i < _childList.size(); i++)
		delete _childList[i];

	_childList.clear();
}

SidneyFile *SidneyFile::createInstance() {
	return new SidneyFile((void *)nullptr);
}

void SidneyFile::serializeFieldsCallback(SidneyFile *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyFile::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "fileType", &_fileType, &defaultZero);
	Persist::persistString(persist, "fileName", &_fileName);
	persist->persistPointerDeque("childList", &_childList, false, "SidneyFile");
}

SidneyFile *SidneyFile::findFileByName(const char *name) {
	for (uint32 i = 0; i < _childList.size(); i++) {
		SidneyFile *child = _childList[i];

		if (child->_fileName.contains(name))
			return child;

		if (child->_fileType == 0) {
			SidneyFile *result = child->findFileByName(name);

			if (result)
				return result;
		}
	}

	return nullptr;
}

SidneyFile *SidneyFile::findFileById(int id) {
	for (uint32 i = 0; i < _childList.size(); i++) {
		SidneyFile *child = _childList[i];

		if (child->_fileType == id)
			return child;

		if (child->_fileType == 0) {
			SidneyFile *result = child->findFileById(id);

			if (result)
				return result;
		}
	}

	return nullptr;
}

void SidneyFile::setFileName(const Common::String &name) {
	_fileName = name;
}

void SidneyFile::setFileType(int type) {
	_fileType = type;
}

void SidneyFile::addChild(SidneyFile *child) {
	_childList.push_back(child);
}

SidneyEMailFile::SidneyEMailFile(int type) : SidneyFile(type), _read(false), _available(false) {
}

SidneyEMailFile::SidneyEMailFile(void *dynamicCtor) : SidneyFile(dynamicCtor), _read(false), _available(false) {
}

SidneyEMailFile::~SidneyEMailFile() {
}

SidneyEMailFile *SidneyEMailFile::createInstance() {
	return new SidneyEMailFile((void *)nullptr);
}

void SidneyEMailFile::serializeFieldsCallback(SidneyEMailFile *object, Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mRead", &object->_read, &defaultFalse);
	Persist::persistBool(persist, "mAvailable", &object->_available, &defaultFalse);
}

SidneyFingerprintFile::SidneyFingerprintFile() : SidneyFile(), _known(0) {
}

SidneyFingerprintFile::SidneyFingerprintFile(int type) : SidneyFile(type), _known(0) {
}

SidneyFingerprintFile::SidneyFingerprintFile(void *dynamicCtor) : SidneyFile(dynamicCtor), _known(0) {
}

SidneyFingerprintFile::~SidneyFingerprintFile() {
}

SidneyFingerprintFile *SidneyFingerprintFile::createInstance() {
	return new SidneyFingerprintFile((void *)nullptr);
}

void SidneyFingerprintFile::serializeFieldsCallback(SidneyFingerprintFile *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyFingerprintFile::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "fKnown", &_known, &defaultZero);
}

} // End of namespace Gk3
