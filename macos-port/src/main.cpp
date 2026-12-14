// Ported for macOS CLI from Omarchy Arabizi (Laren 0.3.5 derivative).
// SPDX-License-Identifier: GPL-3.0-or-later

#include "cli_engine.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

void printUsage(std::ostream& out, const char* prog) {
    out << "Usage: " << prog << " [OPTIONS] [TEXT...]\n"
        << "\n"
        << "Transliterate Egyptian Arabizi (Latin + digits) to Arabic script\n"
        << "using Omarchy Arabizi's Light-mode engine.\n"
        << "\n"
        << "Reads from command-line arguments if given, otherwise from stdin.\n"
        << "Preserves spaces, punctuation, newlines, and existing Arabic text.\n"
        << "\n"
        << "Options:\n"
        << "  -d, --data DIR   Override data directory\n"
        << "  -h, --help       Show this help message\n"
        << "  --               Stop option parsing\n"
        << "\n"
        << "Data path lookup order:\n"
        << "  1. Next to the binary (<exe_dir>, then <exe_dir>/data)\n"
        << "  2. $ARABIZI_DATA\n"
        << "  3. ~/.local/share/arabizi\n";
}

} // namespace

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    std::filesystem::path explicit_data;
    std::vector<std::string> positional;
    bool parse_opts = true;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (parse_opts && arg == "--") {
            parse_opts = false;
            continue;
        }
        if (parse_opts && (arg == "-h" || arg == "--help")) {
            printUsage(std::cout, argv[0]);
            return 0;
        }
        if (parse_opts && (arg == "-d" || arg == "--data")) {
            if (i + 1 >= argc) {
                std::cerr << argv[0] << ": " << arg << " requires a directory argument\n";
                return 2;
            }
            explicit_data = argv[++i];
            continue;
        }
        if (parse_opts && arg.starts_with("--data=")) {
            explicit_data = arg.substr(7);
            continue;
        }
        if (parse_opts && arg.size() > 1 && arg[0] == '-') {
            std::cerr << argv[0] << ": unknown option: " << arg << '\n';
            printUsage(std::cerr, argv[0]);
            return 2;
        }
        positional.push_back(std::move(arg));
    }

    auto data_dir = laren::cli::resolveDataDir(explicit_data);
    auto personal_path = laren::cli::resolvePersonalPath();
    laren::cli::CliEngine engine(data_dir, personal_path);

    if (!engine.hasDictionary()) {
        std::cerr << "Warning: dictionary not found in '" << data_dir.string()
                  << "'; falling back to spelling lists and phonetic rules.\n";
    }

    if (!positional.empty()) {
        std::string joined;
        for (size_t i = 0; i < positional.size(); ++i) {
            if (i > 0)
                joined.push_back(' ');
            joined += positional[i];
        }
        std::cout << engine.transliterateText(joined) << '\n';
        return 0;
    }

    std::string line;
    while (std::getline(std::cin, line)) {
        std::cout << engine.transliterateText(line);
        if (!std::cin.eof()) {
            std::cout << '\n';
        }
    }
    return 0;
}
