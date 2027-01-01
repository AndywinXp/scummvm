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

#ifndef VIDEO_QUICKTIME_COMPONENT_BUILTIN_H
#define VIDEO_QUICKTIME_COMPONENT_BUILTIN_H

#include "common/array.h"

#include "video/quicktime/component.h"
#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The built-in components of the legacy releases, one kind per module of the
 * original (Indeo 3 registers four components).
 */
enum BuiltinKind {
	kBuiltinJpeg,
	kBuiltinRle,
	kBuiltinRt21,
	kBuiltinIndeo3,
	kBuiltinSmc,
	kBuiltinRaw,
	kBuiltinCinepak,
	kBuiltinRpza,
	kBuiltinIndeoYvu9,
	kBuiltinDataHandler,
	kBuiltinQtvrPanorama,
	kBuiltinQtvrObject,
	kBuiltinNavigation,
	kBuiltinMovieController,
	kBuiltinKindCount
};

/** One component of the set of a release, as the original registered it. */
struct BuiltinComponent {
	BuiltinKind kind;
	ComponentDescription description;
	Common::String name;   // the name of its 'thng' resource
	uint32 version;        // what GetComponentVersion answers
};

/**
 * What the rest of the library supplies for a kind: it creates the implementation and registers it
 * in the manager (with registerBuiltinComponent, or through registerImageCodec for a codec). It
 * answers the id, 0 when the registration fails.
 */
typedef ComponentID (*BuiltinHook)(ComponentManager &manager, const BuiltinComponent &component, void *context);

/** The hooks of a runtime. A kind without a hook is not registered. */
struct BuiltinHooks {
	BuiltinHook hooks[kBuiltinKindCount];
	void *context; // handed to every hook

	BuiltinHooks() : context(nullptr) {
		for (int i = 0; i < kBuiltinKindCount; ++i)
			hooks[i] = nullptr;
	}
};

/**
 * The components that a release registers, in the order in which the original registered them. The
 * registry sorts them, so the order only matters for equal descriptors; the membership is what a
 * caller can see through FindNext and CountComponents. The modern releases answer an empty set:
 * their components are registered by the engine that implements them.
 */
void listBuiltinComponents(Version version, Common::Array<BuiltinComponent> &components);

/**
 * Calls the hook of every component of the release, in order. Answers how many
 * components were registered.
 */
uint registerBuiltinComponents(ComponentManager &manager, Version version, const BuiltinHooks &hooks);

/**
 * What a hook usually does: registers the implementation under the description,
 * the name and the version of the set.
 */
ComponentID registerBuiltinComponent(ComponentManager &manager, const BuiltinComponent &component, Component *implementation, uint32 registerFlags = 0);

} // End of namespace QuickTime

#endif
