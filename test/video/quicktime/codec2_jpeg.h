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

#include "common/array.h"
#include "common/base64.h"
#include "common/endian.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/util.h"
#include "graphics/surface.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/component/legacy_manager.h"

namespace QuickTimeCodec2Jpeg {

const uint32 kTagJpeg = MKTAG('j', 'p', 'e', 'g');

/**
 * What PreDecompress of Photo-JPEG answered in the original QuickTime engine.
 *
 * Every row is one question: a description of the size of the table, a display that asked for the
 * bitmap type, and a matrix of the given scale (1, 2, or 4 for half size). The answer is the output
 * type, the pixel size and the extends. QuickTime 1.1 has no rows of a scale other than 1: the tool
 * that collected the rows does not apply the matrix for that release. QuickTime 2.01 has no rows
 * for the display of 8 bits, which the tool cannot run in that release.
 */
struct ExpectedRow {
	uint16 release;
	uint8 display;
	uint8 scale;
	uint8 bitmapType;
	uint8 outputType;
	uint8 wanted;
	uint8 extendWidth;
	uint8 extendHeight;
};

const ExpectedRow kRows160x120[] = {
	{1, 1, 1, 2, 1, 24, 8, 4},
	{1, 2, 1, 1, 1, 24, 8, 4},
	{1, 4, 1, 3, 1, 24, 8, 4},
	{1, 8, 1, 5, 1, 24, 8, 4},
	{1, 16, 1, 6, 1, 24, 8, 4},
	{1, 24, 1, 9, 1, 24, 8, 4},
	{1, 32, 1, 1, 1, 24, 8, 4},
	{2, 1, 1, 2, 1, 24, 8, 4},
	{2, 1, 2, 2, 1, 24, 8, 4},
	{2, 1, 4, 2, 1, 24, 8, 4},
	{2, 2, 1, 1, 1, 24, 8, 4},
	{2, 2, 2, 1, 1, 24, 8, 4},
	{2, 2, 4, 1, 1, 24, 8, 4},
	{2, 4, 1, 3, 1, 24, 8, 4},
	{2, 4, 2, 3, 1, 24, 8, 4},
	{2, 4, 4, 3, 1, 24, 8, 4},
	{2, 8, 1, 5, 1, 24, 8, 4},
	{2, 8, 2, 5, 1, 24, 8, 4},
	{2, 8, 4, 5, 1, 24, 8, 4},
	{2, 16, 1, 6, 1, 24, 8, 4},
	{2, 16, 2, 6, 1, 24, 8, 4},
	{2, 16, 4, 6, 1, 24, 8, 4},
	{2, 24, 1, 9, 1, 24, 8, 4},
	{2, 24, 2, 9, 1, 24, 8, 4},
	{2, 24, 4, 9, 1, 24, 8, 4},
	{2, 32, 1, 1, 1, 24, 8, 4},
	{2, 32, 2, 1, 1, 24, 8, 4},
	{2, 32, 4, 1, 1, 24, 8, 4},
	{212, 1, 1, 2, 1, 24, 8, 4},
	{212, 1, 2, 2, 1, 24, 8, 4},
	{212, 1, 4, 2, 1, 24, 8, 4},
	{212, 2, 1, 1, 1, 24, 8, 4},
	{212, 2, 2, 1, 1, 24, 8, 4},
	{212, 2, 4, 1, 1, 24, 8, 4},
	{212, 4, 1, 3, 1, 24, 8, 4},
	{212, 4, 2, 3, 1, 24, 8, 4},
	{212, 4, 4, 3, 1, 24, 8, 4},
	{212, 8, 1, 5, 1, 24, 8, 4},
	{212, 8, 2, 5, 1, 24, 8, 4},
	{212, 8, 4, 5, 1, 24, 8, 4},
	{212, 16, 1, 6, 1, 24, 8, 4},
	{212, 16, 2, 6, 1, 24, 8, 4},
	{212, 16, 4, 6, 1, 24, 8, 4},
	{212, 24, 1, 9, 1, 24, 8, 4},
	{212, 24, 2, 9, 1, 24, 8, 4},
	{212, 24, 4, 9, 1, 24, 8, 4},
	{212, 32, 1, 16, 1, 24, 8, 4},
	{212, 32, 2, 16, 1, 24, 8, 4},
	{212, 32, 4, 16, 1, 24, 8, 4},
};

const ExpectedRow kRows161x121[] = {
	{1, 16, 1, 6, 1, 24, 8, 4},
	{1, 32, 1, 1, 1, 24, 8, 4},
	{2, 16, 1, 6, 1, 24, 8, 4},
	{2, 16, 2, 6, 1, 24, 8, 4},
	{2, 32, 1, 1, 1, 24, 8, 4},
	{2, 32, 2, 1, 1, 24, 8, 4},
	{212, 16, 1, 6, 1, 24, 8, 4},
	{212, 16, 2, 6, 1, 24, 8, 4},
	{212, 32, 1, 16, 1, 24, 8, 4},
	{212, 32, 2, 16, 1, 24, 8, 4},
};

const ExpectedRow kRows8x8[] = {
	{1, 16, 1, 6, 1, 24, 8, 4},
	{1, 32, 1, 1, 1, 24, 8, 4},
	{2, 16, 1, 6, 1, 24, 8, 4},
	{2, 16, 2, 6, 1, 24, 8, 4},
	{2, 32, 1, 1, 1, 24, 8, 4},
	{2, 32, 2, 1, 1, 24, 8, 4},
	{212, 16, 1, 6, 1, 24, 8, 4},
	{212, 16, 2, 6, 1, 24, 8, 4},
	{212, 32, 1, 16, 1, 24, 8, 4},
	{212, 32, 2, 16, 1, 24, 8, 4},
};

const ExpectedRow kRows640x480[] = {
	{1, 16, 1, 6, 1, 24, 8, 4},
	{1, 32, 1, 1, 1, 24, 8, 4},
	{2, 16, 1, 6, 1, 24, 8, 4},
	{2, 16, 2, 6, 1, 24, 8, 4},
	{2, 32, 1, 1, 1, 24, 8, 4},
	{2, 32, 2, 1, 1, 24, 8, 4},
	{212, 16, 1, 6, 1, 24, 8, 4},
	{212, 16, 2, 6, 1, 24, 8, 4},
	{212, 32, 1, 16, 1, 24, 8, 4},
	{212, 32, 2, 16, 1, 24, 8, 4},
};

/**
 * Photo-JPEG streams that were made for the tests (cjpeg, from pictures that a program drew) and
 * the md5 sums of the pictures that the original engine showed for them in the three releases: 1.1,
 * 2.01, and 2.12. The release 2.12 reads the bytes of the headers as they are, so a comment with
 * stuffed bytes ahead of the tables decodes differently there.
 */
struct Stream {
	const char *name;
	uint16 width;
	uint16 height;
	uint16 depth;
	uint16 size;
	const char *data;
	const char *md5[3];
};

const Stream kStreams[] = {
	{"Grey", 40, 40, 40, 656,
		"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABsSFBcUERsXFhceHBsgKEIrKCUlKFE6PTBCYFVlZF9VXVtqeJmBanGQc1tdhbWGkJ6jq62rZ4C8ybqmx5moq6T/"
		"wAALCAAoACgBAREA/8QAHwAAAQUBAQEBAQEAAAAAAAAAAAECAwQFBgcICQoL/8QAtRAAAgEDAwIEAwUFBAQAAAF9AQIDAAQRBRIhMUEGE1FhByJxFDKBkaEI"
		"I0KxwRVS0fAkM2JyggkKFhcYGRolJicoKSo0NTY3ODk6Q0RFRkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqDhIWGh4iJipKTlJWWl5iZmqKjpKWmp6ip"
		"qrKztLW2t7i5usLDxMXGx8jJytLT1NXW19jZ2uHi4+Tl5ufo6erx8vP09fb3+Pn6/9oACAEBAAA/AM2O2TYjSSFC/wB3C546ZNW7WyiMuJCxKnaVK4BPPfPt"
		"V77DbD/ln/48aX7Hbj/ln+pqvcpBGyqpVT3G6q0TJtQSxl9nTDY4646VdtEMr+e/yQxsS7kZyT/XpT7jVbaB0H2RmQ9WL4Pvx/8AXqG7u5BCLqyCy22drFlO"
		"6NsDg/n1H/6855muGMrgBm646VbVKvyIRp1uoGFLMW46nPH6VSuLL7SVzIEVc5OMk/Qd6Zp6LClxC75jnj2kFRwc4DD1xzTEsgiqrSc4JPAwBn3PvV1Y6t27"
		"KEMMo/dsc5HVT61DeRRxtHh9+4HbtJB7defUiqvlyu+DISzYJ29FGcYx3/8ArfjR2VEZsAFjyePYHt6VeWOpVSo7u1t5IjJcRlxEpbgkfX+VUrT7POxisY2X"
		"A3FWP69fpWrZWEcTeeY9s7DDHPb+XYV//9k=",
		{"4a555d1f74ec8506166e0883d96f753b", "4a555d1f74ec8506166e0883d96f753b", "4a555d1f74ec8506166e0883d96f753b"}},
	{"Color420", 48, 48, 24, 1093,
		"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABsSFBcUERsXFhceHBsgKEIrKCUlKFE6PTBCYFVlZF9VXVtqeJmBanGQc1tdhbWGkJ6jq62rZ4C8ybqmx5moq6T/"
		"2wBDARweHigjKE4rK06kbl1upKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKT/wAARCAAwADADASIAAhEBAxEB/8QA"
		"HwAAAQUBAQEBAQEAAAAAAAAAAAECAwQFBgcICQoL/8QAtRAAAgEDAwIEAwUFBAQAAAF9AQIDAAQRBRIhMUEGE1FhByJxFDKBkaEII0KxwRVS0fAkM2JyggkK"
		"FhcYGRolJicoKSo0NTY3ODk6Q0RFRkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqDhIWGh4iJipKTlJWWl5iZmqKjpKWmp6ipqrKztLW2t7i5usLDxMXG"
		"x8jJytLT1NXW19jZ2uHi4+Tl5ufo6erx8vP09fb3+Pn6/8QAHwEAAwEBAQEBAQEBAQAAAAAAAAECAwQFBgcICQoL/8QAtREAAgECBAQDBAcFBAQAAQJ3AAEC"
		"AxEEBSExBhJBUQdhcRMiMoEIFEKRobHBCSMzUvAVYnLRChYkNOEl8RcYGRomJygpKjU2Nzg5OkNERUZHSElKU1RVVldYWVpjZGVmZ2hpanN0dXZ3eHl6goOE"
		"hYaHiImKkpOUlZaXmJmaoqOkpaanqKmqsrO0tba3uLm6wsPExcbHyMnK0tPU1dbX2Nna4uPk5ebn6Onq8vP09fb3+Pn6/9oADAMBAAIRAxEAPwDMjt02I0kh"
		"Qv8AdwueOmTVu0soml2yFiVO1lK4BPPGc+1MiZNqCWMvs6YbHGc4PFSidhIrqOQWbnuT3r1KrrSTUXbft8vMzjJWLn2C2/55f+PGl+xW/wDzz/U0O8kCq13N"
		"DbBugZSzH/gIPTrTfOkn4sbm3uHH/LNkMbH6ZPPevHl9YTtzv7yrzXUgu44ImVUKqecjdUQKf3l/Oq8skksjPKu184ZcYwRxTa7adaUYJPU7KdaUYpblhUq7"
		"YRhPMuWAPkjIH+0eBUKpV2zXfHNAPvSAFfqOcV11Je6ePSlqY+qs8jo7sWZs5J/CqKsyMGUlWByCDgg1oaupQxAjB+bI/KrU8imNNx8oDhVXB3Z+h5/r/Phq"
		"v3zrjqhsobUbOK8+USgmKU4xuI5B49utV/ssnqv51bSUlwrBiU4PHK8c9/Qev9KFbIAyWAGNxOdx9c5/z71y1JThqTUnOCuiZUqRFIII4I709UqRUr0nI8qE"
		"yO7S1uYzJewljGpO5Dgnj0qnbyR3J2wu7yBSPnXGB+Z7mr10mLOf/rm38qy9AGb1/wDrmf5iuWok3ZHq0nzU5Ns0Usj5ahWMZxj1xwBx+VT2tr5AID"
		"bsgDJHPerSpUipRojSEtj/2Q==",
		{"b527619e816cebc5f64b1a69305d1dac", "b527619e816cebc5f64b1a69305d1dac", "b527619e816cebc5f64b1a69305d1dac"}},
	{"Color444Restart", 40, 40, 24, 1258,
		"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABsSFBcUERsXFhceHBsgKEIrKCUlKFE6PTBCYFVlZF9VXVtqeJmBanGQc1tdhbWGkJ6jq62rZ4C8ybqmx5moq6T/"
		"2wBDARweHigjKE4rK06kbl1upKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKT/wAARCAAoACgDAREAAhEBAxEB/8QA"
		"HwAAAQUBAQEBAQEAAAAAAAAAAAECAwQFBgcICQoL/8QAtRAAAgEDAwIEAwUFBAQAAAF9AQIDAAQRBRIhMUEGE1FhByJxFDKBkaEII0KxwRVS0fAkM2JyggkK"
		"FhcYGRolJicoKSo0NTY3ODk6Q0RFRkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqDhIWGh4iJipKTlJWWl5iZmqKjpKWmp6ipqrKztLW2t7i5usLDxMXG"
		"x8jJytLT1NXW19jZ2uHi4+Tl5ufo6erx8vP09fb3+Pn6/8QAHwEAAwEBAQEBAQEBAQAAAAAAAAECAwQFBgcICQoL/8QAtREAAgECBAQDBAcFBAQAAQJ3AAEC"
		"AxEEBSExBhJBUQdhcRMiMoEIFEKRobHBCSMzUvAVYnLRChYkNOEl8RcYGRomJygpKjU2Nzg5OkNERUZHSElKU1RVVldYWVpjZGVmZ2hpanN0dXZ3eHl6goOE"
		"hYaHiImKkpOUlZaXmJmaoqOkpaanqKmqsrO0tba3uLm6wsPExcbHyMnK0tPU1dbX2Nna4uPk5ebn6Onq8vP09fb3+Pn6/90ABAAD/9oADAMBAAIRAxEAPwDN"
		"jtk2I0khQv8AdwueOmTXszrS5moRvbfX56af5GcWW7WyiMuJCxKnaVK4BPPfPtXHicXUjC8EtdU79NOlvM1cmloXvsNsP+Wf/jxrzfr2I/m/Bf5Ee1mup//Q"
		"sfY7cf8ALP8AU1j9dr/zfgg+sVF1K9ykEbKqlVPcbq7sJXnNN1GduFrylfnZWiZNqCWMvs6YbHHXHSuydOd5OnK1/K/lfdHkQmup/9GS0Qyv57/JDGxLuRnJ"
		"P9eldc6UVB0+rSXyRCfMh9xqttA6D7IzIerF8H34/wDr1yzwsYJXHZEN3dyCEXVkFlts7WLKd0bYHB/PqP8A9ePsIi5Uf//Sz3ma4YyuAGbrjpVQioqyLjsW"
		"1SvVbPKjIvyIRp1uoGFLMW46nPH6Vzp/vJHWn7qP/9NlxZfaSuZAirnJxkn6DvXTiJbfMmOozT0WFLiF3zHPHtIKjg5wGHrjmsWtUl/WgO621GJZBFVWk5wS"
		"eBgDPufes1N3tbT+un9fcP2iSsv0/rfQ/9SRY69Js8eMi3bsoQwyj92xzkdVPrWU078y3OqnNWs9iG8ijjaPD79wO3aSD268+pFc9WTaTtt/Wh1QUOr/AK69"
		"9T//1U8uV3wZCWbBO3oozjGO/wD9b8aqPJGV1stNd7/1+dwbevN0/H7urt/wQ7KiM2ACx5PHsD29KlpSj5/1/wAOFZON23Z7f5eu3p+F7yx12tngxkf/1tJU"
		"rrbPIjIju7W3kiMlxGXESluCR9f5VnJrqdVKTbsupStPs87GKxjZcDcVY/r1+lcNaDnK8UaV6M07s//X1rKwjibzzHtnYYY57fy7ClSTjBJmdH3YpM//2Q==",
		{"d5f3fe8e5d3473f102a12949538cffbc", "d5f3fe8e5d3473f102a12949538cffbc", "d5f3fe8e5d3473f102a12949538cffbc"}},
	{"Color422Odd", 37, 35, 24, 1044,
		"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABsSFBcUERsXFhceHBsgKEIrKCUlKFE6PTBCYFVlZF9VXVtqeJmBanGQc1tdhbWGkJ6jq62rZ4C8ybqmx5moq6T/"
		"2wBDARweHigjKE4rK06kbl1upKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKT/wAARCAAjACUDASEAAhEBAxEB/8QA"
		"HwAAAQUBAQEBAQEAAAAAAAAAAAECAwQFBgcICQoL/8QAtRAAAgEDAwIEAwUFBAQAAAF9AQIDAAQRBRIhMUEGE1FhByJxFDKBkaEII0KxwRVS0fAkM2JyggkK"
		"FhcYGRolJicoKSo0NTY3ODk6Q0RFRkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqDhIWGh4iJipKTlJWWl5iZmqKjpKWmp6ipqrKztLW2t7i5usLDxMXG"
		"x8jJytLT1NXW19jZ2uHi4+Tl5ufo6erx8vP09fb3+Pn6/8QAHwEAAwEBAQEBAQEBAQAAAAAAAAECAwQFBgcICQoL/8QAtREAAgECBAQDBAcFBAQAAQJ3AAEC"
		"AxEEBSExBhJBUQdhcRMiMoEIFEKRobHBCSMzUvAVYnLRChYkNOEl8RcYGRomJygpKjU2Nzg5OkNERUZHSElKU1RVVldYWVpjZGVmZ2hpanN0dXZ3eHl6goOE"
		"hYaHiImKkpOUlZaXmJmaoqOkpaanqKmqsrO0tba3uLm6wsPExcbHyMnK0tPU1dbX2Nna4uPk5ebn6Onq8vP09fb3+Pn6/9oADAMBAAIRAxEAPwDOjtk2I0kh"
		"Uv8AdwueOmTUptlSNyWYMh2kFeM/XNepWxM4ptL8fl2JjKyuRjinBiOwrgeOqPov6+ZUcXOPYd5p9BRS+u1OyNP7Qq9l/XzJYym1BLGW2dMNjjrirsjR29os"
		"zwrJNIxdQ/IAJ6ke/wDSt66abtLvp97Zywb5L2K/9qTyfLchJ4z1VlA/EEdD71HfQJFIrw58iVdyZOceo+oNea3dEt3WpXAyKK1jXlFWR6FKhGUE2TyrtC1e"
		"lj+2WMMicbFETcZ2kf410z1rNd/8jBK+Di/63ZB5cUMQRwC24HftHHI4x3700lkgjjl2nA+TKnKnPp+Oeaw5eW6aM0k0I8kQJZdiqT"
		"wGX/BTRVKHKrctzWMaluv32/QW9XaE/GrOlM6RMUYj5v6Vbs6ruRGVsDFrv+rJbi3knZmUIpyCvJAB4/8Ar/5NM/s+V2TcIyEOQPT9KTjZ3REJpqyJY9PlR3"
		"YbTvOevP6qaKzcE9WdUXG2v6/o1+RT1LrH+NSaX93/AIEf5Vb/AIjOVf8AIvj/AF1ZqqBUqgVTOemSADFFZnYtj//Z",
		{"c4e52bccd677ff12bb418a4182c77806", "c4e52bccd677ff12bb418a4182c77806", "c4e52bccd677ff12bb418a4182c77806"}},
	{"StuffedComment", 48, 48, 24, 1107,
		"/9j/4AAQSkZJRgABAQAAAQABAAD//gAMYWL/AGNk/wBlZv/bAEMAGxIUFxQRGxcWFx4cGyAoQisoJSUoUTo9MEJgVWVkX1VdW2p4mYFqcZBzW12FtYaQnqOr"
		"ratngLzJuqbHmairpP/bAEMBHB4eKCMoTisrTqRuXW6kpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpP/AABEIADAA"
		"MAMBIgACEQEDEQH/xAAfAAABBQEBAQEBAQAAAAAAAAAAAQID"
		"BAUGBwgJCgv/xAC1EAACAQMDAgQDBQUEBAAAAX0BAgMABBEFEiExQQYTUWEHInEUMoGRoQgjQrHBFVLR8CQzYnKCCQoWFxgZGiUmJygpKjQ1Njc4OTpDREVG"
		"R0hJSlNUVVZXWFlaY2RlZmdoaWpzdHV2d3h5eoOEhYaHiImKkpOUlZaXmJmaoqOkpaanqKmqsrO0tba3uLm6wsPExcbHyMnK0tPU1dbX2Nna4eLj5OXm5+jp"
		"6vHy8/T19vf4+fr/xAAfAQADAQEBAQEBAQEBAAAAAAAAAQID"
		"BAUGBwgJCgv/xAC1EQACAQIEBAMEBwUEBAABAncAAQIDEQQFITEGEkFRB2FxEyIygQgUQpGhscEJIzNS8BVictEKFiQ04SXxFxgZGiYnKCkqNTY3ODk6Q0RF"
		"RkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqCg4SFhoeIiYqSk5SVlpeYmZqio6Slpqeoqaqys7S1tre4ubrCw8TFxsfIycrS09TV1tfY2dri4+Tl5ufo"
		"6ery8/T19vf4+fr/2gAMAwEAAhEDEQA/AMyO3TYjSSFC/wB3C546ZNW7SyiaXbIWJU7WUrgE88Zz7UyJk2oJYy+zphscZzg8VKJ2Eiuo5BZue5PevUqutJNR"
		"dt+3y8zOMlYufYLb/nl/48aX7Fb/APPP9TQ7yQKrXc0NsG6BlLMf+Ag9OtN86Sfixube4cf8s2Qxsfpk8968eX1hO3O/vKvNdSC7jgiZVQqp5yN1RAp/eX86"
		"ryySSyM8q7XzhlxjBHFNrtp1pRgk9Tsp1pRiluWFSrthGE8y5YA+SMgf7R4FQqlXbNd8c0A+9IAV+o5xXXUl7p49KWpj6qzyOjuxZmzkn8KoqzIwZSVYHIIO"
		"CDWhq6lDECMH5sj8qtTyKY03HygOFVcHdn6Hn+v8+Gq/fOuOqGyhtRs4rz5RKCYpTjG4jkHj261X+yyeq/nVtJSXCsGJTg8crxz39B6/0oVsgDJYAY3E53H1"
		"zn/PvXLUlOGpNSc4K6JlSpEUggjgjvT1SpFSvScjyoTI7tLW5jMl7CWMak7kOCePSqdvJHcnbC7vIFI+dcYH5nuavXSYs5/+ubfyrL0AZvX/AOuZ/mK5aiTd"
		"kerSfNTk2zRSyPlqFYxnGPXHAHH5VPa2vkAgNuyAMkc96tKlSKlGiNIS2P/Z",
		{"5a672388a80d066a7e55298597a41fb7", "5a672388a80d066a7e55298597a41fb7", "b527619e816cebc5f64b1a69305d1dac"}},
	{"Color440", 40, 40, 24, 1086,
		"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABsSFBcUERsXFhceHBsgKEIrKCUlKFE6PTBCYFVlZF9VXVtqeJmBanGQc1tdhbWGkJ6jq62rZ4C8ybqmx5moq6T/"
		"2wBDARweHigjKE4rK06kbl1upKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKT/wAARCAAoACgDARIAAhEBAxEB/8QA"
		"HwAAAQUBAQEBAQEAAAAAAAAAAAECAwQFBgcICQoL/8QAtRAAAgEDAwIEAwUFBAQAAAF9AQIDAAQRBRIhMUEGE1FhByJxFDKBkaEII0KxwRVS0fAkM2JyggkK"
		"FhcYGRolJicoKSo0NTY3ODk6Q0RFRkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqDhIWGh4iJipKTlJWWl5iZmqKjpKWmp6ipqrKztLW2t7i5usLDxMXG"
		"x8jJytLT1NXW19jZ2uHi4+Tl5ufo6erx8vP09fb3+Pn6/8QAHwEAAwEBAQEBAQEBAQAAAAAAAAECAwQFBgcICQoL/8QAtREAAgECBAQDBAcFBAQAAQJ3AAEC"
		"AxEEBSExBhJBUQdhcRMiMoEIFEKRobHBCSMzUvAVYnLRChYkNOEl8RcYGRomJygpKjU2Nzg5OkNERUZHSElKU1RVVldYWVpjZGVmZ2hpanN0dXZ3eHl6goOE"
		"hYaHiImKkpOUlZaXmJmaoqOkpaanqKmqsrO0tba3uLm6wsPExcbHyMnK0tPU1dbX2Nna4uPk5ebn6Onq8vP09fb3+Pn6/9oADAMBAAIRAxEAPwDNjtk2I0kh"
		"Qv8AdwueOmTVmJk2oJYy+zphscdcdK9ec6l3vbpa36mEZoda2URlxIWJU7SpXAJ5759qt2iGV/Pf5IY2JdyM5J/r0rkrSrSha9np831t1t/XrtzXWg/7DbD/"
		"AJZ/+PGi41W2gdB9kZkPVi+D78f/AF64ZRxMd5P72K8+4v2O3H/LP9TUF3dyCEXVkFlts7WLKd0bYHB/PqP/ANed8R/M/vDmqdxLlII2VVKqe43VnvM1wxlc"
		"AM3XHSuuhOcF7zudVGtOCu3ctqlWVjr0HM8KMyaRCNOt1AwpZi3HU54/SpbdlCGGUfu2Ocjqp9awbcZOXc641E1Yzbiy+0lcyBFXOTjJP0Herl5FHG0eH37g"
		"du0kHt159SKxrTvZm8Ndyhp6LClxC75jnj2kFRwc4DD1xzUvlyu+DISzYJ29FGcYx3/+t+NY7vUporpZBFVWk5wSeBgDPuferHZURmwAWPJ49ge3pU+9umOd"
		"4F5Y6K7Wz5+LZKqUVDZ0RbI7u1t5IjJcRlxEpbgkfX+VFZyZ1Um3JIpWn2edjFYxsuBuKsf16/SiuaVNVHdnZXoRS5jVsrCOJvPMe2dhhjnt/LsKKuK5FZCp"
		"rlVkf//Z",
		{"b4261b1ee9342b0955ee9da420c6aa7a", "b4261b1ee9342b0955ee9da420c6aa7a", "b4261b1ee9342b0955ee9da420c6aa7a"}},
	{"Color420Q100", 36, 36, 24, 3203,
		"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQH/"
		"2wBDAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQH/wAARCAAkACQDASIAAhEBAxEB/8QA"
		"HwAAAQUBAQEBAQEAAAAAAAAAAAECAwQFBgcICQoL/8QAtRAAAgEDAwIEAwUFBAQAAAF9AQIDAAQRBRIhMUEGE1FhByJxFDKBkaEII0KxwRVS0fAkM2JyggkK"
		"FhcYGRolJicoKSo0NTY3ODk6Q0RFRkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqDhIWGh4iJipKTlJWWl5iZmqKjpKWmp6ipqrKztLW2t7i5usLDxMXG"
		"x8jJytLT1NXW19jZ2uHi4+Tl5ufo6erx8vP09fb3+Pn6/8QAHwEAAwEBAQEBAQEBAQAAAAAAAAECAwQFBgcICQoL/8QAtREAAgECBAQDBAcFBAQAAQJ3AAEC"
		"AxEEBSExBhJBUQdhcRMiMoEIFEKRobHBCSMzUvAVYnLRChYkNOEl8RcYGRomJygpKjU2Nzg5OkNERUZHSElKU1RVVldYWVpjZGVmZ2hpanN0dXZ3eHl6goOE"
		"hYaHiImKkpOUlZaXmJmaoqOkpaanqKmqsrO0tba3uLm6wsPExcbHyMnK0tPU1dbX2Nna4uPk5ebn6Onq8vP09fb3+Pn6/9oADAMBAAIRAxEAPwD8L/hh+yP8"
		"Oo/CHw38R/Fn4qat8OtQ+L76rd/D/TtG+GsfjjS7bwvpPifUvAreNfiJrMnjrwleeFfDV1400LxJo9uvhjQfiD4hFp4W1/VJdAjVdDtNd+no/wBjrwH4Q8F/"
		"EfVvEHjbx5pvjv4T+LdH+GviXwbqfww8N2Hhy++JtzqOsWXiDwv4f8d2Pxa17UL+x8OWXhfxVqz69N4AtIruPTtIsryy0W58Tae0Xs/wt1/4X2+ifC3Rfjd8"
		"LNX8f2nwlub+18JSaD8S9P8Ah0L/AMH6l4ov/HF54J8VRaj4C8b/ANs6LB4t13xJq1pPotx4X1iOPxTrdjc6ncRvpE2kfq02gfs1+Gf2VvDH7YH7Vnw78e/G"
		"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",
		{"320ef5e8b46f53f500b273f7dca0418f", "320ef5e8b46f53f500b273f7dca0418f", "320ef5e8b46f53f500b273f7dca0418f"}},
	{"Color420Optimized", 48, 40, 24, 927,
		"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABALDA4MChAODQ4SERATGCgaGBYWGDEjJR0oOjM9PDkzODdASFxOQERXRTc4UG1RV19iZ2hnPk1xeXBkeFxlZ2P/"
		"2wBDARESEhgVGC8aGi9jQjhCY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2P/wAARCAAoADADASIAAhEBAxEB/8QA"
		"GgAAAwEAAwAAAAAAAAAAAAAAAAQFAwECBv/EADAQAAIBAgQDBgUFAQAAAAAAAAECAwQRAAUSITFBYQYTIlFxkRQygaLRM0JTkrHB/8QAGAEBAQEBAQAAAAAA"
		"AAAAAAAABQQGAQP/xAAlEQACAgIBAwMFAAAAAAAAAAABAgADBBEhEjFBIlFhcZGSofD/2gAMAwEAAhEDEQA/AIMNBF3UTzzGMy30AJqFr2ud9hcHz4Yo5dlV"
		"O1TpnZyUYo0ZSwLWOwIa+1jyx1geLREtRA0gi+XS+na97HY8yffD1H39XmEKUyL3jO7eM7Ete5P0/wAw9kvksrKpI788fOtefr9xJ67QRxHBk1AOFP8Ae35x"
		"yMpoRwg+5vzjivzyiytER4WrZybMUfRF1KncnkOu5wvD2ry6ouk1JLRsdkkRu9UE82GxsNuHHfGbYZynRsP5Gegawdm/cxzGCkgdEiKI2+oa7kcLcThdTF/I"
		"n9hjLOIKmGt1VZgZpUWRXga6MpFgR7YRwrj5ViVBW5PuYpRlvWgB5lVIemK2WR6KDMGj/W7tVFtzoJ8W3pbfljBIemHKJjTTCQKGFiGU8GB4g4vtfqXQmSx7"
		"gDzPLdoE0Cn66v8AmCoyIU6prqdTsCSES4Wwvxv7+X1F7naDK6Wu+H7mvp6STxER1TFVttez87G23kemMSC8C/DzGKLTqdjckkC+kXY22sfb0JN77sJ/u0Yq"
		"0V2Z1WnSbJqSi70OYXZ1ltbQrAHTa9jdjxvf6XsicvLKjRSA6gGs9gQCNtgT19sUI4jGRNK8qfuQAksNgbA38fzfb62E16Qzk3YatJJAW5PBTw9Rx88SXu1a"
		"llM5fY9VfUDKyQ9MbpD0wYMLMxmVqYzDMsuo56czVsJkWBGewYg2tc8CPLEvLDRVTtBlULx2Gtkc78he5J6c8GDEGSgt9Jj+PULcdixPE9BluUQ08hqjDpqn"
		"XS7aibi/le3IYqpD0wYMcA6FCjxKaCQAJ//Z",
		{"846cd5f68faac1a5ad65f332125ee65e", "846cd5f68faac1a5ad65f332125ee65e", "846cd5f68faac1a5ad65f332125ee65e"}},
	{"Color420Restart", 48, 48, 24, 1201,
		"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABQODxIPDRQSEBIXFRQYHjIhHhwcHj0sLiQySUBMS0dARkVQWnNiUFVtVkVGZIhlbXd7gYKBTmCNl4x9lnN+gXz/"
		"2wBDARUXFx4aHjshITt8U0ZTfHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHx8fHz/wAARCAAwADADASIAAhEBAxEB/8QA"
		"HwAAAQUBAQEBAQEAAAAAAAAAAAECAwQFBgcICQoL/8QAtRAAAgEDAwIEAwUFBAQAAAF9AQIDAAQRBRIhMUEGE1FhByJxFDKBkaEII0KxwRVS0fAkM2JyggkK"
		"FhcYGRolJicoKSo0NTY3ODk6Q0RFRkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqDhIWGh4iJipKTlJWWl5iZmqKjpKWmp6ipqrKztLW2t7i5usLDxMXG"
		"x8jJytLT1NXW19jZ2uHi4+Tl5ufo6erx8vP09fb3+Pn6/8QAHwEAAwEBAQEBAQEBAQAAAAAAAAECAwQFBgcICQoL/8QAtREAAgECBAQDBAcFBAQAAQJ3AAEC"
		"AxEEBSExBhJBUQdhcRMiMoEIFEKRobHBCSMzUvAVYnLRChYkNOEl8RcYGRomJygpKjU2Nzg5OkNERUZHSElKU1RVVldYWVpjZGVmZ2hpanN0dXZ3eHl6goOE"
		"hYaHiImKkpOUlZaXmJmaoqOkpaanqKmqsrO0tba3uLm6wsPExcbHyMnK0tPU1dbX2Nna4uPk5ebn6Onq8vP09fb3+Pn6/90ABAAG/9oADAMBAAIRAxEAPwDG"
		"itI/LjaaUoZPugLnjOMnnjnPr0q9Y6dC0+2ZnJRtrIVwC2DxkH2qOF49sazxGQR/dw+3jOcHg98/nU4uXEyyIoyGZju7k9T+WPyr2qzxElKMW1v2+Vuvr+Bj"
		"CatoaA0uzH/LH/x4/wCNOGm2g/5Zf+PH/GiSSW2VHv7i3s1ccKyM7n0+UHgdeaj+0S3Py6XeWl3KOsTRtEx/3dx57k+mK8CX1uLs5v72XeoupWvoreFkWIqr"
		"c7hu57YqBTH/AH1/Oqs0ss8rPOmyXOGXBGCOMYP0qOvRo4icKajLVnoUcRKEUty2sdaelxCLzrtgG+zqCqkZyx4H4VXWOtDT08yK4thw0qgr7lecV31Z+6fP"
		"0Z3Zz+tu8skckrFnYsST+FZqO0bq6MVZTkMDgg+tauvIUMAIIPzAg/hV65lQxR7j5AHyoiYO7P0Jz7+vTvz5lZr2jPQh7yGzB9X0+HUDtE6sYZjjAcgZDDHs"
		"ef5VU+wy/wB5PzNXo52LqjqxMXB4GU4wc856A9/6UI2VAyzBRjeTncemc59h/wDXriqznBXWxnVqVKaumf/QsLHUyIVIIyCOQR2qRY6lWOvTlM+dp1CK+js7"
		"yIy6jAzmJS2+M4JGPTOO1Z1rNFeHZbySSTBCMypgheORyR1Nal6mNPuT/wBMm/kaw/C43ajIP+mR/mK4aqTaS0PboPnoyk3sa8enMIlVHMRAxxzjgDg/8BHr"
		"/KrVlYi2BAbdkAZIweM/4/Wrqx1KsdGiNac72uf/2Q==",
		{"82d2bf23a24d621716c3108e908a7a65", "82d2bf23a24d621716c3108e908a7a65", "82d2bf23a24d621716c3108e908a7a65"}},
};

Common::Array<byte> dataOf(const Stream &stream) {
	Common::Array<byte> data;
	data.resize(stream.size);
	Common::String text(stream.data);
	TS_ASSERT(Common::b64DecodeData(text, data.data()));
	return data;
}

QuickTime::Version versionOf(int release) {
	return release == 1 ? QuickTime::kVersion1_1 : (release == 2 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12);
}

QuickTime::Matrix scaleMatrix(int scale) {
	QuickTime::Matrix matrix;
	memset(&matrix, 0, sizeof(matrix));
	matrix.m[0][0] = matrix.m[1][1] = scale == 2 ? 0x20000 : (scale == 4 ? 0x8000 : 0x10000);
	matrix.m[2][2] = 0x40000000;
	return matrix;
}

/**
 * A release of the legacy engine with the built-in decompressors registered.
 */
struct Release {
	QuickTime::Version version;
	QuickTimeLegacy::ComponentManager manager;

