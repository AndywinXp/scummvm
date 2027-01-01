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

#include "video/quicktime/modern/wired_internal.h"

#include "common/endian.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/movie_media.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

// The target of an action or an operand: the `targ` atom that it holds says which movie, which track
// and which sprite or object it is for, and an action without one is for the track and the object that
// the event came from.

namespace {

const OSType kTargetAtom = MKTAG('t', 'a', 'r', 'g');
const OSType kExpressionAtom = MKTAG('e', 'x', 'p', 'r');

const OSType kMovieByName = MKTAG('m', 'o', 'n', 'a');
const OSType kMovieById = MKTAG('m', 'o', 'i', 'd');
const OSType kParentMovie = MKTAG('m', 'o', 'p', 'a');
const OSType kRootMovie = MKTAG('m', 'o', 'r', 'o');
const OSType kTrackOfMovieByName = MKTAG('m', 'o', 't', 'n');
const OSType kTrackOfMovieById = MKTAG('m', 'o', 't', 'i');
const OSType kTrackOfMovieByIndex = MKTAG('m', 'o', 't', 'x');
const OSType kChildMovieByName = MKTAG('m', 'o', 'm', 'n');
const OSType kChildMovieById = MKTAG('m', 'o', 'm', 'i');

const OSType kTrackByType = MKTAG('t', 'r', 't', 'y');
const OSType kTrackByName = MKTAG('t', 'r', 'n', 'a');
const OSType kTrackById = MKTAG('t', 'r', 'i', 'd');
const OSType kTrackByIndex = MKTAG('t', 'r', 'i', 'n');

const OSType kSpriteByName = MKTAG('s', 'p', 'n', 'a');
const OSType kSpriteById = MKTAG('s', 'p', 'i', 'd');
const OSType kSpriteByIndex = MKTAG('s', 'p', 'i', 'n');

const OSType kTrackNameItem = MKTAG('n', 'a', 'm', 'e');
const OSType kPlugItem = MKTAG('p', 'l', 'u', 'g');

// The most that a name can hold: a Pascal string
const uint kNameSize = 256;

byte upperCase(byte c) {
	return c >= 'a' && c <= 'z' ? (byte)(c - 32) : c;
}

/**
 * A Pascal string that an atom holds, which may be shorter than its length byte says.
 *
 * @return false when the atom has no data or more than a Pascal string can hold
 */
bool readPascalString(const AtomContainer &container, WiredAtom atom, byte name[256]) {
	name[0] = 0;
	uint32 size = 0;
	const byte *data = container.dataOf(atom, size);
	if (!data || size > kNameSize)
		return false;

	memcpy(name, data, size);
	if (size && name[0] > size - 1)
		name[0] = (byte)(size - 1);

	return true;
}

/**
 * The number that an atom holds as an expression or as four bytes (a track ID or index, a sprite ID).
 *
 * @return false when the expression cannot be run or the bytes are not there
 */
bool readNumber(WiredContext &context, const WiredActionList &actions, WiredAtom atom, int32 &value) {
	const WiredAtom expression = actions.container->findChild(atom, kExpressionAtom, 1);
	if (expression) {
		float result = 0;
		if (context.evaluate(actions, expression, result) != kNoErr)
			return false;

		value = (int32)wiredRoundFloat(result);
		return true;
	}

	return wiredReadLong(*actions.container, atom, value) == kNoErr;
}

/** The index-th track of a media type, counted from 1. */
ModernTrack *trackOfType(ModernMovie &movie, int32 index, OSType type) {
	if (index < 1)
		return nullptr;

	for (uint i = 0; i < movie.trackCount(); i++) {
		ModernTrack *track = movie.trackAt(i);
		if (track->mediaType() == type && --index == 0)
			return track;
	}

	return nullptr;
}

ModernTrack *trackNamed(const WiredActionList &actions, ModernMovie &movie, WiredAtom nameAtom) {
	byte wanted[256];
	if (!readPascalString(*actions.container, nameAtom, wanted))
		return nullptr;

	const Version version = movie.runtime().version();
	for (uint i = 0; i < movie.trackCount(); i++) {
		ModernTrack *track = movie.trackAt(i);
		byte name[256];
		wiredTrackName(movie, *track, name);
		if (wiredNamesMatch(version, wanted, name))
			return track;
	}

	return nullptr;
}

ModernTrack *trackWithId(WiredContext &context, const WiredActionList &actions, ModernMovie &movie, WiredAtom idAtom) {
	int32 id = 0;
	if (!readNumber(context, actions, idAtom, id))
		return nullptr;

	return movie.trackById((uint32)id);
}

ModernTrack *trackAtIndex(WiredContext &context, const WiredActionList &actions, ModernMovie &movie, WiredAtom indexAtom) {
	int32 index = 0;
	if (!readNumber(context, actions, indexAtom, index))
		return nullptr;

	return index >= 1 ? movie.trackAt((uint)(index - 1)) : nullptr;
}

/** The track that a movie names by the atom that holds its name, ID or index. */
ModernTrack *trackNamedBy(WiredContext &context, const WiredActionList &actions, ModernMovie &movie, WiredAtom parent, OSType byName, OSType byId, OSType byIndex, bool &named) {
	named = true;
	WiredAtom atom = actions.container->findChild(parent, byName, 1);
	if (atom)
		return trackNamed(actions, movie, atom);

	atom = actions.container->findChild(parent, byId, 1);
	if (atom)
		return trackWithId(context, actions, movie, atom);

	atom = actions.container->findChild(parent, byIndex, 1);
	if (atom)
		return trackAtIndex(context, actions, movie, atom);

	named = false;
	return nullptr;
}

/** The track that the atom of a track target (not a movie target) names, as 3.0 reads it. */
ModernTrack *firstTrackBefore412(WiredContext &context, const WiredActionList &actions, WiredAtom atom, ModernMovie &movie, bool &found) {
	found = true;
	const AtomContainer &container = *actions.container;
	const WiredAtom targetAtom = container.findChild(atom, kTargetAtom, 1);
	if (!targetAtom) {
		found = false;
		return nullptr;
	}

	WiredAtom child = container.findChild(targetAtom, kTrackByType, 1);
	if (child) {
		int32 type = 0;
		int32 index = 1;
		if (wiredReadLong(container, child, type) != kNoErr)
			return nullptr;

		child = container.findChild(targetAtom, kTrackByIndex, 1);
		if (child && wiredReadLong(container, child, index) != kNoErr)
			return nullptr;

		return trackOfType(movie, index, (OSType)type);
	}

	bool named = false;
	ModernTrack *track = trackNamedBy(context, actions, movie, targetAtom, kTrackByName, kTrackById, kTrackByIndex, named);
	if (named)
		return track;

	found = false;
	return nullptr;
}

/**
 * The text that a movie gives itself in an item 'plug' of its user data that starts with a prefix ("moviename=" or
 * "movieid="), compared without regard to the case.
 *
 * @return false when no item starts with the prefix
 */
bool plugValue(const MovieInfo &info, const char *prefix, Common::String &value) {
	const uint length = strlen(prefix);
	for (uint i = 0; i < info.userData.size(); i++) {
		const UserDataItem &item = info.userData[i];
		if (item.type != kPlugItem || item.data.size() < length)
			continue;

		const Common::String head((const char *)item.data.data(), length);
		if (!head.equalsIgnoreCase(prefix))
			continue;

		value = Common::String((const char *)item.data.data() + length, item.data.size() - length);
		return true;
	}

	return false;
}

/** The number that a text starts with; the digits end it. */
uint32 parseNumber(const Common::String &text) {
	uint32 value = 0;
	for (uint i = 0; i < text.size() && text[i] >= '0' && text[i] <= '9'; i++)
		value = value * 10 + (uint32)(text[i] - '0');

	return value;
}

/**
 * The movie that a track of movies of a movie plays and that has a name or an ID: the tracks of movies that are enabled are
 * asked in turn for the movie that they show, and the first that is the one is it.
 */
ModernMovie *findChildMovie(ModernMovie &movie, const AtomContainer &container, WiredAtom nameAtom, WiredAtom idAtom, Version version) {
	byte wanted[256];
	uint32 requestedId = 0;

	if (nameAtom) {
		if (!readPascalString(container, nameAtom, wanted))
			return nullptr;
	} else {
		int32 value = 0;
		if (wiredReadLong(container, idAtom, value) != kNoErr)
			return nullptr;

		requestedId = (uint32)value;
	}

	for (uint i = 0; i < movie.trackCount(); i++) {
		ModernTrack *track = movie.trackAt(i);
		if (track->mediaType() != kMovieMediaType || !track->enabled() || !track->handler())
			continue;

		ModernMovie *child = static_cast<MovieMediaHandler *>(track->handler())->childMovie();
		if (!child)
			continue;

		Common::String value;
		if (nameAtom) {
			byte name[256];
			name[0] = 0;
			if (plugValue(child->info(), "moviename=", value)) {
				const uint size = MIN<uint>(value.size(), 255);
				name[0] = (byte)size;
				memcpy(name + 1, value.c_str(), size);
			}

			if (wiredNamesMatch(version, wanted, name))
				return child;
		} else {
			uint32 id = 0;
			if (plugValue(child->info(), "movieid=", value))
				id = parseNumber(value);

			if (id == requestedId)
				return child;
		}
	}

	return nullptr;
}

ModernTrack *spriteTrackOf(ModernTrack *track) {
	if (!track || !track->handler() || track->handler()->mediaType() != kSpriteMediaType)
		return nullptr;

	return track;
}

} // End of anonymous namespace

