#pragma once
#include <bits/stdc++.h>
#include "./ppm_define.h"

Image* resizeNearest(Image* img, int new_width, int new_height) {
	std::cerr << "resizeNearest not implemented yet.\n";
	return img;
}

Image* resizeBilinear(Image* img, int new_width, int new_height) {
	Ppm* ppm = dynamic_cast<Ppm*>(img);
	if (ppm) {
		Ppm* resized = new Ppm();
		resized->width = new_width;
		resized->height = new_height;
		resized->max_color_value = ppm->max_color_value;
		resized->data.resize(
			new_height,
			std::vector<std::array<int, 3>>(new_width)
		);
		double x_ratio = static_cast<double>(ppm->width) / new_width;
		double y_ratio = static_cast<double>(ppm->height) / new_height;
		for (int i = 0; i < new_height; ++i) {
			for (int j = 0; j < new_width; ++j) {
				double x = j * x_ratio;
				double y = i * y_ratio;
				int x1 = static_cast<int>(x);
				int y1 = static_cast<int>(y);
				int x2 = std::min(x1 + 1, ppm->width - 1);
				int y2 = std::min(y1 + 1, ppm->height - 1);
				double dx = x - x1;
				double dy = y - y1;
				for (int c = 0; c < 3; ++c) {
					double value = (1 - dx) * (1 - dy) * ppm->data[y1][x1][c]
						+ dx * (1 - dy) * ppm->data[y1][x2][c]
						+ (1 - dx) * dy * ppm->data[y2][x1][c]
						+ dx * dy * ppm->data[y2][x2][c];
					resized->data[i][j][c] = static_cast<int>(value);
				}
			}
		}
		delete img;
		return resized;
	}

	Pgm* pgm = dynamic_cast<Pgm*>(img);
	if (pgm) {
		Pgm* resized = new Pgm();
		resized->width = new_width;
		resized->height = new_height;
		resized->max_gray_value = pgm->max_gray_value;
		resized->data.resize(
			new_height,
			std::vector<int>(new_width)
		);
		double x_ratio = static_cast<double>(pgm->width) / new_width;
		double y_ratio = static_cast<double>(pgm->height) / new_height;
		for (int i = 0; i < new_height; ++i) {
			for (int j = 0; j < new_width; ++j) {
				double x = j * x_ratio;
				double y = i * y_ratio;
				int x1 = static_cast<int>(x);
				int y1 = static_cast<int>(y);
				int x2 = std::min(x1 + 1, pgm->width - 1);
				int y2 = std::min(y1 + 1, pgm->height - 1);
				double dx = x - x1;
				double dy = y - y1;
				double value = (1 - dx) * (1 - dy) * pgm->data[y1][x1]
					+ dx * (1 - dy) * pgm->data[y1][x2]
					+ (1 - dx) * dy * pgm->data[y2][x1]
					+ dx * dy * pgm->data[y2][x2];
				resized->data[i][j] = static_cast<int>(value);
			}
		}
		delete img;
		return resized;
	}

	throw std::runtime_error("Input image is neither PPM nor PGM");
	return img;
}