	explicit Release(QuickTime::Version version) : version(version), manager(version) {
		QuickTime::registerIndeoJpegCodecs(manager, version);
	}

	QuickTime::ComponentInstance *open() {
		const QuickTime::ComponentDescription looking(MKTAG('d', 'c', 'm', 'p'), kTagJpeg, 0);
		return manager.open(manager.findNext(0, looking));
	}
};

/**
 * One sample description of a movie: what the player keeps between the frames.
 *
 * It negotiates the way the player does and gives the picture of the last frame as the md5 sum of
 * the red, green and blue samples.
 */
class Session {
public:
	Session(Release &release, uint16 width, uint16 height, uint16 depth = 24) : _release(release), _instance(release.open()), _width(width),
			_height(height), _result(QuickTime::kNoErr) {
		if (!_instance) {
			_result = QuickTime::kCodecParamErr;
			return;
		}

		_query.width = width;
		_query.height = height;
		_query.depth = depth;
		_query.sourceRect = Common::Rect(width, height);
		_query.destRect = Common::Rect(width, height);
		_query.bitmapType = QuickTime::kBitmapRgb888;
		_query.outputType = QuickTime::kOutputRaw;
		_result = QuickTime::callPreDecompress(_release.manager, _instance, _query, _capabilities);
		_surface.create(width + _capabilities.extendWidth, height + _capabilities.extendHeight, Graphics::PixelFormat::createFormatRGB24());
	}

