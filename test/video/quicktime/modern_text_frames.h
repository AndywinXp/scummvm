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

#include <cxxtest/TestSuite.h>

#include "common/hashmap.h"
#include "common/hash-str.h"
#include "common/compression/deflate.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_text_refs.h"
#include "video/quicktime/modern/text.h"

// The pictures of the text movies against the pictures of the original QuickTime engine for the
// same movie, time and depth. The glyphs are from other fonts, so the pictures cannot be equal
// where there is text; everything else is: the picture of the video, the area that the text fills
// and its colour, and what keyed text leaves alone. The test finds the pixels of text in both
// pictures (the ones that are not the colour of the fill or, for keyed text, not what is there
// without the text track) and wants every other pixel to be the same, the text to be inside the
// area of its track and the corners of that area to be the fill. The files
// frames_<release>_<depth>.bin of the folder that QUICKTIME_TEXT_REFS names hold the pictures of
// the original, compressed. It passes at once when the folder or the movies are not there.

class QuickTimeModernTextFramesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMovieTest::Rig Rig;

	struct Picture {
		int width;
		int height;
		Common::Array<byte> rgb;
		Picture() : width(0), height(0) {}
	};

	typedef Common::HashMap<Common::String, Picture> Pictures;

	static QuickTime::Version versionOf(int release) {
		return release == 3 ? QuickTime::kVersion3_0 : release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02;
	}

	static Common::String pathOf(const Common::String &name) {
		if (name.hasPrefix("text_"))
			return QuickTimeModernTextRefs::corpusFolder() + "/handlers/" + name + ".mov";

		return QuickTimeModernTextRefs::folder() + "/movies/" + name + ".mov";
	}

	// The records of a file: a name, a time, a size and the compressed bytes of red, green and blue
	// of every pixel
	static bool readPictures(const Common::String &file, Pictures &pictures) {
		Common::Array<byte> bytes;
		if (!QuickTimeModernTextRefs::readFile(QuickTimeModernTextRefs::folder() + "/" + file, bytes))
			return false;

		uint position = 0;
		while (position + 2 <= bytes.size()) {
			const uint length = (bytes[position] << 8) | bytes[position + 1];
			position += 2;
			if (position + length + 16 > bytes.size())
				return false;

			const Common::String name((const char *)&bytes[position], length);
			position += length;
			const uint32 time = READ_BE_UINT32(&bytes[position]);
			Picture picture;
			picture.width = (int)READ_BE_UINT32(&bytes[position + 4]);
			picture.height = (int)READ_BE_UINT32(&bytes[position + 8]);
			const uint32 size = READ_BE_UINT32(&bytes[position + 12]);
			position += 16;
			if (position + size > bytes.size())
				return false;

			picture.rgb.resize(picture.width * picture.height * 3);
			unsigned long outSize = picture.rgb.size();
			if (!Common::inflateZlib(picture.rgb.data(), &outSize, &bytes[position], size) || outSize != picture.rgb.size())
				return false;

			position += size;
			pictures[Common::String::format("%s@%u", name.c_str(), time)] = picture;
		}

		return true;
	}

	// The picture of a surface as the bytes of red, green and blue that the original wrote
	static void pictureOf(const Graphics::Surface &surface, Picture &picture) {
		picture.width = surface.w;
		picture.height = surface.h;
		picture.rgb.resize(surface.w * surface.h * 3);
		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				const uint32 pixel = surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) : *(const uint16 *)surface.getBasePtr(x, y);
				byte *out = &picture.rgb[(y * surface.w + x) * 3];
				if (surface.format.bytesPerPixel == 4) {
					surface.format.colorToRGB(pixel, out[0], out[1], out[2]);
				} else {
					// Five bits of each channel go to the top of a byte and their top bits are
					// repeated below
					const uint r = (pixel >> 10) & 0x1F, g = (pixel >> 5) & 0x1F, b = pixel & 0x1F;
					out[0] = (byte)((r << 3) | (r >> 2));
					out[1] = (byte)((g << 3) | (g >> 2));
					out[2] = (byte)((b << 3) | (b >> 2));
				}
			}
		}
	}

	static bool same(const Picture &a, const Picture &b, int x, int y) {
		const uint i = (y * a.width + x) * 3;
		return a.rgb[i] == b.rgb[i] && a.rgb[i + 1] == b.rgb[i + 1] && a.rgb[i + 2] == b.rgb[i + 2];
	}

	static bool sameAs(const Picture &a, int x, int y, byte red, byte green, byte blue) {
		const uint i = (y * a.width + x) * 3;
		return a.rgb[i] == red && a.rgb[i + 1] == green && a.rgb[i + 2] == blue;
	}

	static QuickTimeModern::ModernTrack *textTrackOf(QuickTimeModern::ModernMovie *movie) {
		for (uint i = 0; i < movie->trackCount(); i++) {
			QuickTimeModern::ModernTrack *track = movie->trackAt(i);
			if (track && track->mediaType() == MKTAG('t', 'e', 'x', 't') && track->handler())
				return track;
		}

		return nullptr;
	}

