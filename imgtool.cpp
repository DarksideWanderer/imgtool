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

// Ensure output filename is set when empty using the same rules as main.
void ensure_output_name(Options& opt) {
	if (opt.output.empty()) {
		string suffix = "";
		if (opt.to_gray) suffix += "_gray";
		if (opt.resize_w && opt.resize_h)
			suffix += "_resized" + to_string(opt.resize_w) + "x" + to_string(opt.resize_h);
		if (opt.compress) suffix += "_compressed";
		if (suffix.empty()) suffix = "_out";
		opt.output = default_output_name(opt.input, suffix);
		std::cerr << "Note: output not specified. Using '" << opt.output << "'\n";
	}
}

// Perform the actual processing (decode/compress/transform/write) and optionally
// launch the viewer. Returns 0 on success, non-zero on failure.
int process_and_maybe_open(Options& opt) {
	try {
		if (opt.decode_compressed) {
			std::cerr << "Decoding compressed file...\n";
			decodeCompressed(opt.input, opt.output);
		} else {
			Image* img = nullptr;
			img = Load(opt.input);

			if (opt.to_gray) {
				std::cout << "Converting to grayscale...\n";
				img = convertToGray(img);
			}

			if (opt.resize_w && opt.resize_h) {
				std::cout << "Resizing image to " << opt.resize_w << "x" << opt.resize_h << "...\n";
				if (opt.resize_alg == Options::ResizeAlg::NEAREST)
					img = resizeNearest(img, opt.resize_w, opt.resize_h);
				else
					img = resizeBilinear(img, opt.resize_w, opt.resize_h);
			}

			if (opt.compress) {
				std::cout << "Compressing image using method: " << opt.compress_method << "\n";
				if (opt.compress_method == "rle") compressRLE(img, opt.output);
				else if (opt.compress_method == "diff") compressDiff(img, opt.output);
				else throw runtime_error("Unknown compress method: " + opt.compress_method);
			} else {
				Write(*img, opt.output);
			}

			delete img;
		}

		std::cout << "Done: output saved to " << opt.output << "\n";

		if (opt.open_window) {
			// spawn viewer in background; quote filename to reduce shell issues
			string cmd = "./viewer \"" + opt.output + "\" &";
			std::cerr << "Launching viewer: " << cmd << "\n";
			int rc = system(cmd.c_str()); (void)rc;
		}
		return 0;
	} catch (const std::exception& e) {
		std::cerr << "Fatal error: " << e.what() << "\n";
		return 2;
	}
}
int main(int argc, char* argv[]) {
	ios::sync_with_stdio(false);
	cin.tie(nullptr);
	auto option_defs = register_options();
	auto conflict_rules = register_conflicts();
	Options opt;
	auto split_command = [](const std::string &line){
		std::vector<std::string> out;
		std::string cur;
		bool in_quote = false;
		char q = 0;
		for (size_t i=0;i<line.size();++i){
			char c = line[i];
			if (!in_quote && (c=='"' || c=='\'')){ in_quote = true; q = c; continue; }
			if (in_quote && c==q){ in_quote = false; continue; }
			if (!in_quote && isspace(static_cast<unsigned char>(c))){ if (!cur.empty()){ out.push_back(cur); cur.clear(); } continue; }
			cur.push_back(c);
		}
		if (!cur.empty()) out.push_back(cur);
		return out;
	};

	// interactive mode: ./imgtool /
	// Accept either literal '/' or the case where the shell expands '/' to a directory (e.g. MSYS root).
	bool enter_interactive = false;
	if (argc >= 2 && std::string(argv[1]) == "/") enter_interactive = true;
	else if (argc == 2) {
		try { if (fs::exists(argv[1]) && fs::is_directory(argv[1])) enter_interactive = true; } catch(...){}
	}
	if (enter_interactive) {
		std::cout << "Entering interactive mode. Type 'exit' or 'quit' to leave.\n";
		std::string line;
		while (true){
			std::cout << '\n' << ">> ";std::cout.flush();
			if (!std::getline(std::cin, line)) break;
			if (line.empty()) continue;
			if (line == "exit" || line == "quit") break;
			auto tokens = split_command(line);
			if (tokens.empty()) continue;
			// build argv-like array
			std::vector<std::string> args; args.push_back(argv[0]);
			for (auto &t : tokens) args.push_back(t);
			std::vector<char*> cargs; cargs.reserve(args.size());
			for (auto &s : args) cargs.push_back(const_cast<char*>(s.c_str()));
			Options local_opt;
			if (!parse_arguments(static_cast<int>(cargs.size()), cargs.data(), local_opt, option_defs, conflict_rules)){
				std::cerr << "Use -h for help.\n";
				continue;
			}
			if (local_opt.show_help){ print_help(argv[0], option_defs); continue; }
			if (!local_opt.input.empty() && !fs::exists(local_opt.input)){
				std::cerr << "Error: input file '" << local_opt.input << "' does not exist\n";
				continue;
			}
			// ensure output name follows the same rules as non-interactive mode
			ensure_output_name(local_opt);
			// run processing and optionally open viewer
			int rc = process_and_maybe_open(local_opt);
			if (rc != 0) {
				// error already printed by helper
			}
		}
		return 0;
	}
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
	// Ensure default output name if needed, then run processing via shared helper
	ensure_output_name(opt);
	int rc = process_and_maybe_open(opt);
	if (rc != 0) return rc;
	return 0;
}
