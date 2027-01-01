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

#include "video/quicktime/legacy/media.h"

#include "common/util.h"

#include "video/quicktime/legacy/music.h"
#include "video/quicktime/legacy/sound.h"
#include "video/quicktime/legacy/video.h"

namespace QuickTimeLegacy {

static const PlayerStep kTaskOrder[] = {
	{kPlayerVideo, false}, {kPlayerText, false}, {kPlayerMpeg, false}, {kPlayerSprite, false}, {kPlayerMusic, false}, {kPlayerSound, true}
};
static const PlayerStep kSetActiveOrder[] = {{kPlayerMpeg, false}, {kPlayerMusic, false}, {kPlayerSound, false}};
static const PlayerStep kRestartOrder[] = {{kPlayerVideo, false}, {kPlayerMpeg, false}, {kPlayerSound, false}, {kPlayerMusic, false}};
static const PlayerStep kPrerollOrder[] = {{kPlayerSound, false}, {kPlayerMusic, false}};
static const PlayerStep kVolumeOrder[] = {{kPlayerSound, false}, {kPlayerMusic, false}, {kPlayerMpeg, false}};
static const PlayerStep kActiveSegmentOrder[] = {{kPlayerMusic, false}, {kPlayerSound, false}};
static const PlayerStep kPlayHintsOrder[] = {{kPlayerMpeg, false}, {kPlayerMusic, false}, {kPlayerSound, false}, {kPlayerVideo, false}};
static const PlayerStep kStatusOrder[] = {
	{kPlayerMpeg, false}, {kPlayerMusic, false}, {kPlayerSound, false}, {kPlayerText, false}, {kPlayerSprite, false}, {kPlayerVideo, false}
};
static const PlayerStep kDataSizeOrder[] = {
	{kPlayerVideo, false}, {kPlayerSound, false}, {kPlayerMusic, false}, {kPlayerText, false}, {kPlayerSprite, false}, {kPlayerMpeg, false}
};
static const PlayerStep kInvalidateOrder[] = {{kPlayerVideo, false}, {kPlayerText, false}, {kPlayerSprite, false}, {kPlayerMpeg, false}};

#define STEPS(table) steps = table; count = ARRAYSIZE(table); break

const PlayerStep *playerSteps(MovieOperation operation, uint &count) {
	const PlayerStep *steps = nullptr;
	count = 0;
	switch (operation) {
	case kOpTask:
		STEPS(kTaskOrder);
	case kOpSetActive:
		STEPS(kSetActiveOrder);
	case kOpRestart:
		STEPS(kRestartOrder);
	case kOpPreroll:
		STEPS(kPrerollOrder);
	case kOpVolume:
		STEPS(kVolumeOrder);
	case kOpActiveSegment:
		STEPS(kActiveSegmentOrder);
	case kOpPlayHints:
		STEPS(kPlayHintsOrder);
	case kOpStatus:
		STEPS(kStatusOrder);
	case kOpDataSize:
		STEPS(kDataSizeOrder);
	case kOpInvalidate:
		STEPS(kInvalidateOrder);
	default:
		break;
	}
	return steps;
}

#undef STEPS

PlayerKind playerKindOf(QuickTime::MediaKind kind, Version version) {
	switch (kind) {
	case QuickTime::kMediaVideo:
		return kPlayerVideo;
	case QuickTime::kMediaSound:
		return kPlayerSound;
	case QuickTime::kMediaText:
		return version >= QuickTime::kVersion2_01 ? kPlayerText : kPlayerKindCount;
	case QuickTime::kMediaSprite:
		return version >= QuickTime::kVersion2_12 ? kPlayerSprite : kPlayerKindCount;
	case QuickTime::kMediaMpeg:
		return version >= QuickTime::kVersion2_01 ? kPlayerMpeg : kPlayerKindCount;
	case QuickTime::kMediaMusic:
		return version >= QuickTime::kVersion2_01 ? kPlayerMusic : kPlayerKindCount;
	default:
		return kPlayerKindCount;
	}
}

MediaPlayer *createMediaPlayer(PlayerKind kind, MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track) {
	switch (kind) {
	case kPlayerVideo:
		return createVideoMedia(host, movie, track);
	case kPlayerSound:
		return createSoundMedia(host, movie, track);
	case kPlayerMusic:
		return createMusicMedia(host, movie, track, nullptr);
	default:
		return nullptr;
	}
}

} // End of namespace QuickTimeLegacy
