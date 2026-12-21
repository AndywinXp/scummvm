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
#include "common/textconsole.h"

#include "gk3/resources/barn_section_set.h"

namespace Gk3 {

BarnSectionSet::BarnSectionSet(const RefPtr<BarnFile> &indexBarn, const RefPtr<NamedBarnSection> &srtASection)
	: _barnId(0), _discNumber(0), _priority(0), _dataSectionId(0), _indexBarn(indexBarn), _srtASection(srtASection),
	  _hasKind1Entries(false) {
	if (!_indexBarn.get() || !_srtASection.get() || !_srtASection->getLinkedDirSection() || !_srtASection->getLinkedDirSection()->getData()) {
		warning("BarnSectionSet::BarnSectionSet(): index barn or index section is missing");
		return;
	}

	_indexBarn->registerView(this);
	_pathSection = _indexBarn->getFirstPathSection();

	const byte *data = _srtASection->getLinkedDirSection()->getData();
	_barnId = (int)READ_LE_UINT32(data + 32);

	const char *text = (const char *)(data + 36);
	uint length = 0;
	while (length < 40 && text[length])
		length++;

	_barnName = Common::String(text, length);

	_discNumber = _srtASection->getDiscNumber();
	_priority = _srtASection->getPriority();
	_dataSectionId = (int)READ_LE_UINT32(data + 76);

	text = (const char *)data;
	length = 0;
	while (length < 32 && text[length])
		length++;

	_dataBarnName = Common::String(text, length);

	_hasKind1Entries = false;

	if (_srtASection.get()) {
		if (_pathSection.get())
			_hasKind1Entries = _srtASection->linkedDirHasEntryWithKind1();
	}

	if (_dataBarnName.empty()) {
		RefPtr<BarnDataSection> dataSection = indexBarn->findDataSection(_dataSectionId);
		if (dataSection.get()) {
			_dataBarn = indexBarn;
			_dataSection = dataSection;
			_dataBarn->registerView(this);
		}
	}
}

BarnSectionSet::~BarnSectionSet() {
	if (_indexBarn.get())
		_indexBarn->unregisterView(this);

	if (_dataBarn.get())
		_dataBarn->unregisterView(this);
}

bool BarnSectionSet::releaseAll() {
	_srtASection.reset();
	_pathSection.reset();
	_dataSection.reset();
	return true;
}

void BarnSectionSet::setDataBarn(const RefPtr<BarnFile> &dataBarn) {
	if (_dataBarn.get())
		_dataBarn->unregisterView(this);

	_dataBarn = dataBarn;
	if (_dataBarn.get())
		_dataBarn->registerView(this);
	else
		warning("BarnSectionSet::setDataBarn(): no data barn");

	_dataSection.reset();
}

bool BarnSectionSet::resolveSrtASection() {
	if (_srtASection.get())
		return true;

	if (_indexBarn.get() && _indexBarn->ensureConnected())
		_srtASection = _indexBarn->findSrtASection(_barnId);

	return _srtASection.get() != nullptr;
}

bool BarnSectionSet::resolveDataSection() {
	if (!_dataBarn.get())
		return false;

	if (_hasKind1Entries)
		return true;

	if (_dataSection.get())
		return true;

	if (_dataBarn->ensureConnected())
		_dataSection = _dataBarn->findDataSection(_dataSectionId);

	bool result = true;

	if (!_hasKind1Entries) {
		if (!_dataSection.get())
			return false;
	}

	return result;
}

BarnEntry BarnSectionSet::findEntry(const Common::String &name, Common::String *path) {
	if (!resolveSrtASection())
		return BarnEntry();

	int offset = _srtASection->lookupByName(name);
	if (offset == -1)
		return BarnEntry();

	BarnDirSection *dirSection = _srtASection->getLinkedDirSection();
	if (!dirSection || !dirSection->getData()) {
		warning("BarnSectionSet::findEntry(): index section has no directory");
		return BarnEntry();
	}

	BarnEntry entry(dirSection->getData() + offset);

	if (path) {
		if (entry.getKind() == 1) {
			if (!_pathSection.get() || !_pathSection->getData()) {
				warning("BarnSectionSet::findEntry(): no path section for an external entry");
				path->clear();
			} else {
				const byte *pathData = _pathSection->getData();
				uint32 pathOffset = READ_LE_UINT32(entry.getData() + entry.getPathRefOffset());
				*path = Common::String((const char *)(pathData + pathOffset + 1));
			}
		} else {
			path->clear();
		}
	}

	return entry;
}

RefPtr<BarnFile> BarnSectionSet::getDirSection(int *offset) {
	if (_hasKind1Entries || _dataSection.get()) {
		if (!_dataSection.get() || !_dataSection->getHeader()) {
			warning("BarnSectionSet::getDirSection(): no data section");
			return RefPtr<BarnFile>();
		}

		*offset += (int)READ_LE_UINT32(_dataSection->getHeader() + 20);
		return _dataBarn;
	}

	return RefPtr<BarnFile>();
}

void BarnSectionSet::collectNames(Common::Array<Common::String> *names, RegExp *regExp) {
	if (_srtASection.get())
		_srtASection->collectNames(names, regExp);
}

bool BarnSectionSet::compareBarnPreference(const RefPtr<BarnFile> &first, const RefPtr<BarnFile> &second) {
	if (!first.get() || !second.get()) {
		warning("BarnSectionSet::compareBarnPreference(): missing barn");
		return false;
	}

	bool result = first->isNewerThan(second.get());
	if (result == second->isNewerThan(first.get())) {
		// Neither barn is ever on a disc drive, so the first one wins a tie
		result = true;
	}

	return result;
}

bool BarnSectionSet::isPreferredOver(const BarnSectionSet *other) const {
	if (_dataBarn.get() && other->_dataBarn.get())
		return compareBarnPreference(_dataBarn, other->_dataBarn);

	return compareBarnPreference(_indexBarn, other->_indexBarn);
}

bool BarnSectionSet::isAvailable(Common::String *path) {
	if (!resolveSrtASection() || _discNumber)
		return true;

	bool available = true;

	if (!resolveDataSection()) {
		available = false;

		if (path) {
			if (_dataBarn.get())
				*path = _dataBarn->getFullPath();
			else
				warning("BarnSectionSet::isAvailable(): no data barn");
		}
	}

	return available;
}

bool BarnSectionSet::resolveBoth() {
	return resolveSrtASection() && resolveDataSection();
}

RefPtr<BarnFile> BarnSectionSet::getIndexBarn() const {
	return _indexBarn;
}

RefPtr<NamedBarnSection> BarnSectionSet::getSrtASectionRef() const {
	return _srtASection;
}

RefPtr<BarnFile> BarnSectionSet::getDataBarn() const {
	return _dataBarn;
}

} // End of namespace Gk3
