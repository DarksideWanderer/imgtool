#pragma once
#include <bits/stdc++.h>

struct Image{
	int width;
	int height;
	virtual ~Image() = default;
};

struct Ppm : public virtual Image {
	int max_color_value;
	std::vector<std::vector<std::array<int, 3>>> data; // 2D array of RGB pixels
	Ppm() : Image(), max_color_value(255) {}
};

struct Pgm : public virtual Image {
	int max_gray_value;
	std::vector<std::vector<int>> data; // 2D array of grayscale pixels
	Pgm() : Image(), max_gray_value(255) {}
};

// Load returns a newly allocated Image* (caller takes ownership)
Image* Load(const std::string& filename){
	std::ifstream file(filename);
	if (!file) {
		throw std::runtime_error("Failed to open file: " + filename);
	}
	std::string format;
	file >> format;
	if(format == "P1"){
		throw std::runtime_error("Not supported format: " + format);
	}
	else if(format == "P2"){
		Pgm* pgm = new Pgm();
		auto read_token = [&file]() -> std::string {
			std::string tok;
			while (file >> tok) {
				if (!tok.empty() && tok[0] == '#') {
					// skip rest of the comment line
					std::string rest;
					std::getline(file, rest);
					continue;
				}
				return tok;
			}
			return std::string();
		};
		std::string w_s = read_token();
		std::string h_s = read_token();
		std::string mgv_s = read_token();
		if (w_s.empty() || h_s.empty() || mgv_s.empty()) {
			throw std::runtime_error("Incomplete PGM header in " + filename);
		}
		int w = std::stoi(w_s);
		int h = std::stoi(h_s);
		int mgv = std::stoi(mgv_s);
		pgm->width = w;
		pgm->height = h;
		pgm->max_gray_value = mgv;
		pgm->data.resize(h, std::vector<int>(w));
		for(int i = 0; i < h; ++i){
			for(int j = 0; j < w; ++j){
				int v;
				file >> v;
				pgm->data[i][j] = v;
			}
		}
		return pgm;
	}
	else if(format == "P3"){
		Ppm* ppm = new Ppm();
		auto read_token = [&file]() -> std::string {
			std::string tok;
			while (file >> tok) {
				if (!tok.empty() && tok[0] == '#') {
					// skip rest of the comment line
					std::string rest;
					std::getline(file, rest);
					continue;
				}
				return tok;
			}
			return std::string();
		};
		std::string w_s = read_token();
		std::string h_s = read_token();
		std::string mcv_s = read_token();
		if (w_s.empty() || h_s.empty() || mcv_s.empty()) {
			throw std::runtime_error("Incomplete PPM header in " + filename);
		}
		int w = std::stoi(w_s);
		int h = std::stoi(h_s);
		int mcv = std::stoi(mcv_s);
		ppm->width = w;
		ppm->height = h;
		ppm->max_color_value = mcv;
		ppm->data.resize(h, std::vector<std::array<int, 3>>(w));
		for(int i = 0; i < h; ++i){
			for(int j = 0; j < w; ++j){
				int r, g, b;
				file >> r >> g >> b;
				ppm->data[i][j] = {r, g, b};
			}
		}
		return ppm;
	}
	else if(format == "P4"){
		throw std::runtime_error("Not supported format: " + format);
	}
	else if(format == "P5"){
		Pgm* pgm = new Pgm();
		file.close();
		file.open(filename, std::ios::binary);
		if (!file) {
			throw std::runtime_error("Failed to open file: " + filename);
		}
		auto read_token = [&file]() -> std::string {
			std::string tok;
			while (file >> tok) {
				if (!tok.empty() && tok[0] == '#') {
					// skip rest of the comment line
					std::string rest;
					std::getline(file, rest);
					continue;
				}
				return tok;
			}
			return std::string();
		};
		std::string magic = read_token();
		if (magic != "P5") {
			throw std::runtime_error("Unexpected magic: " + magic);
		}
		std::string w_s = read_token();
		std::string h_s = read_token();
		std::string mgv_s = read_token();
		if (w_s.empty() || h_s.empty() || mgv_s.empty()) {
			throw std::runtime_error("Incomplete PGM header in " + filename);
		}
		int w = std::stoi(w_s);
		int h = std::stoi(h_s);
		int mgv = std::stoi(mgv_s);
		char c; file.get(c); // consume single whitespace character after header
		int bytes_per_sample = (mgv < 256) ? 1 : 2;
		pgm->width = w;
		pgm->height = h;
		pgm->max_gray_value = mgv;
		pgm->data.resize(h, std::vector<int>(w));
		for(int i = 0; i < h; ++i){
			for(int j = 0; j < w; ++j){
				if (bytes_per_sample == 1) {
					unsigned char v;
					file.read(reinterpret_cast<char*>(&v), 1);
					pgm->data[i][j] = static_cast<int>(v);
				} else {
					// two bytes per sample, big-endian
					unsigned char b[2];
					file.read(reinterpret_cast<char*>(b), 2);
					pgm->data[i][j] = (static_cast<int>(b[0]) << 8) | static_cast<int>(b[1]);
				}
			}
		}
		return pgm;
	}
	else if(format == "P6"){
		Ppm* ppm = new Ppm();
		file.close();
		file.open(filename, std::ios::binary);
		if (!file) {
			throw std::runtime_error("Failed to open file: " + filename);
		}
		auto read_token = [&file]() -> std::string {
			std::string tok;
			while (file >> tok) {
				if (!tok.empty() && tok[0] == '#') {
					// skip rest of the comment line
					std::string rest;
					std::getline(file, rest);
					continue;
				}
				return tok;
			}
			return std::string();
		};
		// magic should be P6
		std::string magic = read_token();
		if (magic != "P6") {
			throw std::runtime_error("Unexpected magic: " + magic);
		}
		std::string w_s = read_token();
		std::string h_s = read_token();
		std::string mcv_s = read_token();
		if (w_s.empty() || h_s.empty() || mcv_s.empty()) {
			throw std::runtime_error("Incomplete PPM header in " + filename);
		}
		int w = std::stoi(w_s);
		int h = std::stoi(h_s);
		int mcv = std::stoi(mcv_s);
		ppm->width = w;
		ppm->height = h;
		ppm->max_color_value = mcv;
		ppm->data.resize(h, std::vector<std::array<int, 3>>(w));
		// consume single whitespace character after header (usually a newline)
		char c;
		file.get(c);
		// Determine bytes per sample: 1 if mcv < 256, else 2
		int bytes_per_sample = (mcv < 256) ? 1 : 2;
		for (int y = 0; y < h; ++y) {
			for (int x = 0; x < w; ++x) {
				int channels[3] = {0,0,0};
				for (int ch = 0; ch < 3; ++ch) {
					if (bytes_per_sample == 1) {
						unsigned char v;
						file.read(reinterpret_cast<char*>(&v), 1);
						channels[ch] = static_cast<int>(v);
					} else {
						// two bytes per sample, big-endian
						unsigned char b[2];
						file.read(reinterpret_cast<char*>(b), 2);
						channels[ch] = (static_cast<int>(b[0]) << 8) | static_cast<int>(b[1]);
					}
				}
				ppm->data[y][x][0] = channels[0];
				ppm->data[y][x][1] = channels[1];
				ppm->data[y][x][2] = channels[2];
			}
		}
		return ppm;
	}
	else{
		throw std::runtime_error("Unknown format: " + format);
	}
}

void Write(const Image& img, const std::string& filename){
	std::ofstream file(filename);
	if (!file) {
		throw std::runtime_error("Failed to open file for writing: " + filename);
	}
	const Ppm* ppm = dynamic_cast<const Ppm*>(&img);
	if (ppm) {
		file << "P3\n";
		file << ppm->width << " " << ppm->height << "\n";
		file << ppm->max_color_value << "\n";
		for (const auto& row : ppm->data) {
			for (const auto& pixel : row) {
				file << pixel[0] << " " << pixel[1] << " " << pixel[2] << " ";
			}
			file << "\n";
		}
		return;
	}
	const Pgm* pgm = dynamic_cast<const Pgm*>(&img);
	if (pgm) {
		file << "P2\n";
		file << pgm->width << " " << pgm->height << "\n";
		file << pgm->max_gray_value << "\n";
		for (const auto& row : pgm->data) {
			for (const auto& pixel : row) {
				file << pixel << " ";
			}
			file << "\n";
		}
		return;
	}
	throw std::runtime_error("Unsupported image type for writing.");
}