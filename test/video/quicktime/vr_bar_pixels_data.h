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

#ifndef TEST_VIDEO_QUICKTIME_VR_BAR_PIXELS_DATA_H
#define TEST_VIDEO_QUICKTIME_VR_BAR_PIXELS_DATA_H

namespace QuickTimeVrBarPixelsTest {

// The bar of each sample movie at the three releases in five states and at two depths, as the
// original drew it: the hash of the red, green and blue bytes of the 16 rows of the bar, row after
// row, for 32 bits and then for 15 bits (the 5-bit values scaled to 8 bits as value * 255 / 31).
// The states: at rest; the button of the hot spots pressed; a moment later; the button of zoom in
// held; and let go.

struct BarSample {
	const char *name;
	int width;
	bool hotSpots;
	bool translate;
	const char *bars[3][5][2];
};

const BarSample kBarSamples[] = {
	{"qtvr_example", 172, false, false, {
		{ // 3.0
			{"7919864dfcefab0088c04b9c03da1c0a", "c1e6146c9c7ab6252a40fb70cb8d4c77"},
			{"7919864dfcefab0088c04b9c03da1c0a", "c1e6146c9c7ab6252a40fb70cb8d4c77"},
			{"7919864dfcefab0088c04b9c03da1c0a", "c1e6146c9c7ab6252a40fb70cb8d4c77"},
			{"2ed4616f1cdf789e857dbd5a5af37bb4", "d100110393bf76de030aa0092ef0197f"},
			{"7919864dfcefab0088c04b9c03da1c0a", "c1e6146c9c7ab6252a40fb70cb8d4c77"}
		},
		{ // 4.1.2
			{"93b44dd45c663fe19a14cff52fceeea9", "a18b95dcbf710b96c43f8fc489289531"},
			{"93b44dd45c663fe19a14cff52fceeea9", "a18b95dcbf710b96c43f8fc489289531"},
			{"93b44dd45c663fe19a14cff52fceeea9", "a18b95dcbf710b96c43f8fc489289531"},
			{"21f5ae520a4a561e45b34af8850e8d63", "e6d6d9a199b9994c34b15b84e05d9961"},
			{"93b44dd45c663fe19a14cff52fceeea9", "a18b95dcbf710b96c43f8fc489289531"}
		},
		{ // 5.02
			{"32ac0fd0a2abc5b4c7388bcd5e965738", "2d32df55f7bbc37f930f294199cb8287"},
			{"32ac0fd0a2abc5b4c7388bcd5e965738", "2d32df55f7bbc37f930f294199cb8287"},
			{"32ac0fd0a2abc5b4c7388bcd5e965738", "2d32df55f7bbc37f930f294199cb8287"},
			{"5833a2adc8f042617e287441e6740e20", "8e8d7d9297e1f49b6d9443e973e3d325"},
			{"32ac0fd0a2abc5b4c7388bcd5e965738", "2d32df55f7bbc37f930f294199cb8287"}
		}
	}},
	{"QTVR1", 500, true, false, {
		{ // 3.0
			{"6312ec5f934867e84804bf0556e8c438", "6af072fcbf4b70b105056033383d6a93"},
			{"c8143213fd4d2e11843c788129d396b6", "9c1389ce729be12afa1c50f1843339fb"},
			{"c8143213fd4d2e11843c788129d396b6", "9c1389ce729be12afa1c50f1843339fb"},
			{"a8ab9edd3a293667d167346442834185", "6d92a4b147851fdc47b60ee67f9b30a2"},
			{"6312ec5f934867e84804bf0556e8c438", "6af072fcbf4b70b105056033383d6a93"}
		},
		{ // 4.1.2
			{"b62b8de898bfbcae9cc0569765398e4f", "130aeb04b451f70d45e620dcc339f7d2"},
			{"d458c17ea5456bbd1dcac022f27c7dc2", "e845e35c815a987c9d0a1ff0b7be1e27"},
			{"d458c17ea5456bbd1dcac022f27c7dc2", "e845e35c815a987c9d0a1ff0b7be1e27"},
			{"1e3846ed8ef9ee9e9d203325d164e33c", "f41b34df130669f373847d0ba5fdde15"},
			{"b62b8de898bfbcae9cc0569765398e4f", "130aeb04b451f70d45e620dcc339f7d2"}
		},
		{ // 5.02
			{"73c24d3235a3c810452dc3d3aae9b531", "4d880977148c759766c8f428c9099848"},
			{"bee6ba418f848bd6a644d403a2c3146e", "fdf6f3cc96328bab5143e71fd93137a5"},
			{"73c24d3235a3c810452dc3d3aae9b531", "4d880977148c759766c8f428c9099848"},
			{"a9b74fd04a7a5ab7c8427b46c20613c5", "1424aaef7dfcf002aa0a3dfa8a26264a"},
			{"73c24d3235a3c810452dc3d3aae9b531", "4d880977148c759766c8f428c9099848"}
		}
	}},
	{"QTVR3", 366, true, false, {
		{ // 3.0
			{"1d5df059aaca48442629957d6df0052b", "d028594598a117d0b965b4b5dac6a8f5"},
			{"19c21153f98eb2033926e5a96359114d", "1081d098ef08f4d9afb3c968712abc7c"},
			{"19c21153f98eb2033926e5a96359114d", "1081d098ef08f4d9afb3c968712abc7c"},
			{"c7fbb324fc359bcf43772fe527f4500b", "29a6bb35f85a84213e2cdfc50c078978"},
			{"1d5df059aaca48442629957d6df0052b", "d028594598a117d0b965b4b5dac6a8f5"}
		},
		{ // 4.1.2
			{"bee8a5fdf11dc71381f0a2ee0e85c04c", "2db5fd1f7ad61640e993b601484fb150"},
			{"4aa69b9f5110ff51e0773e99162a710b", "6aea7a01c9db60e2eebd0ff8457e6914"},
			{"4aa69b9f5110ff51e0773e99162a710b", "6aea7a01c9db60e2eebd0ff8457e6914"},
			{"de6b4c2600f672a1878b5fe6226fce3e", "0a659ea6b6b26d15ec3cd224ff1edf38"},
			{"bee8a5fdf11dc71381f0a2ee0e85c04c", "2db5fd1f7ad61640e993b601484fb150"}
		},
		{ // 5.02
			{"8abc14da73770dac9469f1b9915a5bbe", "bdddabe876a9cb5ce0c225b3305b3323"},
			{"1f121d898904e8a9214fe274072a309e", "ba977773a0c5a7e390ecbbeee03d3f43"},
			{"8abc14da73770dac9469f1b9915a5bbe", "bdddabe876a9cb5ce0c225b3305b3323"},
			{"19251edae1c2caf6c9bbdf63445c0d00", "587b95d1ca2a7a48c864eac36b865b9d"},
			{"8abc14da73770dac9469f1b9915a5bbe", "bdddabe876a9cb5ce0c225b3305b3323"}
		}
	}},
	{"Sir_Real", 320, true, false, {
		{ // 3.0
			{"b48646671d3d6c7c9f5f326061795f77", "dfce66007f67f4bda55b2492322fa0ab"},
			{"c15e00748a1184c2573a869b75b6a461", "10266159259c7f1b75d00dcd261740bb"},
			{"c15e00748a1184c2573a869b75b6a461", "10266159259c7f1b75d00dcd261740bb"},
			{"c0e3a586c211fca3602049a2cbe331b2", "a2e74280ba45d8f9c6c8317726bfc629"},
			{"b48646671d3d6c7c9f5f326061795f77", "dfce66007f67f4bda55b2492322fa0ab"}
		},
		{ // 4.1.2
			{"319ed34dfe0afa7356b959c28ad5b4d2", "db756d15c1da39469d29e71d9ee8b060"},
			{"73871580be29d5ebd8b30ff8b9492054", "2298f140b003c82e6dc83ba997c4446c"},
			{"73871580be29d5ebd8b30ff8b9492054", "2298f140b003c82e6dc83ba997c4446c"},
			{"1d1d75439de1b9f70210017e99add2ce", "df38aa5386733c134493b11f436061c4"},
			{"319ed34dfe0afa7356b959c28ad5b4d2", "db756d15c1da39469d29e71d9ee8b060"}
		},
		{ // 5.02
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"},
			{"9edaa779e1177916fe53af4b23387f4d", "b39f6e9978b47a127dc5123985d0c9e5"},
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"},
			{"e771fc909030c5989a878bb1deec3583", "07add680e988e912b8c6bb2db7b0d309"},
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"}
		}
	}},
	{"Tropical_Paradise", 320, true, false, {
		{ // 3.0
			{"b48646671d3d6c7c9f5f326061795f77", "dfce66007f67f4bda55b2492322fa0ab"},
			{"c15e00748a1184c2573a869b75b6a461", "10266159259c7f1b75d00dcd261740bb"},
			{"c15e00748a1184c2573a869b75b6a461", "10266159259c7f1b75d00dcd261740bb"},
			{"c0e3a586c211fca3602049a2cbe331b2", "a2e74280ba45d8f9c6c8317726bfc629"},
			{"b48646671d3d6c7c9f5f326061795f77", "dfce66007f67f4bda55b2492322fa0ab"}
		},
		{ // 4.1.2
			{"319ed34dfe0afa7356b959c28ad5b4d2", "db756d15c1da39469d29e71d9ee8b060"},
			{"73871580be29d5ebd8b30ff8b9492054", "2298f140b003c82e6dc83ba997c4446c"},
			{"73871580be29d5ebd8b30ff8b9492054", "2298f140b003c82e6dc83ba997c4446c"},
			{"1d1d75439de1b9f70210017e99add2ce", "df38aa5386733c134493b11f436061c4"},
			{"319ed34dfe0afa7356b959c28ad5b4d2", "db756d15c1da39469d29e71d9ee8b060"}
		},
		{ // 5.02
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"},
			{"9edaa779e1177916fe53af4b23387f4d", "b39f6e9978b47a127dc5123985d0c9e5"},
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"},
			{"e771fc909030c5989a878bb1deec3583", "07add680e988e912b8c6bb2db7b0d309"},
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"}
		}
	}},
	{"jpi_interior_vr", 320, true, false, {
		{ // 3.0
			{"b48646671d3d6c7c9f5f326061795f77", "dfce66007f67f4bda55b2492322fa0ab"},
			{"c15e00748a1184c2573a869b75b6a461", "10266159259c7f1b75d00dcd261740bb"},
			{"c15e00748a1184c2573a869b75b6a461", "10266159259c7f1b75d00dcd261740bb"},
			{"c0e3a586c211fca3602049a2cbe331b2", "a2e74280ba45d8f9c6c8317726bfc629"},
			{"b48646671d3d6c7c9f5f326061795f77", "dfce66007f67f4bda55b2492322fa0ab"}
		},
		{ // 4.1.2
			{"319ed34dfe0afa7356b959c28ad5b4d2", "db756d15c1da39469d29e71d9ee8b060"},
			{"73871580be29d5ebd8b30ff8b9492054", "2298f140b003c82e6dc83ba997c4446c"},
			{"73871580be29d5ebd8b30ff8b9492054", "2298f140b003c82e6dc83ba997c4446c"},
			{"1d1d75439de1b9f70210017e99add2ce", "df38aa5386733c134493b11f436061c4"},
			{"319ed34dfe0afa7356b959c28ad5b4d2", "db756d15c1da39469d29e71d9ee8b060"}
		},
		{ // 5.02
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"},
			{"9edaa779e1177916fe53af4b23387f4d", "b39f6e9978b47a127dc5123985d0c9e5"},
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"},
			{"e771fc909030c5989a878bb1deec3583", "07add680e988e912b8c6bb2db7b0d309"},
			{"2ac2dbe445f39213822c62c7630fc99b", "949e1ddb37a347cccb13adb92f411c18"}
		}
	}},
	{"interior", 160, false, false, {
		{ // 3.0
			{"6707c0629b6a34171f9fd719cf90d3f5", "ad93743f4deb143c3d7af77dd972350e"},
			{"6707c0629b6a34171f9fd719cf90d3f5", "ad93743f4deb143c3d7af77dd972350e"},
			{"6707c0629b6a34171f9fd719cf90d3f5", "ad93743f4deb143c3d7af77dd972350e"},
			{"a0b53ad9765af1d3157e014c110a2a65", "b3b68450b9a115012a7d89a0d98477a4"},
			{"6707c0629b6a34171f9fd719cf90d3f5", "ad93743f4deb143c3d7af77dd972350e"}
		},
		{ // 4.1.2
			{"a685fe4f4ac07ca97dde5e91af72da7e", "9ed3d7a8ab0714aae32fa77ae94e59a5"},
			{"a685fe4f4ac07ca97dde5e91af72da7e", "9ed3d7a8ab0714aae32fa77ae94e59a5"},
			{"a685fe4f4ac07ca97dde5e91af72da7e", "9ed3d7a8ab0714aae32fa77ae94e59a5"},
			{"9b2107153b7be13d66671efe9785086f", "988d59797c72721bf8598e34fbe27552"},
			{"a685fe4f4ac07ca97dde5e91af72da7e", "9ed3d7a8ab0714aae32fa77ae94e59a5"}
		},
		{ // 5.02
			{"e8e9f8ec89db9c8013a4aa597d45d3e5", "83600180f8299a52d50a9121790951be"},
			{"e8e9f8ec89db9c8013a4aa597d45d3e5", "83600180f8299a52d50a9121790951be"},
			{"e8e9f8ec89db9c8013a4aa597d45d3e5", "83600180f8299a52d50a9121790951be"},
			{"9bd665ae417ba954a33d26025b0de5f1", "e9b77150323892c5da07041665abdffe"},
			{"e8e9f8ec89db9c8013a4aa597d45d3e5", "83600180f8299a52d50a9121790951be"}
		}
	}},
	{"skull", 320, false, true, {
		{ // 3.0
			{"b33f5088d996a7cb3f397593884f3c97", "e551682f7d990874f5d69fb74c3d5804"},
			{"b33f5088d996a7cb3f397593884f3c97", "e551682f7d990874f5d69fb74c3d5804"},
			{"b33f5088d996a7cb3f397593884f3c97", "e551682f7d990874f5d69fb74c3d5804"},
			{"12aff543419178aa9224bc1b78de6b9a", "d0a6b006dfa782a20a175af238f2a613"},
			{"b33f5088d996a7cb3f397593884f3c97", "e551682f7d990874f5d69fb74c3d5804"}
		},
		{ // 4.1.2
			{"fb7b98c915acde5e5c3927222d36c6f6", "4f74782df68361efd7667d57e3a9a134"},
			{"fb7b98c915acde5e5c3927222d36c6f6", "4f74782df68361efd7667d57e3a9a134"},
			{"fb7b98c915acde5e5c3927222d36c6f6", "4f74782df68361efd7667d57e3a9a134"},
			{"67eb6cf7650406420d69f257a2797614", "f697dd19351bf4c9f9043d8ce819f73f"},
			{"fb7b98c915acde5e5c3927222d36c6f6", "4f74782df68361efd7667d57e3a9a134"}
		},
		{ // 5.02
			{"8d1a7f3ec909bebe85e25eb0678cf88a", "196561affdd8a9285131ace4776009c5"},
			{"8d1a7f3ec909bebe85e25eb0678cf88a", "196561affdd8a9285131ace4776009c5"},
			{"8d1a7f3ec909bebe85e25eb0678cf88a", "196561affdd8a9285131ace4776009c5"},
			{"cedec90ed4f4c169e16e1930f6d5f859", "f7d2cf532cdd99ba5acd35e03e2aeb47"},
			{"8d1a7f3ec909bebe85e25eb0678cf88a", "196561affdd8a9285131ace4776009c5"}
		}
	}},
	{"chapel", 160, false, true, {
		{ // 3.0
			{"7f00b7e7a52145c5437ec0b40c21ecd1", "cd16db58b57efc142a196e0628170201"},
			{"7f00b7e7a52145c5437ec0b40c21ecd1", "cd16db58b57efc142a196e0628170201"},
			{"7f00b7e7a52145c5437ec0b40c21ecd1", "cd16db58b57efc142a196e0628170201"},
			{"72c80610dbeb4e5bdd620f1037e94ee9", "e2256c6c1d7ad83c169d6d55c415c541"},
			{"7f00b7e7a52145c5437ec0b40c21ecd1", "cd16db58b57efc142a196e0628170201"}
		},
		{ // 4.1.2
			{"a41bd06ff2f6957c41fcb27674c20407", "43f3b34db34afc6e5fc6b8201cb7d8d5"},
			{"a41bd06ff2f6957c41fcb27674c20407", "43f3b34db34afc6e5fc6b8201cb7d8d5"},
			{"a41bd06ff2f6957c41fcb27674c20407", "43f3b34db34afc6e5fc6b8201cb7d8d5"},
			{"7d551fe752d50504d1034b05a3d0e6f4", "6818d05bf42e66f70cf12ce4db946b9d"},
			{"a41bd06ff2f6957c41fcb27674c20407", "43f3b34db34afc6e5fc6b8201cb7d8d5"}
		},
		{ // 5.02
			{"5af3813a167a9c25bacd43e4344e1a5a", "afbcbb298aa27b80f9d96b25990ff200"},
			{"5af3813a167a9c25bacd43e4344e1a5a", "afbcbb298aa27b80f9d96b25990ff200"},
			{"5af3813a167a9c25bacd43e4344e1a5a", "afbcbb298aa27b80f9d96b25990ff200"},
			{"493265ed101e741683d4e61dc3d96664", "9a42f1b4ed114397b91736618248ac6c"},
			{"5af3813a167a9c25bacd43e4344e1a5a", "afbcbb298aa27b80f9d96b25990ff200"}
		}
	}},
	{"The_Cube", 80, false, true, {
		{ // 3.0
			{"bfa7f4f4091f8349cb9bff9e798c5261", "e0033fdfafede059682d0948f28f3684"},
			{"bfa7f4f4091f8349cb9bff9e798c5261", "e0033fdfafede059682d0948f28f3684"},
			{"bfa7f4f4091f8349cb9bff9e798c5261", "e0033fdfafede059682d0948f28f3684"},
			{"143d5dd3f596f0261c1abb2525c9117b", "91b1d46112329a2d02d79a6c8dfa19ed"},
			{"bfa7f4f4091f8349cb9bff9e798c5261", "e0033fdfafede059682d0948f28f3684"}
		},
		{ // 4.1.2
			{"b02d7940f5a2492d7479ef7f11bca2f4", "ef1670c26a5389d5b25a327202c0042a"},
			{"b02d7940f5a2492d7479ef7f11bca2f4", "ef1670c26a5389d5b25a327202c0042a"},
			{"b02d7940f5a2492d7479ef7f11bca2f4", "ef1670c26a5389d5b25a327202c0042a"},
			{"9a1f8e0bdcd990a2f04abc8fe803ccbc", "b1492e2fc79e55b6c9894fa353c8ad37"},
			{"b02d7940f5a2492d7479ef7f11bca2f4", "ef1670c26a5389d5b25a327202c0042a"}
		},
		{ // 5.02
			{"b99f319e7d11bbafb013f608023ed04d", "f119f2a6102a37084b98bb5941f51c3a"},
			{"b99f319e7d11bbafb013f608023ed04d", "f119f2a6102a37084b98bb5941f51c3a"},
			{"b99f319e7d11bbafb013f608023ed04d", "f119f2a6102a37084b98bb5941f51c3a"},
			{"182f8c741c3fb9c69bf9e06738803ec6", "6d207893971e09fc4f64d3b3f09262fb"},
			{"b99f319e7d11bbafb013f608023ed04d", "f119f2a6102a37084b98bb5941f51c3a"}
		}
	}}
};

// The bar with every button at 500 pixels, at 32 bits, with the speaker at the volumes 256, 150,
// 50, 0 and -256, for each release.
const char *const kFullBars[3][5] = {
	{ // 3.0
		"682de9f61a5f5f65b38a9abd501adc8e",
		"a584d8ed1e9f8c4de2594f124c7335d4",
		"a4102749375cc6df87a1a8b05b8711b5",
		"5b8e0e6a98fe22688f5be665bff278c0",
		"5b8e0e6a98fe22688f5be665bff278c0"
	},
	{ // 4.1.2
		"4d04f9d31f19ca2563f5c6a15a9e013a",
		"97eb053c2d5291c22f667d7a95cabfc3",
		"216a36b08dc5287069eb885e2b5236c2",
		"05d8b73c272e4eeeae0547fc4c90f5a3",
		"05d8b73c272e4eeeae0547fc4c90f5a3"
	},
	{ // 5.02
		"638425f3c3829fcb9f1b26d19d6da382",
		"1da0df8fe423ad48c0f07aa9773c0865",
		"0985d9eefeeb7455d3b78b8c4dd82da7",
		"8b7be5a0fa863164ae00e677a9926067",
		"8b7be5a0fa863164ae00e677a9926067"
	}
};

// The bar under the skull, 320 pixels wide, after the button that moves an object was pressed once,
// for each release.
const char *const kTranslateBars[3] = {
	"56538a0599fbe50360bbbf815b97b42f",
	"bb732ff5033912849dcecbc539d24ca9",
	"b6283887bda4a0b4c9c677a7fd523312"
};

} // End of namespace QuickTimeVrBarPixelsTest

#endif
