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

#include "video/quicktime/modern/text_scroll.h"

#include "common/util.h"

#include "video/quicktime/modern/text_sample.h"

namespace QuickTimeModern {

namespace {

// Where the text is when the scroll starts and when it is done, and how long the first part of the
// scroll takes
struct Leg {
	int32 initial;
	int32 final;
	int32 segment;
};

// A vertical scroll: the text moves between the edges of the box
Leg verticalLeg(const TextScrollInput &input, uint32 mode, int32 span, int32 delay) {
	const int32 box = input.visibleExtent;
	const int32 extent = input.textExtent;
	Leg leg;

	switch (mode) {
	case kTextScrollIn:
		// In: from below the box to the place where the last line is at the bottom, or the first at
		// the top for a short text
		leg.initial = input.reverse ? -extent : box;
		if (input.reverse)
			leg.final = input.continuous ? 0 : MAX<int32>(box - extent, 0);
		else
			leg.final = input.continuous ? box - extent : MIN<int32>(box - extent, 0);

		leg.segment = delay ? span : input.sampleDuration;
		break;
	case kTextScrollOut:
		// Out: from where the text is to beyond the edge of the box
		leg.initial = input.reverse ? box - extent : 0;
		leg.final = input.reverse ? box : -extent;
		leg.segment = 0;
		break;
	default:
		// Both: through the box from one side to the other
		leg.initial = input.reverse ? -extent : box;
		leg.final = input.reverse ? box : -extent;
		leg.segment = delay ? span / 2 : input.sampleDuration;
		break;
	}

	return leg;
}

// A sideways scroll: the same, with the left and right edges; the justification decides which edge
// the text starts from
Leg sidewaysLeg(const TextScrollInput &input, uint32 mode, int32 span, int32 delay) {
	const int32 box = input.visibleExtent;
	const int32 extent = input.textExtent;
	const bool reverse = input.reverse;
	Leg leg;
	leg.initial = 0;
	leg.final = 0;
	leg.segment = 0;

	switch (mode) {
	case kTextScrollIn:
		switch (input.justification) {
		case kTextJustifyLeft:
		case kTextJustifyLeftOrDefault:
		case kTextJustifyRight: {
			// Text that is aligned to the right comes in as the left aligned text does when it is
			// reversed, and the other way round
			const bool fromRight = (input.justification == kTextJustifyRight) == reverse;
			leg.initial = fromRight ? box : -extent;
			if (fromRight)
				leg.final = input.continuous ? box - extent : MIN<int32>(box - extent, 0);
			else
				leg.final = input.continuous ? 0 : MAX<int32>(box - extent, 0);

			break;
		}
		case kTextJustifyCenter:
			leg.initial = reverse ? -extent : box;
			leg.final = (box - extent) / 2;
			break;
		default:
			break;
		}

		leg.segment = delay ? span : input.sampleDuration;
		break;
	case kTextScrollOut:
		switch (input.justification) {
		case kTextJustifyLeft:
		case kTextJustifyLeftOrDefault:
			leg.initial = reverse ? box - extent : 0;
			leg.final = reverse ? box : -extent;
			break;
		case kTextJustifyRight:
			leg.initial = reverse ? 0 : box - extent;
			leg.final = reverse ? -extent : box;
			break;
		case kTextJustifyCenter:
			leg.initial = (box - extent) / 2;
			leg.final = reverse ? box : -extent;
			break;
		default:
			break;
		}

		leg.segment = 0;
		break;
	default:
		switch (input.justification) {
		case kTextJustifyLeft:
		case kTextJustifyLeftOrDefault:
		case kTextJustifyCenter:
			leg.initial = reverse ? -extent : box;
			leg.final = reverse ? box : -extent;
			break;
		case kTextJustifyRight:
			leg.initial = reverse ? box : -extent;
			leg.final = reverse ? -extent : box;
			break;
		default:
			break;
		}

		leg.segment = delay ? span / 2 : input.sampleDuration;
		break;
	}

	return leg;
}

} // End of anonymous namespace

int32 textScrollOffset(const TextScrollInput &input) {
	const uint32 mode = input.displayFlags & kTextScrollMask;
	if (!mode)
		return 0;

	// The time that the scroll runs is what is left of the sample after the delay, less one tick
	const int32 span = input.sampleDuration - input.delay - 1;

	int32 delay = input.delay;
	if (delay >= 0) {
		if (input.sampleDuration < delay)
			delay = input.sampleDuration;
	} else {
		delay = 0;
	}

	const Leg leg = input.sideways ? sidewaysLeg(input, mode, span, delay) : verticalLeg(input, mode, span, delay);
	const int32 distance = leg.final - leg.initial;

	if (span <= 0) {
		// A sample that is too short to scroll: both stops at once, or the middle
		if (mode == (kTextScrollIn | kTextScrollOut))
			return leg.initial + distance / 2;

		return mode == kTextScrollIn ? leg.final : leg.initial;
	}

	// The part of the scroll that has run: the text waits at the end of the first part for the
	// delay
	int32 run = input.elapsed;
	if (leg.segment <= input.elapsed)
		run = (delay + leg.segment >= input.elapsed) ? leg.segment : input.elapsed - delay;

	return leg.initial + (int32)((int64)run * distance / span);
}

} // End of namespace QuickTimeModern
