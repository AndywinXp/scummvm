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

#include "common/util.h"
#include "graphics/managed_surface.h"

#include "test/video/quicktime/modern_text_support.h"
#include "video/quicktime/modern/text_layout.h"

// The layout of text: where the lines break, how high and wide they are, where a character is, what
// a justification does, and what is drawn. A font of squares of fixed size stands for the fonts of
// ScummVM so that the numbers can be worked out by hand: its characters are 6 wide and 10 high (the
// large size is 8 by 14) and a letter is a solid block of 5 by 8 with the baseline at 8.


class QuickTimeModernTextLayoutTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::TextLayout TextLayout;
	typedef QuickTimeModern::TextStyle TextStyle;

	QuickTimeModernTextTest::BlockFontSource _fonts;

	static Common::Array<TextStyle> plain() {
		Common::Array<TextStyle> styles;
		TextStyle style;
		style.size = 12;
		style.color = QuickTimeModern::TextColor(0xFFFF, 0, 0);
		styles.push_back(style);
		return styles;
	}

	void lay(TextLayout &layout, const char *text, int wrap, int alignment, const Common::Array<TextStyle> &styles) {
		layout.layout(_fonts, Common::U32String(text), styles, Common::Array<QuickTimeModern::TextSample::FontName>(), wrap, alignment);
	}

	void lay(TextLayout &layout, const char *text, int wrap = 60, int alignment = QuickTimeModern::kTextJustifyLeft) {
		lay(layout, text, wrap, alignment, plain());
	}

