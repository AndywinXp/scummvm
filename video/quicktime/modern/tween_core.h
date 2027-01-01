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

#ifndef VIDEO_QUICKTIME_MODERN_TWEEN_CORE_H
#define VIDEO_QUICKTIME_MODERN_TWEEN_CORE_H

#include "common/ptr.h"

#include "video/quicktime/modern/tween_types.h"

namespace QuickTimeModern {

/**
 * The percent of the way that a tween is at a time: how long it has run as a
 * part of its duration, a 16.16 number from 0 to 1 whose last four bits are
 * clear. A time before the start is 0 and a time at or past the end is 1.
 */
QuickTime::Fixed tweenPercent(QuickTime::TimeValue elapsed, QuickTime::TimeValue duration);

/**
 * A tween: the value of something that changes with time, described by a
 * 'twen' atom of a tween sample (QTNewTween and QTDoTween).
 *
 * The atom names the kind of value ('twnt'), when the tween starts ('twst', a
 * time of the sample) and how long it lasts ('twdu'), and holds the data of the
 * motion ('data'): the value at the start and the one at the end, or what a kind
 * of its own needs. At a time the tween answers the value for the part of its
 * duration that has passed. Two refinements exist. A tween may be a sequence:
 * the atom holds entries ('seqe') that each end at a percent of the whole and
 * name a tween atom and a data atom to use up to there, the percent being then
 * counted inside the entry. And a tween may take its time from another tween
 * ('intr'), which answers the time that this one runs on.
 *
 * A tween reads the atoms as it needs them, so the container must outlive it.
 */
class Tween {
public:
	typedef QuickTime::AtomContainer::Atom Atom;

	/**
	 * @param container  The atoms of the sample.
	 */
	Tween(const QuickTime::AtomContainer &container, QuickTime::Version version);
	~Tween();

	/**
	 * Set the tween up from its atom (QTNewTween).
	 *
	 * @param tweenAtom  The 'twen' atom.
	 * @param maxTime    How long the tween lasts when that is not the 'twdu' atom's
	 *                   business: a duration of the caller (0 leaves the atom's).
	 * @return kNoErr, or kParamErr for an atom without a kind of value or one that
	 *         the sequence entries do not match
	 */
	QuickTime::ComponentResult init(Atom tweenAtom, QuickTime::TimeValue maxTime);

	/**
	 * The value at a moment of the tween (QTDoTween).
	 *
	 * @param atTime  The time since the start of the sample, in its time scale.
	 * @param output  Receives the value; empty for a kind of value that is not
	 *                made.
	 */
	QuickTime::ComponentResult doTween(QuickTime::TimeValue atTime, TweenOutput &output);

	/** The kind of value: a TweenType. */
	uint32 type() const { return _type; }

	QuickTime::TimeValue startTime() const { return _startTime; }
	QuickTime::TimeValue duration() const { return _duration; }

private:
	const QuickTime::AtomContainer &_container;
	QuickTime::Version _version;
	uint32 _type;
	Atom _rootTweenAtom;
	Atom _tweenAtom;
	Atom _dataAtom;
	Atom _sequenceAtom;
	QuickTime::TimeValue _startTime;
	QuickTime::TimeValue _duration;
	Common::ScopedPtr<Tweener> _tweener;
	QuickTime::Fixed _sequenceLowerPercent;
	QuickTime::Fixed _sequenceUpperPercent;
	Common::ScopedPtr<Tween> _timeTween;
	TweenOutput _timeResult;
	QuickTime::Fixed _timeScale;
	QuickTime::TimeValue _timeOffset;
	int32 _currentInterpolationId;

	QuickTime::ComponentResult findSequenceEntry(QuickTime::Fixed percent, Atom &tweenAtom, Atom &dataAtom);
	QuickTime::ComponentResult setCurrentAtoms(Atom tweenAtom, Atom dataAtom, QuickTime::TimeValue maxTime, bool initialize);
	QuickTime::ComponentResult makeTimeTween(Atom tweenAtom, int32 previousId);
	QuickTime::ComponentResult makeValue(Atom dataAtom, QuickTime::Fixed percent, TweenOutput &output);
};

} // End of namespace QuickTimeModern

#endif