ComponentResult wiredReadLong(const AtomContainer &container, WiredAtom atom, int32 &value) {
	byte bytes[4];
	if (container.copyData(atom, bytes, 4) < 0) {
		if (!container.typeOf(atom))
			return kAtomErrInvalidAtom;

		uint32 size = 0;
		return container.dataOf(atom, size) ? (ComponentResult)kAtomErrParam : (ComponentResult)kAtomErrNotLeaf;
	}

	value = (int32)READ_BE_UINT32(bytes);
	return kNoErr;
}

bool wiredNamesMatch(Version version, const byte *first, const byte *second) {
	if (version >= kVersion5_02) {
		// The names are taken as the text that comes before a zero byte, and compared without regard to the case
		const uint firstLength = first[0];
		const uint secondLength = second[0];
		for (uint i = 0;; i++) {
			const byte a = i < firstLength ? first[i + 1] : 0;
			const byte b = i < secondLength ? second[i + 1] : 0;
			if (upperCase(a) != upperCase(b))
				return false;

			if (!a)
				return true;
		}
	}

	if (first[0] != second[0])
		return false;

	for (uint i = 1; i <= first[0]; i++) {
		// A zero byte ends the comparison in favour of the names
		if (!first[i] || !second[i])
			return true;

		if (upperCase(first[i]) != upperCase(second[i]))
			return false;
	}

	return true;
}

