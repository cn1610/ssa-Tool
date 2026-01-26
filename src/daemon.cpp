/**
 * [INPUT]: Replacement state information, control signals
 * [OUTPUT]: File restoration on expiration
 * [POS]: Background daemon implementation - monitors and restores files
 * [DEPS]: common.h, POSIX (fork, signal), filesystem, fstream
 * [PROTOCOL]: Update when modifying daemon behavior or state format
 */

#include "daemon.h"
#include <fstream>
#include <filesystem>
#include <sstream>
#include <ctime>
#include <csignal>
#include <cstdlib>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <iostream>
#include <algorithm>

namespace fs = std::filesystem;

namespace ssa {
namespace daemon {

// File paths
static const std::string STATE_FILE = std::string(DAEMON_STATE_DIR) + "state.dat";
static const std::string LOCK_FILE = std::string(DAEMON_STATE_DIR) + "daemon.lock";

// Signal handling
static volatile sig_atomic_t g_shutdown_requested = 0;

static void signal_handler(int signum) {
    (void)signum;
    g_shutdown_requested = 1;
}

// Ensure state directory exists
static bool ensure_state_dir() {
    try {
        if (!fs::exists(DAEMON_STATE_DIR)) {
            fs::create_directories(DAEMON_STATE_DIR);
        }
        return true;
    } catch (...) {
        return false;
    }
}

Result<std::vector<ReplacementState>> load_states() {
    std::vector<ReplacementState> states;
    
    if (!fs::exists(STATE_FILE)) {
        return Result<std::vector<ReplacementState>>::success(std::move(states));
    }
    
    std::ifstream file(STATE_FILE);
    if (!file.is_open()) {
        return Result<std::vector<ReplacementState>>::error(
            ErrorCode::FILE_READ_ERROR,
            "Cannot open state file");
    }
    
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        
        std::istringstream iss(line);
        ReplacementState state;
        
        // Format: original_path|backup_path|expire_timestamp|ssa_filename
        if (std::getline(iss, state.original_path, '|') &&
            std::getline(iss, state.backup_path, '|')) {
            
            std::string timestamp_str, ssa_name;
            if (std::getline(iss, timestamp_str, '|') &&
                std::getline(iss, ssa_name)) {
                
                state.expire_timestamp = std::stoll(timestamp_str);
                state.ssa_filename = ssa_name;
                states.push_back(std::move(state));
            }
        }
    }
    
    return Result<std::vector<ReplacementState>>::success(std::move(states));
}

VoidResult save_states(const std::vector<ReplacementState>& states) {
    if (!ensure_state_dir()) {
        return VoidResult::error(
            ErrorCode::FILE_WRITE_ERROR,
            "Cannot create state directory");
    }
    
    std::ofstream file(STATE_FILE);
    if (!file.is_open()) {
        return VoidResult::error(
            ErrorCode::FILE_WRITE_ERROR,
            "Cannot write state file");
    }
    
    file << "# SSA Daemon State File\n";
    file << "# Format: original_path|backup_path|expire_timestamp|ssa_filename\n";
    
    for (const auto& state : states) {
        file << state.original_path << "|"
             << state.backup_path << "|"
             << state.expire_timestamp << "|"
             << state.ssa_filename << "\n";
    }
    
    return VoidResult::success(true);
}

VoidResult restore_file(const ReplacementState& state) {
    try {
        if (!fs::exists(state.backup_path)) {
            return VoidResult::error(
                ErrorCode::FILE_NOT_FOUND,
                "Backup file not found: " + state.backup_path);
        }
        
        // Restore the original file
        fs::copy_file(state.backup_path, state.original_path, 
                      fs::copy_options::overwrite_existing);
        
        // Remove backup
        fs::remove(state.backup_path);
        
        return VoidResult::success(true);
    } catch (const fs::filesystem_error& e) {
        return VoidResult::error(
            ErrorCode::FILE_WRITE_ERROR,
            std::string("Failed to restore: ") + e.what());
    }
}

bool is_daemon_running() {
    if (!fs::exists(DAEMON_PID_FILE)) {
        return false;
    }
    
    std::ifstream file(DAEMON_PID_FILE);
    pid_t pid;
    if (!(file >> pid)) {
        return false;
    }
    
    // Check if process exists
    return kill(pid, 0) == 0;
}

pid_t get_daemon_pid() {
    if (!fs::exists(DAEMON_PID_FILE)) {
        return -1;
    }
    
    std::ifstream file(DAEMON_PID_FILE);
    pid_t pid;
    if (!(file >> pid)) {
        return -1;
    }
    
    return pid;
}

void daemon_main_loop() {
    // Set up signal handlers
    struct sigaction sa;
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGHUP, &sa, nullptr);
    
    // Write PID file
    {
        std::ofstream pid_file(DAEMON_PID_FILE);
        pid_file << getpid();
    }
    
    // Main loop - check every 60 seconds
    const int CHECK_INTERVAL = 60;
    
