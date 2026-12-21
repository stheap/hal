/**
 * @file audio/hph.hpp
 * @brief Local audio + HPH (Hal Local Audio Playback Hinting).
 *
 * `hal ok` / `hal init` downloads every audio file a deck plays into <deck>/audio/ and leaves a hint in the
 * blueprint logic: the `play sound` response is wrapped in a no-op `note` response whose text is
 *     HAL,HPH->[(<hash>)]
 * <hash> = fnv64 of the file's path inside the deck ("audio/<fileId>.mp3"); .hal/audio.json maps hash -> file.
 * `hal push` uploads every local audio file (uploadUrl "local:audio/x.mp3", or a hinted file changed on disk)
 * with Castle's uploadAudioFile mutation and swaps in the real audio.castle.xyz URL.
 */
#pragma once
#include "common.hpp"

namespace hal {

inline constexpr const char* HPH_PREFIX = "HAL,HPH->[(";

/// 0 = deck setting (default: on), 1 = --audio, -1 = --no-audio (remembered per deck)
extern int g_audioOverride;

struct HphReport {
    size_t downloaded = 0, reused = 0, noted = 0, uploaded = 0, failed = 0, pending = 0;
    std::vector<std::string> errors;
};

std::string hphHash(const std::string& relPath);
bool audioEnabled(const fs::path& deckDir);
void audioSetEnabled(const fs::path& deckDir, bool on);

/// Scene text after a download: fetches the audio, adds HPH notes. Returns the input if nothing changed.
std::string hphLocalize(const fs::path& deckDir, const std::string& scene, HphReport* rep = nullptr);
/// Scene text before a push: uploads local audio, swaps in real URLs. Returns the input if nothing changed.
std::string hphPrepush(const fs::path& deckDir, const std::string& scene, HphReport* rep = nullptr);
/// How many audio files hphPrepush would upload (no network, no changes).
size_t hphPendingUploads(const fs::path& deckDir, const std::string& scene);
/// The local file behind an HPH hash ("" path if unknown / missing).
bool hphResolve(const fs::path& deckDir, const std::string& hash, fs::path& file);
/// For playback: audio URLs (and local: paths) that exist locally become <prefix><hash>.
std::string hphPlaybackRewrite(const fs::path& deckDir, const std::string& scene, const std::string& prefix);

/// `hal audio [status|pull|on|off]`
int audioCmd(const std::vector<std::string>& a);

}  // namespace hal
