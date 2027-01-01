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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/decoder_corpus_movie.h"

#ifdef MACOSX
#include <malloc/malloc.h>
#endif

// What an engine does with several movies and with runtimes that come and go, with the movies of
// the corpus: two movies in one runtime at once, a movie that is refused, runtimes made and
// destroyed again and again, and the pictures that the original gave for a movie that is played
// backwards by seeking. QUICKTIME_TEST_MOVIES names the corpus; without it the tests pass at once.

namespace QuickTimeDecoderCorpusSharedTest {

/** A stream over bytes that counts how often it is deleted. */
class CountedStream : public Common::MemoryReadStream {
public:
	CountedStream(const Common::Array<byte> &bytes, int *deleted) : Common::MemoryReadStream(bytes.data(), bytes.size()), _deleted(deleted) {}
	~CountedStream() override { ++*_deleted; }

private:
	int *_deleted;
};

/**
 * The bytes of a movie of the corpus; empty when the corpus is not there or the
 * movie is not in it.
 */
inline Common::Array<byte> readMovie(const char *name) {
	Common::Array<byte> bytes;
	const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
	if (!corpus.empty())
		QuickTimeAtomsFiles::readWholeFile(corpus + "/" + name, bytes);

	return bytes;
}

/**
 * The pictures of every frame of a movie played in order by a decoder, as
 * numbers.
 */
inline Common::Array<uint64> playAll(QuickTime::Decoder &decoder, uint cap) {
	Common::Array<uint64> hashes;
	while (!decoder.endOfVideo() && hashes.size() < cap) {
		const Graphics::Surface *frame = decoder.decodeNextFrame();
		if (!frame)
			break;

		hashes.push_back(QuickTimeDecoderCorpusTest::hashPicture(*frame));
	}

	return hashes;
}

/**
 * The MD5 of the PPM that the original engine wrote for a picture of an indexed display: P6, the
 * size, 255, then red, green and blue of the palette entry of each pixel.
 */
inline Common::String indexedDigest(const Graphics::Surface &surface, const byte *palette) {
	Common::Array<byte> ppm;
	const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
	for (uint i = 0; i < header.size(); i++)
		ppm.push_back((byte)header[i]);

	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			const byte index = *(const byte *)surface.getBasePtr(x, y);
			ppm.push_back(palette[index * 3]);
			ppm.push_back(palette[index * 3 + 1]);
			ppm.push_back(palette[index * 3 + 2]);
		}
	}

	Common::MemoryReadStream stream(ppm.data(), ppm.size());
	return Common::computeStreamMD5AsString(stream);
}

/**
 * How a movie played on the clock: how many of its frames were shown, and how
 * far from their times the first and the last of them came.
 */
struct PlayedOnTime {
	uint frames;
	uint shown;
	int32 earliest;
	int32 latest;

	PlayedOnTime() : frames(0), shown(0), earliest(0), latest(0) {}
};

/**
 * Plays a movie to its end the way an engine does, every 10 milliseconds, with
 * the device taking the sound as time passes.
 */
inline PlayedOnTime playOnTime(QuickTimeDecoderCorpusTest::World &world, QuickTime::Runtime *runtime, const Common::Array<byte> &file) {
	using namespace QuickTimeDecoderCorpusTest;

	PlayedOnTime result;
	QuickTime::Decoder decoder(runtime);
	if (!decoder.loadStream(makeStream(file)))
		return result;

	Common::Array<int32> times;
	bool forwardOnly = true;
	listTimes(decoder.movie(), false, times, forwardOnly);
	result.frames = decoder.getFrameCount();
	const int32 scale = decoder.movie()->timeScale();
	const uint32 limit = millisecondsOf(decoder.movie()->duration(), scale) + 1500;

	decoder.start();
	for (uint32 elapsed = 0; elapsed < limit && !decoder.endOfVideo(); elapsed += 10) {
		if (decoder.needsUpdate() && decoder.decodeNextFrame()) {
			const int frame = decoder.getCurFrame();
			if (frame >= 0 && (uint)frame < times.size()) {
				const int32 off = (int32)elapsed - (int32)millisecondsOf(times[frame], scale);
				result.earliest = MIN(result.earliest, off);
				result.latest = MAX(result.latest, off);
			}

			result.shown++;
		}

		world.os->advance(10);
	}

	decoder.stop();
	return result;
}