    while (!g_shutdown_requested) {
        auto states_result = load_states();
        if (!states_result.ok()) {
            sleep(CHECK_INTERVAL);
            continue;
        }
        
        auto& states = states_result.value;
        int64_t current_time = std::time(nullptr);
        bool modified = false;
        
        // Check each state for expiration
        auto it = states.begin();
        while (it != states.end()) {
            if (current_time >= it->expire_timestamp) {
                // Time to restore
                auto result = restore_file(*it);
                if (result.ok()) {
                    // Log successful restoration
                    std::ofstream log("/tmp/ssa_daemon.log", std::ios::app);
                    log << "[" << current_time << "] Restored: " 
                        << it->original_path << " (from " << it->ssa_filename << ")\n";
                }
                it = states.erase(it);
                modified = true;
            } else {
                ++it;
            }
        }
        
        if (modified) {
            save_states(states);
        }
        
        // Sleep with interrupt handling
        for (int i = 0; i < CHECK_INTERVAL && !g_shutdown_requested; ++i) {
            sleep(1);
        }
    }
    
    // Cleanup
    fs::remove(DAEMON_PID_FILE);
}

VoidResult start_daemon() {
    if (is_daemon_running()) {
        return VoidResult::success(true); // Already running
    }
    
    if (!ensure_state_dir()) {
        return VoidResult::error(
            ErrorCode::DAEMON_ERROR,
            "Cannot create daemon state directory");
    }
    
    pid_t pid = fork();
    
    if (pid < 0) {
        return VoidResult::error(
            ErrorCode::DAEMON_ERROR,
            "Fork failed");
    }
    
    if (pid > 0) {
        // Parent - wait a bit and verify daemon started
        usleep(500000); // 500ms
        if (is_daemon_running()) {
            return VoidResult::success(true);
        }
        return VoidResult::error(
            ErrorCode::DAEMON_ERROR,
            "Daemon failed to start");
    }
    
    // Child process - become daemon
    
    // Create new session
    if (setsid() < 0) {
        exit(1);
    }
    
    // Fork again to prevent reacquiring terminal
    pid = fork();
    if (pid < 0) {
        exit(1);
    }
    if (pid > 0) {
        exit(0); // First child exits
    }
    
    // Second child - the actual daemon
    
    // Change working directory
    if (chdir("/") < 0) {
        exit(1);
    }
    
    // Set file permissions
    umask(0);
    
    // Close standard file descriptors
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);
    
    // Redirect to /dev/null
    int fd = open("/dev/null", O_RDWR);
    if (fd >= 0) {
        dup2(fd, STDIN_FILENO);
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        if (fd > STDERR_FILENO) {
            close(fd);
        }
    }
    
    // Run daemon main loop
    daemon_main_loop();
    
    exit(0);
    return VoidResult::success(true); // Never reached
}

VoidResult stop_daemon() {
    pid_t pid = get_daemon_pid();
    if (pid <= 0) {
        return VoidResult::success(true); // Not running
    }
    
    // Send SIGTERM
    if (kill(pid, SIGTERM) != 0) {
        return VoidResult::error(
            ErrorCode::DAEMON_ERROR,
            "Failed to send signal to daemon");
    }
    
    // Wait for daemon to exit (max 5 seconds)
    for (int i = 0; i < 50; ++i) {
        if (!is_daemon_running()) {
            return VoidResult::success(true);
        }
        usleep(100000); // 100ms
    }
    
    // Force kill
    kill(pid, SIGKILL);
    fs::remove(DAEMON_PID_FILE);
    
    return VoidResult::success(true);
}

VoidResult register_replacement(const ReplacementState& state) {
    // Start daemon if not running
    if (!is_daemon_running()) {
        auto start_result = start_daemon();
        if (!start_result.ok()) {
            return start_result;
        }
    }
    
    // Load current states
    auto states_result = load_states();
    if (!states_result.ok()) {
        return VoidResult::error(states_result.code, states_result.message);
    }
    
    auto& states = states_result.value;
    
    // Check if already registered (by original path)
    auto it = std::find_if(states.begin(), states.end(),
        [&state](const ReplacementState& s) {
            return s.original_path == state.original_path;
        });
    
    if (it != states.end()) {
        // Update existing
        *it = state;
    } else {
        // Add new
        states.push_back(state);
    }
    
    return save_states(states);
}

Result<std::vector<ReplacementState>> list_replacements() {
    return load_states();
}

VoidResult force_restore(const std::string& original_path) {
    auto states_result = load_states();
    if (!states_result.ok()) {
        return VoidResult::error(states_result.code, states_result.message);
    }
    
    auto& states = states_result.value;
    
    auto it = std::find_if(states.begin(), states.end(),
        [&original_path](const ReplacementState& s) {
            return s.original_path == original_path;
        });
    
    if (it == states.end()) {
        return VoidResult::error(
            ErrorCode::FILE_NOT_FOUND,
            "No replacement found for: " + original_path);
    }
    
    auto restore_result = restore_file(*it);
    if (!restore_result.ok()) {
        return restore_result;
    }
    
    states.erase(it);
    return save_states(states);
}

