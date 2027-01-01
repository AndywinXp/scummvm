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

#include "video/quicktime/modern/errors.h"

#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_actions_track.h"
#include "video/quicktime/modern/wired_operands.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

enum TrackOperand {
	kOperandTrackVolume = 2048,
	kOperandTrackBalance = 2049,
	kOperandTrackEnabled = 2050,
	kOperandTrackLayer = 2051,
	kOperandTrackWidth = 2052,
	kOperandTrackHeight = 2053,
	kOperandTrackDuration = 2054,    // 5.02
	kOperandTrackName = 2055,        // 5.02
	kOperandTrackId = 2056,          // 5.02
	kOperandTrackIdleFrequency = 2057, // 5.02
	kOperandTrackBass = 2058,        // 5.02
	kOperandTrackTreble = 2059       // 5.02
};

const QuickTime::OSType kTagUserDataName = MKTAG('n', 'a', 'm', 'e');

// The name of a track: the first 'name' item of its user data, up to the first 0; empty for a track
// that has none
Common::String trackName(const ModernTrack &track) {
	const Common::Array<QuickTime::UserDataItem> &items = track.trackInfo().userData;
	for (uint i = 0; i < items.size(); i++) {
		if (items[i].type != kTagUserDataName)
			continue;

		uint length = 0;
		while (length < items[i].data.size() && items[i].data[length])
			length++;

		return length ? Common::String((const char *)items[i].data.data(), length) : Common::String();
	}

	return Common::String();
}

// The provider of the operands of a track
class TrackOperands : public WiredOperandProvider {
public:
	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		ModernTrack *track = context.resolveTrack(actions, valueAtom);
		if (!track)
			return kTrackNotInMovie;

		switch (operand) {
		case kOperandTrackVolume:
			value.number = (float)(int32)track->volume();
			return QuickTime::kNoErr;
		case kOperandTrackBalance:
			value.number = (float)(int32)track->balance();
			return QuickTime::kNoErr;
		case kOperandTrackEnabled:
			value.number = track->enabled() ? 1.0f : 0.0f;
			return QuickTime::kNoErr;
		case kOperandTrackLayer:
			value.number = (float)(int32)track->layer();
			return QuickTime::kNoErr;
		case kOperandTrackWidth:
			value.number = (float)((double)track->width() / 65536.0);
			return QuickTime::kNoErr;
		case kOperandTrackHeight:
			value.number = (float)((double)track->height() / 65536.0);
			return QuickTime::kNoErr;
		case kOperandTrackDuration:
			value.number = (float)track->duration();
			return QuickTime::kNoErr;
		case kOperandTrackName:
			value.isText = true;
			value.text = trackName(*track);
			value.number = wiredTextToNumber(value.text);
			return QuickTime::kNoErr;
		case kOperandTrackId:
			value.number = (float)(int32)track->id();
			return QuickTime::kNoErr;
		case kOperandTrackIdleFrequency: {
			// A handler that has no such information answers its error as it is
			int32 frequency = 0;
			const ComponentResult result = wiredTrackIdleFrequency(*track, frequency);
			if (result != QuickTime::kNoErr)
				return result;

			value.number = (float)frequency;
			return QuickTime::kNoErr;
		}
		case kOperandTrackBass:
		case kOperandTrackTreble: {
			int16 bass = 0;
			int16 treble = 0;
			const ComponentResult result = wiredTrackBassAndTreble(*track, bass, treble);
			value.number = (float)(int32)(operand == kOperandTrackBass ? bass : treble);
			return result;
		}
		default:
			return QuickTime::kNoErr;
		}
	}
};

} // End of anonymous namespace

void createWiredTrackOperands(WiredEngine &engine) {
	TrackOperands *operands = new TrackOperands();
	engine.adoptOperandProvider(operands);
	engine.registerOperands(kOperandTrackVolume, kOperandTrackTreble, operands);
}

} // End of namespace QuickTimeModern