#ifdef MACOSX
static uint64 heapBytes() {
	malloc_statistics_t statistics;
	malloc_zone_statistics(nullptr, &statistics);
	return statistics.size_in_use;
}
#endif

/**
 * Bytes of the heap that are in use, for the platforms that can tell; 0 elsewhere, and where a
 * block that is freed stays counted (a sanitizer keeps it for a while): a run under a sanitizer
 * that finds leaks covers those.
 */
inline uint64 heapInUse() {
#ifdef MACOSX
	byte *block = new byte[1 << 20];
	block[0] = 1;
	const uint64 withBlock = heapBytes();
	delete[] block;
	const uint64 without = heapBytes();
	return without + (1 << 19) < withBlock ? without : 0;
#else
	return 0;
#endif
}

/**
 * The pictures that the original engine gave for the movie 'video_codecs/rpza_160x120.mov', of 30
 * frames of 160 by 120 pixels, as the movie is taken from its last frame back to its first by
 * seeking, a frame at a time: output of the original engine of release 2.12 for the same movie. The
 * picture at the start is not the one that the original gives for a movie that has just been
 * opened: this codec draws a key frame onto what is on screen.
 */
static const char *const kBackwardsPictures[30] = {
	"faf4308a09fe3d9557e41fe2e12ba640", "92319a63ce439d32cfefc2a7154aee1f",
	"0ec065f4bc3a4c092b144348fc60d47b", "fcbed3855ca0a9b1411ce05b6ecf08c2",
	"b938dc9795857948ea8e676589446ca4", "5cec6104c5bebaf6cc738e62db94ddd6",
	"91a12dc9c0d18163245b7fd22a269cf0", "0f4d221f6782dce2276e89c36c2b2e22",
	"ece4e6c44a472942f0491dfb345d07b5", "638a1b01b4307b206d5ff05e13905254",
	"69ad6c599ebb1e58e1c4fd17aed5b51c", "25904cc157e18fe2b3e5b6cca95971fd",
	"45aabc10af9afba275a02a8a08198716", "fee69b62603a706a0d9306dcaa9c58cb",
	"d9ebbf6fa06862d9db771caed55ffe36", "b5075d4a99e2634afb1437e7533ff924",
	"bafe5de487cc21fd5a32a8c33cf3a95f", "05bc9d371176105d005bbc31cddf571d",
	"301145d007a7b987bab34ed1cb13615e", "784c44d395f3ca0c0cdeeaa539ef828c",
	"b07c6c8602b508a3389d33d49c652ec1", "492620eab37866e254c77ac10103bba0",
	"faff7885e544876bc1bf3ee2cb9ba69a", "1f5cd944855f66d710d336c8582fb28b",
	"6f3390a340f4bca42be8259fd24a4ddc", "2aff44520c7ec8154c5b57594e264310",
	"bd1ffacb8fdae3c00b8a73d03f847f95", "532a35d8a73618addbfe2c5d704adb3e",
	"7d3cef556d8c40cbb65f52a72618a392", "5e1c8d466aac726afed0bac23c0d440f"
};

} // End of namespace QuickTimeDecoderCorpusSharedTest

