<h1 style="text-align:center">Project2 实验报告</h1>

<h4 style="text-align:center">24325002 陈浩贤</h4>

## 程序功能简要说明

```bash
Options:
  -i              <input>             Specify input file     # 指定输入文件路径
  -o              <output>            Specify output file    # 指定输出文件路径
  --resize        <w> <h>             Resize image to width and height # 缩放的宽和高
  --alg           <nearest|bilinear>  Resize algorithm (default bilinear) # 缩放的方法, 目前仅支持 bilinear
  --gray                              Convert to grayscale # 转化成灰度图
  --compress      <method>            Compress image (rle|diff) # 压缩仅支持差分朴素哈夫曼压缩
  --decode                            Decode a compressed image # 解码(能自动判断类型, 目前仅支持差分哈夫曼编码解压)
  --open                              Open resulting .ppm in an external OpenCV viewer (non-blocking) # 使用opencv展示图片
  -h                                  Show help message
  --help                              Show help message # 显示帮助
```



## 程序运行截图

缩放

![](/Users/piggy/Library/Application Support/typora-user-images/image-20251111165546286.png)

灰度转化

![](/Users/piggy/Library/Application Support/typora-user-images/image-20251111165717719.png)

压缩并解压

![image-20251111170010653](/Users/piggy/Library/Application Support/typora-user-images/image-20251111170010653.png)

![image-20251111170115503](/Users/piggy/Library/Application Support/typora-user-images/image-20251111170115503.png)

![image-20251111170127886](/Users/piggy/Library/Application Support/typora-user-images/image-20251111170127886.png)

压缩比 11% 极高

![image-20251111170621717](/Users/piggy/Library/Application Support/typora-user-images/image-20251111170621717.png)

## 部分关键代码及其说明

```cpp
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
```

灰度部分, 利用灰度公式将rgb转化成灰色, 但是对于color-block效果较差. 

```cpp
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
```

缩放双线性插值部分(仅展示P3), 通过等比例坐标选取原图上的像素复制到新图上.

```cpp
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
```

建出哈夫曼树并分配编码, 

```cpp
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
```

将压缩完毕的内容输出到文件中.

```cpp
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
```

读入编码表, 并且创建一个哈希表用于快速查表 (利用最优前缀码的性质, 每个编码互不为各自的前缀, 所以可以每读入一个bit, 就检查一次是否在编码表中)

```cpp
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
```

还原成图像过程

