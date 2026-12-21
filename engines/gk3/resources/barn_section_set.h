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

#ifndef GK3_RESOURCES_BARN_SECTION_SET_H
#define GK3_RESOURCES_BARN_SECTION_SET_H

#include "common/array.h"
#include "common/str.h"

#include "gk3/ref_counted.h"
#include "gk3/ref_ptr.h"
#include "gk3/resources/barn_file.h"
#include "gk3/resources/barn_section.h"

namespace Gk3 {

class RegExp;

class BarnSectionSet : public Releasable {
public:
	BarnSectionSet(const RefPtr<BarnFile> &indexBarn, const RefPtr<NamedBarnSection> &srtASection);
	~BarnSectionSet() override;

	bool releaseAll() override;

	static bool compareBarnPreference(const RefPtr<BarnFile> &first, const RefPtr<BarnFile> &second);

	void setDataBarn(const RefPtr<BarnFile> &dataBarn);
	bool resolveSrtASection();
	bool resolveDataSection();
	BarnEntry findEntry(const Common::String &name, Common::String *path);
	RefPtr<BarnFile> getDirSection(int32 *offset);
	void collectNames(Common::Array<Common::String> *names, RegExp *regExp);
	bool isPreferredOver(const BarnSectionSet *other) const;
	bool isAvailable(Common::String *path);
	bool resolveBoth();
	RefPtr<BarnFile> getIndexBarn() const;
	RefPtr<NamedBarnSection> getSrtASectionRef() const;
	RefPtr<BarnFile> getDataBarn() const;

	int getBarnId() const { return _barnId; }
	const Common::String &getBarnName() const { return _barnName; }
	int getDiscNumber() const { return _discNumber; }
	int getPriority() const { return _priority; }
	const Common::String &getDataBarnName() const { return _dataBarnName; }
	int getDataSectionId() const { return _dataSectionId; }
	bool hasKind1Entries() const { return _hasKind1Entries; }

private:
	int _barnId;
	Common::String _barnName;
	int _discNumber;
	int _priority;
	Common::String _dataBarnName;
	int _dataSectionId;
	RefPtr<BarnFile> _indexBarn;
	RefPtr<NamedBarnSection> _srtASection;
	RefPtr<BarnPathSection> _pathSection;
	RefPtr<BarnFile> _dataBarn;
	RefPtr<BarnDataSection> _dataSection;
	bool _hasKind1Entries;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_BARN_SECTION_SET_H
