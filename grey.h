#pragma once
#include <bits/stdc++.h>
#include "./ppm_define.h"

Image* convertToGray(Image* img) {
	const Ppm* ppm = dynamic_cast<const Ppm*>(img);
	if (!ppm) {
		throw std::runtime_error("Input image is not a PPM image");
	}
	Pgm* pgm = new Pgm();
	pgm->width = ppm->width;
	pgm->height = ppm->height;
	pgm->max_gray_value = ppm->max_color_value;
	pgm->data.resize(pgm->height, std::vector<int>(pgm->width));
	for (int i = 0; i < ppm->height; ++i) {
		for (int j = 0; j < ppm->width; ++j) {
			const auto& pixel = ppm->data[i][j];
			int gray = static_cast<int>(
				0.21 * pixel[0]
				+ 0.72 * pixel[1]
				+ 0.07 * pixel[2]
			);
			pgm->data[i][j] = gray;
		}
	}
	delete img;
	return pgm;
}