public:
	void test_a_text_that_fits_is_one_line() {
		TextLayout layout;
		lay(layout, "HELLO");
		TS_ASSERT_EQUALS(layout.lineCount(), 1u);
		TS_ASSERT_EQUALS(layout.line(0).start, 0u);
		TS_ASSERT_EQUALS(layout.line(0).end, 5u);
		TS_ASSERT_EQUALS(layout.line(0).width, 30);
		TS_ASSERT_EQUALS(layout.line(0).height, 10);
		TS_ASSERT_EQUALS(layout.height(), 10);
		TS_ASSERT_EQUALS(layout.widestLine(), 30);
	}

	void test_a_line_ends_before_the_word_that_does_not_fit() {
		TextLayout layout;
		lay(layout, "HELLO WORLD");
		TS_ASSERT_EQUALS(layout.lineCount(), 2u);
		TS_ASSERT_EQUALS(layout.line(0).end, 6u);
		// The space at the end of a line is not counted
		TS_ASSERT_EQUALS(layout.line(0).width, 30);
		TS_ASSERT_EQUALS(layout.line(1).start, 6u);
		TS_ASSERT_EQUALS(layout.line(1).end, 11u);
		TS_ASSERT_EQUALS(layout.line(1).top, 10);
		TS_ASSERT_EQUALS(layout.height(), 20);
	}

	void test_a_word_wider_than_the_box_is_cut_where_the_box_ends() {
		TextLayout layout;
		lay(layout, "ABCDEFGHIJKLMNOP");
		TS_ASSERT_EQUALS(layout.lineCount(), 2u);
		TS_ASSERT_EQUALS(layout.line(0).end, 10u);
		TS_ASSERT_EQUALS(layout.line(0).width, 60);
		TS_ASSERT_EQUALS(layout.line(1).start, 10u);
		TS_ASSERT_EQUALS(layout.line(1).end, 16u);
	}

	void test_the_characters_that_end_a_line_make_a_new_one() {
		TextLayout layout;
		lay(layout, "AB\rCD");
		TS_ASSERT_EQUALS(layout.lineCount(), 2u);
		TS_ASSERT_EQUALS(layout.line(0).end, 2u);
		TS_ASSERT_EQUALS(layout.line(1).start, 3u);

		lay(layout, "AB\r\nCD");
		TS_ASSERT_EQUALS(layout.lineCount(), 2u);
		TS_ASSERT_EQUALS(layout.line(1).start, 4u);

		lay(layout, "AB\n\nCD");
		TS_ASSERT_EQUALS(layout.lineCount(), 3u);
		TS_ASSERT_EQUALS(layout.line(1).start, layout.line(1).end);
	}

	void test_a_text_that_ends_with_a_line_break_has_an_empty_line_after_it() {
		TextLayout layout;
		lay(layout, "AB\r");
		TS_ASSERT_EQUALS(layout.lineCount(), 2u);
		TS_ASSERT_EQUALS(layout.line(1).start, 3u);
		TS_ASSERT_EQUALS(layout.line(1).end, 3u);
		TS_ASSERT_EQUALS(layout.line(1).height, 10);
		TS_ASSERT_EQUALS(layout.height(), 20);
	}

	void test_an_empty_text_is_one_empty_line() {
		TextLayout layout;
		lay(layout, "");
		TS_ASSERT_EQUALS(layout.lineCount(), 1u);
		TS_ASSERT_EQUALS(layout.height(), 10);
		TS_ASSERT_EQUALS(layout.widestLine(), 0);
	}

	void test_lines_do_not_wrap_in_a_box_of_no_width() {
		TextLayout layout;
		lay(layout, "ONE LINE OF TEXT THAT IS LONG", 0);
		TS_ASSERT_EQUALS(layout.lineCount(), 1u);
		TS_ASSERT_EQUALS(layout.widestLine(), 29 * 6);
	}

	void test_the_justification_puts_a_line_in_the_box() {
		TextLayout left;
		lay(left, "HELLO", 60, QuickTimeModern::kTextJustifyLeft);
		TS_ASSERT_EQUALS(left.line(0).left, 0);

		TextLayout center;
		lay(center, "HELLO", 60, QuickTimeModern::kTextJustifyCenter);
		TS_ASSERT_EQUALS(center.line(0).left, 15);

		TextLayout right;
		lay(right, "HELLO", 60, QuickTimeModern::kTextJustifyRight);
		TS_ASSERT_EQUALS(right.line(0).left, 30);

		TextLayout defaultOne;
		lay(defaultOne, "HELLO", 60, QuickTimeModern::kTextJustifyLeftOrDefault);
		TS_ASSERT_EQUALS(defaultOne.line(0).left, 0);
	}

	void test_the_highest_font_of_a_line_decides_its_height() {
		Common::Array<TextStyle> styles = plain();
		TextStyle large = styles[0];
		large.startChar = 2;
		large.size = 24;
		styles.push_back(large);

		TextLayout layout;
		lay(layout, "AB CD", 200, QuickTimeModern::kTextJustifyLeft, styles);
		TS_ASSERT_EQUALS(layout.lineCount(), 1u);
		TS_ASSERT_EQUALS(layout.line(0).height, 14);
		TS_ASSERT_EQUALS(layout.line(0).ascent, 11);
		// Two small characters and three large ones
		TS_ASSERT_EQUALS(layout.line(0).width, 2 * 6 + 3 * 8);
	}

	void test_the_style_of_the_first_character_of_an_empty_line_decides_its_height() {
		Common::Array<TextStyle> styles = plain();
		TextStyle large = styles[0];
		large.startChar = 3;
		large.size = 24;
		styles.push_back(large);

		TextLayout layout;
		lay(layout, "AB\r\rCD", 200, QuickTimeModern::kTextJustifyLeft, styles);
		TS_ASSERT_EQUALS(layout.lineCount(), 3u);
		TS_ASSERT_EQUALS(layout.line(0).height, 10);
		// The empty line starts at the character 3, in the large style
		TS_ASSERT_EQUALS(layout.line(1).height, 14);
	}

	void test_a_character_has_a_place() {
		TextLayout layout;
		lay(layout, "HELLO WORLD");
		TS_ASSERT_EQUALS(layout.pointOf(0), Common::Point(0, 10));
		TS_ASSERT_EQUALS(layout.pointOf(3), Common::Point(18, 10));
		TS_ASSERT_EQUALS(layout.pointOf(6), Common::Point(0, 20));
		TS_ASSERT_EQUALS(layout.pointOf(9), Common::Point(18, 20));
		TS_ASSERT_EQUALS(layout.pointOf(11), Common::Point(30, 20));
		// Past the end it is the end
		TS_ASSERT_EQUALS(layout.pointOf(50), Common::Point(30, 20));
		TS_ASSERT_EQUALS(layout.lineOf(7), 1u);
	}

	void test_a_range_of_characters_covers_a_rectangle_in_each_line() {
		TextLayout layout;
		lay(layout, "HELLO WORLD");
		Common::Array<Common::Rect> rects;
		layout.rangeRects(2, 4, rects);
		TS_ASSERT_EQUALS(rects.size(), 1u);
		TS_ASSERT_EQUALS(rects[0], Common::Rect(12, 0, 24, 10));

		layout.rangeRects(3, 9, rects);
		TS_ASSERT_EQUALS(rects.size(), 2u);
		TS_ASSERT_EQUALS(rects[0], Common::Rect(18, 0, 36, 10));
		TS_ASSERT_EQUALS(rects[1], Common::Rect(0, 10, 18, 20));

		layout.rangeRects(4, 4, rects);
		TS_ASSERT(rects.empty());
	}

	void test_a_range_in_a_justified_line_moves_with_it() {
		TextLayout layout;
		lay(layout, "HELLO", 60, QuickTimeModern::kTextJustifyCenter);
		Common::Array<Common::Rect> rects;
		layout.rangeRects(0, 1, rects);
		TS_ASSERT_EQUALS(rects[0], Common::Rect(15, 0, 21, 10));
	}

	void test_the_text_is_drawn_in_the_colour_of_its_style_and_clipped() {
		TextLayout layout;
		lay(layout, "AB CD");

		Graphics::ManagedSurface surface(40, 20, Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24));
		surface.fillRect(Common::Rect(40, 20), 0);
		const QuickTimeModern::TextPixels pixels(surface.format, nullptr, 0);
		QuickTimeModern::TextPaint paint;
		paint.image = &surface;
		paint.pixels = &pixels;
		paint.clip = Common::Rect(0, 0, 40, 20);
		paint.originX = 2;
		paint.originY = 3;
		layout.paint(paint);

		const uint32 red = pixels.pixel(QuickTimeModern::TextColor(0xFFFF, 0, 0));
		// The first letter is a block of 5 by 8 whose top left corner is the origin: the baseline
		// is at 8, the block is 8 high
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(2, 3), red);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(6, 10), red);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(7, 3), 0u);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(2, 11), 0u);
		// The second letter follows after 6
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(8, 3), red);
		// The space draws nothing
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(15, 5), 0u);

		// Clipped to a smaller area nothing goes outside of it
		surface.fillRect(Common::Rect(40, 20), 0);
		paint.clip = Common::Rect(4, 4, 9, 9);
		layout.paint(paint);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(3, 5), 0u);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(5, 5), red);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(9, 5), 0u);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(5, 9), 0u);
	}

	void test_a_mask_receives_the_places_of_the_characters() {
		TextLayout layout;
		lay(layout, "A");

		Graphics::ManagedSurface surface(20, 20, Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24));
		Graphics::ManagedSurface mask(20, 20, Graphics::PixelFormat::createFormatCLUT8());
		surface.fillRect(Common::Rect(20, 20), 0);
		mask.fillRect(Common::Rect(20, 20), 0);

		const QuickTimeModern::TextPixels pixels(surface.format, nullptr, 0);
		QuickTimeModern::TextPaint paint;
		paint.image = &surface;
		paint.mask = &mask;
		paint.pixels = &pixels;
		paint.clip = Common::Rect(20, 20);
		layout.paint(paint);

		TS_ASSERT_EQUALS(*(const byte *)mask.getBasePtr(0, 0), 255);
		TS_ASSERT_EQUALS(*(const byte *)mask.getBasePtr(4, 7), 255);
		TS_ASSERT_EQUALS(*(const byte *)mask.getBasePtr(5, 0), 0);
		TS_ASSERT_EQUALS(*(const byte *)mask.getBasePtr(0, 8), 0);
	}

	void test_a_colour_that_overrides_the_styles_is_the_colour_of_every_character() {
		TextLayout layout;
		lay(layout, "A");

		Graphics::ManagedSurface surface(20, 20, Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24));
		surface.fillRect(Common::Rect(20, 20), 0);
		const QuickTimeModern::TextPixels pixels(surface.format, nullptr, 0);
		QuickTimeModern::TextPaint paint;
		paint.image = &surface;
		paint.pixels = &pixels;
		paint.clip = Common::Rect(20, 20);
		paint.overrideColor = true;
		paint.color = QuickTimeModern::TextColor(0, 0xFFFF, 0);
		layout.paint(paint);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(1, 1), pixels.pixel(QuickTimeModern::TextColor(0, 0xFFFF, 0)));
	}

	void test_a_range_is_filled_or_inverted() {
		TextLayout layout;
		lay(layout, "HELLO");

		Graphics::ManagedSurface surface(40, 20, Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24));
		const QuickTimeModern::TextPixels pixels(surface.format, nullptr, 0);
		surface.fillRect(Common::Rect(40, 20), pixels.pixel(0x20, 0x40, 0x60));
		QuickTimeModern::TextPaint paint;
		paint.image = &surface;
		paint.pixels = &pixels;
		paint.clip = Common::Rect(40, 20);
		layout.paintRange(paint, 1, 3, QuickTimeModern::TextColor(0xFFFF, 0, 0), false);

		// The characters 1 and 2 are at 6 to 18; a pixel is added on each side
		const uint32 red = pixels.pixel(0xFF, 0, 0);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(5, 0), red);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(18, 9), red);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(4, 0), pixels.pixel(0x20, 0x40, 0x60));
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(19, 0), pixels.pixel(0x20, 0x40, 0x60));

		layout.paintRange(paint, 1, 3, QuickTimeModern::TextColor(), true);
		TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(5, 0), pixels.pixel(0, 0xFF, 0xFF));
	}

	void test_the_pixel_of_a_colour_on_an_indexed_surface_is_the_nearest_entry() {
		static const byte palette[] = {0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0, 255};
		const QuickTimeModern::TextPixels pixels(Graphics::PixelFormat::createFormatCLUT8(), palette, 4);
		TS_ASSERT_EQUALS(pixels.pixel(QuickTimeModern::TextColor(0, 0, 0)), 0u);
		TS_ASSERT_EQUALS(pixels.pixel(QuickTimeModern::TextColor(0xFFFF, 0xFFFF, 0xFFFF)), 1u);
		TS_ASSERT_EQUALS(pixels.pixel(QuickTimeModern::TextColor(0xF000, 0x1000, 0)), 2u);
		TS_ASSERT_EQUALS(pixels.pixel(QuickTimeModern::TextColor(0, 0x1000, 0xE000)), 3u);
		// The inverse of white is black
		TS_ASSERT_EQUALS(pixels.invert(1), 0u);
	}

	void test_the_pixel_of_a_colour_takes_the_high_byte_of_each_channel() {
		const QuickTimeModern::TextPixels direct(Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24), nullptr, 0);
		TS_ASSERT_EQUALS(direct.pixel(QuickTimeModern::TextColor(0x1234, 0x5678, 0x9ABC)), direct.format().RGBToColor(0x12, 0x56, 0x9A));

		const QuickTimeModern::TextPixels fifteen(Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0), nullptr, 0);
		TS_ASSERT_EQUALS(fifteen.pixel(QuickTimeModern::TextColor(0xFFFF, 0, 0)), 0x7C00u);
	}
};
