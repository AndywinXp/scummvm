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

#ifndef TEST_VIDEO_QUICKTIME_VR_OVERLAY_MOVIES_DATA_H
#define TEST_VIDEO_QUICKTIME_VR_OVERLAY_MOVIES_DATA_H

namespace QuickTimeVrOverlayMoviesTest {

// The pictures of the panoramas of the samples above the bar as the original drew them at 32 bits
// in the states of the bar test: the hash of the red, green and blue bytes of the rows of the
// picture, row after row. A picture whose tiles the image library decodes in another way than the
// original, and the picture of an object, which the movie draws and not the player, has no hash:
// its bars are compared, its pictures are not. The same goes for the picture of Tropical_Paradise
// after the zoom in the two newest releases, which the view of a panorama does not draw as the
// original does (the pictures of its set views at these releases are left out of the table of the
// views of the panoramas for the same reason).

struct PictureSample {
	const char *name;
	const char *path;
	int width;
	int height;
	const char *pictures[3][5];
};

const PictureSample kPictureSamples[] = {
	{"QTVR1", "qt3.0_cd_mac/QTVR1.mov", 500, 300, {
		{ // 3.0
			"",
			"",
			"",
			"",
			""
		},
		{ // 4.1.2
			"",
			"",
			"",
			"",
			""
		},
		{ // 5.02
			"",
			"",
			"",
			"",
			""
		}
	}},
	{"QTVR3", "qt3.0_cd_mac/QTVR3.mov", 366, 252, {
		{ // 3.0
			"",
			"",
			"",
			"",
			""
		},
		{ // 4.1.2
			"",
			"",
			"",
			"",
			""
		},
		{ // 5.02
			"",
			"",
			"",
			"",
			""
		}
	}},
	{"Sir_Real", "qt3.0_cd_mac/Sir_Real.mov", 320, 240, {
		{ // 3.0
			"0f7ff23b4f19297b75c032b520060ac1",
			"0f7ff23b4f19297b75c032b520060ac1",
			"0f7ff23b4f19297b75c032b520060ac1",
			"5ac2ea6463123151174130f92937e01d",
			"bf5914b8fcaf6566e9c16dd90deb82ae"
		},
		{ // 4.1.2
			"07c60dc68df5da0348963b2904cc71b4",
			"07c60dc68df5da0348963b2904cc71b4",
			"07c60dc68df5da0348963b2904cc71b4",
			"bef717b54cc7f94ae6d0437da1fe0528",
			"618f703a189463c2a50b8f24e74714ac"
		},
		{ // 5.02
			"f30b8bbca25edefe7c204b2ff550b013",
			"f30b8bbca25edefe7c204b2ff550b013",
			"f30b8bbca25edefe7c204b2ff550b013",
			"bef717b54cc7f94ae6d0437da1fe0528",
			"9b470c85ab3559c0da480a4a7b375ca8"
		}
	}},
	{"Tropical_Paradise", "qt3.0_cd_mac/Tropical_Paradise.mov", 320, 240, {
		{ // 3.0
			"29fb457001189a9c66992f81a6dc3fc2",
			"b0355446f05ffac0c8353aee06c58b75",
			"b0355446f05ffac0c8353aee06c58b75",
			"840397b982ef8c41a5eca3b7e22770ba",
			"0992a804c1d1e2ce6640abaca68df9b6"
		},
		{ // 4.1.2
			"e2950fb320e5273e25cae57765ea4cf5",
			"fbc6ceca7115760d79559760d6a67276",
			"fbc6ceca7115760d79559760d6a67276",
			"211937f676798b103b5b487ca0ec2e70",
			""
		},
		{ // 5.02
			"9c425b69ea21f7777ea7d9983c114805",
			"de740805800b4b4afc32881413ad629a",
			"9c425b69ea21f7777ea7d9983c114805",
			"211937f676798b103b5b487ca0ec2e70",
			""
		}
	}},
	{"jpi_interior_vr", "qt3.0_cd_mac/jpi_interior_vr.mov", 320, 240, {
		{ // 3.0
			"6f3ad8f779aaf3203d840e8f3b4c1333",
			"1454a1ef4ec9e415e936a16eeb3e1d9b",
			"1454a1ef4ec9e415e936a16eeb3e1d9b",
			"8f20a35cf6c5ff785049418fc6e36e7c",
			"a10f42e008f5395e71e552ca1657e850"
		},
		{ // 4.1.2
			"7deeea68bac07f1a12be1455be5c0882",
			"393ecdd1569a5a39946c26485b358dec",
			"393ecdd1569a5a39946c26485b358dec",
			"c573ffd791c95f34ea321f210aa85495",
			"1ca86856065ac6e0371431492fc5a80c"
		},
		{ // 5.02
			"0c48069cb537639e876ee90e4d4d41e0",
			"d0b51356952d60d75337f31a4596fb32",
			"0c48069cb537639e876ee90e4d4d41e0",
			"a9c5bbd51b3fc8b1f8538acc292ff98d",
			"245ce731d1646876806654405eb8e114"
		}
	}},
	{"qtvr_example", "qt3.0_cd_mac/qtvr_example.mov", 172, 151, {
		{ // 3.0
			"e292745ab2df67a6c2121536582e8fd9",
			"e292745ab2df67a6c2121536582e8fd9",
			"e292745ab2df67a6c2121536582e8fd9",
			"a6a4f271c940503aa573d4d334a4987b",
			"33dc48f6bad53b5dce725be3359ecf72"
		},
		{ // 4.1.2
			"91f0036384bae0ef02dcd3fd6690242e",
			"91f0036384bae0ef02dcd3fd6690242e",
			"91f0036384bae0ef02dcd3fd6690242e",
			"21a6a015b9f8ff11aa4bc156597f026a",
			"a5d352ed4d2906fb53024eb8ec5517f9"
		},
		{ // 5.02
			"91f0036384bae0ef02dcd3fd6690242e",
			"91f0036384bae0ef02dcd3fd6690242e",
			"91f0036384bae0ef02dcd3fd6690242e",
			"21a6a015b9f8ff11aa4bc156597f026a",
			"7c622f8ea7dd4a47f26ab698a806581a"
		}
	}},
	{"interior", "qt2.12_qtvr32/interior.mov", 160, 120, {
		{ // 3.0
			"346dfe6b2b31827c4ab1446597529bed",
			"346dfe6b2b31827c4ab1446597529bed",
			"346dfe6b2b31827c4ab1446597529bed",
			"e98a23b9a006318b19b6cd35fef9bada",
			"ec89afa4de45a2cae76570e5135a02c1"
		},
		{ // 4.1.2
			"e44b7b8fa32e03ba5e0b252a01288051",
			"e44b7b8fa32e03ba5e0b252a01288051",
			"e44b7b8fa32e03ba5e0b252a01288051",
			"3ae6e1167b4023a1dfc9f293cb2ab0ae",
			"db33fe75248da584e42fb10759ed14d3"
		},
		{ // 5.02
			"0d8a589ecaae76f3782252617770e56f",
			"0d8a589ecaae76f3782252617770e56f",
			"0d8a589ecaae76f3782252617770e56f",
			"3ae6e1167b4023a1dfc9f293cb2ab0ae",
			"db33fe75248da584e42fb10759ed14d3"
		}
	}},
	{"skull", "qt3.0_cd_mac/skull.mov", 320, 240, {
		{ // 3.0
			"",
			"",
			"",
			"",
			""
		},
		{ // 4.1.2
			"",
			"",
			"",
			"",
			""
		},
		{ // 5.02
			"",
			"",
			"",
			"",
			""
		}
	}},
	{"chapel", "qt2.12_qtvr32/chapel.mov", 160, 120, {
		{ // 3.0
			"",
			"",
			"",
			"",
			""
		},
		{ // 4.1.2
			"",
			"",
			"",
			"",
			""
		},
		{ // 5.02
			"",
			"",
			"",
			"",
			""
		}
	}},
	{"The_Cube", "qt2.12_qtvr32/The_Cube.mov", 80, 80, {
		{ // 3.0
			"",
			"",
			"",
			"",
			""
		},
		{ // 4.1.2
			"",
			"",
			"",
			"",
			""
		},
		{ // 5.02
			"",
			"",
			"",
			"",
			""
		}
	}}
};

} // End of namespace QuickTimeVrOverlayMoviesTest

#endif