	~Session() {
		_surface.free();
		if (_instance)
			_release.manager.close(_instance);
	}

	QuickTime::ComponentResult negotiated() const { return _result; }
	const QuickTime::CodecCapabilities &capabilities() const { return _capabilities; }

	QuickTime::ComponentResult decode(const byte *data, uint32 size, bool firstBand = true) {
		QuickTime::DecompressRequest request = _query;
		request.compressed = data;
		request.compressedSize = size;
		request.frameNumber = ++_frames;
		request.stopRow = _height;
		request.outputType = _capabilities.outputType;
		request.destination = &_surface;
		request.firstBand = firstBand;
		return QuickTime::callDecompressBand(_release.manager, _instance, request);
	}

	QuickTime::ComponentResult decode(const Common::Array<byte> &data, bool firstBand = true) { return decode(data.data(), data.size(), firstBand); }

	Common::String picture() const {
		Common::Array<byte> rgb;
		for (uint y = 0; y < _height; y++) {
			const byte *row = (const byte *)_surface.getBasePtr(0, y);
			for (uint x = 0; x < _width * 3u; x++)
				rgb.push_back(row[x]);
		}

		Common::MemoryReadStream stream(rgb.data(), rgb.size());
		return Common::computeStreamMD5AsString(stream);
	}

private:
	Release &_release;
	QuickTime::ComponentInstance *_instance;
	uint16 _width;
	uint16 _height;
	QuickTime::ComponentResult _result;
	QuickTime::DecompressRequest _query;
	QuickTime::CodecCapabilities _capabilities;
	Graphics::Surface _surface;
	int _frames = 0;
};

/**
 * A small generator of numbers, so that the damage to the streams is the same
 * in every run.
 */
class NumberSource {
public:
	explicit NumberSource(uint32 seed) : _state(seed) {}

