/**
 * [INPUT]: Command line arguments for pack/pack-sfx/extract/info/daemon operations
 * [OUTPUT]: SSA files, SFX files, decode keys, extracted files, status messages
 * [POS]: Main entry point - CLI interface for the SSA tool
 * [DEPS]: packer.cpp, extractor.cpp, daemon.cpp, crypto.cpp, sfx.cpp
 * [PROTOCOL]: Update when adding new commands or options
 */

#include "common.h"
#include "crypto.h"
#include "packer.h"
#include "extractor.h"
#include "daemon.h"
#include "sfx.h"
#include <filesystem>
#include <iostream>
#include <iomanip>
#include <ctime>
#include <cstring>
#include <getopt.h>

using namespace ssa;

static void print_version() {
    std::cout << "SSA Tool (Self-extracting Secure Archive) v"
              << VERSION_MAJOR << "." << VERSION_MINOR << "." << VERSION_PATCH
              << std::endl;
}

static void print_usage(const char* program) {
    std::cout << R"(
SSA Tool - Self-extracting Secure Archive with Time-Limited Deployment

USAGE:
    )" << program << R"( <command> [options]

COMMANDS:
    pack        Create an encrypted .ssa package
    pack-sfx    Create a self-extracting executable (.sfx)
    extract     Extract and deploy a .ssa package
    info        Show information about a .ssa file
    daemon      Control the restoration daemon

PACK OPTIONS:
    -f, --file <path>       Source file to pack (required)
    -p, --password <pwd>    Encryption password (required)
    -d, --days <n>          Validity period in days (required)
    -t, --target <path>     Target search path for deployment (required)
    -o, --output <path>     Output file path (default: <source>.ssa)

PACK-SFX OPTIONS:
    -f, --file <path>       Source file to pack (required)
    -p, --password <pwd>    Encryption password (required)
    -d, --days <n>          Validity period in days (required)
    -t, --target <path>     Target search path for deployment (required)
    -o, --output <path>     Output file path (default: ssa.sfx)
    -s, --stub <path>       Path to stub executable (default: auto-detect)

EXTRACT OPTIONS:
    -f, --file <path>       SSA file to extract (required)
    -k, --key <decode_key>  Decode key (required)
    --dry-run               Validate only, don't extract
    --no-daemon             Don't register with daemon

INFO OPTIONS:
    -f, --file <path>       SSA file to inspect (required)

DAEMON COMMANDS:
    daemon start            Start the restoration daemon
    daemon stop             Stop the daemon
    daemon status           Show daemon status
    daemon list             List active replacements
    daemon restore <path>   Force restore a specific file
    daemon restore-all      Force restore all files
    daemon check            Check and restore expired files (for cron)
    daemon install-cron     Install cron job for auto-check after reboot
    daemon remove-cron      Remove cron job
    daemon cron-status      Check if cron job is installed

EXAMPLES:
    # Pack a file with 30-day validity (requires ssa tool on target)
    )" << program << R"( pack -f mylib.so -p "secret123" -d 30 -t /usr/lib

    # Create self-extracting executable (no tools needed on target)
    )" << program << R"( pack-sfx -f mylib.so -p "secret123" -d 30 -t /usr/lib

    # Extract using decode key
    )" << program << R"( extract -f mylib.so.ssa -k "BASE64_DECODE_KEY..."

    # Run self-extracting file (on target system)
    ./ssa.sfx -k "BASE64_DECODE_KEY..."

    # Check daemon status
    )" << program << R"( daemon status

)";
}

static std::string format_time(int64_t timestamp) {
    std::time_t t = static_cast<std::time_t>(timestamp);
    std::tm* tm = std::localtime(&t);
    char buffer[64];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", tm);
    return std::string(buffer);
}

