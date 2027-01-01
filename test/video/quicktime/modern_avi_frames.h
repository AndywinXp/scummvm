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

#include "common/md5.h"
#include "common/stream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_icm_support.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// The pictures of the AVI files of the corpus against the output of the original QuickTime engine for the same file (the md5 of the PPM of
// frames_412.tsv and frames_502.tsv in QUICKTIME_REFERENCE_DIR), shown by the handlers of the engine: the file is made into a movie by the importer, its
// frames are decoded by the codec of its description and drawn. A picture that differs has a reason that this test lists, so that it fails when a
// picture that should differ is equal (the list is out of date) as well as when one that should be equal is not.
class QuickTimeModernAviFramesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;

	// The md5 of the PPM: P6, the size, 255, then red, green and blue of each pixel
	static Common::String ppmDigest(const Graphics::Surface &surface) {
		Common::Array<byte> ppm;
		const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
		for (uint i = 0; i < header.size(); i++)
			ppm.push_back((byte)header[i]);

		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				uint32 pixel = 0;
				if (surface.format.bytesPerPixel == 4)
					pixel = *(const uint32 *)surface.getBasePtr(x, y);
				else
					pixel = *(const uint16 *)surface.getBasePtr(x, y);

				uint8 red, green, blue;
				surface.format.colorToRGB(pixel, red, green, blue);
				ppm.push_back(red);
				ppm.push_back(green);
				ppm.push_back(blue);
			}
		}

		Common::MemoryReadStream stream(ppm.data(), ppm.size());
		return Common::computeStreamMD5AsString(stream);
	}

	// What this library does not draw as the original does, and why
	static const char *noDecoder() { return "its video is Microsoft run length coded and no decoder of the library reads that format"; }

	static const char *whiteBackground() {
		return "the original draws no picture for it and leaves the white of its surface, this library the black of the background of its movie";
	}

	struct Known {
		const char *name;
		const char *why;
	};

	static const Known *known(uint &count) {
		static const Known list[] = {
			{"avi/audio_adpcm_ima_wav.avi", noDecoder()},
			{"avi/audio_adpcm_ms.avi", noDecoder()},
			{"avi/audio_ulaw.avi", noDecoder()},
			{"avi/msrle_8bit.avi", noDecoder()},
			{"avi/mjpeg.avi", whiteBackground()},
			{"avi/msvc_cram16.avi", whiteBackground()},
			{"avi/video_only.avi", whiteBackground()}
		};
		count = ARRAYSIZE(list);
		return list;
	}

	static const char *explained(const Common::String &name) {
		uint count = 0;
		const Known *list = known(count);
		for (uint i = 0; i < count; i++) {
			if (name == list[i].name)
				return list[i].why;
		}

		return nullptr;
	}

	// Cinepak asks the system for the screen format when its decoder is made
	QuickTimeModernIcmTest::IcmWorld *_world;

public:
	void setUp() {
		_world = new QuickTimeModernIcmTest::IcmWorld();
	}

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_pictures_of_the_avi_files_are_those_of_the_original_or_have_a_reason_not_to_be() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR");
		if (corpus.empty() || references.empty())
			return;

		static const struct {
			const char *file;
			QuickTime::Version version;
		} releases[] = {{"frames_412.tsv", QuickTime::kVersion4_12}, {"frames_502.tsv", QuickTime::kVersion5_02}};

		Common::String report;
		uint compared = 0, equal = 0, wronglyEqual = 0, wronglyDifferent = 0;

		for (int r = 0; r < 2; r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + releases[r].file, bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());
			Rig rig32(releases[r].version, false, 32);
			Rig rig16(releases[r].version, false, 15);

			while (!text.empty()) {
				uint end = 0;
				while (end < text.size() && text[end] != '\n')
					end++;

				const Common::String line = text.substr(0, end);
				text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();
				if (line.empty() || line[0] == '#')
					continue;

				char name[512], release[8], status[32], md5[64];
				int depth, time, width, height;
				if (sscanf(line.c_str(), "%511[^\t]\t%7s\t%d\t%d\t%31s\t%d\t%d\t%63s", name, release, &depth, &time, status, &width, &height, md5) != 8)
					continue;

				if (!Common::String(name).hasPrefix("avi/") || (depth != 32 && depth != 16) || Common::String(status) != "ok")
					continue;

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + name, file))
					continue;

				Rig &rig = depth == 32 ? rig32 : rig16;
				ModernMovie *movie = rig.openFile(file);
				rig.runtime().getMoviesError();
				if (!movie) {
					report += Common::String::format("  %s release %d: the movie does not open\n", name, (int)releases[r].version);
					continue;
				}

				movie->setCurrentTime(time);
				const Graphics::Surface *surface = movie->render();
				compared++;

				const bool same = surface && surface->w == width && surface->h == height && ppmDigest(*surface) == md5;
				const char *why = explained(name);
				if (same)
					equal++;

				if (same && why) {
					wronglyEqual++;
					report += Common::String::format("  %s release %d depth %d time %d: equal to the original, so the reason is out of date\n", name,
						(int)releases[r].version, depth, time);
				} else if (!same && !why) {
					wronglyDifferent++;
					report += Common::String::format("  %s release %d depth %d time %d: another picture\n", name, (int)releases[r].version, depth, time);
				}

				rig.runtime().closeMovie(movie);
			}
		}

		TS_WARN(Common::String::format("%u pictures of AVI files compared: %u equal\n%s", compared, equal, report.c_str()).c_str());
		TS_ASSERT(compared > 0u);
		TS_ASSERT_EQUALS(wronglyEqual, 0u);
		TS_ASSERT_EQUALS(wronglyDifferent, 0u);
	}
};
