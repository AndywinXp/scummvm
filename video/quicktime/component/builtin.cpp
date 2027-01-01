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

#include "video/quicktime/component/builtin.h"

#include "common/endian.h"

namespace QuickTime {

namespace {

enum {
	kBuiltinIn1_1 = 1 << 0,
	kBuiltinIn2_01 = 1 << 1,
	kBuiltinIn2_12 = 1 << 2,
	kBuiltinAllReleases = kBuiltinIn1_1 | kBuiltinIn2_01 | kBuiltinIn2_12
};

// the rows follow the registration of the original; a descriptor field or a version that differs
// between releases is an array of three: 1.1, 2.01, 2.12
struct BuiltinRow {
	BuiltinKind kind;
	OSType type;
	OSType subType;
	OSType manufacturer;
	const char *name;
	uint8 releases;
	uint32 flags[3];
	uint32 version[3];
};

const OSType kDecompressor = MKTAG('d', 'c', 'm', 'p');
const OSType kApple = MKTAG('a', 'p', 'p', 'l');
const OSType kIntel = MKTAG('i', 'n', 't', 'l');
const OSType kPlay = MKTAG('p', 'l', 'a', 'y');
const OSType kStandard = MKTAG('s', 't', 'd', ' ');

// the component versions are the product versions of the modules: 1.1 modules 0x0110, 2.0.1.41
// modules 0x2001, 2.1.2.59 modules 0x2102
const BuiltinRow kRows[] = {
	{kBuiltinJpeg, kDecompressor, MKTAG('j', 'p', 'e', 'g'), kApple, "Apple JPEG", kBuiltinAllReleases, {0, 0, 0x10}, {0x0110, 0x2001, 0x2102}},
	{kBuiltinRle, kDecompressor, MKTAG('r', 'l', 'e', ' '), kApple, "Apple RLE", kBuiltinAllReleases, {0x0C5C, 0x0C5C, 0x0C5C}, {0x0110, 0x2001, 0x2102}},
	{kBuiltinRt21, kDecompressor, MKTAG('r', 't', '2', '1'), kApple, "Apple Route21", kBuiltinIn1_1 | kBuiltinIn2_01, {0, 0, 0}, {0x0110, 0x0110, 0}},
	{kBuiltinIndeo3, kDecompressor, MKTAG('i', 'v', '3', '1'), kIntel, "Intel Indeo R3.2", kBuiltinAllReleases, {0x0C5C, 0x0C5C, 0x0C5C}, {0x3204, 0x3204, 0x3206}},
	{kBuiltinIndeo3, kDecompressor, MKTAG('I', 'V', '3', '1'), kIntel, "Intel Indeo R3.2", kBuiltinAllReleases, {0x0C5C, 0x0C5C, 0x0C5C}, {0x3204, 0x3204, 0x3206}},
	{kBuiltinIndeo3, kDecompressor, MKTAG('i', 'v', '3', '2'), kIntel, "Intel Indeo R3.2", kBuiltinAllReleases, {0x0C5C, 0x0C5C, 0x0C5C}, {0x3204, 0x3204, 0x3206}},
	{kBuiltinIndeo3, kDecompressor, MKTAG('I', 'V', '3', '2'), kIntel, "Intel Indeo R3.2", kBuiltinAllReleases, {0x0C5C, 0x0C5C, 0x0C5C}, {0x3204, 0x3204, 0x3206}},
	{kBuiltinSmc, kDecompressor, MKTAG('s', 'm', 'c', ' '), kApple, "Apple SMC", kBuiltinAllReleases, {0x0C5C, 0x0C5C, 0x0C5C}, {0x0110, 0x2001, 0x2102}},
	{kBuiltinRaw, kDecompressor, MKTAG('r', 'a', 'w', ' '), kApple, "Apple Raw", kBuiltinAllReleases, {0, 0, 0x1C}, {0x0110, 0x2001, 0x2102}},
	// the 16-bit module of 1.1 and 2.01 (the 2.01 file is the 1.1 module rebuilt), 32-bit for 2.12
	{kBuiltinCinepak, kDecompressor, MKTAG('c', 'v', 'i', 'd'), kApple, "Apple Cinepak", kBuiltinAllReleases, {0x0C5C, 0x0C5C, 0x2C5C}, {0x0110, 0x2001, 0x2102}},
	{kBuiltinRpza, kDecompressor, MKTAG('r', 'p', 'z', 'a'), kApple, "Apple RPZA", kBuiltinAllReleases, {0x0C5C, 0x0C5C, 0x0C5C}, {0x0110, 0x2001, 0x2102}},
	{kBuiltinIndeoYvu9, kDecompressor, MKTAG('Y', 'V', 'U', '9'), kIntel, "Intel Indeo Raw", kBuiltinIn1_1 | kBuiltinIn2_01, {0x0C5C, 0x0C5C, 0}, {0x1101, 0x1101, 0}},
	// file access is inside the toolbox of 1.1
	{kBuiltinDataHandler, MKTAG('d', 'h', 'l', 'r'), MKTAG('h', 'n', 'd', 'l'), kApple, "Handle data hdlr", kBuiltinIn2_01 | kBuiltinIn2_12, {0, 0, 0}, {0, 0x2001, 0x2102}},
	// the 16-bit codecs of 2.01 cannot feed the 32-bit QTVR module: only 2.12 registers the two
	// players
	{kBuiltinQtvrPanorama, kPlay, MKTAG('S', 'T', 'p', 'n'), MKTAG('j', 'k', 'd', ' '), "Apple QTVR Pano", kBuiltinIn2_12, {0, 0, 0}, {0, 0, 0x1003}},
	{kBuiltinQtvrObject, kPlay, MKTAG('s', 't', 'n', 'a'), kApple, "Apple QTVR Obj", kBuiltinIn2_12, {0, 0, 0}, {0, 0, 0x1003}},
	{kBuiltinNavigation, MKTAG('N', 'A', 'V', 'G'), kStandard, kApple, "NAVGstd appl", kBuiltinIn2_01 | kBuiltinIn2_12, {0, 0, 0}, {0, 0x2001, 0x2102}},
	// the standard movie controller: the wildcard subtype of 1.1, the standard subtype of 2.01,
	// MC32 of 2.12
	{kBuiltinMovieController, kPlay, 0, kApple, "Apple MC", kBuiltinIn1_1, {0, 0, 0}, {0x1100, 0, 0}},
	{kBuiltinMovieController, kPlay, kStandard, kApple, "Apple MC", kBuiltinIn2_01, {0, 0, 0}, {0, 0x2001, 0}},
	{kBuiltinMovieController, kPlay, kStandard, kApple, "Apple MC32", kBuiltinIn2_12, {0, 0, 0}, {0, 0, 0x2102}}
};

int releaseIndex(Version version) {
	switch (version) {
	case kVersion1_1:
		return 0;
	case kVersion2_01:
		return 1;
	case kVersion2_12:
		return 2;
	default:
		return -1;
	}
}

} // End of anonymous namespace

void listBuiltinComponents(Version version, Common::Array<BuiltinComponent> &components) {
	components.clear();

	int release = releaseIndex(version);
	if (release < 0)
		return;

	for (uint i = 0; i < sizeof(kRows) / sizeof(kRows[0]); ++i) {
		const BuiltinRow &row = kRows[i];
		if ((row.releases & (1 << release)) == 0)
			continue;

		BuiltinComponent component;
		component.kind = row.kind;
		component.description = ComponentDescription(row.type, row.subType, row.manufacturer, row.flags[release]);
		component.name = row.name;
		component.version = row.version[release];
		components.push_back(component);
	}
}

uint registerBuiltinComponents(ComponentManager &manager, Version version, const BuiltinHooks &hooks) {
	Common::Array<BuiltinComponent> components;
	listBuiltinComponents(version, components);

	uint registered = 0;
	for (uint i = 0; i < components.size(); ++i) {
		BuiltinHook hook = hooks.hooks[components[i].kind];
		if (hook && hook(manager, components[i], hooks.context) != 0)
			++registered;
	}

	return registered;
}

ComponentID registerBuiltinComponent(ComponentManager &manager, const BuiltinComponent &component, Component *implementation, uint32 registerFlags) {
	ComponentInfo info;
	info.name = component.name;
	info.version = component.version;
	return manager.registerComponent(component.description, info, implementation, registerFlags | kRegisterGlobal);
}

} // End of namespace QuickTime