void wiredTrackName(ModernMovie &movie, const ModernTrack &track, byte name[256]) {
	name[0] = 0;

	const TrackInfo *info = movie.info().trackById(track.id());
	if (!info)
		return;

	for (uint i = 0; i < info->userData.size(); i++) {
		if (info->userData[i].type != kTrackNameItem)
			continue;

		// The name is the text of the item, cut to what a Pascal string holds
		uint size = info->userData[i].data.size();
		if (size > 255)
			size = 255;

		if (size) {
			memcpy(name + 1, info->userData[i].data.data(), size);
			name[0] = (byte)size;
		}

		return;
	}
}

WiredMovieTarget resolveWiredMovieTarget(WiredContext &context, const WiredActionList &actions, WiredAtom atom, WiredAtom targetAtom, ModernMovie *searchFrom) {
	ModernMovie &searchMovie = searchFrom ? *searchFrom : context.movie();
	WiredMovieTarget target;
	target.movie = &searchMovie;

	const AtomContainer &container = *actions.container;
	const Version version = context.movie().runtime().version();

	if (!targetAtom)
		targetAtom = container.findChild(atom, kTargetAtom, 1);

	if (targetAtom) {
		target.targetAtom = targetAtom;

		bool movieIsGone = false;
		bool movieDecided = false;
		const WiredAtom byName = container.findChild(targetAtom, kMovieByName, 1);
		const WiredAtom byId = container.findChild(targetAtom, kMovieById, 1);

		if (byName || byId) {
			// A movie that another controller owns: the expression of an ID is run, and no such movie is here
			if (!byName) {
				const WiredAtom expression = container.findChild(byId, kExpressionAtom, 1);
				float ignored = 0;
				if (expression)
					context.evaluate(actions, expression, ignored);
			}

			target.external = version >= kVersion5_02;
			movieIsGone = true;
		} else if (container.findChild(targetAtom, kParentMovie, 1)) {
			// The movie that plays this one
			ModernTrack *parent = searchMovie.parentTrack();
			if (parent) {
				target.movie = parent->ownerMovie();
				movieDecided = true;
			} else {
				movieIsGone = true;
			}
		} else if (container.findChild(targetAtom, kRootMovie, 1)) {
			// The movie that nothing plays, above this one. A movie that is played by none has no root before 5.02; from then
			// on it is the movie itself
			ModernMovie *root = &searchMovie;
			while (root->parentTrack())
				root = root->parentTrack()->ownerMovie();

			if (root != &searchMovie) {
				target.movie = root;
				movieDecided = true;
			} else {
				movieIsGone = version < kVersion5_02;
			}
		} else {
			bool named = false;
			ModernTrack *track = trackNamedBy(context, actions, searchMovie, targetAtom, kTrackOfMovieByName, kTrackOfMovieById, kTrackOfMovieByIndex, named);

			// The movie that a track of movies plays; a track that plays no movies does not name one
			if (named && track) {
				MovieMediaHandler *movies = track->mediaType() == kMovieMediaType ? static_cast<MovieMediaHandler *>(track->handler()) : nullptr;
				target.movie = movies ? movies->childMovie() : nullptr;
				movieIsGone = target.movie == nullptr;
				movieDecided = true;
			}
		}

		// A movie that a track of movies plays, named by the name or the ID that it gives itself
		if (!movieIsGone && !movieDecided) {
			const WiredAtom childByName = container.findChild(targetAtom, kChildMovieByName, 1);
			const WiredAtom childById = container.findChild(targetAtom, kChildMovieById, 1);
			if (childByName || childById) {
				target.movie = findChildMovie(searchMovie, container, childByName, childById, version);
				movieIsGone = target.movie == nullptr;
			}
		}

		if (movieIsGone) {
			target.movie = nullptr;
			return target;
		}
	}

	// A target inside a target: the movie that it names is looked for in the movie found
	const WiredAtom nested = container.findChild(targetAtom, kTargetAtom, 1);
	if (nested) {
		const bool external = target.external;
		target = resolveWiredMovieTarget(context, actions, atom, nested, target.movie);
		target.external = target.external || external;
	}

	return target;
}

