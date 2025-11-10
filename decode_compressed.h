#pragma once
#include <bits/stdc++.h>
#include "./ppm_define.h"
#include "./compress.h"

// Read the custom binary compressed format (P8 for grayscale, P9 for color)
// and write the decompressed image to `out_filename` using Write().
void decodeCompressed(const std::string& in_filename, const std::string& out_filename){
	std::ifstream ifs(in_filename, std::ios::binary);
	if (!ifs) throw std::runtime_error("Failed to open compressed file: " + in_filename);

	auto read_token = [&ifs]() -> std::string {
		std::string tok;
		while (ifs >> tok) {
			if (!tok.empty() && tok[0] == '#') {
				std::string rest;
				std::getline(ifs, rest);
				continue;
			}
			return tok;
		}
		return std::string();
	};

	std::string magic = read_token();
	if (magic != "P8" && magic != "P9") {
		throw std::runtime_error("Unsupported compressed magic: " + magic);
	}
	std::string w_s = read_token();
	std::string h_s = read_token();
	std::string mcv_s = read_token();
	if (w_s.empty() || h_s.empty() || mcv_s.empty()) throw std::runtime_error("Incomplete header in compressed file");
	int w = std::stoi(w_s);
	int h = std::stoi(h_s);
	int mcv = std::stoi(mcv_s);
	// consume single whitespace after header
	char c; ifs.get(c);

	if (magic == "P9") {
		// read table (symbol entries with code length and code)
		uint32_t table_n = 0; ifs.read(reinterpret_cast<char*>(&table_n), sizeof(table_n));
		std::vector<std::tuple<int32_t,int32_t,int32_t>> symbols;
		symbols.reserve(table_n);
		std::vector<int> code_len(table_n);
		std::vector<uint64_t> codes(table_n);
		for (uint32_t i = 0; i < table_n; ++i) {
			int32_t r, g, b;
			ifs.read(reinterpret_cast<char*>(&r), sizeof(r));
			ifs.read(reinterpret_cast<char*>(&g), sizeof(g));
			ifs.read(reinterpret_cast<char*>(&b), sizeof(b));
			uint8_t len8;
			ifs.read(reinterpret_cast<char*>(&len8), sizeof(len8));
			uint64_t code64;
			ifs.read(reinterpret_cast<char*>(&code64), sizeof(code64));
			symbols.emplace_back(r, g, b);
			code_len[i] = static_cast<int>(len8);
			codes[i] = code64;
		}
		uint64_t bitcount = 0;
		ifs.read(reinterpret_cast<char*>(&bitcount), sizeof(bitcount));
		std::vector<uint8_t> packed((bitcount + 7) / 8);
		if (!packed.empty())
			ifs.read(reinterpret_cast<char*>(packed.data()), packed.size());
		// build fast decode map: map (len, code) -> symbol index
		std::unordered_map<uint64_t,int> decode_map;
		decode_map.reserve(table_n * 2);
		for (uint32_t i = 0; i < table_n; ++i) {
			uint64_t key = (static_cast<uint64_t>(code_len[i]) << 56) | codes[i];
			decode_map[key] = static_cast<int>(i);
		}
	// decode bitstream
		Ppm* ppm = new Ppm();
		ppm->width = w;
		ppm->height = h;
		ppm->max_color_value = mcv;
		ppm->data.resize(h, std::vector<std::array<int,3>>(w));
			uint64_t acc = 0;
			int acc_len = 0;
			uint64_t bits_read = 0;
			int y = 0, x = 0;
			auto read_bit = [&](void) -> int {
				if (bits_read >= bitcount) return -1;
				size_t bidx = bits_read / 8;
				int bit_in_byte = 7 - (bits_read % 8);
				int bit = (packed[bidx] >> bit_in_byte) & 1;
				bits_read++;
				return bit;
			};
			while (true) {
				int b = read_bit();
				if (b < 0) break;
				acc = (acc << 1) | static_cast<uint64_t>(b);
				acc_len++;
				uint64_t key = (static_cast<uint64_t>(acc_len) << 56) | acc;
				auto it = decode_map.find(key);
				if (it != decode_map.end()) {
					int sym_idx = it->second;
					auto s = symbols[sym_idx];
					int dr = std::get<0>(s);
					int dg = std::get<1>(s);
					int db = std::get<2>(s);
					int pr = (x == 0) ? 0 : ppm->data[y][x-1][0];
					int pg = (x == 0) ? 0 : ppm->data[y][x-1][1];
					int pb = (x == 0) ? 0 : ppm->data[y][x-1][2];
					ppm->data[y][x][0] = pr + dr;
					ppm->data[y][x][1] = pg + dg;
					ppm->data[y][x][2] = pb + db;
					x++;
					if (x >= w) { x = 0; y++; }
					acc = 0;
					acc_len = 0;
					if (y >= h) break;
				}
			}
		ifs.close();
		Write(*ppm, out_filename);
		delete ppm;
		return;
	} else {
	// P8 grayscale
	uint32_t table_n = 0;
		ifs.read(reinterpret_cast<char*>(&table_n), sizeof(table_n));

		std::vector<int32_t> symbols;
		symbols.reserve(table_n);
		std::vector<int> code_len;
		code_len.reserve(table_n);
		for (uint32_t i = 0; i < table_n; ++i) {
			int32_t sym;
			ifs.read(reinterpret_cast<char*>(&sym), sizeof(sym));
			uint8_t len8;
			ifs.read(reinterpret_cast<char*>(&len8), sizeof(len8));
			symbols.push_back(sym);
			code_len.push_back(static_cast<int>(len8));
		}
		uint64_t bitcount = 0;
		ifs.read(reinterpret_cast<char*>(&bitcount), sizeof(bitcount));
		std::vector<uint8_t> packed((bitcount + 7) / 8);
		if (!packed.empty())
			ifs.read(reinterpret_cast<char*>(packed.data()), packed.size());
		// canonical codes
		std::vector<int> idxs(table_n);
		for (uint32_t i = 0; i < table_n; ++i)
			idxs[i] = i;

		std::sort(idxs.begin(), idxs.end(), [&](int a, int b) {
			if (code_len[a] != code_len[b])
				return code_len[a] < code_len[b];
			return symbols[a] < symbols[b];
		});

		uint64_t code = 0;
		int prev_len = 0;
		std::vector<uint64_t> codes(table_n, 0);
		for (int id : idxs) {
			int len = code_len[id];
			code <<= (len - prev_len);
			codes[id] = code;
			code++;
			prev_len = len;
		}

		std::unordered_map<uint64_t,int> decode_map;
		for (uint32_t i = 0; i < table_n; ++i) {
			uint64_t k = (static_cast<uint64_t>(code_len[i]) << 56) | codes[i];
			decode_map[k] = static_cast<int>(i);
		}

		Pgm* pgm = new Pgm();
		pgm->width = w;
		pgm->height = h;
		pgm->max_gray_value = mcv;
		pgm->data.resize(h, std::vector<int>(w));

		uint64_t bits_read = 0;
		uint64_t acc = 0;
		int acc_len = 0;
		int y = 0, x = 0;
		auto read_bit = [&](void) -> int {
			if (bits_read >= bitcount)
				return -1;
			size_t bidx = bits_read / 8;
			int bit_in_byte = 7 - (bits_read % 8);
			int bit = (packed[bidx] >> bit_in_byte) & 1;
			bits_read++;
			return bit;
		};

		while (true) {
			int b = read_bit();
			if (b < 0)
				break;
			acc = (acc << 1) | static_cast<uint64_t>(b);
			acc_len++;
			uint64_t key = (static_cast<uint64_t>(acc_len) << 56) | acc;
			auto it = decode_map.find(key);
			if (it != decode_map.end()) {
				int sym_idx = it->second;
				int dv = symbols[sym_idx];
				int pv = (x == 0) ? 0 : pgm->data[y][x-1];
				pgm->data[y][x] = pv + dv;
				x++;
				if (x >= w) {
					x = 0;
					y++;
				}
				acc = 0;
				acc_len = 0;
				if (y >= h)
					break;
			}
		}
		ifs.close();
		Write(*pgm, out_filename);
		delete pgm;
		return;
	}
}