	uint32 next() {
		_state = _state * 1664525u + 1013904223u;
		return _state >> 8;
	}

private:
	uint32 _state;
};

} // End of namespace QuickTimeCodec2Jpeg

class QuickTimeCodec2JpegTestSuite : public CxxTest::TestSuite {
public:
	void test_registered_in_every_release() {
		using namespace QuickTimeCodec2Jpeg;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			QuickTime::ComponentInstance *instance = engine.open();
			TSM_ASSERT("component of the release", instance != nullptr);
			if (instance)
				engine.manager.close(instance);
		}
	}

	void test_codec_information() {
		using namespace QuickTime;
		using namespace QuickTimeCodec2Jpeg;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			ComponentInstance *instance = engine.open();
			TS_ASSERT(instance != nullptr);
			if (!instance)
				continue;

			CodecInfo info;
			TS_ASSERT_EQUALS(callGetCodecInfo(engine.manager, instance, info), kNoErr);
			// the module of the newest release marks one more thing in its flags
			TS_ASSERT_EQUALS(info.decompressFlags, kReleases[r] == 212 ? 0x10u : 0u);
			TS_ASSERT_EQUALS(info.formatFlags, 0x2420u);
			TS_ASSERT_EQUALS(info.decompressionSpeed, 397);
			engine.manager.close(instance);
		}
	}

	void test_negotiation_of_the_original() {
		using namespace QuickTimeCodec2Jpeg;
		checkRows(kRows160x120, ARRAYSIZE(kRows160x120), 160, 120);
		checkRows(kRows161x121, ARRAYSIZE(kRows161x121), 161, 121);
		checkRows(kRows8x8, ARRAYSIZE(kRows8x8), 8, 8);
		checkRows(kRows640x480, ARRAYSIZE(kRows640x480), 640, 480);
	}

	void test_a_band_is_32_rows_at_least_and_grows_by_16() {
		using namespace QuickTimeCodec2Jpeg;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session session(engine, 160, 120);
			TS_ASSERT_EQUALS(session.negotiated(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(session.capabilities().bandMinimum, 32);
			TS_ASSERT_EQUALS(session.capabilities().bandIncrement, 16);
		}
	}

	void test_pictures_of_the_original() {
		using namespace QuickTimeCodec2Jpeg;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			for (uint i = 0; i < ARRAYSIZE(kStreams); i++) {
				Release engine(versionOf(kReleases[r]));
				Session session(engine, kStreams[i].width, kStreams[i].height, kStreams[i].depth);
				const Common::Array<byte> data = dataOf(kStreams[i]);
				TSM_ASSERT_EQUALS(kStreams[i].name, session.decode(data), QuickTime::kNoErr);
				TSM_ASSERT_EQUALS(kStreams[i].name, session.picture(), kStreams[i].md5[r]);

				// the same stream again, the way a movie repeats it
				TSM_ASSERT_EQUALS(kStreams[i].name, session.decode(data), QuickTime::kNoErr);
				TSM_ASSERT_EQUALS(kStreams[i].name, session.picture(), kStreams[i].md5[r]);
			}
		}
	}

	void test_a_later_band_of_the_first_row_is_refused() {
		using namespace QuickTimeCodec2Jpeg;
		// the module starts a picture on the first band only: a call that is not the first and
		// begins at the top finds no picture to continue
		Release engine(versionOf(1));
		Session session(engine, kStreams[1].width, kStreams[1].height);
		const Common::Array<byte> data = dataOf(kStreams[1]);
		TS_ASSERT_EQUALS(session.decode(data, false), QuickTime::kCodecInvalidMedia);
		TS_ASSERT_EQUALS(session.decode(data, true), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.picture(), kStreams[1].md5[0]);
	}

	void test_the_size_of_the_picture_is_the_one_of_the_description() {
		using namespace QuickTimeCodec2Jpeg;
		// a description that is smaller than the stream shows the part that it covers; one that is
		// larger or odd does not crash
		static const uint16 kSizes[][2] = {{8, 8}, {16, 16}, {31, 17}, {33, 49}, {48, 48}, {49, 49}, {64, 64}, {200, 100}, {640, 480}};
		static const int kReleases[] = {1, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			for (uint i = 0; i < ARRAYSIZE(kSizes); i++) {
				Release engine(versionOf(kReleases[r]));
				Session session(engine, kSizes[i][0], kSizes[i][1]);
				const Common::Array<byte> data = dataOf(kStreams[1]);
				session.decode(data);
				const Common::String first = session.picture();
				session.decode(data);
				TS_ASSERT_EQUALS(session.picture(), first);
			}
		}
	}

	void test_samples_that_are_not_pictures_are_refused() {
		using namespace QuickTimeCodec2Jpeg;
		Release engine(versionOf(2));
		Session session(engine, 48, 48);
		const Common::Array<byte> good = dataOf(kStreams[1]);
		TS_ASSERT_EQUALS(session.decode(good), QuickTime::kNoErr);
		const Common::String before = session.picture();

		static const byte kSoiOnly[] = {0xFF, 0xD8};
		static const byte kEmptyPicture[] = {0xFF, 0xD8, 0xFF, 0xD9};
		static const byte kNoSof[] = {0xFF, 0xD8, 0xFF, 0xFE, 0x00, 0x04, 'a', 'b', 0xFF, 0xDA, 0x00, 0x02, 0xFF, 0xD9};
		Common::Array<byte> noise;
		for (uint i = 0; i < 400; i++)
			noise.push_back((byte)(i * 37 + 11));

		Common::Array<byte> ones;
		ones.resize(300);
		memset(ones.data(), 0xFF, ones.size());
		Common::Array<byte> zeros;
		zeros.resize(300);

		TS_ASSERT(session.decode(kSoiOnly, sizeof(kSoiOnly)) != QuickTime::kNoErr);
		TS_ASSERT(session.decode(kEmptyPicture, sizeof(kEmptyPicture)) != QuickTime::kNoErr);
		TS_ASSERT(session.decode(kNoSof, sizeof(kNoSof)) != QuickTime::kNoErr);
		TS_ASSERT(session.decode(noise) != QuickTime::kNoErr);
		TS_ASSERT(session.decode(ones) != QuickTime::kNoErr);
		TS_ASSERT(session.decode(zeros) != QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.picture(), before);
	}

	void test_damaged_streams_never_crash() {
		using namespace QuickTimeCodec2Jpeg;
		static const int kReleases[] = {1, 212};
		static const byte kChanges[] = {0x00, 0xFF, 0x80, 0x55};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			for (uint i = 0; i < ARRAYSIZE(kStreams); i++) {
				Release engine(versionOf(kReleases[r]));
				Session session(engine, kStreams[i].width, kStreams[i].height, kStreams[i].depth);
				const Common::Array<byte> good = dataOf(kStreams[i]);

				for (uint k = 0; k < good.size(); k++) {
					for (uint c = 0; c < ARRAYSIZE(kChanges); c++) {
						Common::Array<byte> data = good;
						data[k] = kChanges[c];
						session.decode(data);
					}
				}

				for (uint size = 0; size <= good.size(); size += 3)
					session.decode(good.data(), size);
			}
		}
	}

	void test_streams_with_random_damage_never_crash() {
		using namespace QuickTimeCodec2Jpeg;
		NumberSource numbers(3);
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			for (uint i = 0; i < ARRAYSIZE(kStreams); i++) {
				Session session(engine, kStreams[i].width, kStreams[i].height, kStreams[i].depth);
				const Common::Array<byte> good = dataOf(kStreams[i]);
				for (int round = 0; round < 400; round++) {
					Common::Array<byte> data = good;
					const uint changes = 1 + numbers.next() % 8;
					for (uint k = 0; k < changes; k++)
						data[numbers.next() % data.size()] = (byte)numbers.next();

					session.decode(data);
				}
			}
		}
	}

