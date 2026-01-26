/**
 * [INPUT]: Command line arguments (decode key)
 * [OUTPUT]: Extracted and deployed file
 * [POS]: SFX Stub - standalone self-extracting executable entry point
 * [DEPS]: sfx.cpp, crypto.cpp, extractor.cpp, daemon.cpp
 * [PROTOCOL]: This file is compiled separately as the stub executable
 * 
 * This is the entry point for self-extracting archives.
 * When compiled, it becomes the stub that gets prepended to encrypted data.
 */

#include "common.h"
#include "crypto.h"
#include "sfx.h"
#include "daemon.h"
#include <iostream>
#include <cstring>
#include <getopt.h>

using namespace ssa;

int main(int argc, char* argv[]) {
    static struct option long_options[] = {
        {"key",       required_argument, 0, 'k'},
        {"dry-run",   no_argument,       0, 'n'},
        {"no-daemon", no_argument,       0, 'D'},
        {0, 0, 0, 0}
    };
    
    std::string decode_key;
    bool dry_run = false;
    bool no_daemon = false;
    
    int opt;
    while ((opt = getopt_long(argc, argv, "k:nD", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'k':
                decode_key = optarg;
                break;
            case 'n':
                dry_run = true;
                break;
            case 'D':
                no_daemon = true;
                break;
            default:
                std::cerr << "Usage: " << argv[0] << " -k <decode_key>" << std::endl;
                return 1;
        }
    }
    
    if (decode_key.empty()) {
        std::cerr << "Usage: " << argv[0] << " -k <decode_key>" << std::endl;
        return 1;
    }
    
    // Initialize crypto
    crypto::initialize();
    
    // First, check and restore any previously expired files
    // This handles the case where system rebooted and daemon wasn't running
    daemon::check_and_restore_expired();
    
    auto result = sfx::extract_self(decode_key, dry_run, no_daemon);
    
    // Cleanup crypto
    crypto::cleanup();
    
    if (!result.ok()) {
        std::cerr << result.message << std::endl;
        return 1;
    }
    
    std::cout << "OK" << std::endl;
    
    return 0;
}