class QuickTimeDecoderCorpusSharedTestSuite : public CxxTest::TestSuite {
public:
	// Two movies that an engine plays side by side in one runtime: each gives the pictures and the
	// sound that it gives alone
	void test_two_movies_play_at_once_in_one_runtime() {
		using namespace QuickTimeDecoderCorpusTest;
		using namespace QuickTimeDecoderCorpusSharedTest;

		World world;
		const Common::Array<byte> silent = readMovie("video_depth/rle_24bit.mov");
		const Common::Array<byte> loud = readMovie("audio/snd_twos_stereo_22k.mov");
		if (silent.empty() || loud.empty())
			return;

		for (uint release = 0; release < kReleaseCount; release++) {
			RuntimeOwner owner(world.os, release);

			// What each of them gives when it is alone
			Common::Array<uint64> aloneSilent, aloneLoud;
			{
				QuickTime::Decoder decoder(owner.runtime());
				TSM_ASSERT(releaseAt(release).name, decoder.loadStream(makeStream(silent)));
				aloneSilent = playAll(decoder, kMaxFrames);
			}
			{
				QuickTime::Decoder decoder(owner.runtime());
				TSM_ASSERT(releaseAt(release).name, decoder.loadStream(makeStream(loud)));
				aloneLoud = playAll(decoder, kMaxFrames);
			}

			TSM_ASSERT(releaseAt(release).name, !aloneSilent.empty() && !aloneLoud.empty());

			// Both are open at once and their frames are taken by turns
			QuickTime::Decoder first(owner.runtime());
			QuickTime::Decoder second(owner.runtime());
			TSM_ASSERT(releaseAt(release).name, first.loadStream(makeStream(silent)) && second.loadStream(makeStream(loud)));
			TSM_ASSERT_EQUALS(releaseAt(release).name, first.getFrameCount(), aloneSilent.size());
			TSM_ASSERT_EQUALS(releaseAt(release).name, second.getFrameCount(), aloneLoud.size());

			Common::Array<uint64> byTurnsSilent, byTurnsLoud;
			while (!first.endOfVideo() || !second.endOfVideo()) {
				const Graphics::Surface *frame = first.endOfVideo() ? nullptr : first.decodeNextFrame();
				if (frame)
					byTurnsSilent.push_back(hashPicture(*frame));

				frame = second.endOfVideo() ? nullptr : second.decodeNextFrame();
				if (frame)
					byTurnsLoud.push_back(hashPicture(*frame));
			}

			TSM_ASSERT(releaseAt(release).name, byTurnsSilent == aloneSilent);
			TSM_ASSERT(releaseAt(release).name, byTurnsLoud == aloneLoud);
			first.close();
			second.close();

			// Played on the clock together, the movie with sound is over when it is, and the other
			// one gives all its frames
			QuickTime::Decoder playing(owner.runtime());
			QuickTime::Decoder beside(owner.runtime());
			TSM_ASSERT(releaseAt(release).name, playing.loadStream(makeStream(loud)) && beside.loadStream(makeStream(silent)));
			playing.start();
			beside.start();

			uint shown = 0;
			uint32 elapsed = 0;
			for (; elapsed < 6000 && !(playing.endOfVideo() && beside.endOfVideo()); elapsed += 10) {
				if (playing.needsUpdate())
					playing.decodeNextFrame();

				if (beside.needsUpdate() && beside.decodeNextFrame())
					shown++;

				world.os->advance(10);
			}

			TSM_ASSERT_EQUALS(releaseAt(release).name, shown, aloneSilent.size());
			TSM_ASSERT(releaseAt(release).name, playing.endOfVideo() && beside.endOfVideo());
			TSM_ASSERT(releaseAt(release).name, elapsed < 5000);
		}
	}

	// An engine plays one movie after the other in the same runtime: what the first one leaves
	// behind does not matter to the next
	void test_a_movie_after_another_one_plays_on_time() {
		using namespace QuickTimeDecoderCorpusTest;
		using namespace QuickTimeDecoderCorpusSharedTest;

		World world;
		const char *names[] = {"audio/snd_twos_stereo_22k.mov", "audio/snd_balance_left.mov", "handlers/tween_volume_fade_in.mov",
			"structure/chunk_all_in_one.mov", "real_content/real_rle16_sowt22k.mov"};
		Common::Array<byte> files[ARRAYSIZE(names)];
		for (uint i = 0; i < ARRAYSIZE(names); i++) {
			files[i] = readMovie(names[i]);
			if (files[i].empty())
				return;
		}

		Common::String report;
		for (uint release = 0; release < kReleaseCount; release++) {
			RuntimeOwner owner(world.os, release);
			for (uint i = 0; i < ARRAYSIZE(names); i++) {
				const PlayedOnTime played = playOnTime(world, owner.runtime(), files[i]);
				if (played.shown != played.frames || played.earliest < -30 || played.latest > 40)
					report += Common::String::format("  release %s, the movie %u (%s): %u of %u frames shown, %d to %d ms from their time\n",
						releaseAt(release).name, i + 1, names[i], played.shown, played.frames, played.earliest, played.latest);
			}
		}

		if (!report.empty())
			TS_FAIL(("movies that do not play on time after another one:\n" + report).c_str());
	}

