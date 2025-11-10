#include <bits/stdc++.h>
#include "./decode_compressed.h"
#include "./compress.h"
#include "./ppm_define.h"
#include "./grey.h"
#include "./resize.h"
using namespace std;
namespace fs = std::filesystem;
struct Options {
	string input;
	string output;
	bool show_help = false;
	bool to_gray = false;
	bool decode_compressed = false;
	bool compress = false;
	string compress_method;
	int resize_w = 0;
	int resize_h = 0;
	enum class ResizeAlg { NEAREST, BILINEAR } resize_alg = ResizeAlg::BILINEAR;
    bool open_window = false;
};
struct OptionDef {
	string name;
	string arg_name;
	string description;
	int arg_count; // 参数个数
	function<void(Options&, const vector<string>&)> handler;
	function<bool(const Options&)> is_active;
};
struct ConflictRule {
	string a, b;
	string message;
};
void print_help(const char* prog, const vector<OptionDef>& defs) {
	cout << "Usage: " << prog << " [options]\n";
	cout << "A simple image processing tool (pure C++ implementation).\n\n";
	cout << "Options:\n";
	for (auto& d : defs) {
		cout << "  " << setw(15) << left << d.name;
		if (!d.arg_name.empty())
			cout << " " << setw(20) << left << d.arg_name;
		else
			cout << " " << setw(20) << left << "";
		cout << d.description << "\n";
	}
	cout << endl;
}
vector<OptionDef> register_options() {
	return {
		{"-i", "<input>", "Specify input file", 1,
			[](Options& opt, const vector<string>& args){ opt.input = args[0]; },
			[](const Options& opt){ return !opt.input.empty(); }},
		{"-o", "<output>", "Specify output file", 1,
			[](Options& opt, const vector<string>& args){ opt.output = args[0]; },
			[](const Options& opt){ return !opt.output.empty(); }},
		{"--resize", "<w> <h>", "Resize image to width and height", 2,
			[](Options& opt, const vector<string>& args){
				opt.resize_w = stoi(args[0]);
				opt.resize_h = stoi(args[1]);
			},
			[](const Options& opt){ return opt.resize_w && opt.resize_h; }},
		{"--alg", "<nearest|bilinear>", "Resize algorithm (default bilinear)", 1,
			[](Options& opt, const vector<string>& args){
				string v = args[0];
				if (v == "nearest") opt.resize_alg = Options::ResizeAlg::NEAREST;
				else if (v == "bilinear") opt.resize_alg = Options::ResizeAlg::BILINEAR;
				else throw runtime_error("Unknown algorithm: " + v);
			},
			[](const Options&){ return false; }},
		{"--gray", "", "Convert to grayscale", 0,
			[](Options& opt, const vector<string>&){ opt.to_gray = true; },
			[](const Options& opt){ return opt.to_gray; }},
		{"--compress", "<method>", "Compress image (rle|diff)", 1,
			[](Options& opt, const vector<string>& args){ opt.compress = true; opt.compress_method = args[0]; },
			[](const Options& opt){ return opt.compress; }},
		{"--decode", "", "Decode a compressed image", 0,
			[](Options& opt, const vector<string>&){ opt.decode_compressed = true; },
			[](const Options& opt){ return opt.decode_compressed; }},
        {"--open", "", "Open resulting .ppm in an external OpenCV viewer (non-blocking)", 0,
            [](Options& opt, const vector<string>&){ opt.open_window = true; },
            [](const Options& opt){ return opt.open_window; }},
		{"-h", "", "Show help message", 0,
			[](Options& opt, const vector<string>&){ opt.show_help = true; },
			[](const Options& opt){ return opt.show_help; }},
		{"--help", "", "Show help message", 0,
			[](Options& opt, const vector<string>&){ opt.show_help = true; },
			[](const Options& opt){ return opt.show_help; }},
	};
}
vector<ConflictRule> register_conflicts() {
	return {
		{"--compress", "--decode", "Cannot use --compress and --decode together"},
		{"--resize", "--decode", "Cannot resize a compressed file directly"}
	};
}
bool parse_arguments(int argc, char* argv[], Options& opt,
                     const vector<OptionDef>& defs,
                     const vector<ConflictRule>& conflicts) {
	unordered_map<string, const OptionDef*> lookup;
	for (auto& d : defs) lookup[d.name] = &d;
	for (int i = 1; i < argc; ) {
		string arg = argv[i];
		if (!lookup.count(arg)) {
			cerr << "Unknown option: " << arg << "\n";
			return false;
		}
		const OptionDef* def = lookup[arg];
		vector<string> args_for_this;
		for (int j = 0; j < def->arg_count; ++j) {
			if (i + 1 >= argc) {
				cerr << "Error: Option " << arg << " requires " << def->arg_count << " argument(s)\n";
				return false;
			}
			args_for_this.push_back(argv[++i]);
		}
		try {
			def->handler(opt, args_for_this);
		} catch (const exception& e) {
			cerr << "Error while processing " << arg << ": " << e.what() << "\n";
			return false;
		}
		++i;
	}
	unordered_map<string, function<bool(const Options&)>> is_active;
	for (auto& d : defs) is_active[d.name] = d.is_active;

	for (auto& rule : conflicts) {
		bool a = is_active.count(rule.a) ? is_active[rule.a](opt) : false;
		bool b = is_active.count(rule.b) ? is_active[rule.b](opt) : false;
		if (a && b) {
			cerr << "Conflict: " << rule.message << "\n";
			return false;
		}
	}
	if (opt.input.empty() && !opt.show_help) {
		cerr << "Error: input file must be specified with -i\n";
		return false;
	}
	return true;
}
string default_output_name(const string& input, const string& suffix) {
	fs::path p(input);
	string stem = p.stem().string();
	string ext = p.extension().string();
	if (ext.empty()) ext = ".ppm";
	return (p.parent_path() / (stem + suffix + ext)).string();
}
int main(int argc, char* argv[]) {
	ios::sync_with_stdio(false);
	cin.tie(nullptr);
	auto option_defs = register_options();
	auto conflict_rules = register_conflicts();
	Options opt;
	if (argc < 2) {
		print_help(argv[0], option_defs);
		return 0;
	}
	if (!parse_arguments(argc, argv, opt, option_defs, conflict_rules)) {
		cerr << "Use -h for help.\n";
		return 1;
	}
	if (opt.show_help) {
		print_help(argv[0], option_defs);
		return 0;
	}
	if (!fs::exists(opt.input)) {
		cerr << "Error: input file '" << opt.input << "' does not exist\n";
		return 1;
	}
	if (opt.output.empty()) {
		string suffix = "";
		if (opt.to_gray) suffix += "_gray";
		if (opt.resize_w && opt.resize_h)
			suffix += "_resized" + to_string(opt.resize_w) + "x" + to_string(opt.resize_h);
		if (opt.compress) suffix += "_compressed";
		if (suffix.empty()) suffix = "_out";
		opt.output = default_output_name(opt.input, suffix);
		cerr << "Note: output not specified. Using '" << opt.output << "'\n";
	}
	try {
		if (opt.decode_compressed) {
			cerr << "Decoding compressed file...\n";
			decodeCompressed(opt.input, opt.output);
		}
		else{
			Image * img = nullptr;
			img = Load(opt.input); // Load now returns allocated Image*

			if (opt.to_gray) {
				std::cout << "Converting to grayscale...\n";
				img = convertToGray(img); // ← TODO
			}

			if (opt.resize_w && opt.resize_h) {
				std::cout << "Resizing image to " << opt.resize_w << "x" << opt.resize_h << "...\n";
				if (opt.resize_alg == Options::ResizeAlg::NEAREST)
					img = resizeNearest(img, opt.resize_w, opt.resize_h);
				else
					img = resizeBilinear(img, opt.resize_w, opt.resize_h);
			}
			if (opt.compress) {
				cout << "Compressing image using method: " << opt.compress_method << "\n";
				if (opt.compress_method == "rle") compressRLE(img, opt.output);
				else if (opt.compress_method == "diff") compressDiff(img, opt.output);
				else throw runtime_error("Unknown compress method: " + opt.compress_method);
			} else {
				Write(*img, opt.output); // ← TODO: 在 ppm_define.h 中实现 Write()
			}
		}
		cout << "Done: output saved to " << opt.output << "\n";
		// If requested, launch the viewer in background so the window remains
		// but does not block this process. We rely on the `viewer` executable
		// being present in the current working directory.
		if (opt.open_window) {
			string cmd = "./viewer \"" + opt.output + "\" &";
			cerr << "Launching viewer: " << cmd << "\n";
			// Use system to spawn the viewer process; appending '&' sends it to background
			int rc = system(cmd.c_str()); (void)rc;
		}
	}
	catch (const exception& e) {
		cerr << "Fatal error: " << e.what() << "\n";
		return 2;
	}
	return 0;
}
