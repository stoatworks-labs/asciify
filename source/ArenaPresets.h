// SPDX-License-Identifier: MIT
#pragma once

/**
    Arena-native presets, carried inside the plugin and put where Resolume looks.

    VENDORED FROM stoatworks-backend/resolume-presets/cpp. Do not edit the copy
    in a plugin repo; fix the master and re-run resolume-presets/sync.sh.

    Resolume keeps an effect's presets as XML files under
        Documents/Resolume <Edition>/Presets/<Kind>/<Display Name>/<Preset>.xml
    and reads that tree once, at startup. A preset file has to reach that
    folder somehow, and of the four ways a fleet plugin arrives (the .dmg, the
    .zip, the Windows installer and Burrow) only the installer could put one
    there. So the plugin does it: the XML is compiled in by
    cmake/ArenaPresets.cmake, and the first instance in a process writes the
    files out.

    It is deliberately polite about it, because the folder is the user's:

    - It only runs inside Arena or Avenue, never in another FFGL host.
    - It never deletes anything and never overwrites a file it did not write.
    - A preset the user deleted stays deleted. A preset the user edited keeps
      the user's edit. A preset we wrote and nobody touched is updated when a
      new release changes it.
    - It does all of that from a small ledger kept outside Resolume's folders
      (Application Support / %APPDATA%), and once the ledger says this exact
      set is installed it costs one small file read per process.
    - Every failure is logged and swallowed. Presets are a convenience; a
      plugin that fails to load because a Documents folder is read-only would
      be a much worse bug than a missing preset.
*/

#include <cstddef>
#include <string>

namespace stoatworks
{
namespace arena_presets
{

/// One preset file, path relative to the Presets folder, for example
/// "Video Effects/SW Porthole/Classic Fisheye.xml".
struct File
{
	const char* path;
	const unsigned char* data;
	std::size_t size;
};

/// Where a message goes. The plugin passes its own diag function.
using LogFn = void ( * )( const std::string& message );

/// What one run did, for the log and for tests.
struct Report
{
	int written        = 0;//new file
	int updated        = 0;//ours, untouched, and changed in this release
	int unchanged      = 0;//already exactly what we would write
	int keptUserEdit   = 0;//ours once, edited since: left alone
	int keptDeleted    = 0;//ours once, deleted since: left deleted
	int keptForeign    = 0;//a file of the same name we never wrote: left alone
	int failed         = 0;
	bool skipped       = false;//not Arena/Avenue, or the ledger said nothing to do
	std::string reason;
};

/// The presets this plugin was built with, from cmake/ArenaPresets.cmake.
/// The one call a plugin makes: from its constructor, every time. It installs
/// once per process and does nothing at all outside Arena and Avenue.
void installBundled( LogFn log );

/// How many presets are compiled in (0 when the repo has none).
std::size_t bundledCount();
const File* bundledFiles();

/// The whole job: work out the host edition and its folders, then install.
/// Runs once per process however often it is called, and never throws.
/// `ledgerKey` names the ledger file (use the FFGL plugin id, e.g. "PH01").
void install( const char* ledgerKey, const File* files, std::size_t count, LogFn log );

/// The mechanism without the guesswork, for the offline harness: install into
/// `presetsRoot` (the folder that holds "Video Effects", "Sources", ...) and
/// keep the ledger at `ledgerPath`. Not guarded: every call does the work.
Report installInto( const std::string& presetsRoot, const std::string& ledgerPath,
                    const File* files, std::size_t count );

/// "Arena", "Avenue", or "" when the host is neither.
std::string hostEdition();

/// 64-bit FNV-1a, as hex. Public so the harness can check the ledger.
std::string hashOf( const unsigned char* data, std::size_t size );

} // namespace arena_presets
} // namespace stoatworks