ComponentResult WiredContext::resolveMovie(const WiredActionList &actions, WiredAtom atom, ModernMovie *&movie) {
	movie = nullptr;
	if (!actions.container)
		return kInvalidMovie;

	const WiredMovieTarget target = resolveWiredMovieTarget(*this, actions, atom, 0);
	movie = target.movie;
	return movie ? kNoErr : kInvalidMovie;
}

ModernTrack *WiredContext::resolveTrack(const WiredActionList &actions, WiredAtom atom, WiredAtom *targetAtom) {
	if (targetAtom)
		*targetAtom = 0;

	if (!actions.container)
		return nullptr;

	const AtomContainer &container = *actions.container;
	ModernMovie &own = movie();
	const Version version = own.runtime().version();

	if (version < kVersion4_12) {
		// The sprites of the action are looked for in the atom of the action
		if (targetAtom)
			*targetAtom = atom;

		bool found = false;
		ModernTrack *track = firstTrackBefore412(*this, actions, atom, own, found);
		return found ? track : _target.track;
	}

	// An atom of a target is taken as it is, any other holds one
	const OSType type = container.typeOf(atom ? atom : AtomContainer::kRoot);
	if (!type)
		return nullptr;

	const WiredAtom targ = type == kTargetAtom ? atom : container.findChild(atom, kTargetAtom, 1);
	const WiredMovieTarget movieTarget = resolveWiredMovieTarget(*this, actions, atom, targ);
	if (targetAtom)
		*targetAtom = movieTarget.targetAtom;

	if (!movieTarget.movie)
		return nullptr;

	const WiredAtom parent = movieTarget.targetAtom;
	if (!parent)
		return _target.track;

	WiredAtom child = container.findChild(parent, kTrackByType, 1);
	if (child) {
		int32 trackType = 0;
		int32 index = 1;
		if (wiredReadLong(container, child, trackType) != kNoErr)
			return nullptr;

		child = container.findChild(parent, kTrackByIndex, 1);
		if (child && wiredReadLong(container, child, index) != kNoErr)
			return nullptr;

		return trackOfType(*movieTarget.movie, index, (OSType)trackType);
	}

	bool named = false;
	ModernTrack *track = trackNamedBy(*this, actions, *movieTarget.movie, parent, kTrackByName, kTrackById, kTrackByIndex, named);
	return named ? track : _target.track;
}