static int cmd_pack(int argc, char* argv[]) {
    static struct option long_options[] = {
        {"file",     required_argument, 0, 'f'},
        {"password", required_argument, 0, 'p'},
        {"days",     required_argument, 0, 'd'},
        {"target",   required_argument, 0, 't'},
        {"output",   required_argument, 0, 'o'},
        {"help",     no_argument,       0, 'h'},
        {0, 0, 0, 0}
    };
    
    packer::PackOptions options;
    
    int opt;
    optind = 2; // Reset for subcommand parsing
    while ((opt = getopt_long(argc, argv, "f:p:d:t:o:h", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'f':
                options.source_file = optarg;
                break;
            case 'p':
                options.password = optarg;
                break;
            case 'd':
                options.validity_days = std::atoi(optarg);
                break;
            case 't':
                options.target_search_path = optarg;
                break;
            case 'o':
                options.output_file = optarg;
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                return 1;
        }
    }
    
    // Validate required options
    if (options.source_file.empty()) {
        std::cerr << "Error: Source file (-f) is required\n";
        return 1;
    }
    if (options.password.empty()) {
        std::cerr << "Error: Password (-p) is required\n";
        return 1;
    }
    if (options.validity_days <= 0) {
        std::cerr << "Error: Validity days (-d) must be positive\n";
        return 1;
    }
    if (options.target_search_path.empty()) {
        std::cerr << "Error: Target search path (-t) is required\n";
        return 1;
    }
    
    // Calculate and display expire time
    int64_t now = std::time(nullptr);
    int64_t expire_time = now + static_cast<int64_t>(options.validity_days) * SECONDS_PER_DAY;
    
    std::cout << "Packing file: " << options.source_file << std::endl;
    std::cout << "Target path: " << options.target_search_path << std::endl;
    std::cout << "Validity period: " << options.validity_days << " days" << std::endl;
    std::cout << "  Created at: " << format_time(now) << std::endl;
    std::cout << "  Expires at: " << format_time(expire_time) << std::endl;
    
    auto result = packer::pack(options);
    
    if (!result.ok()) {
        std::cerr << "Error: " << result.message << std::endl;
        return 1;
    }
    
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << "SUCCESS!" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    std::cout << "Output file: " << result.value.ssa_file_path << std::endl;
    std::cout << "Expire time: " << format_time(result.value.expire_timestamp) << std::endl;
    std::cout << "\n" << std::string(60, '-') << std::endl;
    std::cout << "DECODE KEY (keep this safe and share with recipient):\n" << std::endl;
    std::cout << result.value.decode_key << std::endl;
    std::cout << std::string(60, '-') << std::endl;
    
    return 0;
}

static std::string find_stub_path(const char* program) {
    // Try to find stub relative to the main executable
    namespace fs = std::filesystem;
    
    fs::path exe_path(program);
    fs::path exe_dir = exe_path.parent_path();
    
    // Try common locations
    std::vector<fs::path> candidates = {
        exe_dir / "ssa-stub",
        exe_dir / "../lib/ssa-stub",
        "/usr/local/lib/ssa-stub",
        "/usr/lib/ssa-stub"
    };
    
    for (const auto& path : candidates) {
        if (fs::exists(path)) {
            return path.string();
        }
    }
    
    return "";
}

static std::string format_size(size_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB"};
    int unit = 0;
    double size = static_cast<double>(bytes);
    
    while (size >= 1024 && unit < 3) {
        size /= 1024;
        unit++;
    }
    
    char buffer[32];
    if (unit == 0) {
        snprintf(buffer, sizeof(buffer), "%zu %s", bytes, units[unit]);
    } else {
        snprintf(buffer, sizeof(buffer), "%.1f %s", size, units[unit]);
    }
    return std::string(buffer);
}

static int cmd_pack_sfx(int argc, char* argv[]) {
    static struct option long_options[] = {
        {"file",     required_argument, 0, 'f'},
        {"password", required_argument, 0, 'p'},
        {"days",     required_argument, 0, 'd'},
        {"target",   required_argument, 0, 't'},
        {"output",   required_argument, 0, 'o'},
        {"stub",     required_argument, 0, 's'},
        {"help",     no_argument,       0, 'h'},
        {0, 0, 0, 0}
    };
    
    sfx::PackSFXOptions options;
    
    int opt;
    optind = 2;
    while ((opt = getopt_long(argc, argv, "f:p:d:t:o:s:h", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'f':
                options.source_file = optarg;
                break;
            case 'p':
                options.password = optarg;
                break;
            case 'd':
                options.validity_days = std::atoi(optarg);
                break;
            case 't':
                options.target_search_path = optarg;
                break;
            case 'o':
                options.output_file = optarg;
                break;
            case 's':
                options.stub_path = optarg;
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                return 1;
        }
    }
    
    // Validate required options
    if (options.source_file.empty()) {
        std::cerr << "Error: Source file (-f) is required\n";
        return 1;
    }
    if (options.password.empty()) {
        std::cerr << "Error: Password (-p) is required\n";
        return 1;
    }
    if (options.validity_days <= 0) {
        std::cerr << "Error: Validity days (-d) must be positive\n";
        return 1;
    }
    if (options.target_search_path.empty()) {
        std::cerr << "Error: Target search path (-t) is required\n";
        return 1;
    }
    
    // Find stub if not specified
    if (options.stub_path.empty()) {
        options.stub_path = find_stub_path(argv[0]);
        if (options.stub_path.empty()) {
            std::cerr << "Error: Cannot find stub executable. Use -s to specify path.\n";
            std::cerr << "       Build the stub with: make stub\n";
            return 1;
        }
    }
    
    // Set fixed output filename: ssa.sfx
    if (options.output_file.empty()) {
        // Get directory of source file, output to same directory as ssa.sfx
        std::filesystem::path source_path(options.source_file);
        std::filesystem::path output_dir = source_path.parent_path();
        if (output_dir.empty()) {
            output_dir = ".";
        }
        options.output_file = (output_dir / "ssa.sfx").string();
    }
    
    // Calculate and display expire time
    int64_t now = std::time(nullptr);
    int64_t expire_time = now + static_cast<int64_t>(options.validity_days) * SECONDS_PER_DAY;
    
    std::cout << "Creating self-extracting archive..." << std::endl;
    std::cout << "Source file: " << options.source_file << std::endl;
    std::cout << "Target path: " << options.target_search_path << std::endl;
    std::cout << "Validity period: " << options.validity_days << " days" << std::endl;
    std::cout << "  Created at: " << format_time(now) << std::endl;
    std::cout << "  Expires at: " << format_time(expire_time) << std::endl;
    std::cout << "Stub: " << options.stub_path << std::endl;
    
    auto result = sfx::pack_sfx(options);
    
    if (!result.ok()) {
        std::cerr << "Error: " << result.message << std::endl;
        return 1;
    }
    
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << "SUCCESS!" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    std::cout << "Output file: " << result.value.sfx_file_path << std::endl;
    std::cout << "File size: " << format_size(result.value.total_size) << std::endl;
    std::cout << "Expire time: " << format_time(result.value.expire_timestamp) << std::endl;
    std::cout << "\n" << std::string(60, '-') << std::endl;
    std::cout << "DECODE KEY (share with recipient):\n" << std::endl;
    std::cout << result.value.decode_key << std::endl;
    std::cout << std::string(60, '-') << std::endl;
    std::cout << "\nUsage on target system:" << std::endl;
    std::cout << "  ./ssa.sfx -k \"<decode_key>\"" << std::endl;
    
    return 0;
}

static int cmd_extract(int argc, char* argv[]) {
    static struct option long_options[] = {
        {"file",      required_argument, 0, 'f'},
        {"key",       required_argument, 0, 'k'},
        {"dry-run",   no_argument,       0, 'n'},
        {"no-daemon", no_argument,       0, 'D'},
        {"help",      no_argument,       0, 'h'},
        {0, 0, 0, 0}
    };
    
    extractor::ExtractOptions options;
    options.dry_run = false;
    options.no_daemon = false;
    
    int opt;
    optind = 2;
    while ((opt = getopt_long(argc, argv, "f:k:nDh", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'f':
                options.ssa_file = optarg;
                break;
            case 'k':
                options.decode_key = optarg;
                break;
            case 'n':
                options.dry_run = true;
                break;
            case 'D':
                options.no_daemon = true;
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                return 1;
        }
    }
    
    if (options.ssa_file.empty()) {
        std::cerr << "Error: SSA file (-f) is required\n";
        return 1;
    }
    if (options.decode_key.empty()) {
        std::cerr << "Error: Decode key (-k) is required\n";
        return 1;
    }
    
    std::cout << "Extracting: " << options.ssa_file << std::endl;
    if (options.dry_run) {
        std::cout << "Mode: DRY RUN (validation only)" << std::endl;
    }
    
    auto result = extractor::extract(options);
    
    if (!result.ok()) {
        std::cerr << "Error: " << result.message << std::endl;
        return 1;
    }
    
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << "SUCCESS!" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    if (options.dry_run) {
        std::cout << "Validation passed." << std::endl;
        std::cout << "Original filename: " << result.value.original_filename << std::endl;
        std::cout << "Expires: " << format_time(result.value.expire_timestamp) << std::endl;
    } else {
        std::cout << "Deployed to: " << result.value.extracted_file << std::endl;
        std::cout << "Backup at: " << result.value.backup_file << std::endl;
        std::cout << "Will restore: " << format_time(result.value.expire_timestamp) << std::endl;
        
        if (!options.no_daemon) {
            std::cout << "\nDaemon registered to restore file automatically on expiration." 
                      << std::endl;
        }
    }
    
    return 0;
}

static int cmd_info(int argc, char* argv[]) {
    static struct option long_options[] = {
        {"file", required_argument, 0, 'f'},
        {"help", no_argument,       0, 'h'},
        {0, 0, 0, 0}
    };
    
    std::string ssa_file;
    
    int opt;
    optind = 2;
    while ((opt = getopt_long(argc, argv, "f:h", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'f':
                ssa_file = optarg;
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                return 1;
        }
    }
    
    if (ssa_file.empty()) {
        std::cerr << "Error: SSA file (-f) is required\n";
        return 1;
    }
    
    auto result = extractor::get_info(ssa_file);
    
    if (!result.ok()) {
        std::cerr << "Error: " << result.message << std::endl;
        return 1;
    }
    
    const auto& header = result.value;
    
    std::cout << "SSA File Information" << std::endl;
    std::cout << std::string(40, '-') << std::endl;
    std::cout << "File: " << ssa_file << std::endl;
    std::cout << "Version: " << ((header.version >> 16) & 0xFF) << "."
              << ((header.version >> 8) & 0xFF) << "."
              << (header.version & 0xFF) << std::endl;
    std::cout << "Expires: " << format_time(header.expire_timestamp) << std::endl;
    
    // Check if expired
    if (std::time(nullptr) > header.expire_timestamp) {
        std::cout << "Status: EXPIRED" << std::endl;
    } else {
        int64_t remaining = header.expire_timestamp - std::time(nullptr);
        int days = remaining / SECONDS_PER_DAY;
        int hours = (remaining % SECONDS_PER_DAY) / 3600;
        std::cout << "Status: Valid (" << days << " days, " << hours << " hours remaining)" 
                  << std::endl;
    }
    
    return 0;
}

static int cmd_daemon(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Error: Daemon subcommand required\n";
        std::cerr << "  start/stop/status/list/restore/restore-all/check/install-cron/remove-cron\n";
        return 1;
    }
    
    std::string subcmd = argv[2];
    
    if (subcmd == "start") {
        auto result = daemon::start_daemon();
        if (!result.ok()) {
            std::cerr << "Error: " << result.message << std::endl;
            return 1;
        }
        std::cout << "Daemon started (PID: " << daemon::get_daemon_pid() << ")" << std::endl;
        return 0;
    }
    
    if (subcmd == "stop") {
        auto result = daemon::stop_daemon();
        if (!result.ok()) {
            std::cerr << "Error: " << result.message << std::endl;
            return 1;
        }
        std::cout << "Daemon stopped" << std::endl;
        return 0;
    }
    
    if (subcmd == "status") {
        if (daemon::is_daemon_running()) {
            std::cout << "Daemon is running (PID: " << daemon::get_daemon_pid() << ")" 
                      << std::endl;
        } else {
            std::cout << "Daemon is not running" << std::endl;
        }
        return 0;
    }
    
    if (subcmd == "list") {
        auto result = daemon::list_replacements();
        if (!result.ok()) {
            std::cerr << "Error: " << result.message << std::endl;
            return 1;
        }
        
        const auto& states = result.value;
        
        if (states.empty()) {
            std::cout << "No active replacements" << std::endl;
            return 0;
        }
        
        std::cout << "Active Replacements:" << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        std::cout << std::left << std::setw(40) << "Original File"
                  << std::setw(25) << "Restore Time"
                  << "Source" << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        for (const auto& state : states) {
            std::cout << std::left << std::setw(40) << state.original_path
                      << std::setw(25) << format_time(state.expire_timestamp)
                      << state.ssa_filename << std::endl;
        }
        
        return 0;
    }
    
    if (subcmd == "restore") {
        if (argc < 4) {
            std::cerr << "Error: Path to restore is required\n";
            return 1;
        }
        
        auto result = daemon::force_restore(argv[3]);
        if (!result.ok()) {
            std::cerr << "Error: " << result.message << std::endl;
            return 1;
        }
        std::cout << "File restored: " << argv[3] << std::endl;
        return 0;
    }
    
    if (subcmd == "restore-all") {
        auto result = daemon::force_restore_all();
        if (!result.ok()) {
            std::cerr << "Error: " << result.message << std::endl;
            return 1;
        }
        std::cout << "All files restored" << std::endl;
        return 0;
    }
    
    // Check and restore expired files (for cron use)
    if (subcmd == "check") {
        auto result = daemon::check_and_restore_expired();
        if (!result.ok()) {
            std::cerr << "Error: " << result.message << std::endl;
            return 1;
        }
        if (result.value > 0) {
            std::cout << "Restored " << result.value << " expired file(s)" << std::endl;
        }
        return 0;
    }
    
    // Install cron job for automatic checking
    if (subcmd == "install-cron") {
        auto result = daemon::install_cron_job();
        if (!result.ok()) {
            std::cerr << "Error: " << result.message << std::endl;
            return 1;
        }
        std::cout << "Cron job installed. Expired files will be checked every minute." << std::endl;
        return 0;
    }
    
    // Remove cron job
    if (subcmd == "remove-cron") {
        auto result = daemon::remove_cron_job();
        if (!result.ok()) {
            std::cerr << "Error: " << result.message << std::endl;
            return 1;
        }
        std::cout << "Cron job removed" << std::endl;
        return 0;
    }
    
    // Show cron status
    if (subcmd == "cron-status") {
        if (daemon::is_cron_installed()) {
            std::cout << "Cron job is installed (checking every minute)" << std::endl;
        } else {
            std::cout << "Cron job is not installed" << std::endl;
        }
        return 0;
    }
    
    std::cerr << "Unknown daemon command: " << subcmd << std::endl;
    return 1;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }
    
    // Initialize crypto
    crypto::initialize();
    
    std::string command = argv[1];
    int result = 0;
    
    if (command == "pack") {
        result = cmd_pack(argc, argv);
    } else if (command == "pack-sfx") {
        result = cmd_pack_sfx(argc, argv);
    } else if (command == "extract") {
        result = cmd_extract(argc, argv);
    } else if (command == "info") {
        result = cmd_info(argc, argv);
    } else if (command == "daemon") {
        result = cmd_daemon(argc, argv);
    } else if (command == "--version" || command == "-v") {
        print_version();
    } else if (command == "--help" || command == "-h") {
        print_usage(argv[0]);
    } else {
        std::cerr << "Unknown command: " << command << std::endl;
        print_usage(argv[0]);
        result = 1;
    }
    
    // Cleanup crypto
    crypto::cleanup();
    
    return result;
}
