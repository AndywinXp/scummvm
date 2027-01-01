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

#ifndef TEST_VIDEO_QUICKTIME_DECODER_CORPUS_SURVEY_H
#define TEST_VIDEO_QUICKTIME_DECODER_CORPUS_SURVEY_H

// The movies of the corpus played through the decoder of each release, and what is compared: what the decoder says about the movie, the
// pictures it decodes, the pictures after a seek, the pictures of a movie that plays on a clock, and the sound. A difference that is
// understood does not fail the test; the table below says what it is.

#include "test/video/quicktime/decoder_corpus_support.h"
#include "video/quicktime/decoder.h"

namespace QuickTimeDecoderCorpusTest {

enum Check {
	kCheckOpen,
	kCheckInfo,
	kCheckFrames,
	kCheckPicture,
	kCheckSeek,
	kCheckPlay,
	kCheckAudio,
	kCheckCount
};

static const char *const kCheckNames[kCheckCount] = {"open", "information", "frames", "pictures", "seeks", "playing", "audio"};

/**
 * What differs from the original engine and is understood: the movies (a name
 * or a pattern), the releases (bit i is release i), the check and why.
 */
struct Known {
	const char *movie;
	uint releases;
	Check check;
	const char *cause;
};

static const uint kAllReleases = (1u << kReleaseCount) - 1;
static const uint kLegacyReleases = 7;
static const uint kModernReleases = 0x38;
static const uint kRelease212 = 1u << 2;
static const uint kRelease30 = 1u << 3;
static const uint kLaterReleases = 0x30; // 4.1.2 and 5.02

static const char *const kCauseDamagedKept =
	"the atom reader keeps what it can read of a damaged movie, the original refuses it";
static const char *const kCauseSearchRounded =
	"a sample that starts between two units of the time scale of the movie is listed at the unit before, and the search answers with its own start";
static const char *const kCauseSampleRounded =
	"a sample that starts between two units of the time scale of the movie is listed at the unit before, where the movie still shows the sample before";
static const char *const kCauseEditReplayed =
	"the search for the next sample does not go on into the second playing of the media by a later edit";
static const char *const kCauseShortSizes =
	"the table of the sizes of the samples is shorter than the table of their times: fewer frames are listed than the original has";
static const char *const kCauseKeyFrameOnScreen =
	"the codec draws a key frame onto what is on screen, as the original does (see the test of the backward seeks)";
static const char *const kCauseShortSample =
	"a sample shorter than its picture leaves the rest of the picture as the frame before it left it";
static const char *const kCauseNoDuration =
	"the samples have no duration, so all the frames start at the same time";
static const char *const kCauseLateStart =
	"the movie starts with the first frame that is asked for, a little after its sound channel, and the sound is not one of the starts of the original";
static const char *const kCause64Bit =
	"the original does not read 64 bit offsets, this library does";
static const char *const kCauseCrossedWhileTasked =
	"the time of the movie crosses the start of a frame while the movie is tasked, and the picture is still the one of the frame before";

static const char *const kCauseEmptyBox =
	"the box of the movie is empty in these releases: the original shows no picture, and there is nothing to play";
static const char *const kCauseNoHintHandler =
	"no handler for the type 'hint': the original refuses the movie, this library disables the track";
static const char *const kCauseAliasUnresolved =
	"an alias that cannot be resolved: the original refuses the movie, this library disables the track";
static const char *const kCauseFirstPictureLate =
	"the first picture comes after an empty edit: before it nothing is on screen, and the decoder starts with the first picture";
static const char *const kCauseGoesBlank =
	"the picture goes blank where an empty edit starts and no sample starts, so the list of frames has no frame there";
static const char *const kCauseTrackEnds =
	"the picture goes blank where its track ends and no sample starts, so the list of frames has no frame there";
static const char *const kCauseEditStarts =
	"the picture changes where an edit starts and no sample starts, so the list of frames has no frame there";

static const Known kKnown[] = {
	// The movies that one engine opens and the other refuses
	{"composition/matrix_*", kLegacyReleases, kCheckOpen, kCauseEmptyBox},
	{"robustness/child_larger_than_parent.mov", kAllReleases, kCheckOpen, kCauseDamagedKept},
	{"robustness/moov_size_overflow.mov", kAllReleases, kCheckOpen, kCauseDamagedKept},
	{"robustness/truncated_inside_moov.mov", kAllReleases, kCheckOpen, kCauseDamagedKept},
	{"robustness/truncated_moov_first_60pct.mov", kAllReleases, kCheckOpen, kCauseDamagedKept},
	{"robustness/stsz_count_too_large.mov", kModernReleases, kCheckOpen, kCauseDamagedKept},
	{"structure/co64_offsets.mov", kLegacyReleases | kRelease30, kCheckOpen, kCause64Bit},
	{"structure/layout_mdat64.mov", kLegacyReleases | kRelease30, kCheckOpen, kCause64Bit},
	{"structure/layout_cmov_zlib.mov", kLegacyReleases, kCheckOpen, "the original does not read a compressed movie atom, this library does"},
	{"handlers/hint_track_rtp.mov", kModernReleases, kCheckOpen, kCauseNoHintHandler},
	{"structure/ext_dataref_alias.mov", kLaterReleases, kCheckOpen, kCauseAliasUnresolved},
	{"robustness/edit_media_time_beyond_end.mov", kModernReleases, kCheckOpen, "no sample of the movie is ever shown, so it has no frame and no sound to play"},
	{"robustness/mvhd_timescale_zero.mov", kModernReleases, kCheckOpen, "the atom reader refuses a movie time scale of 0, the original keeps the movie"},
	{"robustness/no_tracks.mov", kModernReleases, kCheckOpen, "the movie has no track, so there is nothing to play"},

	{"video_codecs/cvid_*", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"video_codecs/h263_*", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"video_codecs/jpeg_*", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"video_codecs/mjpa_*", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"video_codecs/msvc_16bit_*", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"video_codecs/rpza_ntsc_23976.mov", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"video_codecs/svq1.mov", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"video_codecs/yuv2.mov", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"real_content/real_cvid_*", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"real_content/real_jpeg_*", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"handlers/tmcd_dropframe_2997.mov", kModernReleases, kCheckInfo, kCauseSearchRounded},
	{"structure/edit_reorder.mov", kModernReleases, kCheckInfo, kCauseEditReplayed},
	{"structure/edit_many_segments.mov", kModernReleases, kCheckInfo, kCauseEditReplayed},
	{"structure/edit_reorder.mov", kModernReleases, kCheckFrames, kCauseEditReplayed},
	{"structure/edit_many_segments.mov", kModernReleases, kCheckFrames, kCauseEditReplayed},
	{"robustness/stsz_count_mismatch.mov", kModernReleases, kCheckInfo, kCauseShortSizes},
	{"robustness/stsz_count_mismatch.mov", kModernReleases, kCheckFrames, kCauseShortSizes},

	// The pictures: where the picture changes without a sample that starts, the list of frames has no frame
	{"structure/edit_empty_start.mov", kAllReleases, kCheckPicture, kCauseFirstPictureLate},
	{"structure/edit_empty_middle.mov", kAllReleases, kCheckPicture, kCauseGoesBlank},
	{"structure/alternate_group_audio_langs.mov", kAllReleases, kCheckPicture, kCauseTrackEnds},
	{"structure/edit_rate_zero_freeze.mov", kModernReleases, kCheckPicture, kCauseEditStarts},
	{"structure/edit_reorder.mov", kModernReleases, kCheckPicture, kCauseEditReplayed},
	{"structure/edit_many_segments.mov", kModernReleases, kCheckPicture, kCauseEditReplayed},
	{"video_codecs/cvid_*", kModernReleases, kCheckPicture, kCauseSampleRounded},
	{"video_codecs/jpeg_*", kModernReleases, kCheckPicture, kCauseSampleRounded},
	{"video_codecs/msvc_16bit_*", kModernReleases, kCheckPicture, kCauseSampleRounded},
	{"video_codecs/rpza_ntsc_23976.mov", kModernReleases, kCheckPicture, kCauseSampleRounded},
	{"video_codecs/yuv2.mov", kModernReleases, kCheckPicture, kCauseSampleRounded},
	{"robustness/stsz_count_mismatch.mov", kModernReleases, kCheckPicture, kCauseShortSizes},
	{"robustness/stts_duration_zero.mov", kModernReleases, kCheckPicture, kCauseNoDuration},

	// Seeking and playing: what a frame shows depends on what was decoded before it
	{"robustness/short_raw_samples.mov", kAllReleases, kCheckSeek, kCauseShortSample},
	{"robustness/short_raw_samples.mov", kAllReleases, kCheckPlay, kCauseShortSample},
	{"video_codecs/rpza_*", kRelease212, kCheckSeek, kCauseKeyFrameOnScreen},
	{"video_codecs/rpza_*", kRelease212, kCheckPlay, kCauseKeyFrameOnScreen},
	{"real_content/real_rpza_ima4_22k.mov", kRelease212, kCheckSeek, kCauseKeyFrameOnScreen},
	{"real_content/real_rpza_ima4_22k.mov", kRelease212, kCheckPlay, kCauseKeyFrameOnScreen},
	{"robustness/stts_duration_zero.mov", kModernReleases, kCheckPlay, kCauseNoDuration},
	{"real_content/real_cvid_320x240_*", kModernReleases, kCheckPlay, kCauseSampleRounded},
	{"real_content/real_jpeg_*", kModernReleases, kCheckPlay, kCauseSampleRounded},
	{"real_content/*", kRelease30, kCheckPlay, kCauseCrossedWhileTasked},

	{"audio/*", kRelease30, kCheckAudio, kCauseLateStart},
	{"real_content/*", kRelease30, kCheckAudio, kCauseLateStart},
	{"real_content/real_jpeg_320x240_twos22k.mov", 1u << 5, kCheckAudio, "the original plays no sound for this movie, this library does"}
};

/** The numbers of one check in one release. */
struct Tally {
	uint compared;
	uint equal;
	uint understood;
	uint inherited; // Differences that the movie has too, before the decoder: another picture than the original's in the movie itself.
	uint different;
	uint skipped;   // Comparisons that could not be made, because the release does not have what they need.