	// The displays of 8, 4, 2 and 1 bits: the frames hold palette indices, and the palette comes
	// with the first one
	void test_indexed_displays_give_the_pictures_of_the_original() {
		using namespace QuickTimeDecoderCorpusTest;
		using namespace QuickTimeDecoderCorpusSharedTest;

		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR");
		if (corpus.empty() || references.empty())
			return;

		World world;
		Common::String report;
		uint inheritedCount = 0, differentCount = 0;
		for (uint release = 0; release < kReleaseCount; release++) {
			Results results;
			if (!results.read(references, releaseAt(release).tag))
				continue;

			Common::Array<Common::String> names;
			listMovies(Common::FSNode(Common::Path(corpus + "/video_depth", '/')), "video_depth/", names);
			uint compared = 0, equal = 0;

			for (uint n = 0; n < names.size(); n++) {
				const MovieResults *reference = results.find(names[n]);
				Common::Array<byte> file;
				if (!reference || !QuickTimeAtomsFiles::readWholeFile(corpus + "/" + names[n], file))
					continue;

				for (uint r = 0; r < reference->frames.size(); r++) {
					const FrameRow &row = reference->frames[r];
					if (!row.hasPicture() || (row.depth != 8 && row.depth != 4 && row.depth != 2 && row.depth != 1))
						continue;

					RuntimeOwner owner(world.os, release, row.depth);
					QuickTime::Decoder decoder(owner.runtime());
					if (!decoder.loadStream(makeStream(file)))
						continue;

					if (row.movieTime != 0)
						decoder.seek(Audio::Timestamp(0, row.movieTime, row.timeScale));

					const Graphics::Surface *frame = decoder.decodeNextFrame();
					if (!frame || frame->format.bytesPerPixel != 1 || !decoder.hasDirtyPalette()) {
						report += Common::String::format("  release %s, %s at depth %u: %s\n", releaseAt(release).name, names[n].c_str(), row.depth,
							!frame ? "no picture" : frame->format.bytesPerPixel != 1 ? "the frame has no palette indices" : "no palette with the first frame");
						continue;
					}

					compared++;
					const Common::String digest = indexedDigest(*frame, decoder.getPalette());
					if (digest == row.md5) {
						equal++;
						continue;
					}

					// Where the movie draws the same picture without the decoder, it is not the
					// decoder's
					Common::MemoryReadStream stream(file.data(), file.size());
					QuickTime::Movie *movie = owner.runtime()->openMovie(&stream, DisposeAfterUse::NO);
					Common::String own;
					if (movie) {
						movie->setCurrentTime(row.movieTime);
						const Graphics::Surface *surface = movie->render();
						if (surface && movie->palette())
							own = indexedDigest(*surface, movie->palette());

						owner.runtime()->closeMovie(movie);
					}

					const bool inherited = own == digest;
					(inherited ? inheritedCount : differentCount)++;
					report += Common::String::format("  release %s, %s at depth %u time %d: another picture%s\n", releaseAt(release).name,
						names[n].c_str(), row.depth, row.movieTime, inherited ? " (the movie draws it too)" : "");
				}
			}

			report += Common::String::format("release %s: %u pictures of the displays of 8 bits and less compared, %u equal\n", releaseAt(release).name,
				compared, equal);
		}

		TS_WARN(report.c_str());
		TSM_ASSERT_EQUALS("pictures of the indexed displays that only the decoder gets wrong", differentCount, 0u);
	}

	// A stream that holds no movie, or one that the runtime opens and the decoder has nothing to
	// play of, is released by the decoder
	void test_a_movie_that_does_not_open_leaves_nothing_behind() {
		using namespace QuickTimeDecoderCorpusTest;
		using namespace QuickTimeDecoderCorpusSharedTest;

		World world;
		const Common::Array<byte> garbage = readMovie("robustness/garbage_bytes.mov");
		const Common::Array<byte> empty = readMovie("robustness/no_tracks.mov");
		const Common::Array<byte> good = readMovie("video_depth/rle_24bit.mov");
		if (garbage.empty() || empty.empty() || good.empty())
			return;

		for (uint release = 0; release < kReleaseCount; release++) {
			RuntimeOwner owner(world.os, release);
			int deleted = 0;

			const Common::Array<byte> refused[2] = {garbage, empty};
			for (uint i = 0; i < 2; i++) {
				QuickTime::Decoder decoder(owner.runtime());
				TSM_ASSERT(releaseAt(release).name, !decoder.loadStream(new CountedStream(refused[i], &deleted)));
				TSM_ASSERT_EQUALS(releaseAt(release).name, deleted, (int)i + 1);
				TSM_ASSERT(releaseAt(release).name, !decoder.movie() && !decoder.isVideoLoaded());
				TSM_ASSERT(releaseAt(release).name, !decoder.decodeNextFrame() && decoder.endOfVideo());

				// The runtime is the same as before for the next movie
				TSM_ASSERT(releaseAt(release).name, decoder.loadStream(makeStream(good)));
				TSM_ASSERT_EQUALS(releaseAt(release).name, deleted, (int)i + 1);
				TSM_ASSERT(releaseAt(release).name, decoder.decodeNextFrame() != nullptr);
			}

			// A stream that is not there is refused, and loading again after a refusal works
			QuickTime::Decoder decoder(owner.runtime());
			TSM_ASSERT(releaseAt(release).name, !decoder.loadStream(nullptr));
			TSM_ASSERT(releaseAt(release).name, decoder.loadStream(makeStream(good)) && !decoder.loadStream(new CountedStream(garbage, &deleted)));
			TSM_ASSERT_EQUALS(releaseAt(release).name, deleted, 3);
			TSM_ASSERT(releaseAt(release).name, !decoder.isVideoLoaded());
		}
	}