public:
	void test_the_pictures_are_the_ones_of_the_original_except_where_there_is_text() {
		QuickTimeModernTextRefs::System system;
		if (QuickTimeModernTextRefs::folder().empty() || QuickTimeModernTextRefs::corpusFolder().empty())
			return;

		uint compared = 0;
		uint failed = 0;
		uint inkPixels = 0;
		uint pictures = 0;
		Common::String report;

		for (int release = 3; release <= 5; release++) {
			for (int depth = 32; depth >= 16; depth -= 16) {
				Pictures originals;
				if (!readPictures(Common::String::format("frames_%d_%d.bin", release, depth), originals))
					continue;

				Rig rig(versionOf(release), false, depth == 32 ? 32 : 15);
				for (Pictures::const_iterator it = originals.begin(); it != originals.end(); ++it) {
					const Common::String &label = it->_key;
					if (label.contains("+notext@"))
						continue;

					const int at = label.findFirstOf('@');
					const Common::String name = label.substr(0, at);

					// Keyed text on a transparent graphics mode over no picture is not compared:
					// the colour of the surface behind it and of the pixels that the two make
					// together are not understood
					if (name == "v_keyed")
						continue;

					const int32 time = (int32)strtol(label.c_str() + at + 1, nullptr, 10);
					Common::Array<byte> file;
					if (!QuickTimeModernTextRefs::readFile(pathOf(name), file))
						continue;

					QuickTimeModern::ModernMovie *movie = rig.openFile(file);
					QuickTimeModern::ModernTrack *track = movie ? textTrackOf(movie) : nullptr;
					if (!movie || !track) {
						failed++;
						continue;
					}

					if (movie->box().left != 0 || movie->box().top != 0)
						movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

					movie->setCurrentTime(time);
					const Graphics::Surface *surface = movie->render();
					Picture mine;
					if (surface)
						pictureOf(*surface, mine);

					const Picture &original = it->_value;
					compared++;
					Common::String problem;

					if (!surface || mine.width != original.width || mine.height != original.height) {
						problem = Common::String::format(" size %dx%d (%dx%d)", mine.width, mine.height, original.width, original.height);
					} else {
						const QuickTimeModern::TextState &state = static_cast<QuickTimeModern::TextMediaHandler *>(track->handler())->state();
						Common::Rect rect = track->displayBounds();
						rect.clip(Common::Rect(mine.width, mine.height));
						const bool keyed = (state.displayFlags & QuickTimeModern::kTextKeyedText) != 0;

						// What is there without the text: the picture of the original with the text
						// track off, and ours
						const Pictures::const_iterator baseline = originals.find(label.substr(0, at) + "+notext" + label.substr(at));
						Picture mineWithout;
						if (keyed && baseline != originals.end()) {
							track->setEnabled(false);
							movie->setCurrentTime(time);
							const Graphics::Surface *without = movie->render();
							if (without)
								pictureOf(*without, mineWithout);

							track->setEnabled(true);
						}

						const byte fillRed = (byte)(state.background.red >> 8);
						const byte fillGreen = (byte)(state.background.green >> 8);
						const byte fillBlue = (byte)(state.background.blue >> 8);
						byte red = fillRed, green = fillGreen, blue = fillBlue;
						if (depth == 16) {
							// A pixel of 15 bits is four bits fewer than the colour: the same
							// expansion as the picture has
							red = (byte)(((fillRed >> 3) << 3) | (fillRed >> 5));
							green = (byte)(((fillGreen >> 3) << 3) | (fillGreen >> 5));
							blue = (byte)(((fillBlue >> 3) << 3) | (fillBlue >> 5));
						}

						// The box of the text in the movie: the track is not scaled in these movies
						Common::Rect inBox = rect;
						if (rect.width() == state.trackBounds.width() && rect.height() == state.trackBounds.height()) {
							inBox = state.textBounds;
							inBox.translate(rect.left, rect.top);
							inBox.clip(rect);
						}

						// What the track fills: all of it, but for a track that shrinks to its box
						const uint32 shrinkFlags = QuickTimeModern::kTextClipToTextBox | QuickTimeModern::kTextShrinkBoxToFit;
						const bool shrinks = (state.displayFlags & (shrinkFlags | QuickTimeModern::kTextDontDisplay)) == shrinkFlags;
						const Common::Rect fillRect = shrinks ? inBox : rect;

						uint inks = 0;
						uint inksOfOriginal = 0;
						const bool noText = state.sampleNumber < 0;
						const bool haveBaseline = keyed && baseline != originals.end() && mineWithout.width == mine.width;
						for (int y = 0; y < mine.height && problem.empty(); y++) {
							for (int x = 0; x < mine.width; x++) {
								// A time at which the track shows no text (past the end of the
								// track) leaves the picture of the video alone
								if (noText) {
									if (!same(mine, original, x, y))
										problem = Common::String::format(" pixel %d,%d differs where there is no text", x, y);

									continue;
								}

								const bool inside = (keyed ? rect : fillRect).contains(x, y);
								bool inkMine, inkOriginal;
								if (keyed) {
									if (haveBaseline) {
										inkMine = !same(mine, mineWithout, x, y);
										inkOriginal = !same(original, baseline->_value, x, y);
									} else {
										// Text over nothing: what is not text is the colour of the
										// corner of the picture
										inkMine = !sameAs(mine, x, y, mine.rgb[0], mine.rgb[1], mine.rgb[2]);
										inkOriginal = !sameAs(original, x, y, original.rgb[0], original.rgb[1], original.rgb[2]);
									}
								} else {
									inkMine = inside && !sameAs(mine, x, y, red, green, blue);
									inkOriginal = inside && !sameAs(original, x, y, red, green, blue);
								}

								if ((inkMine || inkOriginal) && !inside) {
									problem = Common::String::format(" text outside the track at %d,%d", x, y);
									break;
								}

								// The text is drawn inside its box only (when the track is not
								// scaled the box is where the sample says). The original at 15 bits
								// dithers a fill that the display cannot make, which counts as
								// text.
								if ((inkMine || (inkOriginal && depth == 32)) && !inBox.contains(x, y)) {
									problem = Common::String::format(" text outside its box at %d,%d", x, y);
									break;
								}

								inks += inkMine ? 1 : 0;
								inksOfOriginal += inkOriginal ? 1 : 0;
								if (!inkMine && !inkOriginal && !same(mine, original, x, y)) {
									problem = Common::String::format(" pixel %d,%d differs", x, y);
									break;
								}
							}
						}

						// The amounts of text are of the same order, whatever the fonts. Text that
						// scrolls is half out of the box at most times, so it is left out, and the
						// original at 15 bits fills part of the lines with a dither that counts as
						// text.
						const uint area = (uint)(inBox.width() * inBox.height());
						if (problem.empty() && !noText && inks * 2 > area)
							problem = " most of the box is text";

						if (problem.empty() && !noText && depth == 32 && !(state.displayFlags & 0x60) && inksOfOriginal >= 20 &&
								(inks * 8 < inksOfOriginal || inks > inksOfOriginal * 8))
							problem = Common::String::format(" %u pixels of text (%u)", inks, inksOfOriginal);

						if (problem.empty() && !keyed && !noText) {
							// The corners of the track are the fill; so are most of the pixels
							const int corners[4][2] = {{fillRect.left, fillRect.top}, {fillRect.right - 1, fillRect.top}, {fillRect.left, fillRect.bottom - 1},
								{fillRect.right - 1, fillRect.bottom - 1}};
							for (int c = 0; c < 4; c++) {
								if (!sameAs(mine, corners[c][0], corners[c][1], red, green, blue))
									problem = Common::String::format(" corner %d is not the fill", c);
							}

							// The original has the same fill: it is what most of its track is (at
							// 15 bits it dithers part of the fill)
							if (problem.empty() && depth == 32) {
								uint fills = 0;
								for (int y = fillRect.top; y < fillRect.bottom; y++) {
									for (int x = fillRect.left; x < fillRect.right; x++)
										fills += sameAs(original, x, y, red, green, blue) ? 1 : 0;
								}

								if (fills * 2 < (uint)(fillRect.width() * fillRect.height()))
									problem = " the fill of the original is another colour";
							}
						}

						inkPixels += inks;
					}

					pictures++;
					if (!problem.empty()) {
						failed++;
						if (failed <= 8)
							report += Common::String::format("\n  release %d depth %d %s at %d:%s", release, depth, name.c_str(), time, problem.c_str());
					}

					rig.runtime().closeMovie(movie);
				}
			}
		}

		TS_ASSERT(compared > 100);
		TSM_ASSERT_EQUALS((Common::String::format("%u of %u pictures differ (%u pixels of text):", failed, compared, inkPixels) + report).c_str(), failed, 0u);
		TS_ASSERT(pictures > 0);
	}

	void test_the_links_are_drawn_in_the_colours_that_the_original_draws_in_each_release() {
		QuickTimeModernTextRefs::System system;
		QuickTimeModernTextRefs::Rows rows;
		if (!rows.open("link_colors.tsv"))
			return;

		Common::Array<byte> file;
		if (!QuickTimeModernTextRefs::readFile(QuickTimeModernTextRefs::folder() + "/movies/v_link.mov", file))
			return;

		for (uint i = 0; i < rows.count(); i++) {
			const int release = rows.number(i, 0);
			const int32 time = rows.number(i, 1);
			Rig rig(versionOf(release), false, 32);
			QuickTimeModern::ModernMovie *movie = rig.openFile(file);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setCurrentTime(time);
			const Graphics::Surface *surface = movie->render();
			TS_ASSERT(surface != nullptr);
			if (!surface)
				return;

			uint black = 0, blue = 0, red = 0;
			const uint32 blackPixel = surface->format.RGBToColor(0, 0, 0);
			const uint32 bluePixel = surface->format.RGBToColor(0, 0, 255);
			const uint32 redPixel = surface->format.RGBToColor(255, 0, 0);
			for (int y = 0; y < surface->h; y++) {
				for (int x = 0; x < surface->w; x++) {
					const uint32 pixel = *(const uint32 *)surface->getBasePtr(x, y);
					black += pixel == blackPixel ? 1 : 0;
					blue += pixel == bluePixel ? 1 : 0;
					red += pixel == redPixel ? 1 : 0;
				}
			}

			const Common::String where = Common::String::format("release %d at %d", release, time);
			TSM_ASSERT((where + ": black text").c_str(), black > 0);
			TSM_ASSERT_EQUALS((where + ": blue").c_str(), blue > 0, rows.number(i, 3) > 0);
			TSM_ASSERT_EQUALS((where + ": red").c_str(), red > 0, rows.number(i, 4) > 0);
			rig.runtime().closeMovie(movie);
		}
	}
};