int32 WiredContext::resolveObjectId(const WiredActionList &actions, WiredAtom atom, ModernTrack *track) {
	if (!actions.container)
		return 0;

	const AtomContainer &container = *actions.container;
	const Version version = movie().runtime().version();

	WiredAtom targetAtom = atom;
	if (version >= kVersion4_12) {
		// From 4.1.2 the atom may be the one of a target itself; the root holds the targets of a list of actions
		const OSType type = container.typeOf(atom ? atom : AtomContainer::kRoot);
		if (!type)
			return 0;

		if (type != kTargetAtom)
			targetAtom = container.findChild(atom, kTargetAtom, 1);
	} else {
		targetAtom = container.findChild(atom, kTargetAtom, 1);
	}

	if (!targetAtom)
		return _target.objectId;

	WiredAtom child = container.findChild(targetAtom, kSpriteByName, 1);
	if (child) {
		byte wanted[256];
		if (!readPascalString(container, child, wanted))
			return 0;

		ModernTrack *spriteTrack = spriteTrackOf(track);
		if (!spriteTrack)
			return 0;

		SpriteMediaHandler *sprites = static_cast<SpriteMediaHandler *>(spriteTrack->handler());
		for (uint i = 0; i < sprites->spriteCount(); i++) {
			const int32 spriteId = sprites->spriteIdAt(i);
			byte name[256];
			sprites->spriteName(spriteId, name);
			if (wiredNamesMatch(version, wanted, name))
				return spriteId;
		}

		return 0;
	}

	child = container.findChild(targetAtom, kSpriteById, 1);
	if (child) {
		const WiredAtom expression = container.findChild(child, kExpressionAtom, 1);
		if (expression) {
			float value = 0;
			if (evaluate(actions, expression, value) != kNoErr)
				return 0;

			return (int32)wiredRoundFloat(value);
		}

		// A number that is not there is 0
		int32 spriteId = 0;
		wiredReadLong(container, child, spriteId);
		return spriteId;
	}

	child = container.findChild(targetAtom, kSpriteByIndex, 1);
	if (child) {
		int32 index = 0;
		const WiredAtom expression = container.findChild(child, kExpressionAtom, 1);
		if (expression) {
			float value = 0;
			if (evaluate(actions, expression, value) != kNoErr)
				return 0;

			index = (int32)wiredRoundFloat(value);
		} else {
			byte bytes[2];
			if (container.copyData(child, bytes, 2) < 0)
				return 0;

			index = READ_BE_UINT16(bytes);
		}

		// The index is a number of 16 bits, counted from 1
		const int16 place = (int16)index;
		ModernTrack *spriteTrack = spriteTrackOf(track);
		if (!spriteTrack || place < 1)
			return 0;

		return static_cast<SpriteMediaHandler *>(spriteTrack->handler())->spriteIdAt((uint)(place - 1));
	}

	return _target.objectId;
}

WiredContext::WiredContext(WiredEngine &engine, const WiredEvent *event, const WiredTarget &target) : _engine(engine), _event(event), _target(target) {
}

StandardController &WiredContext::controller() {
	return *movie().wiredController();
}

void WiredContext::boxMayHaveChanged(const Common::Rect &before) {
	ModernMovie &own = movie();

	// The movie goes back to where its box was, then the controller learns that the movie changed and the
	// movie is tasked
	Common::Rect box = own.box();
	if (box.left != before.left || box.top != before.top) {
		box.translate(before.left - box.left, before.top - box.top);
		own.setBox(box);
	}

	controller().movieChanged();
	own.taskMovie(0);
}

} // End of namespace QuickTimeModern