	// Runtimes that are made, used and destroyed again and again give the same pictures every time
	// and do not keep memory
	void test_runtimes_come_and_go() {
		using namespace QuickTimeDecoderCorpusTest;
		using namespace QuickTimeDecoderCorpusSharedTest;

		World world;
		const Common::Array<byte> video = readMovie("video_depth/rle_24bit.mov");
		const Common::Array<byte> sound = readMovie("audio/snd_twos_stereo_22k.mov");
		if (video.empty() || sound.empty())
			return;

		for (uint release = 0; release < kReleaseCount; release++) {
			Common::Array<uint64> expected;
			uint64 before = 0;
			uint64 after = 0;
			const uint cycles = 12;

			for (uint cycle = 0; cycle < cycles; cycle++) {
				// The first cycle makes what stays for good (tables that are made once), the others
				// are measured
				if (cycle == 2)
					before = heapInUse();

				{
					RuntimeOwner owner(world.os, release);
					QuickTime::Decoder first(owner.runtime());
					QuickTime::Decoder second(owner.runtime());
					TSM_ASSERT(releaseAt(release).name, first.loadStream(makeStream(video)) && second.loadStream(makeStream(sound)));
					const Common::Array<uint64> pictures = playAll(first, 10);
					if (expected.empty())
						expected = pictures;

					TSM_ASSERT(releaseAt(release).name, pictures == expected);

					// The movie with sound runs for a while, with its stream pulled by the mixer,
					// and is closed while it plays
					second.start();
					for (uint step = 0; step < 30; step++) {
						if (second.needsUpdate())
							second.decodeNextFrame();

						world.os->advance(10);
					}
				}

				if (cycle == cycles - 1)
					after = heapInUse();
			}

			// A cycle that kept the movie, the runtime or the sound would add hundreds of
			// kilobytes; what the bookkeeping of the allocator and the mixer keep is far less
			if (before != 0)
				TSM_ASSERT(releaseAt(release).name, after < before + (1 << 18));
		}
	}

	void test_seeking_backwards_gives_the_pictures_of_the_original() {
		using namespace QuickTimeDecoderCorpusTest;
		using namespace QuickTimeDecoderCorpusSharedTest;

		World world;
		const Common::Array<byte> movie = readMovie("video_codecs/rpza_160x120.mov");
		if (movie.empty())
			return;

		RuntimeOwner owner(world.os, 2);
		QuickTime::Decoder decoder(owner.runtime());
		TS_ASSERT(decoder.loadStream(makeStream(movie)));
		TS_ASSERT_EQUALS(decoder.getFrameCount(), 30u);

		for (uint i = 0; i < 30; i++) {
			const bool seeked = decoder.seek(Audio::Timestamp(0, 1160 - 40 * (int)i, 600));
			const Graphics::Surface *frame = decoder.decodeNextFrame();
			TSM_ASSERT(Common::String::format("seeking to the frame %u of 30", 29 - i).c_str(), seeked && frame);
			if (frame)
				TSM_ASSERT_EQUALS(Common::String::format("the picture of frame %u", 29 - i).c_str(), ppmDigest(*frame), kBackwardsPictures[i]);
		}
	}
};
