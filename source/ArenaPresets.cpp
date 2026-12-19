// SPDX-License-Identifier: MIT
// VENDORED FROM stoatworks-backend/resolume-presets/cpp. Edit the master.
#include "ArenaPresets.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <system_error>
#include <vector>

#if defined( _WIN32 )
	#ifndef NOMINMAX
		#define NOMINMAX
	#endif
	#include <windows.h>
	#include <knownfolders.h>
	#include <shlobj.h>
	#if defined( _MSC_VER )
		#pragma comment( lib, "shell32.lib" )
		#pragma comment( lib, "ole32.lib" )
	#endif
#elif defined( __APPLE__ )
	#include <mach-o/dyld.h>
#endif

namespace fs = std::filesystem;

namespace stoatworks
{
namespace arena_presets
{
namespace
{
constexpr const char* kLedgerMagic = "stoatworks-arena-presets 1";

std::string lower( std::string s )
{
	for( char& c : s )
		if( c >= 'A' && c <= 'Z' )
			c = char( c - 'A' + 'a' );
	return s;
}

std::string env( const char* name )
{
	const char* v = std::getenv( name );
	return v ? std::string( v ) : std::string();
}

/// Relative paths come from the compiled-in table and are ASCII by
/// construction (the build tool refuses anything else), so u8path is exact.
fs::path rel( const char* p )
{
	return fs::u8path( p );
}

bool readFile( const fs::path& p, std::string& out )
{
	std::ifstream in( p, std::ios::binary );
	if( !in )
		return false;
	std::ostringstream ss;
	ss << in.rdbuf();
	out = ss.str();
	return bool( in ) || in.eof();
}

/// Write beside the target, then rename over it, so Resolume never reads half
/// a preset and an interrupted write never leaves one.
bool writeFileAtomic( const fs::path& p, const unsigned char* data, std::size_t size )
{
	std::error_code ec;
	fs::create_directories( p.parent_path(), ec );
	fs::path tmp = p;
	tmp += ".stoatworks-tmp";
	{
		std::ofstream out( tmp, std::ios::binary | std::ios::trunc );
		if( !out )
			return false;
		out.write( reinterpret_cast< const char* >( data ), std::streamsize( size ) );
		if( !out )
		{
			out.close();
			fs::remove( tmp, ec );
			return false;
		}
	}
	fs::rename( tmp, p, ec );
	if( ec )
	{
		fs::remove( tmp, ec );
		return false;
	}
	return true;
}

struct Ledger
{
	std::string stamp;
	std::map< std::string, std::string > hashes;//relative path -> hash we wrote
};

bool readLedger( const fs::path& p, Ledger& ledger )
{
	std::string text;
	if( !readFile( p, text ) )
		return false;
	std::istringstream in( text );
	std::string line;
	if( !std::getline( in, line ) || line != kLedgerMagic )
		return false;
	while( std::getline( in, line ) )
	{
		if( !line.empty() && line.back() == '\r' )
			line.pop_back();
		if( line.rfind( "set ", 0 ) == 0 )
		{
			ledger.stamp = line.substr( 4 );
			continue;
		}
		const std::size_t sp = line.find( ' ' );
		if( sp == std::string::npos || sp == 0 )
			continue;
		ledger.hashes[ line.substr( sp + 1 ) ] = line.substr( 0, sp );
	}
	return true;
}

bool writeLedger( const fs::path& p, const Ledger& ledger )
{
	std::string text = std::string( kLedgerMagic ) + "\n";
	text += "set " + ledger.stamp + "\n";
	for( const auto& kv : ledger.hashes )
		text += kv.second + " " + kv.first + "\n";
	return writeFileAtomic( p, reinterpret_cast< const unsigned char* >( text.data() ), text.size() );
}

std::string setStamp( const File* files, std::size_t count )
{
	std::string all;
	for( std::size_t i = 0; i < count; ++i )
	{
		all += files[ i ].path;
		all += '\n';
		all += hashOf( files[ i ].data, files[ i ].size );
		all += '\n';
	}
	return hashOf( reinterpret_cast< const unsigned char* >( all.data() ), all.size() );
}

/// Every folder the set installs into, which is how "the user's preset tree
/// was reset" is told apart from "the user deleted one preset".
std::set< std::string > groupFolders( const File* files, std::size_t count )
{
	std::set< std::string > groups;
	for( std::size_t i = 0; i < count; ++i )
		groups.insert( rel( files[ i ].path ).parent_path().generic_u8string() );
	return groups;
}

#if defined( _WIN32 )
fs::path knownFolder( REFKNOWNFOLDERID id )
{
	PWSTR raw = nullptr;
	fs::path result;
	if( SUCCEEDED( SHGetKnownFolderPath( id, 0, nullptr, &raw ) ) && raw )
		result = fs::path( std::wstring( raw ) );
	if( raw )
		CoTaskMemFree( raw );
	return result;
}
#endif

fs::path documentsFolder()
{
#if defined( _WIN32 )
	return knownFolder( FOLDERID_Documents );
#else
	const std::string home = env( "HOME" );
	return home.empty() ? fs::path() : fs::u8path( home ) / "Documents";
#endif
}

fs::path ledgerFolder()
{
#if defined( _WIN32 )
	const fs::path base = knownFolder( FOLDERID_RoamingAppData );
	return base.empty() ? base : base / "Stoatworks" / "arena-presets";
#else
	const std::string home = env( "HOME" );
	return home.empty() ? fs::path()
	                    : fs::u8path( home ) / "Library" / "Application Support" / "Stoatworks" / "arena-presets";
#endif
}

std::once_flag g_once;
} // namespace

std::string hashOf( const unsigned char* data, std::size_t size )
{
	unsigned long long h = 1469598103934665603ULL;
	for( std::size_t i = 0; i < size; ++i )
	{
		h ^= data[ i ];
		h *= 1099511628211ULL;
	}
	char buf[ 17 ];
	std::snprintf( buf, sizeof buf, "%016llx", h );
	return buf;
}

std::string hostEdition()
{
	std::string exe;
#if defined( _WIN32 )
	wchar_t buf[ 4096 ];
	const DWORD n = GetModuleFileNameW( nullptr, buf, DWORD( sizeof buf / sizeof buf[ 0 ] ) );
	if( n == 0 || n >= sizeof buf / sizeof buf[ 0 ] )
		return {};
	exe = lower( fs::path( std::wstring( buf, n ) ).stem().u8string() );
#elif defined( __APPLE__ )
	char buf[ 4096 ];
	uint32_t size = sizeof buf;
	if( _NSGetExecutablePath( buf, &size ) != 0 )
		return {};
	exe = lower( fs::u8path( buf ).stem().u8string() );
#else
	return {};
#endif
	if( exe == "arena" )
		return "Arena";
	if( exe == "avenue" )
		return "Avenue";
	return {};
}

Report installInto( const std::string& presetsRootU8, const std::string& ledgerPathU8,
                    const File* files, std::size_t count )
{
	Report r;
	const fs::path root       = fs::u8path( presetsRootU8 );
	const fs::path ledgerPath = fs::u8path( ledgerPathU8 );
	std::error_code ec;

	Ledger old;
	const bool haveLedger = readLedger( ledgerPath, old );
	const std::string stamp = setStamp( files, count );

	// A group folder that is not there at all means Resolume's preset tree was
	// reset (a new machine, a fresh Documents), not that the user deleted our
	// presets one by one -- so it is installed again from scratch.
	std::set< std::string > missingGroups;
	for( const std::string& g : groupFolders( files, count ) )
		if( !fs::is_directory( root / fs::u8path( g ), ec ) )
			missingGroups.insert( g );

	if( haveLedger && old.stamp == stamp && missingGroups.empty() )
	{
		r.skipped = true;
		r.reason  = "already installed";
		return r;
	}

	Ledger next;
	next.stamp  = stamp;
	next.hashes = old.hashes;//entries for files a release dropped stay recognisable

	for( std::size_t i = 0; i < count; ++i )
	{
		const File& f        = files[ i ];
		const std::string p  = f.path;
		const std::string h  = hashOf( f.data, f.size );
		const fs::path where = root / rel( f.path );
		const auto known     = old.hashes.find( p );
		const bool ours      = known != old.hashes.end();
		const bool groupGone = missingGroups.count( rel( f.path ).parent_path().generic_u8string() ) > 0;

		if( fs::exists( where, ec ) )
		{
			std::string current;
			if( !readFile( where, current ) )
			{
				++r.failed;
				continue;
			}
			const std::string ch = hashOf( reinterpret_cast< const unsigned char* >( current.data() ), current.size() );
			if( ch == h )
			{
				++r.unchanged;
				next.hashes[ p ] = h;
			}
			else if( ours && known->second == ch )
			{
				if( writeFileAtomic( where, f.data, f.size ) )
				{
					++r.updated;
					next.hashes[ p ] = h;
				}
				else
					++r.failed;
			}
			else if( ours )
				++r.keptUserEdit;
			else
				++r.keptForeign;
		}
		else if( ours && !groupGone )
		{
			++r.keptDeleted;
		}
		else if( writeFileAtomic( where, f.data, f.size ) )
		{
			++r.written;
			next.hashes[ p ] = h;
		}
		else
			++r.failed;
	}

	// A failed write leaves the stamp unset so the next process tries again.
	if( r.failed )
		next.stamp = "incomplete";
	if( !writeLedger( ledgerPath, next ) )
		r.reason = "could not write the ledger";
	return r;
}

void install( const char* ledgerKey, const File* files, std::size_t count, LogFn log )
{
	std::call_once( g_once, [ & ]() {
		try
		{
			if( count == 0 )
				return;
			// The host first: outside Resolume nothing is installed and nothing is
			// logged, opted out or not, so a harness's constructor stays silent.
			const std::string edition = hostEdition();
			if( edition.empty() )
				return;//not Resolume: nothing of ours belongs in this host's folders
			if( lower( env( "STOATWORKS_ARENA_PRESETS" ) ) == "off" )
			{
				if( log )
					log( "arena presets: STOATWORKS_ARENA_PRESETS=off, not installing" );
				return;
			}

			const fs::path docs   = documentsFolder();
			const fs::path ledger = ledgerFolder();
			if( docs.empty() || ledger.empty() )
			{
				if( log )
					log( "arena presets: no Documents or ledger folder, not installing" );
				return;
			}
			const fs::path root = docs / ( "Resolume " + edition ) / "Presets";
			const fs::path file = ledger / ( std::string( ledgerKey ) + "-" + lower( edition ) + ".txt" );

			const Report r = installInto( root.u8string(), file.u8string(), files, count );
			if( log && !r.skipped )
			{
				log( "arena presets: " + root.u8string() + ": " + std::to_string( r.written ) + " written, "
				     + std::to_string( r.updated ) + " updated, " + std::to_string( r.unchanged ) + " unchanged, "
				     + std::to_string( r.keptUserEdit ) + " kept (user edit), "
				     + std::to_string( r.keptDeleted ) + " kept deleted, "
				     + std::to_string( r.keptForeign ) + " kept (not ours), "
				     + std::to_string( r.failed ) + " failed"
				     + ( r.reason.empty() ? "" : " - " + r.reason ) );
			}
		}
		catch( ... )
		{
			if( log )
				log( "arena presets: install threw, presets skipped" );
		}
	} );
}

} // namespace arena_presets
} // namespace stoatworks
