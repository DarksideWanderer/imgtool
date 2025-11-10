#pragma once
#include <bits/stdc++.h>
#include "./ppm_define.h"

struct CompressedDiff{
	virtual ~CompressedDiff() = default;
};

struct CompressedPpmDiff : public CompressedDiff {
	int width;
	int height;
	int max_color_value;
	std::vector<std::array<int, 3>> data; // Flattened RGB pixel data
	std::vector<std::array<int, 3>> Hiffmans; // RGB differences
	CompressedPpmDiff(int w, int h, int mcv) : width(w), height(h), max_color_value(mcv) {}
};

struct CompressedPgmDiff : public CompressedDiff {
	int width;
	int height;
	int max_gray_value;
	std::vector<int> data;
	std::vector<int> Hiffmans; // Horizontal differences
	CompressedPgmDiff(int w, int h, int mgv) : width(w), height(h), max_gray_value(mgv) {}
};

void compressRLE(Image* img, const std::string& filename){
	std::cerr<<"RLE compression not implemented yet.\n";
}

void compressDiff(Image* img, const std::string& filename){
	const Ppm* ppm = dynamic_cast<const Ppm*>(img);
	if (ppm){
		int w = ppm->width;
		int h = ppm->height;
		int mcv = ppm->max_color_value;
		CompressedPpmDiff compressed(w, h, mcv);
		// compute horizontal differences per channel
		std::vector<std::array<int,3>> diffs; diffs.reserve(w*h);
		for (int y = 0; y < h; ++y){
			for (int x = 0; x < w; ++x){
				int r = ppm->data[y][x][0];
				int g = ppm->data[y][x][1];
				int b = ppm->data[y][x][2];
				int pr = (x==0)?0:ppm->data[y][x-1][0];
				int pg = (x==0)?0:ppm->data[y][x-1][1];
				int pb = (x==0)?0:ppm->data[y][x-1][2];
				diffs.push_back({r-pr, g-pg, b-pb});
			}
		}
		// build unique symbol table (list unique triplets) and frequency
		std::map<std::tuple<int,int,int>, uint64_t> freq;
		for (auto &t : diffs)
			freq[std::make_tuple(t[0], t[1], t[2])]++;
		// collect symbols in deterministic order (map is ordered)
		std::vector<std::tuple<int,int,int>> symbols;
		symbols.reserve(freq.size());
		for (auto &p : freq) symbols.push_back(p.first);

		// build Huffman tree (simple) and derive codes by traversing tree
		struct Node { uint64_t freq; int symbol_idx; int left, right; };
		std::vector<Node> nodes;
		struct PQNode { uint64_t freq; int node_idx; };
		struct Cmp { bool operator()(PQNode const&a, PQNode const&b) const { if (a.freq!=b.freq) return a.freq > b.freq; return a.node_idx > b.node_idx; } };
		std::priority_queue<PQNode, std::vector<PQNode>, Cmp> pq;
		for (size_t i = 0; i < symbols.size(); ++i) {
			nodes.push_back({
				freq[symbols[i]],
				static_cast<int>(i),
				-1,
				-1
			});
			pq.push({nodes.back().freq, static_cast<int>(nodes.size() - 1)});
		}
		if (nodes.empty()) return;
		if (nodes.size() == 1) { // single symbol: assign code 0, len 1
			std::vector<uint64_t> codes(1, 0);
			std::vector<int> lens(1, 1);

			// build packed bitstream: all codes are 0 of length 1
			uint64_t bitcount = static_cast<uint64_t>(diffs.size()) * 1;
			std::vector<uint8_t> packed((bitcount + 7) / 8, 0);

			// serialize
			std::ofstream ofs(filename, std::ios::binary);
			if (!ofs) {
				std::cerr << "Failed to open " << filename << " for writing\n";
				return;
			}
			ofs << "P9\n" << w << " " << h << "\n" << mcv << "\n";

			uint32_t table_n = 1;
			ofs.write(reinterpret_cast<const char*>(&table_n), sizeof(table_n));

			int32_t r = std::get<0>(symbols[0]);
			int32_t g = std::get<1>(symbols[0]);
			int32_t b = std::get<2>(symbols[0]);
			ofs.write(reinterpret_cast<const char*>(&r), sizeof(r));
			ofs.write(reinterpret_cast<const char*>(&g), sizeof(g));
			ofs.write(reinterpret_cast<const char*>(&b), sizeof(b));

			uint8_t len8 = 1;
			ofs.write(reinterpret_cast<const char*>(&len8), sizeof(len8));

			uint64_t bitcount64 = bitcount;
			ofs.write(reinterpret_cast<const char*>(&bitcount64), sizeof(bitcount64));
			if (!packed.empty())
				ofs.write(reinterpret_cast<const char*>(packed.data()), packed.size());
			ofs.close();
			return;
		}
		while (pq.size() > 1) {
			auto a = pq.top();
			pq.pop();
			auto b = pq.top();
			pq.pop();
			int left = a.node_idx;
			int right = b.node_idx;
			nodes.push_back({a.freq + b.freq, -1, left, right});
			pq.push({nodes.back().freq, static_cast<int>(nodes.size() - 1)});
		}
		int root = pq.top().node_idx;
		std::vector<uint64_t> codes(symbols.size(),0); std::vector<int> lens(symbols.size(),0);
		std::function<void(int,uint64_t,int)> dfs = [&](int node_idx, uint64_t code, int len){
			auto &n = nodes[node_idx];
			if (n.symbol_idx >= 0){ codes[n.symbol_idx] = code; lens[n.symbol_idx] = len; return; }
			// left: append 0
			dfs(n.left, (code<<1), len+1);
			// right: append 1
			dfs(n.right, (code<<1)|1u, len+1);
		};
		dfs(root, 0, 0);

		// build symbol->index map using std::map for lookup
		std::map<std::tuple<int,int,int>, uint32_t> sym_to_idx;
		for (uint32_t i = 0; i < symbols.size(); ++i) {
			sym_to_idx[symbols[i]] = i;
		}

		// encode diffs into bitstream
		uint64_t bitcount = 0;
		for (auto &d : diffs) {
			uint32_t idx = sym_to_idx[d];
			bitcount += lens[idx];
		}
		std::vector<uint8_t> packed((bitcount + 7) / 8, 0);
		uint64_t bp = 0;
		auto write_bit = [&](uint8_t bit) {
			size_t byte_idx = bp / 8;
			int bit_in_byte = 7 - (bp % 8);
			packed[byte_idx] |= (bit << bit_in_byte);
			bp++;
		};
		for (auto &d : diffs) {
			uint32_t idx = sym_to_idx[d];
			uint64_t code = codes[idx];
			int len = lens[idx];
			for (int k = len - 1; k >= 0; --k) {
				uint8_t bit = (code >> k) & 1u;
				write_bit(bit);
			}
		}

		// serialize: header + table (symbol + len + code) + bitcount + bitstream
		std::ofstream ofs(filename, std::ios::binary);
		if (!ofs) {
			std::cerr << "Failed to open " << filename << " for writing\n";
			return;
		}
		ofs << "P9\n" << w << " " << h << "\n" << mcv << "\n";

		uint32_t table_n = static_cast<uint32_t>(symbols.size());
		ofs.write(reinterpret_cast<const char*>(&table_n), sizeof(table_n));
		for (uint32_t i = 0; i < table_n; ++i) {
			int32_t r = std::get<0>(symbols[i]);
			int32_t g = std::get<1>(symbols[i]);
			int32_t b = std::get<2>(symbols[i]);
			ofs.write(reinterpret_cast<const char*>(&r), sizeof(r));
			ofs.write(reinterpret_cast<const char*>(&g), sizeof(g));
			ofs.write(reinterpret_cast<const char*>(&b), sizeof(b));
			uint8_t len8 = static_cast<uint8_t>(lens[i]);
			uint64_t code64 = codes[i];
			ofs.write(reinterpret_cast<const char*>(&len8), sizeof(len8));
			ofs.write(reinterpret_cast<const char*>(&code64), sizeof(code64));
		}

		uint64_t bitcount64 = bitcount;
		ofs.write(reinterpret_cast<const char*>(&bitcount64), sizeof(bitcount64));
		if (!packed.empty())
			ofs.write(reinterpret_cast<const char*>(packed.data()), packed.size());
		ofs.close();
		return;
	}
	const Pgm* pgm = dynamic_cast<const Pgm*>(img);
	if (pgm){
		int w = pgm->width;
		int h = pgm->height;
		int mgv = pgm->max_gray_value;
		CompressedPgmDiff compressed(w, h, mgv);
		// compute horizontal differences
		std::vector<int> diffs; diffs.reserve(w*h);
		for (int y = 0; y < h; ++y){
			for (int x = 0; x < w; ++x){
				int v = pgm->data[y][x];
				int pv = (x==0)?0:pgm->data[y][x-1];
				diffs.push_back(v - pv);
			}
		}
		// build unique symbol table and frequency
		std::map<int,uint64_t> freq;
		for (int v : diffs) freq[v]++;
		std::vector<int> symbols;
		for (auto &p : freq) symbols.push_back(p.first);
		if (symbols.empty()) return;
		// build Huffman tree
		struct Node { uint64_t freq; int symidx; int left, right; };
		std::vector<Node> nodes;
		struct PQN{ uint64_t f; int idx; };
		struct CMP{ bool operator()(PQN const &a, PQN const &b) const { if (a.f!=b.f) return a.f > b.f; return a.idx > b.idx; } };
		std::priority_queue<PQN, std::vector<PQN>, CMP> pq;
		for (size_t i = 0; i < symbols.size(); ++i) {
			nodes.push_back({
				freq[symbols[i]],
				static_cast<int>(i),
				-1,
				-1
			});
			pq.push({nodes.back().freq, static_cast<int>(nodes.size() - 1)});
		}

		if (nodes.size() == 1) { // single symbol
			std::vector<int> lens(1, 1);
			std::vector<uint64_t> codes(1, 0);

			uint64_t bitcount = static_cast<uint64_t>(diffs.size());
			std::vector<uint8_t> packed((bitcount + 7) / 8, 0);

			std::ofstream ofs(filename, std::ios::binary);
			if (!ofs) {
				std::cerr << "Failed to open " << filename << " for writing\n";
				return;
			}
			ofs << "P8\n" << w << " " << h << "\n" << mgv << "\n";

			uint32_t table_n = 1;
			ofs.write(reinterpret_cast<const char*>(&table_n), sizeof(table_n));

			int32_t s0 = static_cast<int32_t>(symbols[0]);
			ofs.write(reinterpret_cast<const char*>(&s0), sizeof(s0));

			uint8_t len8 = 1;
			ofs.write(reinterpret_cast<const char*>(&len8), sizeof(len8));

			uint64_t bc = bitcount;
			ofs.write(reinterpret_cast<const char*>(&bc), sizeof(bc));
			if (!packed.empty())
				ofs.write(reinterpret_cast<const char*>(packed.data()), packed.size());
			ofs.close();
			return;
		}

		while (pq.size() > 1) {
			auto a = pq.top();
			pq.pop();
			auto b = pq.top();
			pq.pop();
			int left = a.idx;
			int right = b.idx;
			nodes.push_back({a.f + b.f, -1, left, right});
			pq.push({nodes.back().freq, static_cast<int>(nodes.size() - 1)});
		}

		int root = pq.top().idx;

		std::vector<int> lens(symbols.size(), 0);
		std::function<void(int,int)> dfs = [&](int ni, int d) {
			auto &n = nodes[ni];
			if (n.symidx >= 0) {
				lens[n.symidx] = d;
				return;
			}
			dfs(n.left, d + 1);
			dfs(n.right, d + 1);
		};
		dfs(root, 0);

		// canonical codes
		std::vector<int> idxs(symbols.size());
		for (size_t i = 0; i < idxs.size(); ++i)
			idxs[i] = static_cast<int>(i);

		std::sort(idxs.begin(), idxs.end(), [&](int a, int b) {
			if (lens[a] != lens[b]) return lens[a] < lens[b];
			return symbols[a] < symbols[b];
		});

		uint64_t code = 0;
		int prev_len = 0;
		std::vector<uint64_t> codes(symbols.size(), 0);
		for (int id : idxs) {
			int L = lens[id];
			code <<= (L - prev_len);
			codes[id] = code;
			code++;
			prev_len = L;
		}

		// map symbol->idx
		std::unordered_map<int,int> sym_idx;
		for (size_t i = 0; i < symbols.size(); ++i)
			sym_idx[symbols[i]] = static_cast<int>(i);

		// encode diffs
		uint64_t bitcount = 0;
		for (int v : diffs)
			bitcount += lens[sym_idx[v]];

		std::vector<uint8_t> packed((bitcount + 7) / 8, 0);
		uint64_t bp = 0;
		auto write_bit = [&](uint8_t bit) {
			size_t byte_idx = bp / 8;
			int bit_in_byte = 7 - (bp % 8);
			packed[byte_idx] |= (bit << bit_in_byte);
			bp++;
		};

		for (int v : diffs) {
			int si = sym_idx[v];
			uint64_t c = codes[si];
			int L = lens[si];
			for (int k = L - 1; k >= 0; --k) {
				uint8_t bit = (c >> k) & 1u;
				write_bit(bit);
			}
		}

		// write file: header, table entries (symbol + len), bitcount, bitstream
		std::ofstream ofs(filename, std::ios::binary);
		if (!ofs) {
			std::cerr << "Failed to open " << filename << " for writing\n";
			return;
		}
		ofs << "P8\n" << w << " " << h << "\n" << mgv << "\n";

		uint32_t table_n = static_cast<uint32_t>(symbols.size());
		ofs.write(reinterpret_cast<const char*>(&table_n), sizeof(table_n));
		for (size_t i = 0; i < symbols.size(); ++i) {
			int32_t s = static_cast<int32_t>(symbols[i]);
			ofs.write(reinterpret_cast<const char*>(&s), sizeof(s));
			uint8_t l8 = static_cast<uint8_t>(lens[i]);
			ofs.write(reinterpret_cast<const char*>(&l8), sizeof(l8));
		}

		uint64_t bc = bitcount;
		ofs.write(reinterpret_cast<const char*>(&bc), sizeof(bc));
		if (!packed.empty())
			ofs.write(reinterpret_cast<const char*>(packed.data()), packed.size());
		ofs.close();
		return;
	}
	std::cerr<<"Diff compression not implemented yet.\n";
}