	Tally() : compared(0), equal(0), understood(0), inherited(0), different(0), skipped(0) {}
};

class Findings {
public:
	explicit Findings(uint release) : _release(release) {
		for (uint i = 0; i < ARRAYSIZE(kKnown); i++)
			_understoodBy.push_back(0);
	}

	void compare(Check check, const Common::String &movie, bool same, const Common::String &what) {
		Tally &tally = _tallies[check];
		tally.compared++;
		if (same) {
			tally.equal++;
			return;
		}

		const int line = knownLine(check, movie);
		if (line >= 0) {
			tally.understood++;
			_understoodBy[line]++;
			return;
		}

		tally.different++;
		if (tally.different <= kMaxReported)
			_details[check] += Common::String::format("  %s: %s\n", movie.c_str(), what.c_str());
	}

	/** Something that is not a comparison went wrong. */
	void fail(Check check, const Common::String &movie, const Common::String &what) { compare(check, movie, false, what); }

	void skip(Check check, const Common::String &movie, const Common::String &why) {
		Tally &tally = _tallies[check];
		tally.skipped++;
		if (tally.skipped <= kMaxReported)
			_skipped[check] += Common::String::format("  %s: %s\n", movie.c_str(), why.c_str());
	}

	/**
	 * One thing compared that differs from the original in the movie as well:
	 * not the decoder's doing.
	 */
	void compareInherited(Check check, const Common::String &movie, const Common::String &what) {
		Tally &tally = _tallies[check];
		tally.compared++;
		tally.inherited++;
		if (tally.inherited <= kMaxReported)
			_inherited[check] += Common::String::format("  %s: %s\n", movie.c_str(), what.c_str());
	}