VoidResult force_restore_all() {
    auto states_result = load_states();
    if (!states_result.ok()) {
        return VoidResult::error(states_result.code, states_result.message);
    }
    
    auto& states = states_result.value;
    
    for (const auto& state : states) {
        restore_file(state); // Ignore individual errors
    }
    
    states.clear();
    return save_states(states);
}

Result<int> check_and_restore_expired() {
    auto states_result = load_states();
    if (!states_result.ok()) {
        // No state file means nothing to restore
        if (states_result.code == ErrorCode::FILE_NOT_FOUND || 
            states_result.code == ErrorCode::FILE_READ_ERROR) {
            return Result<int>::success(0);
        }
        return Result<int>::error(states_result.code, states_result.message);
    }
    
    auto& states = states_result.value;
    if (states.empty()) {
        return Result<int>::success(0);
    }
    
    int64_t current_time = std::time(nullptr);
    int restored_count = 0;
    bool modified = false;
    
    // Check each state for expiration
    auto it = states.begin();
    while (it != states.end()) {
        if (current_time >= it->expire_timestamp) {
            // Time to restore
            auto result = restore_file(*it);
            if (result.ok()) {
                restored_count++;
                // Log restoration
                std::ofstream log("/tmp/ssa_daemon.log", std::ios::app);
                if (log.is_open()) {
                    log << "[" << current_time << "] Auto-restored (check): " 
                        << it->original_path << " (from " << it->ssa_filename << ")\n";
                }
            }
            it = states.erase(it);
            modified = true;
        } else {
            ++it;
        }
    }
    
    if (modified) {
        save_states(states);
    }
    
    return Result<int>::success(restored_count);
}

// Cron job content
static const char* CRON_JOB_MARKER = "# SSA-DAEMON-AUTO-CHECK";
static const char* CRON_JOB_CMD = "* * * * * /usr/local/bin/ssa daemon check 2>/dev/null";

VoidResult install_cron_job() {
    // Get current crontab
    FILE* pipe = popen("crontab -l 2>/dev/null", "r");
    std::string current_crontab;
    
    if (pipe) {
        char buffer[256];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            current_crontab += buffer;
        }
        pclose(pipe);
    }
    
    // Check if already installed
    if (current_crontab.find(CRON_JOB_MARKER) != std::string::npos) {
        return VoidResult::success(true); // Already installed
    }
    
    // Add new cron job
    std::string new_crontab = current_crontab;
    if (!new_crontab.empty() && new_crontab.back() != '\n') {
        new_crontab += '\n';
    }
    new_crontab += CRON_JOB_MARKER;
    new_crontab += '\n';
    new_crontab += CRON_JOB_CMD;
    new_crontab += '\n';
    
    // Write new crontab
    pipe = popen("crontab -", "w");
    if (!pipe) {
        return VoidResult::error(
            ErrorCode::DAEMON_ERROR,
            "Failed to open crontab for writing");
    }
    
    fputs(new_crontab.c_str(), pipe);
    int result = pclose(pipe);
    
    if (result != 0) {
        return VoidResult::error(
            ErrorCode::DAEMON_ERROR,
            "Failed to install cron job");
    }
    
    return VoidResult::success(true);
}

VoidResult remove_cron_job() {
    // Get current crontab
    FILE* pipe = popen("crontab -l 2>/dev/null", "r");
    if (!pipe) {
        return VoidResult::success(true); // No crontab
    }
    
    std::string new_crontab;
    char buffer[256];
    bool skip_next = false;
    
    while (fgets(buffer, sizeof(buffer), pipe)) {
        std::string line(buffer);
        
        // Skip marker line and the command line after it
        if (line.find(CRON_JOB_MARKER) != std::string::npos) {
            skip_next = true;
            continue;
        }
        if (skip_next) {
            skip_next = false;
            continue;
        }
        
        new_crontab += line;
    }
    pclose(pipe);
    
    // Write new crontab
    if (new_crontab.empty()) {
        // Remove crontab entirely if empty
        system("crontab -r 2>/dev/null");
    } else {
        pipe = popen("crontab -", "w");
        if (pipe) {
            fputs(new_crontab.c_str(), pipe);
            pclose(pipe);
        }
    }
    
    return VoidResult::success(true);
}

bool is_cron_installed() {
    FILE* pipe = popen("crontab -l 2>/dev/null", "r");
    if (!pipe) {
        return false;
    }
    
    char buffer[256];
    bool found = false;
    
    while (fgets(buffer, sizeof(buffer), pipe)) {
        if (strstr(buffer, CRON_JOB_MARKER)) {
            found = true;
            break;
        }
    }
    pclose(pipe);
    
    return found;
}

} // namespace daemon
} // namespace ssa