private:
	void checkRows(const QuickTimeCodec2Jpeg::ExpectedRow *rows, uint count, uint16 width, uint16 height) {
		using namespace QuickTimeCodec2Jpeg;
		for (uint i = 0; i < count; i++) {
			const ExpectedRow &row = rows[i];
			Release engine(versionOf(row.release));
			QuickTime::ComponentInstance *instance = engine.open();
			TS_ASSERT(instance != nullptr);
			if (!instance)
				continue;

			// the identity matrix and no matrix at all are the same request
			for (int variant = 0; variant < (row.scale == 1 ? 2 : 1); variant++) {
				QuickTime::DecompressRequest request;
				request.width = width;
				request.height = height;
				request.depth = 24;
				request.sourceRect = Common::Rect(width, height);
				request.bitmapType = row.bitmapType;
				request.outputType = QuickTime::kOutputBitmap;
				const QuickTime::Matrix matrix = scaleMatrix(row.scale);
				request.matrix = variant == 0 ? &matrix : nullptr;

				QuickTime::CodecCapabilities caps;
				const QuickTime::ComponentResult result = QuickTime::callPreDecompress(engine.manager, instance, request, caps);
				const Common::String what = Common::String::format("%dx%d, release %d, display %d bits (bitmap type %d), scale %d", width, height,
					row.release, row.display, row.bitmapType, row.scale);
				TSM_ASSERT_EQUALS(what.c_str(), (int)caps.outputType, (int)row.outputType);
				TSM_ASSERT_EQUALS(what.c_str(), caps.wantedPixelSize, row.wanted);
				TSM_ASSERT_EQUALS(what.c_str(), caps.extendWidth, row.extendWidth);
				TSM_ASSERT_EQUALS(what.c_str(), caps.extendHeight, row.extendHeight);
				// the codec answers codecConditionErr when it settled on another output type than
				// the one asked for
				TSM_ASSERT_EQUALS(what.c_str(), result, row.outputType == QuickTime::kOutputBitmap ? QuickTime::kNoErr : (int)QuickTime::kCodecConditionErr);
			}

			engine.manager.close(instance);
		}
	}
};
