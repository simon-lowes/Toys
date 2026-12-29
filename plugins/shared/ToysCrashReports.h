#pragma once

#include <juce_core/juce_core.h>

#include <cstddef>
#include <optional>

namespace toys::crashReports
{

/** Represents an atomically claimed crash report awaiting delivery. */
struct PendingCrash
{
    juce::File sendingFile;
    juce::File txtFile;
    juce::String jsonText;
};

/** Platform crash report folder:
    - macOS:   ~/Library/Application Support/Toys/CrashReports
    - Windows: %APPDATA%\Toys\CrashReports
    - Linux:   ~/.local/share/Toys/CrashReports */
juce::File defaultFolder();

/** Replaces the current user's home directory and generic /Users/<name>/,
    /home/<name>/, and C:\Users\<name>\ prefixes with ~/. */
juce::String scrubHomePath(const juce::String& path);

/** Zero-allocation RFC 8259 JSON formatter for crash report payloads.
    Writes a NUL-terminated JSON object into out[0..cap-1] and returns the
    number of bytes written (excluding the trailing NUL). */
size_t formatCrashJson(char* out,
                       size_t cap,
                       const char* details,
                       const char* steps,
                       const char* crashText) noexcept;

/** Installs process-wide fatal crash handlers once per process (first call wins).
    about: short build/header block written at the top of crash reports. */
void install(const juce::File& folder, const juce::String& about);

/** Updates the lock-free double-buffered state snapshot read by the crash handler.
    Safe to call from the message thread; fixed 12288-byte capacity per slot. */
void updateStateSnapshot(const juce::String& snapshot);

/** Records a breadcrumb event in the 16-entry ring buffer.
    Never call on the audio thread. */
void step(const juce::String& what);

/** Returns recorded breadcrumbs oldest first, one per line with timestamp. */
juce::String recentSteps();

/** Atomically renames one waiting crash-*.json to crash-*.sending and returns
    its payload plus matching .txt companion file, or std::nullopt if none. */
std::optional<PendingCrash> claimPending(const juce::File& folder);

/** Completes delivery of a claimed crash report: deletes .sending and .txt on
    success, or restores .sending back to .json for retry on failure. */
void completeClaim(const PendingCrash& claim, bool delivered);

/** True once install() has executed in this process. */
bool isInstalled() noexcept;

} // namespace toys::crashReports
