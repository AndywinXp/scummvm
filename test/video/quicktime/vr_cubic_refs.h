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

#ifndef TEST_VIDEO_QUICKTIME_VR_CUBIC_REFS_H
#define TEST_VIDEO_QUICKTIME_VR_CUBIC_REFS_H

#include "common/scummsys.h"

// What the original engine drew for the cases that vr_cubic_reference.h makes again: the view that
// the camera kept for each case, and a hash of the picture for each layout and sampling.
namespace QuickTimeVrCubicRefs {

struct Geometry {
	int width;
	int height;
	int face;
	int count;
	uint32 seed;
};

struct Block {
	uint32 format;     // the code of the layout in the original: a depth or four characters
	int geometry;
	int sampling;      // 0 nearest, 1 blend, 2 nearest at the highest quality
	uint64 hashes[12];
};

static const Geometry kGeometries[2] = {
	{96, 64, 32, 12, 1u},
	{61, 47, 29, 12, 7u},
};

// The pan, the tilt and the field of view as the bits of the floats, after the camera cut them to
// its limits.
static const uint32 kViews0[12][3] = {
	{0x3f9dd568, 0xbe509178, 0x3e9ecb54},
	{0x4048d0f2, 0x3f90c974, 0x3fa74e4d},
	{0x3ed356a3, 0x3f97cd40, 0x3ef22afd},
	{0x40b702d3, 0xbf7b7622, 0x3f14791b},
	{0x3fe27677, 0x3fb0d85b, 0x3f9a926b},
	{0x3f2ca52a, 0x3e9fc6f7, 0x3f9db8cf},
	{0x3f3a7391, 0xbc89421e, 0x3f5b2852},
	{0x40900e27, 0x3eb73094, 0x3f5c4647},
	{0x404855fc, 0x3fb583a5, 0x3e5a65df},
	{0x409b4c4a, 0x3bc82b17, 0x3f36be32},
	{0x40946516, 0x3fab3cdd, 0x3fb57ded},
	{0x3fb3f34f, 0xbcb594ce, 0x3fef26e9},
};

static const uint32 kViews1[12][3] = {
	{0x3fe11f52, 0x3d85538f, 0x3f01c081},
	{0x3cf033b5, 0x3f13c218, 0x3f23c0f7},
	{0x3fb9fb77, 0xbe882f9a, 0x3ff5d4ec},
	{0x405c4edb, 0xbfa871fa, 0x3f2ea7e2},
	{0x406996db, 0x3ef2f8e0, 0x3fdb5bcb},
	{0x3ff376b2, 0x3e8d30ae, 0x3fb69be2},
	{0x40bf136b, 0x3fb4d813, 0x3fe26b07},
	{0x40204d5e, 0x3f3386a6, 0x3fa61f31},
	{0x409a04df, 0xbe736b42, 0x3fd63867},
	{0x40571d2a, 0xbdcbbe25, 0x3fb0a4e2},
	{0x40852184, 0x3e8c79ab, 0x3ff66f56},
	{0x4089b1a4, 0x3f18956b, 0x3ffe021c},
};

static const Block kBlocks[42] = {
	{0x42475241, 0, 0, {
		0x6217cddb033466b5ull, 0xa5ccaf518384e5b6ull, 0x1f200693b02e9321ull,
		0x8f13171e64287c57ull, 0x2289f58385136093ull, 0x9d687b9b06a126f7ull,
		0x2aae4dccf5d73d61ull, 0x6d4899e254033664ull, 0xbf7025f02b13f71aull,
		0x4b96a53a60ee6cdeull, 0xa7d2bb31bf38aca1ull, 0xe38ea3da78b5edb2ull,
	}},
	{0x42475241, 0, 1, {
		0x89db76d4ccd03a71ull, 0xfe06e1c29776f3c3ull, 0xc0a68b543b311e86ull,
		0x2578c4b64646a324ull, 0xd335e1f3b7752689ull, 0xaf7e6b55ae90b3dcull,
		0x9c3fdeece13e05f5ull, 0x643d3204c20cb85full, 0xd403257416f2a2b4ull,
		0x5d337cbcbbc6f9f4ull, 0x5f89b3fe45129a04ull, 0x9fd00583a20fee90ull,
	}},
	{0x42475241, 0, 2, {
		0xe6e49986941eb66cull, 0x1ed720dc8a0a6b1full, 0xb7392db24c86f573ull,
		0x55fc048ee7d2389full, 0xafe7540a6dca0a0aull, 0x5b14bf136b1f6b7aull,
		0x1c5858b1360b4436ull, 0xb15ee9b668b19f56ull, 0x4f92977fcadc3986ull,
		0x3dd819fddeb86110ull, 0x42df6dd304e35922ull, 0x5b9bcffce7a264c8ull,
	}},
	{0x4C353535, 0, 0, {
		0x2520434970f3c710ull, 0xafe86d445b4e9f2cull, 0x31e193faa73dcff0ull,
		0x7b5c23d4d052efd6ull, 0x9ec0d3cb55d851a3ull, 0xe5b0da19c69ec317ull,
		0x7c75ba3cf1651d2dull, 0xd25cfc2a826434f2ull, 0x3f84aa9aaaff4358ull,
		0xf308c736bd2ef8ecull, 0x75f86665af49c08aull, 0x27f37da6f4d735b0ull,
	}},
	{0x4C353535, 0, 1, {
		0x2b5f10a8bd2826b8ull, 0x1ea44d175e5aadc2ull, 0x0127045e391b1f02ull,
		0xcaaa4513a3df711full, 0x40d0d339282f88d8ull, 0x307e52da1e552e30ull,
		0x72e5f4013720f800ull, 0xb598a658cd8acdcbull, 0xc489024fbcca7f41ull,
		0x4e295fb922c21f4cull, 0xac5504c2e9303092ull, 0xfa513fcd2c62bc76ull,
	}},
	{0x4C353535, 0, 2, {
		0xe0b579f5db026cecull, 0x9c138e57611b9bc9ull, 0x8bf7dd1d9ab0509aull,
		0xd5b50ff64aba81ceull, 0xa7914da1fab671c2ull, 0xffd0cc4739667839ull,
		0x72cf958a27630b99ull, 0xf4c408cef3a335d1ull, 0xe47b449afd095e92ull,
		0x2a6eb601a41d3a72ull, 0x00d7fab959705a61ull, 0xfd2e1fe3c4197f07ull,
	}},
	{0x4C353635, 0, 0, {
		0x2520434970f3c710ull, 0xafe86d445b4e9f2cull, 0x31e193faa73dcff0ull,
		0x7b5c23d4d052efd6ull, 0x9ec0d3cb55d851a3ull, 0xe5b0da19c69ec317ull,
		0x7c75ba3cf1651d2dull, 0xd25cfc2a826434f2ull, 0x3f84aa9aaaff4358ull,
		0xf308c736bd2ef8ecull, 0x75f86665af49c08aull, 0x27f37da6f4d735b0ull,
	}},
	{0x4C353635, 0, 1, {
		0xdc67379456a5ea6full, 0x4eefb75bf04fb218ull, 0x82e5cd3f1491b77full,
		0xf4f303de232205ccull, 0x7a7746603f00505full, 0x9f6d2bb65f756e3eull,
		0x8a001bd74978c81aull, 0x697743251cadf879ull, 0x8d692740506fc05bull,
		0xe9fe9002e5174105ull, 0xec968dc9db3130baull, 0x4e5dac582312a672ull,
	}},
	{0x4C353635, 0, 2, {
		0xe0b579f5db026cecull, 0x9c138e57611b9bc9ull, 0x8bf7dd1d9ab0509aull,
		0xd5b50ff64aba81ceull, 0xa7914da1fab671c2ull, 0xffd0cc4739667839ull,
		0x72cf958a27630b99ull, 0xf4c408cef3a335d1ull, 0xe47b449afd095e92ull,
		0x2a6eb601a41d3a72ull, 0x00d7fab959705a61ull, 0xfd2e1fe3c4197f07ull,
	}},
	{0x00000010, 0, 0, {
		0x2520434970f3c710ull, 0xafe86d445b4e9f2cull, 0x31e193faa73dcff0ull,
		0x7b5c23d4d052efd6ull, 0x9ec0d3cb55d851a3ull, 0xe5b0da19c69ec317ull,
		0x7c75ba3cf1651d2dull, 0xd25cfc2a826434f2ull, 0x3f84aa9aaaff4358ull,
		0xf308c736bd2ef8ecull, 0x75f86665af49c08aull, 0x27f37da6f4d735b0ull,
	}},
	{0x00000010, 0, 1, {
		0x598b8decd4f604ccull, 0x11f3fb847a1945ccull, 0x72df7b697ab87b08ull,
		0x33f89bee1d725d2eull, 0x0069c5824bec1a80ull, 0xbb9809c550b29ca3ull,
		0x62b202f1b30c051bull, 0xae75661358cf3a8eull, 0x9d4f4ed664c345fcull,
		0x82678cf3fda2b0d1ull, 0x490aa7b937287afeull, 0x9976f2499054fdc9ull,
	}},
	{0x00000010, 0, 2, {
		0xcc995c9e93034be7ull, 0xb4b33a5365656647ull, 0x3ab635f9c20d780dull,
		0xdc85158cc8df8da9ull, 0xe52def8bd3c5ce52ull, 0xd243ed980d07cb05ull,
		0x154e6fc4c874e5c3ull, 0x0d60f772f41be2e9ull, 0xdc9e5ac6e8ebd410ull,
		0x912e05caf1037e4bull, 0x14dafc6931d99bfdull, 0x7d3cec1da16446d3ull,
	}},
	{0x00000018, 0, 0, {
		0xe543689edee57e43ull, 0x9f05a687ce242c6eull, 0x4fadbdc1f93c076eull,
		0x3e94a8991065520cull, 0x8c01180ee18ee4ccull, 0x788dcc93153396c0ull,
		0xe3907cc913e8ecb3ull, 0x71de0d9337aab09aull, 0xd0cd6afc85755793ull,
		0x424c6f4ed758e056ull, 0xbf7db97ff399f807ull, 0x600f1fa330632f59ull,
	}},
	{0x00000018, 0, 1, {
		0x2b6198dd1450b9faull, 0x52bb8e5b1753982bull, 0xc415f590cabd5695ull,
		0xb3dd9247674770eeull, 0x2394bcbdb8b39278ull, 0x4f92f2dba25efc0cull,
		0x6d982667cbfeb66aull, 0x35b9713794b6610cull, 0xcb0de3bbf33b0946ull,
		0xbdffe08f4ab6f9b3ull, 0x8d054ee1c6474aafull, 0x7065d88b474aeaa7ull,
	}},
	{0x00000018, 0, 2, {
		0x4465b93d636911c6ull, 0x26376dd786388f5aull, 0xe7460f3b19e96b8cull,
		0xac9d2f6542b16dbbull, 0x3dcba45bfb11e4cdull, 0xabf5a8e4f3661791ull,
		0x95b214b05b486571ull, 0x08d80bfac94422fdull, 0xd88b232b3044d3cdull,
		0x6d48c5f5b6d25ea5ull, 0x3ec76a32b0361f64ull, 0x8c3ac80328d0671eull,
	}},
	{0x00000020, 0, 0, {
		0x6217cddb033466b5ull, 0xa5ccaf518384e5b6ull, 0x1f200693b02e9321ull,
		0x8f13171e64287c57ull, 0x2289f58385136093ull, 0x9d687b9b06a126f7ull,
		0x2aae4dccf5d73d61ull, 0x6d4899e254033664ull, 0xbf7025f02b13f71aull,
		0x4b96a53a60ee6cdeull, 0xa7d2bb31bf38aca1ull, 0xe38ea3da78b5edb2ull,
	}},
	{0x00000020, 0, 1, {
		0x89db76d4ccd03a71ull, 0xfe06e1c29776f3c3ull, 0xc0a68b543b311e86ull,
		0x2578c4b64646a324ull, 0xd335e1f3b7752689ull, 0xaf7e6b55ae90b3dcull,
		0x9c3fdeece13e05f5ull, 0x643d3204c20cb85full, 0xd403257416f2a2b4ull,
		0x5d337cbcbbc6f9f4ull, 0x5f89b3fe45129a04ull, 0x9fd00583a20fee90ull,
	}},
	{0x00000020, 0, 2, {
		0x7144be8cbe672325ull, 0x7144be8cbe672325ull, 0x7144be8cbe672325ull,
		0x7144be8cbe672325ull, 0x7144be8cbe672325ull, 0x7144be8cbe672325ull,
		0x7144be8cbe672325ull, 0x7144be8cbe672325ull, 0x7144be8cbe672325ull,
		0x7144be8cbe672325ull, 0x7144be8cbe672325ull, 0x7144be8cbe672325ull,
	}},
	{0x00000008, 0, 0, {
		0x37183388747ad676ull, 0xc7732bd46a3c8809ull, 0x01c5605642f65df9ull,
		0xafd92633eac3e2fbull, 0x08d7279d5a532abaull, 0x92e871c4692cf4f9ull,
		0x2a68ea802465d868ull, 0x1bf762e5e2886120ull, 0xabc35dba2522cddfull,
		0x6dc65ff9a671cfbeull, 0x568194f4c4046771ull, 0x3dd7e73b53cb7037ull,
	}},
	{0x00000008, 0, 1, {
		0x37183388747ad676ull, 0xc7732bd46a3c8809ull, 0x01c5605642f65df9ull,
		0xafd92633eac3e2fbull, 0x08d7279d5a532abaull, 0x92e871c4692cf4f9ull,
		0x2a68ea802465d868ull, 0x1bf762e5e2886120ull, 0xabc35dba2522cddfull,
		0x6dc65ff9a671cfbeull, 0x568194f4c4046771ull, 0x3dd7e73b53cb7037ull,
	}},
	{0x00000008, 0, 2, {
		0x37183388747ad676ull, 0xc7732bd46a3c8809ull, 0x01c5605642f65df9ull,
		0xafd92633eac3e2fbull, 0x08d7279d5a532abaull, 0x92e871c4692cf4f9ull,
		0x2a68ea802465d868ull, 0x1bf762e5e2886120ull, 0xabc35dba2522cddfull,
		0x6dc65ff9a671cfbeull, 0x568194f4c4046771ull, 0x3dd7e73b53cb7037ull,
	}},
	{0x42475241, 1, 0, {
		0xf21a16142d34f33bull, 0x618ea23a07fc5328ull, 0x553f1b5117e17e36ull,
		0xd7af15792602870bull, 0xccbda648c43902d0ull, 0x490816fc6a821788ull,
		0x1e1ad7f9a717c19bull, 0x7f43ed51a0a3ae6full, 0x8c17607b4bff2bb9ull,
		0xdaaa14155797e317ull, 0xf3e8df0bbf623276ull, 0x4a4dc26397875923ull,
	}},
	{0x42475241, 1, 1, {
		0x0d4a500bf439834dull, 0x76b1c0e2bffe126aull, 0x81108ecb256c716aull,
		0xd4f8c44c1ad2c9a6ull, 0xc53296f83836f260ull, 0x3d1e30a170d99d00ull,
		0x77d47807af330c81ull, 0x62cabc0f9ec8394full, 0x17bd4ef401275299ull,
		0xc49d32a2c470f8c4ull, 0xc6c1b1a82a2626b5ull, 0xc61ae47662f58b65ull,
	}},
	{0x42475241, 1, 2, {
		0xdcc6ad45e42df731ull, 0xbcf9c9ca3177cc9cull, 0x62c3a7ebbe57dd85ull,
		0x35aca61e4e886735ull, 0x93229d494ebeb0b4ull, 0x36f3986c87a2d683ull,
		0x6cbba4cf644f40bfull, 0x51a12bfeb164070dull, 0x79d7c2fc05141d8eull,
		0x13c120b36a4db36bull, 0xaeeec69185380c30ull, 0x758bc02470e6e7d6ull,
	}},
	{0x4C353535, 1, 0, {
		0xe32070b63e14ac63ull, 0x23c61af26cafa9b5ull, 0xe16871aaac3a3510ull,
		0x256fac5080226f1eull, 0xfd45e013d6e7724eull, 0xed4a8f7e4b3825afull,
		0x43524c838bc88401ull, 0x42c51de73a9222bcull, 0xb76e6ef71e85ac4eull,
		0x9136638e4a47a6c7ull, 0xca64cb019fcfde9dull, 0x57fa7f5400c65e42ull,
	}},
	{0x4C353535, 1, 1, {
		0x31778b4798da78b3ull, 0xe59498cdacfe2d63ull, 0x7ed3a4d7537eba77ull,
		0xf7c4c9c4f4798d93ull, 0x992300e19ee17541ull, 0x63ed883125fdd20dull,
		0xa906839e3cbd5d6bull, 0xe39aebbf63f29b1aull, 0x595f638e3601cdeaull,
		0xcb55badb311f6e1cull, 0xdebeb61b76d24507ull, 0x55ab0e835270d778ull,
	}},
	{0x4C353535, 1, 2, {
		0x9d21523a34b968c4ull, 0x7f72b34076981780ull, 0x81e0100d20716c4full,
		0xc9fc8eb248afa997ull, 0x877e123d5b9c082dull, 0x0d9abc51a3680c9cull,
		0x406f03d5dfa3d589ull, 0xd460372309fd0911ull, 0x6ae1e9ff0fdff85full,
		0xd6fe7b33ddfe5d49ull, 0xaa82bef017cfbf19ull, 0x43b32ba3001ca178ull,
	}},
	{0x4C353635, 1, 0, {
		0xe32070b63e14ac63ull, 0x23c61af26cafa9b5ull, 0xe16871aaac3a3510ull,
		0x256fac5080226f1eull, 0xfd45e013d6e7724eull, 0xed4a8f7e4b3825afull,
		0x43524c838bc88401ull, 0x42c51de73a9222bcull, 0xb76e6ef71e85ac4eull,
		0x9136638e4a47a6c7ull, 0xca64cb019fcfde9dull, 0x57fa7f5400c65e42ull,
	}},
	{0x4C353635, 1, 1, {
		0xc12b90c878739ab3ull, 0xe30ab9ba100dab71ull, 0x224b2e9574037a22ull,
		0xdb9a879b742d6025ull, 0x37c5acc8a2b59c0dull, 0x0acbe91a504147a8ull,
		0xdc489c278ef16debull, 0x042a9c08c10cc66bull, 0x08851227154df999ull,
		0x261a0a31bddc5f06ull, 0xdca0f57fcb033204ull, 0x5e3ffaf414203ad2ull,
	}},
	{0x4C353635, 1, 2, {
		0x9d21523a34b968c4ull, 0x7f72b34076981780ull, 0x81e0100d20716c4full,
		0xc9fc8eb248afa997ull, 0x877e123d5b9c082dull, 0x0d9abc51a3680c9cull,
		0x406f03d5dfa3d589ull, 0xd460372309fd0911ull, 0x6ae1e9ff0fdff85full,
		0xd6fe7b33ddfe5d49ull, 0xaa82bef017cfbf19ull, 0x43b32ba3001ca178ull,
	}},
	{0x00000010, 1, 0, {
		0xe32070b63e14ac63ull, 0x23c61af26cafa9b5ull, 0xe16871aaac3a3510ull,
		0x256fac5080226f1eull, 0xfd45e013d6e7724eull, 0xed4a8f7e4b3825afull,
		0x43524c838bc88401ull, 0x42c51de73a9222bcull, 0xb76e6ef71e85ac4eull,
		0x9136638e4a47a6c7ull, 0xca64cb019fcfde9dull, 0x57fa7f5400c65e42ull,
	}},
	{0x00000010, 1, 1, {
		0x5cca05d9a724cf5dull, 0x8fe3db35437d6813ull, 0xb4f5c449068ca99bull,
		0x72d8f3c45fc50504ull, 0x09460351d5a99ffeull, 0x988a3adeae9ba59eull,
		0x20529ac07c3182feull, 0xde19c5bc571e7f4cull, 0x1b74fad0455bbdd1ull,
		0xb7770fe0486fd81eull, 0x6b46284393f8dd79ull, 0x525d2342c7df3fc8ull,
	}},
	{0x00000010, 1, 2, {
		0x40976804cc70c1b7ull, 0xba8df7fd5a074756ull, 0xe1a9667a1866d956ull,
		0x2cab24a2246df7d6ull, 0x880f6c6440853afeull, 0x691549f6f2d07fe7ull,
		0x9908e155db4dbedbull, 0x42529c3adccb9e76ull, 0xc68b1e837025cf7eull,
		0x1a5c1df062c95567ull, 0x9c83e73752bad18aull, 0x147a52304e3f6032ull,
	}},
	{0x00000018, 1, 0, {
		0x9fd5ffb58c5f6d33ull, 0x71234e2c14cd6099ull, 0x68ecd2484e338b73ull,
		0xd643bb05fbf3c754ull, 0xf4a235cf31e830c9ull, 0x9e26dc92e1e8c628ull,
		0x3228e90e3693c08dull, 0x32caefad80ef9a2cull, 0x3026cb40f43fb801ull,
		0x40cfeb876ce5ef78ull, 0x3e2ecee669700b51ull, 0x82b57b3c7fff7c77ull,
	}},
	{0x00000018, 1, 1, {
		0x6ce9ee6f9de21fa2ull, 0xce78814b5a6191b0ull, 0x1b0f4f79175f1e31ull,
		0xb6c0a6c6c8a668f9ull, 0x1d77b5f120d0f655ull, 0x3cb7d0054ef47becull,
		0xf24c0224488b0ab5ull, 0xd98b8a2ca1b57e67ull, 0x2d20d5efb7f65c31ull,
		0x3d26867607f36a2bull, 0xff37202a294ec41full, 0x93e19b52c2734f75ull,
	}},
	{0x00000018, 1, 2, {
		0x45e3c991f7ae3afbull, 0x951207f3c7193ec3ull, 0x37c8831c166c5e94ull,
		0x044f7b5eaaaab5bbull, 0x027486f665a17e74ull, 0x39c1a6f46e8779e1ull,
		0xdd0afd5bc2b807fcull, 0x1533608b26b4e3b5ull, 0xbeeec80a20082e64ull,
		0xe61281e0aa18c386ull, 0xe82cd90fcbddabbfull, 0x24387ecdfd977766ull,
	}},
	{0x00000020, 1, 0, {
		0xf21a16142d34f33bull, 0x618ea23a07fc5328ull, 0x553f1b5117e17e36ull,
		0xd7af15792602870bull, 0xccbda648c43902d0ull, 0x490816fc6a821788ull,
		0x1e1ad7f9a717c19bull, 0x7f43ed51a0a3ae6full, 0x8c17607b4bff2bb9ull,
		0xdaaa14155797e317ull, 0xf3e8df0bbf623276ull, 0x4a4dc26397875923ull,
	}},
	{0x00000020, 1, 1, {
		0x0d4a500bf439834dull, 0x76b1c0e2bffe126aull, 0x81108ecb256c716aull,
		0xd4f8c44c1ad2c9a6ull, 0xc53296f83836f260ull, 0x3d1e30a170d99d00ull,
		0x77d47807af330c81ull, 0x62cabc0f9ec8394full, 0x17bd4ef401275299ull,
		0xc49d32a2c470f8c4ull, 0xc6c1b1a82a2626b5ull, 0xc61ae47662f58b65ull,
	}},
	{0x00000020, 1, 2, {
		0xc451e4e94c4d2745ull, 0xc451e4e94c4d2745ull, 0xc451e4e94c4d2745ull,
		0xc451e4e94c4d2745ull, 0xc451e4e94c4d2745ull, 0xc451e4e94c4d2745ull,
		0xc451e4e94c4d2745ull, 0xc451e4e94c4d2745ull, 0xc451e4e94c4d2745ull,
		0xc451e4e94c4d2745ull, 0xc451e4e94c4d2745ull, 0xc451e4e94c4d2745ull,
	}},
	{0x00000008, 1, 0, {
		0xcf80ffae9fa43380ull, 0x8fb4c9bf3fe5a499ull, 0xc2d2d68b74fe0083ull,
		0xff8e4505dbf3eecaull, 0xd544d879f0473edaull, 0xdf8ecd958d29649eull,
		0x2700ca8a029475d6ull, 0x197c5440e44993c2ull, 0x2ccd6fcb6d40409dull,
		0x25f72c562f8bb0c7ull, 0xa7fb50aa720d8afdull, 0xdc60bec4657a8768ull,
	}},
	{0x00000008, 1, 1, {
		0xcf80ffae9fa43380ull, 0x8fb4c9bf3fe5a499ull, 0xc2d2d68b74fe0083ull,
		0xff8e4505dbf3eecaull, 0xd544d879f0473edaull, 0xdf8ecd958d29649eull,
		0x2700ca8a029475d6ull, 0x197c5440e44993c2ull, 0x2ccd6fcb6d40409dull,
		0x25f72c562f8bb0c7ull, 0xa7fb50aa720d8afdull, 0xdc60bec4657a8768ull,
	}},
	{0x00000008, 1, 2, {
		0xcf80ffae9fa43380ull, 0x8fb4c9bf3fe5a499ull, 0xc2d2d68b74fe0083ull,
		0xff8e4505dbf3eecaull, 0xd544d879f0473edaull, 0xdf8ecd958d29649eull,
		0x2700ca8a029475d6ull, 0x197c5440e44993c2ull, 0x2ccd6fcb6d40409dull,
		0x25f72c562f8bb0c7ull, 0xa7fb50aa720d8afdull, 0xdc60bec4657a8768ull,
	}},
};

// The same for cameras that go anywhere, faces that are not square and faces that are turned and
// scaled by the orientations of a file.
struct ExtendedGeometry {
	int viewWidth;
	int viewHeight;
	int faceWidth;
	int faceHeight;
	int count;
	uint32 seed;
	bool orientations;  // every face has an orientation that the generator makes
};

struct ExtendedBlock {
	uint32 format;
	int geometry;
	int sampling;
	uint64 hashes[16];
};

static const ExtendedGeometry kExtendedGeometries[5] = {
	{80, 60, 40, 24, 16, 3u, true},
	{50, 70, 33, 33, 16, 5u, true},
	{200, 40, 64, 48, 16, 9u, false},
	{9, 7, 16, 16, 16, 11u, true},
	{128, 128, 100, 100, 16, 13u, true},
};

static const uint32 kExtendedViews0[16][3] = {
	{0x405fdf0d, 0xbf507a98, 0x3f2370e6},
	{0x4001bacc, 0xbe8b3966, 0x4008242a},
	{0x4060aa12, 0xbfb32b24, 0x3f70bcf7},
	{0x401e0e9c, 0xbfbf07fb, 0x3eca225f},
	{0x40bd735b, 0xbfb4992a, 0x3ff4d390},
	{0x3f7b6ab8, 0x3dc6bd11, 0x40032316},
	{0x40848e40, 0xbec75d34, 0x4030130c},
	{0x40ac1a7a, 0xbf16e2c4, 0x3e921ae1},
	{0x4088edc4, 0x3f9ae27c, 0x3f90be04},
	{0x3f752960, 0x3fb43238, 0x40196ebe},
	{0x40abb941, 0xbf028e64, 0x3f7d3439},
	{0x403544ba, 0xbf4f0122, 0x401f880e},
	{0x3fb6e640, 0xbfaed5a3, 0x3fc8a8e9},
	{0x3f11b3f0, 0x3eb14abd, 0x4021406d},
	{0x406a4b04, 0xbf8ac704, 0x3e5f0b72},
	{0x4051c92c, 0x3fa82d59, 0x3e1e86b3},
};

static const uint32 kExtendedViews1[16][3] = {
	{0x40b8904d, 0xbf146dab, 0x402a0ae4},
	{0x40871ba8, 0xbe539b44, 0x4007ba5c},
	{0x4008faa4, 0x3f6cac17, 0x3f65415a},
	{0x3f64c388, 0x3f8b4a8f, 0x4037e1df},
	{0x3fbcf41b, 0xbf05ba81, 0x3f0a6013},
	{0x3f2cf53c, 0x3fb20d30, 0x3fc20657},
	{0x3fd67198, 0x3eb82c38, 0x4024dc10},
	{0x4016d19d, 0x3f94cee4, 0x403437f0},
	{0x408fc53c, 0xbd9957de, 0x4027baf7},
	{0x3f82b670, 0xbf73e914, 0x3faea22a},
	{0x3fa01150, 0x3eac1be8, 0x3fd0b981},
	{0x40879530, 0x3e7033b5, 0x3f1ecb54},
	{0x3e8024c0, 0xbf07eaf9, 0x3fc96b5c},
	{0x40ade570, 0x3fbbd06e, 0x3f2e1330},
	{0x3f969870, 0xbfa39336, 0x3fe2378e},
	{0x403b3e98, 0xbfa50cac, 0x3fcec239},
};

static const uint32 kExtendedViews2[16][3] = {
	{0x4080c201, 0xbe23e348, 0x3e0c79ab},
	{0x403e0f34, 0xbf2cd2eb, 0x3fe7277a},
	{0x40bf7ea7, 0xbf62a9f0, 0x3e892b3e},
	{0x3ebff277, 0xbe8c4bea, 0x3e640c85},
	{0x3da35a00, 0x3f62654f, 0x402863ae},
	{0x408c851b, 0xbf3c3d18, 0x3fe65f4e},
	{0x3fae7fdc, 0xbf85f969, 0x40281c30},
	{0x40c08003, 0xbfc5214b, 0x402441a5},
	{0x3f78bc70, 0xbf201709, 0x3fd5595b},
	{0x402d8fa8, 0xbefbd1a3, 0x3f8de1f9},
	{0x3ffb874a, 0x3f7fc033, 0x3ebba866},
	{0x40aa5262, 0x3fc53de4, 0x4022cb0b},
	{0x40558440, 0x3e73c6c3, 0x40192465},
	{0x4098c1bd, 0xbf8da310, 0x401b7452},
	{0x40112d8a, 0x3f49322b, 0x40202555},
	{0x40b3b5d5, 0x3f1c2879, 0x3dfb4861},
};

static const uint32 kExtendedViews3[16][3] = {
	{0x3c230000, 0x3d98a0db, 0x4009f645},
	{0x4096ecc7, 0xbc2e6eb1, 0x3fe51f0a},
	{0x408a08dc, 0xbfb6e083, 0x3ee603cd},
	{0x401cb496, 0xbefe0d8c, 0x3f48cb3a},
	{0x3f04b36c, 0xbf861602, 0x3fde20f6},
	{0x3e0f2800, 0xbf69523a, 0x4010afb8},
	{0x3f3fb946, 0xbf15802f, 0x3fb6be32},
	{0x40b5519b, 0x3e09f921, 0x3fe8b218},
	{0x4091dbf8, 0xbf6310e1, 0x3f08a1fc},
	{0x3fe4d4b0, 0x3fabaf3f, 0x3fc5a4d5},
	{0x3fd4bef1, 0xbebb9185, 0x3e8dd0d0},
	{0x3fe456e0, 0x3e638343, 0x3f9fddd8},
	{0x403fd5de, 0xbf9574bf, 0x3fcbacfd},
	{0x3f7cef98, 0xbfb3aeae, 0x3f8c350a},
	{0x3bea7c00, 0x3fb0e3cb, 0x4034ddcb},
	{0x40102678, 0x3e35c28e, 0x402df974},
};

static const uint32 kExtendedViews4[16][3] = {
	{0x4011e76c, 0x3e9e4211, 0x3f654cca},
	{0x3f20d980, 0x3d5fc274, 0x3fbc7091},
	{0x4048abc6, 0x3f65415a, 0x3ecef5b2},
	{0x3f5f5018, 0xbf875647, 0x3e976096},
	{0x400a9942, 0xbe22d0c3, 0x3d545247},
	{0x40c3ba6c, 0x3ec3f7e7, 0x3fb544bc},
	{0x409213bb, 0x3decfc29, 0x3fa0503a},
	{0x402942ba, 0xbfa0a603, 0x3fb0d2a3},
	{0x40928eb1, 0x3f784a05, 0x40018474},
	{0x4002c4bc, 0xbf827784, 0x3f5288c0},
	{0x4080af6b, 0x3edc4647, 0x3f6b32a2},
	{0x404c1112, 0x3fa1f1b8, 0x4029ee4c},
	{0x3fe8c8f8, 0xbeaa3b81, 0x3fcc6f70},
	{0x40b52991, 0xbe90c3bc, 0x400e4332},
	{0x40739903, 0x3f981d51, 0x3f8c6e3b},
	{0x3ff33218, 0x3f374774, 0x3f9b1bad},
};

static const uint32 (*const kExtendedViews[5])[3] = {
	kExtendedViews0,
	kExtendedViews1,
	kExtendedViews2,
	kExtendedViews3,
	kExtendedViews4,
};

static const ExtendedBlock kExtendedBlocks[18] = {
	{0x42475241, 0, 0, {
		0xb04f07d6b6d5385eull, 0xe1e7aebefe61822bull, 0x36498f40251efe7bull, 0x033778890382d692ull,
		0xb4278df3205e6022ull, 0x490c9413eed75accull, 0x0a0ab7b176e07300ull, 0xe283e458a181c1eeull,
		0xf057863b806c9dadull, 0x3d22cc2713ca9a8dull, 0x69e32849a0a38bdeull, 0x1dfac8908ea9e9beull,
		0xe6e545ee3767078cull, 0xd3fbca847a99c66eull, 0x29357b7c9624e738ull, 0x279545b0f5980b25ull,
	}},
	{0x42475241, 0, 1, {
		0x66a139de486b1d7dull, 0xa254e3db5aeb8bb8ull, 0x7d41f5b1e9660684ull, 0x99a1e8bf5c1a6594ull,
		0xb8388ecd4a4e152full, 0x1afe614b87b5fc46ull, 0x3aa8dbef47ac15b6ull, 0xc9effb0e4f61f275ull,
		0x7700f4a0f5b1913eull, 0xbee348526f84fcb6ull, 0x5e0a2fa23b537b34ull, 0xed5b2257c63f96ebull,
		0xa9f53ad36af7fff3ull, 0x27d0563489d58b33ull, 0x3ee90f51904bd342ull, 0x279545b0f5980b25ull,
	}},
	{0x42475241, 0, 2, {
		0xdffbd2cf099b6b2dull, 0x4fb95e92f17c0b42ull, 0xd40cf66ffef43204ull, 0xa91853bf84152d08ull,
		0x2b590bae8150e613ull, 0x5cd4cbdc864a3c19ull, 0x00326b67b3aad7cdull, 0x5a694aaf0b63c958ull,
		0xa8cc322fcb86528eull, 0xffe6a813f3fcb1ceull, 0x1f71cdaabb05b9eeull, 0xebe1d0fb3a13717aull,
		0xaea8436b3503b57aull, 0x99410389654fcd3aull, 0x5aef25804213e7a3ull, 0x279545b0f5980b25ull,
	}},
	{0x4C353535, 0, 1, {
		0x02af28e22d13c754ull, 0x96e2282f9bf7b2edull, 0x924c0c3dc05523c9ull, 0x325b8ce7b2587da3ull,
		0x6b1ae6eafaa7e52cull, 0x44a8f6698f126d32ull, 0x6949dbe7dfb8603full, 0x052e654fe5bb3369ull,
		0xc59225c6b7ee0b59ull, 0xa399469839c8bce1ull, 0x34e064aee40fc85eull, 0x7ba656f8cdf96e00ull,
		0x14b370a1f0e187fbull, 0xce7adeb619b3b122ull, 0xe8bfa9c549734e6full, 0xe31eb6e648611725ull,
	}},
	{0x00000018, 0, 1, {
		0x3d362ba54b282362ull, 0x7f1b2e6a5df103f0ull, 0xe9b556b51020c921ull, 0x34279e05e038d684ull,
		0x0e1820e8e7be6bcaull, 0xaf0e6c8a1723bcb0ull, 0xe6a3393b9dcc5eb3ull, 0x03f9041c941247fcull,
		0x1c41c6d4890d1a6dull, 0x9ec22c63b3a479e2ull, 0x6bdd3623a0791e82ull, 0xe29c3be5d690ee1aull,
		0xe0f45c849966f62bull, 0x4f85f643f701f8f1ull, 0x3d04a5359fd2d1eeull, 0x55e4f09f6cdd9125ull,
	}},
	{0x4C353635, 1, 0, {
		0xa3d607566d097e7dull, 0xd738d3b33b24081aull, 0x5f29c3127d68e641ull, 0x7ef37dfec4da8c9dull,
		0x165c81a1ba6702daull, 0x1dca24054b319d5cull, 0xab84c8ceb73b51ceull, 0x7e7f66acddd37b8eull,
		0xf6fc2396e424aa70ull, 0xca472ad4cd77e145ull, 0x3040764aea8eaf63ull, 0xf43c7eb87551120eull,
		0x49a3ace9e64c9322ull, 0x1b026ba7389532feull, 0x2370894cf722df67ull, 0x7a8f9f5c874cc577ull,
	}},
	{0x4C353635, 1, 1, {
		0x107e8cf4fe584c53ull, 0xf50e561d7d050183ull, 0x059a9a1024e1f224ull, 0xcb7cd2630b5ac25full,
		0x6f2a6ce2ce2e7666ull, 0x14e7964b6fbc7a7cull, 0x3184903f5df1d9c1ull, 0xbc5d4116eb36c231ull,
		0xe025aa853dded6f3ull, 0x200aeb4a181f362eull, 0x7e124018f9d6c17eull, 0x4843652c7e957cffull,
		0x1de46762f28b8423ull, 0xd98ceda88bc60b59ull, 0xc35ff84c616a4cedull, 0xaaaa0eec1bdf2928ull,
	}},
	{0x4C353635, 1, 2, {
		0x28e623db17fe5a98ull, 0x0d8700a513a32d71ull, 0xed011ef56211da01ull, 0x3920b866e530a736ull,
		0x910a2921e892cd74ull, 0x6edc00d4956524e0ull, 0x803e6107869a8ca4ull, 0xa7bd49c40dafea22ull,
		0xcf1147c68787f6fdull, 0x1ebc230a66ebf15cull, 0x92c0d48b936445feull, 0x2ce96c514b69ab3cull,
		0xbe6f5e67013e51aeull, 0xb590560136fcf5dcull, 0xabe40d149e9291e4ull, 0xa548603bcd2a7606ull,
	}},
	{0x00000008, 1, 0, {
		0xf757ae591c5acaacull, 0x5b6b05a52148c591ull, 0x10cc377d2b0bd0faull, 0xeab334ba61719cafull,
		0x594ba6ea5e39e310ull, 0x0022bfea05052cadull, 0x086ae0574bcc5c26ull, 0x7e6f7de6097c11d3ull,
		0xdf2a1697a55276daull, 0x1b11dfd0532958f5ull, 0xd95f4f5fc07208baull, 0x4b6f22901243f385ull,
		0xd714f1d3e0aef2b7ull, 0x380fc6efb0b31208ull, 0xf7bb461287c36452ull, 0x56f69bbbc2bd8baaull,
	}},
	{0x42475241, 2, 1, {
		0x694fd5187928c29cull, 0xb51829672302bfa9ull, 0x3e13a556a8c68711ull, 0x668cdf1b246a787aull,
		0xea245313a6a4c20aull, 0xb65ce83e4516413eull, 0x7754169649ee8b86ull, 0xa0a6ca43026e7aacull,
		0xa39f1d0d2ba7086cull, 0xcf193dd600a7e934ull, 0x0daa8921ac843cd6ull, 0xb6d9136b0bc72ce0ull,
		0x125e16fa5ef4c163ull, 0x99b58a75d595b289ull, 0x21dd4bd373d417e1ull, 0xb401860a0fd77a8full,
	}},
	{0x00000010, 2, 1, {
		0x9fc67f27be9f3aebull, 0xb4e62f723c8eb40aull, 0x5095049ed736bf7dull, 0x585c95b819fb4161ull,
		0xa6cf69cb8b0a0a1bull, 0xda9896d36c1b8661ull, 0x740ff8fa1e619113ull, 0x224f0098f75c3899ull,
		0xeb7f02fc60f9c7edull, 0xf772577276ea5360ull, 0xfa37060b0b999eceull, 0x03081a3b9d6bad7cull,
		0xdd55a6c85566c83full, 0x8bb2a11f150e86c6ull, 0xe3fc8636cceea365ull, 0x6dd004f93b92f3ffull,
	}},
	{0x00000020, 2, 1, {
		0x694fd5187928c29cull, 0xb51829672302bfa9ull, 0x3e13a556a8c68711ull, 0x668cdf1b246a787aull,
		0xea245313a6a4c20aull, 0xb65ce83e4516413eull, 0x7754169649ee8b86ull, 0xa0a6ca43026e7aacull,
		0xa39f1d0d2ba7086cull, 0xcf193dd600a7e934ull, 0x0daa8921ac843cd6ull, 0xb6d9136b0bc72ce0ull,
		0x125e16fa5ef4c163ull, 0x99b58a75d595b289ull, 0x21dd4bd373d417e1ull, 0xb401860a0fd77a8full,
	}},
	{0x42475241, 3, 0, {
		0x64e895ff0b41511aull, 0xeecc6c196d556740ull, 0x154301c016731bafull, 0x657658bb2a9f0172ull,
		0x4c1c302e927bb32full, 0xfa5278b0a104efe4ull, 0xdbf1ad3781e8fbf2ull, 0xc2bf7be5e63b9f7full,
		0x2e911b18264f13f0ull, 0x43e89175284e5e07ull, 0x4a97623a2069d1c5ull, 0xf293cf61c43a0835ull,
		0x29efeb3d4296ce5aull, 0x5298355296c0c6acull, 0x2782f1f35ea5a70dull, 0xbbe246671ce5c148ull,
	}},
	{0x42475241, 3, 1, {
		0xdb59e728949bd90cull, 0x8a34e5a40954e071ull, 0xd8e25d94c65747f9ull, 0xe0e0723b9db32e3dull,
		0xadb266ed3b75d49dull, 0x8e2d3d37a4a626deull, 0x9d3bd787ec3c88a2ull, 0x48a7f5d39446d4aaull,
		0xb1a8534ad8c700bdull, 0x02632a6bd97d6e97ull, 0x4a97623a2069d1c5ull, 0xd489a8172f55addaull,
		0x8c5d8c2ba00be618ull, 0x3fd507d4b6150034ull, 0xf396ae8be2f1a3b0ull, 0x4a29fb8b33c90235ull,
	}},
	{0x4C353535, 3, 1, {
		0x529edf912fd0bb1bull, 0x7915c6783539dc6bull, 0x3d5a7f6ee5a9df15ull, 0xdf07847fbd020bd5ull,
		0xbba71db3260ee230ull, 0x91f11c3ccc1163c9ull, 0x9e8fa6f10bf330daull, 0x57b0c8ff238cc957ull,
		0x0600b13bcbf19db1ull, 0xa63c6079d75d75c2ull, 0x87778ff12a201135ull, 0x25828d75f7d264eaull,
		0x77feaca3370e1362ull, 0xd3f0071802ff25edull, 0x7baafd5d0b3eae89ull, 0x488413e85772870cull,
	}},
	{0x42475241, 4, 1, {
		0x4c52ba41de880ae7ull, 0xbd1e9117ff5e84dcull, 0x3772f0e126a5dff6ull, 0xce6ffee45eaef734ull,
		0xa97a7a6074da2325ull, 0x462ce0b0317650eaull, 0xf254df1d1669cc84ull, 0x2ad424a7375f22e4ull,
		0x907ae6810825b2c6ull, 0x05b66c79d94faa52ull, 0x41ae5deb7539f185ull, 0xa51faf66a57bbd03ull,
		0x7c4d06d6df59bfedull, 0x00f03cc1123c0efeull, 0xb66088e2d86a812full, 0xd866cb1337ff9eb7ull,
	}},
	{0x4C353635, 4, 1, {
		0xed7afc078000f8b0ull, 0xe28976f59bdc0f28ull, 0xf51e66afd727144cull, 0xc5e4277c7c7a306full,
		0x2afbac467c7e2325ull, 0xb84676dce75ea778ull, 0x2917cf02a4b8d8d3ull, 0x211054872f3997a4ull,
		0x59cb320fdc8d000dull, 0xb4c2f95f8422ddc1ull, 0x33cbb10e0666365bull, 0x1eb817dcdd72cddbull,
		0x4619955082c77f65ull, 0xef246fda9969b4dcull, 0x022264e7ace71937ull, 0x629ca0574be08e54ull,
	}},
	{0x00000018, 4, 1, {
		0x655d7ca9b5a9444bull, 0x631c227d92a7a723ull, 0x15b8bca2df660458ull, 0x62f4db132f563273ull,
		0x04b55b7c78ac2325ull, 0x708bc978b0f28764ull, 0x3d53230afed01afdull, 0x48ecd5b5fd65e81cull,
		0xeda34ec1535b1299ull, 0x45e5287f81a06581ull, 0xe4ff343b258865d8ull, 0xb7e6cc74221a4a69ull,
		0x8ca7193d788c25fbull, 0x97f339479d525effull, 0x4fa3b7b59562b639ull, 0x57bee44d67cae241ull,
	}},
};

// The chain of the answers of the camera for the sequences of calls that vr_cubic_camera.h makes
// again.
static const uint64 kCameraChains[48] = {
	0x8bd0eaeade2408a1ull, 0xaa60e975087c8706ull, 0xd4d970a5634ad2cbull,
	0x7a0bce25a0759e88ull, 0x2c13094ff82506f0ull, 0x81175b08e7dfaab6ull,
	0xe619ff9949a94037ull, 0x9ab9be0050a1fd32ull, 0xac02e61794a23cbeull,
	0xd4a776a1a85baa11ull, 0xf39a112248fcbb9dull, 0x49ea1adf6df568daull,
	0x94b16218797c9b33ull, 0x3220c95d598ad01bull, 0x23a87e447c6265c7ull,
	0x83b15285ace97d21ull, 0xebd39f326edee349ull, 0xdae0e70e106872c1ull,
	0xe4b349e930bfb345ull, 0xc4ba59e08041dcc6ull, 0x9df59b8a2de71208ull,
	0x6ca92699c708472full, 0xb469d7f5b2a2ab88ull, 0x86e6e78c04470635ull,
	0x1d1e5e64153ba136ull, 0x79abd15e64d2ac55ull, 0x5d0c4f9e8aa64b0dull,
	0x7b6fa67110a4604cull, 0x2cd2c013b44a52f6ull, 0x4d166df79c1ed6aaull,
	0x39495474a23e5633ull, 0xda191fe23f551e2eull, 0xb0c05366adbf9d5cull,
	0x424d8df9663ba26aull, 0x1e3f732c2bbbc38aull, 0x0000b46d31b171fbull,
	0xfa8b95d7a2980658ull, 0x1282c2b8a14d33d3ull, 0xe14b8964824839d2ull,
	0x434403bd913d124aull, 0xd270737ae6377d7bull, 0xaba75044d2015d28ull,
	0x69ad7449451435a6ull, 0x3bfa7ebc09e35b26ull, 0x0e7c677d7d878763ull,
	0x91296c70db9cd82full, 0x5656349c5c6ff0fbull, 0xdfdee58ff3524fbbull,
};

// The colours that a viewer of the solid cube must see: for the views that the generator of the
// movies lists, the pixels whose face is not in doubt, with the colour of the face.
struct SolidPoint {
	int x;
	int y;
	int red;
	int green;
	int blue;
};

struct SolidView {
	int pan;   // degrees
	int tilt;
	int fieldOfView;
	int count;
	SolidPoint points[5];
};

static const SolidView kSolidViews[30] = {
	{0, 0, 90, 5, {{64, 64, 220, 40, 40}, {32, 64, 220, 40, 40}, {95, 64, 220, 40, 40}, {64, 32, 220, 40, 40}, {64, 95, 220, 40, 40}}},
	{90, 0, 90, 5, {{64, 64, 240, 220, 30}, {32, 64, 240, 220, 30}, {95, 64, 240, 220, 30}, {64, 32, 240, 220, 30}, {64, 95, 240, 220, 30}}},
	{180, 0, 90, 5, {{64, 64, 40, 80, 230}, {32, 64, 40, 80, 230}, {95, 64, 40, 80, 230}, {64, 32, 40, 80, 230}, {64, 95, 40, 80, 230}}},
	{270, 0, 90, 5, {{64, 64, 40, 180, 60}, {32, 64, 40, 180, 60}, {95, 64, 40, 180, 60}, {64, 32, 40, 180, 60}, {64, 95, 40, 180, 60}}},
	{0, 60, 90, 5, {{64, 64, 220, 40, 220}, {32, 64, 220, 40, 220}, {95, 64, 220, 40, 220}, {64, 32, 220, 40, 220}, {64, 95, 220, 40, 40}}},
	{0, -60, 90, 5, {{64, 64, 30, 210, 220}, {32, 64, 30, 210, 220}, {95, 64, 30, 210, 220}, {64, 32, 220, 40, 40}, {64, 95, 30, 210, 220}}},
	{30, 0, 90, 5, {{64, 64, 220, 40, 40}, {32, 64, 240, 220, 30}, {95, 64, 220, 40, 40}, {64, 32, 220, 40, 40}, {64, 95, 220, 40, 40}}},
	{60, 0, 90, 5, {{64, 64, 240, 220, 30}, {32, 64, 240, 220, 30}, {95, 64, 220, 40, 40}, {64, 32, 240, 220, 30}, {64, 95, 240, 220, 30}}},
	{120, 0, 90, 5, {{64, 64, 240, 220, 30}, {32, 64, 40, 80, 230}, {95, 64, 240, 220, 30}, {64, 32, 240, 220, 30}, {64, 95, 240, 220, 30}}},
	{150, 0, 90, 5, {{64, 64, 40, 80, 230}, {32, 64, 40, 80, 230}, {95, 64, 240, 220, 30}, {64, 32, 40, 80, 230}, {64, 95, 40, 80, 230}}},
	{210, 0, 90, 5, {{64, 64, 40, 80, 230}, {32, 64, 40, 180, 60}, {95, 64, 40, 80, 230}, {64, 32, 40, 80, 230}, {64, 95, 40, 80, 230}}},
	{240, 0, 90, 5, {{64, 64, 40, 180, 60}, {32, 64, 40, 180, 60}, {95, 64, 40, 80, 230}, {64, 32, 40, 180, 60}, {64, 95, 40, 180, 60}}},
	{300, 0, 90, 5, {{64, 64, 40, 180, 60}, {32, 64, 220, 40, 40}, {95, 64, 40, 180, 60}, {64, 32, 40, 180, 60}, {64, 95, 40, 180, 60}}},
	{330, 0, 90, 5, {{64, 64, 220, 40, 40}, {32, 64, 220, 40, 40}, {95, 64, 40, 180, 60}, {64, 32, 220, 40, 40}, {64, 95, 220, 40, 40}}},
	{0, 30, 90, 5, {{64, 64, 220, 40, 40}, {32, 64, 220, 40, 40}, {95, 64, 220, 40, 40}, {64, 32, 220, 40, 220}, {64, 95, 220, 40, 40}}},
	{0, -30, 90, 5, {{64, 64, 220, 40, 40}, {32, 64, 220, 40, 40}, {95, 64, 220, 40, 40}, {64, 32, 220, 40, 40}, {64, 95, 30, 210, 220}}},
	{0, 50, 90, 5, {{64, 64, 220, 40, 220}, {32, 64, 220, 40, 220}, {95, 64, 220, 40, 220}, {64, 32, 220, 40, 220}, {64, 95, 220, 40, 40}}},
	{0, -50, 90, 5, {{64, 64, 30, 210, 220}, {32, 64, 30, 210, 220}, {95, 64, 30, 210, 220}, {64, 32, 220, 40, 40}, {64, 95, 30, 210, 220}}},
	{90, 50, 90, 5, {{64, 64, 220, 40, 220}, {32, 64, 220, 40, 220}, {95, 64, 220, 40, 220}, {64, 32, 220, 40, 220}, {64, 95, 240, 220, 30}}},
	{270, -50, 90, 5, {{64, 64, 30, 210, 220}, {32, 64, 30, 210, 220}, {95, 64, 30, 210, 220}, {64, 32, 40, 180, 60}, {64, 95, 30, 210, 220}}},
	{45, 0, 90, 2, {{32, 64, 240, 220, 30}, {95, 64, 220, 40, 40}}},
	{135, 0, 90, 2, {{32, 64, 40, 80, 230}, {95, 64, 240, 220, 30}}},
	{225, 0, 90, 2, {{32, 64, 40, 180, 60}, {95, 64, 40, 80, 230}}},
	{315, 0, 90, 2, {{32, 64, 220, 40, 40}, {95, 64, 40, 180, 60}}},
	{0, 0, 60, 5, {{64, 64, 220, 40, 40}, {32, 64, 220, 40, 40}, {95, 64, 220, 40, 40}, {64, 32, 220, 40, 40}, {64, 95, 220, 40, 40}}},
	{0, 0, 120, 5, {{64, 64, 220, 40, 40}, {32, 64, 220, 40, 40}, {95, 64, 220, 40, 40}, {64, 32, 220, 40, 40}, {64, 95, 220, 40, 40}}},
	{200, 20, 60, 5, {{64, 64, 40, 80, 230}, {32, 64, 40, 80, 230}, {95, 64, 40, 80, 230}, {64, 32, 40, 80, 230}, {64, 95, 40, 80, 230}}},
	{100, -35, 120, 5, {{64, 64, 240, 220, 30}, {32, 64, 40, 80, 230}, {95, 64, 240, 220, 30}, {64, 32, 240, 220, 30}, {64, 95, 30, 210, 220}}},
	{0, 90, 90, 5, {{64, 64, 220, 40, 220}, {32, 64, 220, 40, 220}, {95, 64, 220, 40, 220}, {64, 32, 220, 40, 220}, {64, 95, 220, 40, 220}}},
	{0, -90, 90, 5, {{64, 64, 30, 210, 220}, {32, 64, 30, 210, 220}, {95, 64, 30, 210, 220}, {64, 32, 30, 210, 220}, {64, 95, 30, 210, 220}}},
};

// A hash of the red, green and blue of every pixel of the picture of a cube made from a panorama,
// as the original drew it, for the views (pan, tilt, field of view in degrees) that follow.
static const int kPanoramaViews[7][3] = {{0, 0, 90}, {90, 0, 90}, {180, 0, 90}, {270, 0, 90}, {45, 20, 70}, {0, 80, 90}, {0, -80, 90}};

static const uint64 kSyntheticHashes[7] = {
	0x3e1442499bc9515full, 0xaa4ef40aa958ef66ull, 0x80c512cec47e02f2ull, 0xa39d754e4bef14b8ull,
	0x0a7e44846de5346eull, 0xb7a297fc0d2d0d82ull, 0x21d600cf2e0768c7ull,
};

static const uint64 kParkingHashes[7] = {
	0x39ddadcc09afc914ull, 0x569fe959796331ccull, 0xfebb9d20911d4d2bull, 0x25aecd0e3afc50f4ull,
	0xf57f77dfc0a1506bull, 0x5bfc017ac178df34ull, 0x7e2cd7403f7a4a39ull,
};

// The faces and the pixels that points of the picture show: the cameras that Generator makes, and a
// chain of the answers of the original for the twelve points of every camera.
struct ProjectionGeometry {
	int viewWidth;
	int viewHeight;
	int faceWidth;
	int faceHeight;
	int count;
	uint32 seed;
	bool orientations;
	uint64 chains[12];
};

static const ProjectionGeometry kProjectionGeometries[4] = {
	{80, 60, 40, 40, 12, 3u, false, {
		0x51b2cf51c8c95e44ull, 0x045432593de9a0e0ull, 0x4e7c09e1ce39125dull,
		0xe847245bb1e88b75ull, 0x695cfc2a2d90a292ull, 0x77e3fc7c36450980ull,
		0x119c1e4d90b4c5eaull, 0xf0d2014b66bfad53ull, 0x17abb6beaa1d65fbull,
		0x4b29470b31ca5df1ull, 0x03deafeeaab19eb7ull, 0x04ac44266f58d7cbull,
	}},
	{61, 47, 29, 29, 12, 5u, true, {
		0x0ae4571b7eeb85b7ull, 0x7c2d9c3ee4b599bcull, 0x9b4554595acd9d48ull,
		0xe612d0719d1e4f57ull, 0xe84c6ad7f07648f1ull, 0x86f9322644f03d51ull,
		0xf74d90696755f253ull, 0x5dc613b98c6f30d9ull, 0x7217fa65ac900be1ull,
		0x7928042c0d717130ull, 0x14319c84b282f057ull, 0xeefd9d7acc15d558ull,
	}},
	{96, 64, 32, 32, 12, 7u, false, {
		0xf1d4f7e767d9a5f8ull, 0x160bf3424e03953dull, 0xf4d34e8c0ebc2882ull,
		0x563537f875cd4689ull, 0x163960a8b9eab982ull, 0x666f4f752b55fb50ull,
		0x5225d8417b760d0full, 0x211e81c71af9c87eull, 0xbaf5cb0cef07b4c5ull,
		0x4dbe24884f398e5cull, 0xbd89893c8d1ac577ull, 0x89bd9b02a5494948ull,
	}},
	{128, 128, 100, 80, 12, 9u, true, {
		0xb9d88e55fc423f89ull, 0x7d1acf07f38b4e20ull, 0x1d9df1fa45cb84b5ull,
		0x97c9ba8686451b50ull, 0x1d9df1fa45cb84b5ull, 0x7ee02fb7ab28a204ull,
		0xa33ab775b842fe08ull, 0x52546a6765c8a770ull, 0xe36ea03cdfe3e318ull,
		0xe0110e4485e69c93ull, 0x3c2970f627e5f563ull, 0xc74f1344aec07264ull,
	}},
};

// The chain of the answers of the view for the sequences of calls that vr_cubic_view.h makes again.
static const uint64 kViewChains[60] = {
	0x727c1c2ba95fcff7ull, 0xf61b120446205e96ull, 0x4c81e5c77f7cd771ull,
	0x6769fdc657dd0fceull, 0x1f393c6650d7deeeull, 0xa72b3ace99658419ull,
	0x49dccaf85b09a438ull, 0x3e29a9d03632ae9full, 0xc5cae1a96139605full,
	0xd2d021c1426d4abeull, 0x2852a9ec8e495d66ull, 0x68760efec15082c0ull,
	0xc230768b88d603e6ull, 0x805f720cea5d949bull, 0xcfa1e62df5b6ff41ull,
	0x4929b0ebcbcb70e5ull, 0x37a9b4f8aedb311aull, 0x71a9f5c12a2d5048ull,
	0x48376d123654de22ull, 0x7adf1f548f48481dull, 0x77a9a7b1d53aa116ull,
	0x8202b9932498934dull, 0x1c9c4f70509c6d25ull, 0x533cb5ffd98fc9ccull,
	0x17472f0beb95185eull, 0x1a38fca161c8012dull, 0xf3d2f07dd1b8f9b7ull,
	0x9d76a533a13ba1c5ull, 0x4dadd45aeae90e3eull, 0xe80f644c8f63f265ull,
	0xa6eb70cf1a38570eull, 0x3e12074308dd8e0cull, 0x99e8c2a6d1f25f0eull,
	0xeda4470eecbc7d05ull, 0x85b1c409af022c8cull, 0x68247656f471779cull,
	0x023708ca41958295ull, 0xaf002d48b864a88cull, 0x306dd7d56541eb03ull,
	0xcb376486c409471eull, 0xa74e326cffc9b9a3ull, 0xfade396ff296f7d0ull,
	0x6ac815df942e841eull, 0xba3b672a748b0a77ull, 0x2cdf06bd6ec8bf6cull,
	0x705f560455460d4bull, 0xcb5ae6e0b70215eeull, 0x03c99360aeebe754ull,
	0x47c4c44e3c26dc60ull, 0x5a6ed82f0b1059c9ull, 0xe4e6bb35a11378d3ull,
	0xb0203619388fffb5ull, 0xaba15fb8d678582cull, 0x243fc68c74778e2full,
	0xf7491a4993c6dfb2ull, 0x8d39c76b5c9f0c83ull, 0x01983711fe49da6aull,
	0xeaf654694d71461cull, 0xe1d25896f9c8ef1aull, 0xcf2209acf20fe018ull,
};

// A hash of the colour bytes of the picture that stands for a face that could not be read, by the
// layout of the picture and the size of the face.
struct PlaceholderCase {
	uint32 format;
	int width;
	int height;
	uint64 hash;
};

static const PlaceholderCase kPlaceholders[20] = {
	{0x42475241, 32, 32, 0xe1e0a68af7312725ull},
	{0x4C353535, 32, 32, 0xa84d27d7bea2e325ull},
	{0x4C353635, 32, 32, 0x2de7b9553cd28025ull},
	{0x18, 32, 32, 0xe1e0a68af7312725ull},
	{0x42475241, 61, 47, 0x9f227111d2be5ef3ull},
	{0x4C353535, 61, 47, 0x125f5741c270f543ull},
	{0x4C353635, 61, 47, 0x5c71849a7aea6de2ull},
	{0x18, 61, 47, 0x9f227111d2be5ef3ull},
	{0x42475241, 200, 130, 0xcebe6e1bce07ab69ull},
	{0x4C353535, 200, 130, 0x328b758e73eeadebull},
	{0x4C353635, 200, 130, 0x3b96e0c8bacae1d2ull},
	{0x18, 200, 130, 0xcebe6e1bce07ab69ull},
	{0x42475241, 300, 260, 0x9e8e00d66c5ecb65ull},
	{0x4C353535, 300, 260, 0xc453017987a9a625ull},
	{0x4C353635, 300, 260, 0x05afc84a2f420ea5ull},
	{0x18, 300, 260, 0x9e8e00d66c5ecb65ull},
	{0x42475241, 40, 300, 0xce8d87c8c3cd7425ull},
	{0x4C353535, 40, 300, 0x2be599fbcf0445e5ull},
	{0x4C353635, 40, 300, 0x1768eba442a4f225ull},
	{0x18, 40, 300, 0xce8d87c8c3cd7425ull},
};

} // End of namespace QuickTimeVrCubicRefs

#endif
