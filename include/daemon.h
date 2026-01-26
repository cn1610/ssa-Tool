/**
 * [INPUT]: Replacement state information, control commands
 * [OUTPUT]: File restoration on expiration
 * [POS]: Background daemon module - monitors expiration and restores original files
 * [DEPS]: common.h, filesystem operations, POSIX signals
 * [PROTOCOL]: Update this header when modifying daemon behavior
 */

#ifndef SSA_DAEMON_H
#define SSA_DAEMON_H

#include "common.h"
#include <string>
#include <vector>

namespace ssa {
namespace daemon {

/**
 * Register a file replacement with the daemon
 * If daemon is not running, starts it automatically
 * 
 * @param state Replacement information including paths and expiration
 * @return Success or error
 */
VoidResult register_replacement(const ReplacementState& state);

/**
 * Start the daemon process
 * @return Success or error (returns immediately, daemon runs in background)
 */
VoidResult start_daemon();

/**
 * Stop the daemon process gracefully
 * @return Success or error
 */
VoidResult stop_daemon();

/**
 * Check if daemon is currently running
 * @return true if daemon is running
 */
bool is_daemon_running();

/**
 * Get daemon process ID
 * @return PID or -1 if not running
 */
pid_t get_daemon_pid();

/**
 * List all active replacements tracked by daemon
 * @return Vector of replacement states
 */
Result<std::vector<ReplacementState>> list_replacements();

/**
 * Force restore a specific file immediately
 * @param original_path Path to the replaced file
 * @return Success or error
 */
VoidResult force_restore(const std::string& original_path);

/**
 * Force restore all replaced files immediately
 * @return Success or error
 */
VoidResult force_restore_all();

/**
 * Daemon main loop (internal use)
 * Called by the daemonized process
 */
void daemon_main_loop();

/**
 * Load replacement states from persistent storage
 * @return Vector of saved states
 */
Result<std::vector<ReplacementState>> load_states();

/**
 * Save replacement states to persistent storage
 * @param states States to save
 * @return Success or error
 */
VoidResult save_states(const std::vector<ReplacementState>& states);

/**
 * Restore a single file from backup
 * @param state Replacement state with backup info
 * @return Success or error
 */
VoidResult restore_file(const ReplacementState& state);

/**
 * Check and restore any expired files (for cron/startup use)
 * This function checks all registered replacements and restores
 * any that have expired. Safe to call repeatedly.
 * 
 * @return Number of files restored, or error
 */
Result<int> check_and_restore_expired();

/**
 * Install cron job for automatic checking
 * Adds a cron entry to check every minute
 * @return Success or error
 */
VoidResult install_cron_job();

/**
 * Remove cron job
 * @return Success or error
 */
VoidResult remove_cron_job();

/**
 * Check if cron job is installed
 * @return true if cron job exists
 */
bool is_cron_installed();

} // namespace daemon
} // namespace ssa

#endif // SSA_DAEMON_H