	const Tally &tally(Check check) const { return _tallies[check]; }
	const Common::String &details(Check check) const { return _details[check]; }
	const Common::String &inherited(Check check) const { return _inherited[check]; }
	const Common::String &skipped(Check check) const { return _skipped[check]; }

	/**
	 * What the understood differences were, a line for each cause that was met.
	 */
	Common::String causes() const {
		Common::String text;
		for (uint i = 0; i < _understoodBy.size(); i++) {
			if (_understoodBy[i])
				text += Common::String::format("  %u of %s (%s): %s\n", _understoodBy[i], kKnown[i].movie, kCheckNames[kKnown[i].check], kKnown[i].cause);
		}

		return text;
	}

	/** The table of the numbers, a line for each check. */
	Common::String table() const {
		Common::String text;
		for (uint c = 0; c < kCheckCount; c++) {
			const Tally &t = _tallies[c];
			text += Common::String::format("  %-12s %6u compared %6u equal %5u understood %5u inherited %4u different %4u skipped\n", kCheckNames[c],
				t.compared, t.equal, t.understood, t.inherited, t.different, t.skipped);
		}

		return text;
	}

private:
	static const uint kMaxReported = 60;

	int knownLine(Check check, const Common::String &movie) const {
		for (uint i = 0; i < ARRAYSIZE(kKnown); i++) {
			if (kKnown[i].check == check && (kKnown[i].releases & (1u << _release)) && (movie == kKnown[i].movie || movie.matchString(kKnown[i].movie)))
				return (int)i;
		}

		return -1;
	}

	uint _release;
	Tally _tallies[kCheckCount];
	Common::String _details[kCheckCount];
	Common::String _inherited[kCheckCount];
	Common::String _skipped[kCheckCount];
	Common::Array<uint> _understoodBy;
};

} // End of namespace QuickTimeDecoderCorpusTest

#endif
